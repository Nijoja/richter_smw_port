/* richter_step.c - M3 bridge: shadow FSM (M3-A) and FSM ownership (M3-B).
 *
 * One rich_step_tick() per in-level game frame:
 *   1. gate on the exact M2 gameplay predicate (game_mode==20, state==0,
 *      no pause/message/freeze/sprite-lock/end-level)
 *   2. sync the FSM position from SMW (read-only)
 *   3. set the flat ground plane from player_blocked_flags bit 2, else put it
 *      1048 px below the player (24 px snap + 1024 px slack, so fsm_physics
 *      can never magnet the player down)
 *   4. map the real RichInput latch to RichFsmInput exactly like
 *      out/glue_final_ds/richter_glue.c:256-272
 *   5. rich_fsm_step()
 *   6. trace one row and bump s_frame
 *
 * Default (RICHTER_OWN unset/0) is M3-A shadow: s_owns stays 0 and no SMW
 * position, velocity or pose byte is written here.  RICHTER_OWN=1 publishes
 * the FSM's post-step position and 1/16-px velocity plus the collision
 * selector flags, and sets s_owns so PlayerState00_00CD24 skips
 * UpdatePlayerSpritePosition and PlayerState00_00CD82 skips the vanilla
 * physics chain.  HandlePlayerLevelCollision still runs in both cases.
 *
 * The only writes outside this TU are the autopilot bytes in
 * PollJoypadInputs (before rich_input_update) and main.c's clean-exit flag.
 *
 * The body is compiled only under RICHTER_PORT so the vanilla build stays
 * byte-identical to upstream.
 */
#include "richter_step.h"

#ifdef RICHTER_PORT

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Include order is load-bearing: RichInput must be declared before
 * variables.h, whose macros (flag_pause, ...) collide with the predicate
 * parameter names.  richter_fsm.h -> richter_anim.h has no such names. */
#include "richter_input.h"
#include "richter_fsm.h"
#include "richter_sfx.h"
#include "rich_whip_bridge.h"
#include "rich_vram_pager.h"
#include "rich_subweapon.h"
#include "rich_blink.h"    /* RichBlink_InvincibleRefresh (PL_T_INVINCIBLE mirror) */
#include "rich_terrain_probe.h" /* RichTerrain_TileSolid (eject probe) */
#include "funcs.h"        /* CollInfo + GetSpriteClippingA (smw_03.c helper) */
#include "common_rtl.h"   /* types.h + g_ram */
#include "variables.h"

/* Owned by src/smw_00.c (M2); same declaration as smw_rtl.h. */
const RichInput *rich_input_get(void);
/* Eject terrain probe host symbols (rich_vibhuti_normal.c:104-106 pattern). */
uint16_t GetLevelLayoutPtr_Horizontal(int i);
uint16_t GetLevelLayoutPtr_Vertical(int i);
uint8_t LmHook_ModifyMap16IDForSpecialBlocks(uint8_t a);
uint16 GetSprXPos(uint8 k);
uint16 GetSprYPos(uint8 k);
void SprStatus02_Dead_SetNorSprStatus04(uint8 k);
void SpawnContactEffectFromSide_NoKickSound(uint8 k);
void GivePoints(uint8 k, uint8 a);
#ifdef RICHTER_PORT
/* smw_00.c: leading-edge wall probe used by the publish-time sweep. */
int RichPlayerWallBlocked(int box_x, int box_y, int duck, int side);
int RichPipeMouthAt(int box_x, int box_y, int duck, int probe_side);
int RichCentreSolidAt(int box_x, int box_y, int duck);
int RichGrabBlockAt(int box_x, int box_y, int duck, int probe_side);
/* smw_00.c: step-down ground-retention probe for the ground plane. */
int RichGroundBelowFeet(int box_x, int box_y, int *surface_y);
/* smw_00.c: vanilla block reaction at an arbitrary world tile (whip/attack). */
int RichHitBlockAt(int16_t wx, int16_t wy);
/* main.c: packed level-data lookup, used only to identify the loaded level in
 * the diagnostic log. */
extern MemBlk FindInAssetArray(int asset, int idx);
#endif

#define RICH_STEP_Q16_ONE 65536
#define RICH_STEP_FEET_DY 24
#define RICH_STEP_PLANE_SLACK (1024 * RICH_STEP_Q16_ONE)
#define RICH_AP_MAX_ROWS 65536
#define RICH_AP_LINE 2048

typedef struct RichApRow {
  uint8_t hold1, press1, hold2, press2;
} RichApRow;

/* ---- shadow FSM state ------------------------------------------------ */
static RichFsm s_fsm;
static RichFsmOut s_out;
static uint8_t s_ready, s_stepped, s_owns;
static uint8_t s_prevOwned; /* ownership of the previous gated tick */
/* SolidSpriteBlock platform support (see RichStep_PlatTryCarrySnap).
 * surf_top is Solid-time sprite top = post-snap player_ypos+31 (temp-
 * caller safe: $62/$63 temp -8, $A3/$8F temp ends record their Solid-time
 * top, not the restored spr pos). clip_x/clip_w are the GetSpriteClippingA
 * rect at snap time (clip_w<0 = idx>=60, x-check disabled). */
typedef struct {
  uint8_t active, slot, sid;
  int32_t surf_top, clip_x, clip_w;
  int32_t last_dy_q16;  /* surf_top delta of last snap, clamped +-32<<16 */
  int32_t lost_dy_q16;  /* latched on terminal loss while previously grounded */
} RichPlatSupport;
static RichPlatSupport s_plat;
static int32_t s_last_publish_advance_q16; /* H1/H4: diag + anchor comp */
static uint8_t s_plane_src;                /* H4 */
static int32_t s_branch_surf;              /* H4 */
static uint8_t s_plat_note_slot;           /* H5: caller slot for miss notes */
static uint32_t s_plat_carry_count; /* optional trace diagnostics (see fire path) */
static uint8_t s_own_mode, s_own_env_done;
static uint32_t s_frame;
/* Boss damage adapter dedupe (boss-room Phase 1): last counted-hit frame
 * per sprite slot.  Reset in rich_step_level_load() to s_frame-100 so the
 * first hit in a room is never blocked by the cooldown gap (unsigned
 * wraparound makes the initial difference exactly 100). */
static uint32_t s_bossLastHit[12];
static int8_t s_bossHurtDir[12]; /* Iggy/Larry adapter hurt dir: downhill-at-hit latch (-1/+1); 0 = no adapter hurt (vanilla law) */
static uint32_t s_bossRejectLogFrame; /* P0-lite throttle (rich_boss_reject_log) */

/* Water / swim overlay (see rich_step_tick).  While swimming, vanilla SMW
 * keeps the player's motion, so s_owns stays 0; the FSM instead runs as a
 * grounded sandbox that only feeds normal whip + normal subweapon.  s_water
 * is the current/last tick's overlay state (draw hooks read it the way they
 * read s_owns), s_wasWater the previous gated tick's (entry/exit seeding). */
static uint8_t s_water, s_wasWater;

/* Native PL_T_INVINCIBLE mirror (pl_utils.c:192 RicSetInvincibilityFrames;
 * pl_main.c timers loop): ticks remaining.  Refreshed to 16 by the five
 * crash states (pl_main.c:683-690: FLAME_WHIP / HYDROSTORM / THROW_DAGGERS
 * / SUBWPN_CRASH fall through to STAND_IN_AIR) and to 10 while an E31
 * pinwheel blink (rows 0/7) is flashing (pl_blueprints.c:2104-2106).
 * Decremented once per gated tick; DamagePlayer_Hurt() ignores hits for
 * Richter while rich_step_invincible() is 1. */
static uint8_t s_invTimer;

static uint8_t s_pose, s_clip, s_state;
/* FSM x at the start of this tick's step (post-sync), for the publish-time
 * wall sweep. */
static int32_t s_xBeforeStep;

/* ---- SMW item-box mirror (box value 5 = mapped SotN subweapon held) ----
 * s_fsm.subweapon is the inventory truth.  s_box_plw is the plw currently
 * mirrored in player_current_item_box==5 (0 = box holds nothing SotN);
 * s_pending_plw/s_pending_slot are the HUD-primary falling prize (newest
 * per-sprite seed in spr_unused_table1fd6; grants read the seed itself).
 * Character 0 only: the FSM is P1's.
 * The neighbour byte $7E0DC3 (unusedram_7e0dc3, zeroed with the box word
 * on new game) carries the same plw best-effort across save/load/reconcile
 * paths; it is never trusted over the runtime mirror while s_box_plw is
 * set.  Transitions: grant/FORCE-first-init -> box5; hit drop -> pending;
 * re-touch falling 120 -> box5; vanilla store over 5 -> inventory cleared;
 * Bowser-end clear -> held+pending lost; room load -> pending lost, held
 * kept; death/pit/time-up -> no touch (persist). */
static uint8_t s_box_plw;
static uint8_t s_pending_plw;
static uint8_t s_pending_slot = 0xFFu;
static uint8_t s_allow_force_once = 1u; /* RICHTER_FORCE_PLW at first init */
static uint8_t s_new_game_seed;         /* next level load seeds PL_W_NONE (no subweapon; crash = flame whip, engine.js:854) */
static int s_current_level = -1;        /* asset-43 idx of loaded level (3 = room 003) */
static int s_room003_visits;            /* room-003 loads this process (box-set cycling) */

static uint8_t rich_box_neighbor(void) { return unusedram_7e0dc3[0]; }
static void rich_box_neighbor_set(uint8_t v) { unusedram_7e0dc3[0] = v; }

/* PLW -> pack prize item id (engine PLW_TO_ITEM; richter_combat.c:140). */
static const uint8_t kRichPlwToItem[10] = { 0, 14, 15, 17, 16, 19, 18, 20, 21, 22 };

int rich_step_plw_hud_frame(uint8_t plw) {
  /* Boxes4: all PLWs 1..9 map to prize frames (items_frames[0..8] via
   * kRichPlwToItem[plw]-14).  Verified against richter_draw.c: its HUD
   * home pool is s_hudHome[9][RICH_HUD_MAX_GROUPS=8] and every items
   * frame has <=6 groups, so all 9 frames fit; pending pickups draw via
   * rich_step_pending_plw() -> RichHudItem_DrawFalling/Upload.  PLW 0
   * and >9 stay unmapped (-1). */
  if (plw < 1u || plw > 9u) return -1;
  return (int)kRichPlwToItem[plw] - 14;
}

static int rich_plw_mapped(uint8_t plw) {
  return rich_step_plw_hud_frame(plw) >= 0;
}

/* Eject spawn/clear are defined with rich_smw_*_q16 below. */
static void rich_eject_spawn(uint8_t oldPlw);
static void rich_eject_clear_all(void);

/* ---- per-sprite prize storage (spr_unused_table1fd6[12]) -----------------
 * PLW 1..9 seeded per sprite slot after the slot's final sprite init (init
 * clears the byte, smw_07.c:50).  s_pending_* is the HUD-primary only: the
 * newest registration wins, and the accessors lazily validate it (dead /
 * wrong-id / unmapped => clear + promote the lowest live seeded slot), so
 * simultaneous prizes each grant their own PLW on touch. */
int rich_step_prize_convert_ok(void) {
  return (player_current_character == 0u &&
          !RichVramPager_BossStripActive()) ? 1 : 0;
}

uint8_t rich_step_prize_plw(uint8_t slot) {
  uint8_t plw;
  if (slot >= 12u) return 0u;
  plw = spr_unused_table1fd6[slot];
  return rich_plw_mapped(plw) ? plw : 0u;
}

static int rich_prize_slot_live(uint8_t k) {
  return k < 12u && spr_current_status[k] != 0u && spr_spriteid[k] == 120u &&
         rich_step_prize_plw(k) != 0u;
}

uint8_t rich_step_prize_live_plw(uint8_t slot) {
  return rich_prize_slot_live(slot) ? rich_step_prize_plw(slot) : 0u;
}

static void rich_prize_promote(void) {
  uint8_t k;
  if (s_pending_slot < 12u && rich_prize_slot_live(s_pending_slot)) return;
  s_pending_plw = 0u;
  s_pending_slot = 0xFFu;
  for (k = 0; k < 12u; k++) {
    if (rich_prize_slot_live(k)) {
      s_pending_plw = rich_step_prize_plw(k);
      s_pending_slot = k;
      return;
    }
  }
}

void rich_step_prize_seed(uint8_t slot, uint8_t plw) {
  if (slot >= 12u) return;
  spr_unused_table1fd6[slot] = plw;
  if (rich_plw_mapped(plw)) { /* newest registration = HUD-primary */
    s_pending_plw = plw;
    s_pending_slot = slot;
  }
}

void rich_step_prize_clear(uint8_t slot) {
  if (slot >= 12u) { rich_prize_promote(); return; }
  spr_unused_table1fd6[slot] = 0u;
  if (s_pending_slot == slot) {
    s_pending_plw = 0u;
    s_pending_slot = 0xFFu;
    rich_prize_promote();
  }
}

static void rich_prize_clear_all(void) {
  uint8_t k;
  for (k = 0; k < 12u; k++) spr_unused_table1fd6[k] = 0u;
  s_pending_plw = 0u;
  s_pending_slot = 0xFFu;
}

uint8_t rich_step_subweapon(void) { return s_ready ? s_fsm.subweapon : 0u; }
uint8_t rich_step_box_plw(void) { return s_box_plw; }
uint8_t rich_step_pending_plw(void) { rich_prize_promote(); return s_pending_plw; }
uint8_t rich_step_pending_slot(void) { rich_prize_promote(); return s_pending_slot; }
int rich_step_current_level(void) { return s_current_level; }

/* Room-003 item-box set variant: 0 on the 1st room-003 load of this
 * process, 1 on the 2nd, alternating ((visits-1)&1 after the increment
 * in rich_step_level_load).  0 before any room-003 load. */
int rich_step_box_set_variant(void) {
  if (s_room003_visits <= 0) return 0;
  return (s_room003_visits - 1) & 1;
}

void rich_step_grant_subweapon(uint8_t plw) {
  if (plw == 0u || plw > 9u) return;
  if (s_ready) s_fsm.subweapon = plw;
  if (rich_plw_mapped(plw) && player_current_character == 0u) {
    s_box_plw = plw;
    if (s_pending_slot != 0xFFu) rich_step_prize_clear(s_pending_slot);
    player_current_item_box = 5u;
    rich_box_neighbor_set(plw);
  } else {
    s_box_plw = 0u;
    rich_box_neighbor_set(0u);
  }
}

void rich_step_on_drop_box5(uint8_t slot) {
  uint8_t held = s_box_plw;
  if (!held && s_ready) held = s_fsm.subweapon;
  if (!held) {
    uint8_t nb = rich_box_neighbor();
    if (nb >= 1u && nb <= 9u) held = nb;
  }
  s_box_plw = 0u;
  if (s_ready) s_fsm.subweapon = 0u; /* throw unavailable; crash = flame whip */
  if (!rich_plw_mapped(held)) {
    /* Box held a value with no mapped plw (unknown save edge): the falling
     * sprite 120 still spawns by vanilla rules, but nothing is seeded, so
     * its pickup falls through the vanilla table (points only).  Only make
     * sure the HUD-primary is not pointing at the dropped slot. */
    if (s_pending_slot == slot) rich_step_prize_clear(slot);
    rich_box_neighbor_set(0u);
    return;
  }
  /* Slot was initialized at spawn (smw_02.c) before this call, so the seed
   * written here survives; it also becomes the HUD-primary (dropped-reserve
   * recovery has top world-art priority). */
  rich_step_prize_seed(slot, held);
  rich_box_neighbor_set(held);
}

/* Block-spawned pending pickup: deliberately does NOT clear the held box or
 * the FSM inventory and does NOT touch the neighbour byte (pending_lost /
 * level-load keep it consistent with s_box_plw).  Pickup grants via
 * rich_step_on_recollect(); offscreen/level-load loses it like a drop. */
void rich_step_begin_pending(uint8_t plw, uint8_t slot) {
  if (!rich_plw_mapped(plw)) return; /* unmapped plw: no drawable pending */
  rich_step_prize_seed(slot, plw);
}

static const uint8_t kRichBlockPrizeCycle[9] = { 1, 2, 3, 4, 7, 8, 5, 6, 9 }; /* cost order */
static uint8_t s_block_prize_idx; /* deterministic loop counter; reset on new game */
/* Frame-mixed deterministic loop: peek offsets the cycle by s_frame % 9, so
 * the starting point shifts pseudo-randomly with timing, while commit()
 * still advances s_block_prize_idx by 1 per converted block.  Same-frame
 * blocks therefore get different items, consecutive-frame blocks get a
 * +2 combined shift, and identical inputs/frame timing replay
 * deterministically.  s_block_prize_idx resets on new game
 * (rich_step_on_new_game); s_frame resets in rich_step_reset(). */
uint8_t rich_step_block_prize_peek(void) {
  uint8_t idx = (uint8_t)((s_block_prize_idx +
                           (uint8_t)(s_frame % 9u)) % 9u);
  return kRichBlockPrizeCycle[idx];
}
void rich_step_block_prize_commit(void) {
  s_block_prize_idx = (uint8_t)((s_block_prize_idx + 1u) % 9u);
}
uint8_t rich_step_next_block_prize(void) {
  uint8_t plw = rich_step_block_prize_peek();
  rich_step_block_prize_commit();
  return plw;
}

uint8_t rich_step_prize_alloc(uint8_t slot) {
  /* Every caller has already proven the slot owned (sprite allocated and
   * initialized), so the frame-mixed cycle step commits exactly once here. */
  uint8_t plw = rich_step_next_block_prize();
  rich_step_prize_seed(slot, plw);
  return plw;
}

int rich_step_on_recollect(uint8_t slot) {
  uint8_t plw = rich_step_prize_plw(slot);
  uint8_t old;
  if (!plw) return 0;
  /* Capture the previously held PLW before the overwrite: a different old
   * subweapon ejects behind the player (SotN swap; same-item = no eject). */
  old = s_box_plw ? s_box_plw
                  : ((s_ready && rich_plw_mapped(s_fsm.subweapon))
                         ? s_fsm.subweapon
                         : 0u);
  rich_step_prize_clear(slot);
  if (s_ready) s_fsm.subweapon = plw;
  s_box_plw = plw;
  player_current_item_box = 5u;
  rich_box_neighbor_set(plw);
  if (old && old != plw) rich_eject_spawn(old);
  return 1;
}

void rich_step_on_vanilla_replace(void) {
  /* Vanilla item stored over box 5: the SotN inventory is overwritten
   * (known short-term issue; a future wave replaces vanilla box items
   * with SotN subweapons).  A falling pending item, if any, stays
   * recoverable exactly like a vanilla dropped item would. */
  if (s_box_plw && s_ready && s_fsm.subweapon == s_box_plw)
    s_fsm.subweapon = 0u;
  s_box_plw = 0u;
  rich_box_neighbor_set(0u);
}

void rich_step_on_box5_cleared(void) {
  if (s_box_plw && s_ready && s_fsm.subweapon == s_box_plw)
    s_fsm.subweapon = 0u;
  s_box_plw = 0u;
  rich_prize_clear_all();
  rich_box_neighbor_set(0u);
}

void rich_step_on_pending_lost(uint8_t slot) {
  if (slot != 0xFFu)
    rich_step_prize_clear(slot);
  else
    rich_prize_promote();
  rich_box_neighbor_set(s_box_plw);
}

void rich_step_on_new_game(void) {
  s_box_plw = 0u;
  rich_prize_clear_all();
  rich_eject_clear_all();
  s_block_prize_idx = 0u;
  s_allow_force_once = 1u;
  s_new_game_seed = 1u;
  if (s_ready) s_fsm.subweapon = 0u;
  rich_box_neighbor_set(0u);
}

/* Per-tick mirror reconciliation + pending phantom sweep.  Runs only on
 * gated gameplay ticks.  While an item is falling the box is 0 and the
 * pending state is authoritative (a vanilla store in that window leaves
 * pending recoverable, matching vanilla dropped-item re-collect). */
static void rich_step_box_sync_tick(void) {
  if (player_current_character != 0u) return;
  {
    /* Seed sweep: any seed whose slot is no longer a live sprite-120 prize
     * (offscreen erase, slot reuse, id change) dies here; then promote the
     * HUD-primary.  While any live prize exists the pending state stays
     * authoritative and box sync below is deferred, as before. */
    uint8_t k;
    for (k = 0; k < 12u; k++)
      if (spr_unused_table1fd6[k] && !rich_prize_slot_live(k))
        spr_unused_table1fd6[k] = 0u;
    rich_prize_promote();
    if (s_pending_plw) return;
  }
  if (player_current_item_box == 5u) {
    if (!s_box_plw) {
      uint8_t plw = (s_ready && rich_plw_mapped(s_fsm.subweapon))
                        ? s_fsm.subweapon
                        : rich_box_neighbor();
      if (rich_plw_mapped(plw)) {
        s_box_plw = plw;
        if (s_ready) s_fsm.subweapon = plw;
        rich_box_neighbor_set(plw);
      }
    } else if (s_ready && s_fsm.subweapon != s_box_plw) {
      s_fsm.subweapon = s_box_plw; /* box mirror is authoritative */
    }
    return;
  }
  if (s_box_plw) {
    if (s_ready && s_fsm.subweapon == s_box_plw) s_fsm.subweapon = 0u;
    s_box_plw = 0u;
    rich_box_neighbor_set(0u);
  }
}

/* No camera state is kept here: publish never rewrites the level's scroll
 * setting or the mirror (see the vertical-camera block in
 * rich_step_publish), so there is nothing to save/restore across a jump or
 * a pipe/sublevel load and nothing that can leak into the next room. */

/* ---- trace ------------------------------------------------------------ */
static FILE *s_trace;
static uint8_t s_trace_tried;
static uint8_t s_start_marker;
static uint8_t s_aborted;

/* ---- autopilot -------------------------------------------------------- */
static RichApRow s_ap_rows[RICH_AP_MAX_ROWS];
static uint32_t s_ap_count;
static uint32_t s_ap_next;
static uint8_t s_ap_loaded;
static uint8_t s_ap_enabled;
static uint8_t s_ap_pending_done;
static int32_t s_ap_latched;            /* table row whose bytes were latched */
static char s_ap_path[1024];
static uint8_t s_finished;

/* ---- shadow invariant counters --------------------------------------- */
static uint8_t s_inv_bad_state;
static uint8_t s_inv_bad_ground;
static uint8_t s_inv_anchor_noted;
static uint8_t s_inv_reported;

static uint8_t rich_clamp1(uint8_t v) { return (uint8_t)(v != 0); }

/* Coins are hearts under RICHTER_PORT (this TU is compiled only then): SMW's
 * coin count is the authoritative balance, capped at 99; s_fsm.hearts is a
 * per-tick cache synced in/out at rich_step_tick() boundaries. */
static uint8_t rich_clamp99(uint8_t v) { return (uint8_t)(v > 99 ? 99 : v); }

/* ---- M3-B ownership --------------------------------------------------- */

/* Opt-in per process.  Read once so a tick never sees a half-changed mode.
 * Unset/empty/0/off/false keeps the M3-A shadow path byte-for-byte. */
static int rich_step_own_mode(void) {
  const char *v;
  if (s_own_env_done) return s_own_mode;
  s_own_env_done = 1;
  v = getenv("RICHTER_OWN");
  if (!v || !*v) return 0;
  if (strcmp(v, "0") == 0 || strcmp(v, "off") == 0 ||
      strcmp(v, "OFF") == 0 || strcmp(v, "false") == 0)
    return 0;
  s_own_mode = 1;
  fprintf(stderr, "richter_step: RICHTER_OWN=%s -> FSM ownership\n", v);
  return s_own_mode;
}

/* Q16 px/tick -> SMW 1/16 px/tick.  >>12 is exact: 65536/4096 = 16. */
static int32_t rich_step_clamp_speed(int32_t v) {
  if (v > 127) return 127;
  if (v < -128) return -128;
  return v;
}

/* Publish the FSM's final post-step state so the vanilla tile collision runs
 * on FSM motion instead of vanilla HandlePlayerPhysics motion.
 *
 * The bridge anchor is player_ypos + 8 (rich_smw_y_q16), so the inverse
 * subtracts 8.  SMW has an 8-bit subpixel; the low 16 bits of the Q16
 * fraction are truncated to bits 8..15, which is the exact SMW subpixel.
 * SMW speed is signed 1/16 px/tick, i.e. Q16 >> 12.
 *
 * player_xspeed/yspeed are uint8 macros; writing the int8 bit pattern back
 * through uint8 is what the rest of SMW reads. */
static void rich_step_publish(void) {
  int32_t vx = rich_step_clamp_speed(s_out.vx_q16 >> 12);
  int32_t vy = rich_step_clamp_speed(s_out.vy_q16 >> 12);
  int32_t xq = s_out.x_q16;

  /* High-speed wall sweep. SMW selects its wall probes from
   * player_xpos & 0xF, so a >2 px step can cross the half-tile boundary and
   * flip the probe to the opposite side, losing a wall that is already
   * overlapped.  Blade dash is 5.5 px/tick, so it can tunnel through a
   * normal wall before the 1 px/frame push-out resolves it.  Walk the
   * proposed X in 1 px steps in box-left space and stop at the last clear
   * pixel; if the start box is already blocked on the motion side, back
   * out directionally instead of publishing into the wall.  Slopes
   * (tile >= 0x6E) and thin/special tiles are left to vanilla collision. */
  {
    int x0 = (int)(s_xBeforeStep >> 16);
    int x1 = (int)(xq >> 16);
    int side = (x1 > x0) ? 1 : (x1 < x0 ? -1 : 0);
    int diff = x1 - x0;
    if (diff < 0) diff = -diff;
    if (side != 0 && diff < 64) {
      int duck = (s_out.state == RICH_FSM_SLIDE ||
                  s_out.state == RICH_FSM_SLIDE_KICK ||
                  s_out.state == RICH_FSM_CROUCH) ? 1 : 0;
      int ytop = (int)((s_out.y_q16 >> 16) - 8);
      /* Sweep in SMW box-left space: RichPlayerWallBlocked treats its
       * argument as player_xpos (box left, probes +14/+2), while x0/x1 are
       * FSM centres (box left + 8). Stop at the LAST CLEAR pixel; if the
       * start box is already blocked on the motion side, back out to the
       * last clear pixel (also clear on the reverse side) instead of
       * publishing unchecked motion into the wall. */
      int bx0 = x0 - 8, bx1 = x1 - 8;
      int safe_bx = bx0;
      int clamped = 0;
      if (RichPlayerWallBlocked(bx0, ytop, duck, side)) {
        int k, found = 0;
        for (k = 1; k <= 16; k++) {
          int cand = bx0 - side * k;
          if (RichPlayerWallBlocked(cand, ytop, duck, side)) continue;
          if (RichPlayerWallBlocked(cand, ytop, duck, -side)) break;
          safe_bx = cand; found = 1; break;
        }
        if (!found) safe_bx = bx0;   /* still blocked at cap: refuse motion */
        clamped = 1;
      } else {
        int i;
        for (i = bx0 + side; ; i += side) {
          if (RichPlayerWallBlocked(i, ytop, duck, side)) {
            safe_bx = i - side;      /* last clear pixel */
            break;
          }
          safe_bx = i;
          if (i == bx1) break;
        }
        if (safe_bx != bx1) clamped = 1;
      }
      /* Pipe-mouth window adjustment: EB77 entry needs the decisive side
       * probe in tile 0x3F with the centre probe still out of the mouth
       * column ([M-14,M-9] rightward / [M+8,M+13] leftward). The sweep
       * alone stops 1 px short standing (rim tile 0x3B) or overshoots
       * ducking to the shaft stop (centre inside 0x3F -> crush path).
       * Backoff clamp is ungated safety; the +1 entry nudge mirrors
       * EB77's own gates using this frame's to-be-published selectors
       * (live SMW facing/in-air are stale until :562-567 below). */
      if (RichPipeMouthAt(safe_bx, ytop, duck, side)) {
        if (RichCentreSolidAt(safe_bx, ytop, duck)) {
          int k, found = 0;
          for (k = 1; k <= 16; k++) {
            int cand = safe_bx - side * k;
            if (!RichCentreSolidAt(cand, ytop, duck)) {
              safe_bx = cand; found = 1; break;
            }
          }
          if (!found) safe_bx = bx0;  /* StdObj10 needs <=10 px; refuse motion */
          clamped = 1;
        }
        /* else: already in window centre-clear -- publish as sweep decided */
      } else {
        int cand = safe_bx + side;
        int hdir = ((cand & 15) >= 8) ? 1 : 0;
        int facing = (s_out.facing < 0) ? 0 : 1;
        if (s_out.grounded && facing != hdir &&
            ((hdir == 0 && side > 0) || (hdir == 1 && side < 0)) &&
            (io_controller_hold1 & (facing ? 1 : 2)) != 0 &&
            RichPipeMouthAt(cand, ytop, duck, side) &&
            !RichCentreSolidAt(cand, ytop, duck)) {
          safe_bx = cand;             /* standing 1 px short -> window edge */
          clamped = 1;
        }
      }
      if (clamped) {
        xq = (int32_t)(safe_bx + 8) << 16;
        s_out.x_q16 = xq;
        s_out.vx_q16 = 0;
        if (s_fsm.vx != 0) s_fsm.vx = 0;
        vx = 0;
      }
    }
  }

  /* Grab-block contact nudge: the sweep stops at the last
   * probe-clear pixel, 1 px short of EB77's decisive side probe, so
   * tile-46 side grabs never reach CheckIfGrabbingThrowBlock. On
   * the Y press edge, if advancing 1 px toward facing reaches
   * EB77's exact-contact tile 46 with the centre probe clear,
   * publish that flush pixel and let vanilla EB77 grab this same
   * tick. Runs even when side==0 (stop next to the block, then
   * press Y). Gates mirror CheckIfGrabbingThrowBlock
   * (smw_00.c:6284) plus the interaction-disable bypass
   * (smw_00.c:5527); duck/facing are the to-be-published selectors.
   * Placed before the prev-verdict block and screen-edge clamp so
   * both can veto (pipe-window precedent). */
  {
    int bxCur, dir, cand, duck2, ytop2;
    if ((io_controller_press1 & 0x40) != 0 &&
        !(player_riding_yoshi_flag | player_carrying_something_flag2) &&
        !player_disable_object_interaction_flag) {
      bxCur = (int)(xq >> 16) - 8;
      dir = (s_out.facing < 0) ? -1 : 1;
      cand = bxCur + dir;
      duck2 = (s_out.state == RICH_FSM_SLIDE ||
               s_out.state == RICH_FSM_SLIDE_KICK ||
               s_out.state == RICH_FSM_CROUCH) ? 1 : 0;
      ytop2 = (int)((s_out.y_q16 >> 16) - 8);
      if (RichGrabBlockAt(cand, ytop2, duck2, dir) &&
          !RichCentreSolidAt(cand, ytop2, duck2)) {
        xq = (int32_t)(cand + 8) << 16;
        s_out.x_q16 = xq;
        s_out.vx_q16 = 0;
        if (s_fsm.vx != 0) s_fsm.vx = 0;
        vx = 0;
      }
    }
  }

  /* A previous-frame side verdict is authoritative for this frame's motion:
   * do not keep feeding the FSM into a wall while vanilla's 1 px/frame
   * push-out is still resolving.  Allows moving away immediately. */
  {
    int32_t start = s_xBeforeStep;
    int into = (((player_blocked_flags & 2) != 0 && xq < start) ||
                ((player_blocked_flags & 1) != 0 && xq > start));
    if (into) {
      xq = start;
      s_out.x_q16 = start;
      s_out.vx_q16 = 0;
      if (s_fsm.vx != 0) s_fsm.vx = 0;
      vx = 0;
    }
  }

  /* World/screen edge: SMW kills at player_on_screen_pos_x >= 0xF0 when the
   * level has no side exit.  Keep the box inside screen 0..0xEF instead so
   * the camera boundary is a wall, not a death plane; side-exit levels keep
   * their vanilla crossing.
   *
   * Only clamp when the player is genuinely at the visible edge.  On the
   * first frame after a pipe/sublevel load the camera can still hold the
   * previous level's scroll value, so screen_x differs by hundreds of pixels;
   * clamping there teleports the player into the wrong part of the new level
   * (seen as a prize-room spawn above the room, then a fall death).  The
   * vanilla check is a uint8 compare, so the left edge wraps too: use the same
   * small window on both sides. */
  if (!flag_side_exits) {
    int32_t cam = (int32_t)(int16_t)mirror_current_layer1_xpos;
    int32_t screen = (xq >> 16) - cam;  /* box centre relative to camera */
    int32_t clamped = xq;
    /* SMW tests (uint8)(player_on_screen_pos_x) >= 0xF0, where
     * player_on_screen_pos_x = screen - 8.  That wraps, so the actual death
     * strips are centre-screen -8..7 and 0xF8..0x107.  Clamp only inside
     * those strips: after a pipe/sublevel load the camera can still hold the
     * previous level's value, and clamping a hundreds-of-pixels mismatch
     * teleports Richter into the wrong part of the new level. */
    if (screen < 8 && screen >= -8)
      clamped = (cam + 8) << 16;      /* box left = camera left edge */
    else if (screen > 0xEF && screen <= 0x107)
      clamped = (cam + 0xEF) << 16;   /* keep the verified 8 px edge buffer */
    if (clamped != xq) {
      xq = clamped;
      s_out.x_q16 = xq;
      s_out.vx_q16 = 0;
      if (s_fsm.vx != 0) s_fsm.vx = 0;
      vx = 0;
    }
  }

  /* Publish the SMW box CENTRE, not its left edge. The box is 16 px wide
   * (HITBOX_SPEC.md:93-94), centre = left + 8; FSM origin O is the sprite
   * centre. Y already anchors box bottom to feet on line 137 below. */
  player_xpos = (uint16)(int16)((xq >> 16) - 8);
  player_sub_xpos = (uint8)((xq >> 8) & 0xFF);
  player_ypos = (uint16)(int16)((s_out.y_q16 >> 16) - 8);
  player_sub_ypos = (uint8)((s_out.y_q16 >> 8) & 0xFF);

  /* Sprite-standing advance (verify4): owned publishes skip vanilla's
   * UpdatePlayerSpritePosition, so on a +1px descent step the live
   * clip bottom touches an S+D=31 custom rect with zero overlap and
   * the snap misses (FALL pairs / tile dips).  When last Process
   * snapped (Branch-A predicate) and this publish is grounded with
   * vy==0, advance the SMW box 1px like UpdatePlayerSpritePosition
   * does for yspeed=16 (smw_00.c:5340-5342; sub_ypos preserved).
   * A firing snap overwrites player_ypos every frame, so this never
   * accumulates; tile standing (misc==0) is untouched.  Cloud is
   * excluded: its handler never snaps player_ypos, so +1 would
   * ratchet via the next tick's sync.
   * Interactive Layer-2 carry (r5): vanilla RunPlayerBlockCode_00EEE1
   * (smw_00.c:6060-6064) adds +40 to yspeed on a Layer-2 floor hit and
   * UpdatePlayerSpritePosition (smw_00.c:5340-5342) pre-moves the box
   * +2px + 128/256 subpx next frame before collision.  Owned publishes
   * skip that integration and overwrite the 40 (player_yspeed = vy at
   * :582), so a 1px Layer-2 descent presents feet 1px above the shifted
   * tile top and the floor probe misses.  Reproduce the positional
   * advance: sprites_layer2_is_touched_flag still holds last collision's
   * value here (reset at smw_00.c:5657 runs in the next collision).
   * Collision snaps player_ypos back to the tile top each frame, so
   * this never accumulates; the slope-peak path (smw_00.c:6050) never
   * sets the flag, matching vanilla.  Sprite advance takes precedence
   * (vanilla Process snap yspeed=16 overwrites collision +40). */
  s_last_publish_advance_q16 = 0;
  if (s_out.grounded && s_out.vy_q16 == 0 &&
      !flag_player_in_lakitus_cloud &&
      s_out.state != RICH_FSM_JUMP &&
      s_out.state != RICH_FSM_HIGH_JUMP &&
      s_out.state != RICH_FSM_BACKFLIP &&
      s_out.state != RICH_FSM_SLIDE_KICK_AIR) {
    if (misc_player_on_solid_sprite != 0 &&
        misc_player_on_solid_sprite != 2) {
      player_ypos = (uint16)(int16)((int16_t)player_ypos + 1);
      s_last_publish_advance_q16 = RICH_STEP_Q16_ONE;
    } else if (misc_player_on_solid_sprite == 0 &&
               (misc_level_layout_flags & 0x80) != 0 &&
               sprites_layer2_is_touched_flag != 0) {
      uint16_t ty = (uint16_t)((uint16_t)player_sub_ypos +
                               (uint8_t)(40 * 16));
      player_sub_ypos = (uint8_t)ty;
      player_ypos = (uint16)(int16)((int16_t)player_ypos +
                                    (40 >> 4) + (int)(ty >> 8));
      s_last_publish_advance_q16 = 40 * 16 * 256; /* 2.5px in Q16 */
    }
  }

  player_xspeed = (uint8)(int8)vx;
  player_yspeed = (uint8)(int8)vy;

  /* Vertical camera: the level owns this policy; publish must not.
   *
   * flag_layer1_vert_scroll_level_setting is a load-time header byte
   * (LoadLevelHeader, smw_05.c:615; forced to 1 at load only for vertical
   * layouts). The previous code rewrote it to 1 on every rising frame and
   * restored a saved copy at the apex. That was unsound, not mistimed:
   *  - Setting 0 (fixed camera): HandleStandardLevelCameraScroll_00F7F4
   *    is gated off entirely (smw_00.c:6743), so dragging the mirror up
   *    during the rise and restoring 0 at the apex left it frozen raised
   *    with no down-slew ever again. screen_y = player_y - mirror then
   *    reached CheckPlayerPitFall's kill threshold (smw_00.c:6533) at a
   *    world Y up to 192 px too high for the rest of the room.
   *  - Setting 2: restoring 2 re-selected the v1=4 branch, whose floor
   *    DATA_00F6AD[2]=192 (smw_00.c:6789) snaps the mirror in one frame.
   *  - Forcing a raised mirror in a fixed level is wrong in itself: a
   *    horizontal level loads one vertical screen of tiles
   *    (camera_last_screen_vert=1, smw_05.c:575-580), so there is no
   *    loaded space above the canonical view to scroll into.
   *
   * So publish never writes the level setting, the enable byte, or the
   * mirror, and keeps no save/restore state. The sole borrow from vanilla
   * is its sustained-follow enable -- the cape timer -- and only in the
   * modes the vanilla handler allows the blocker pull in: setting!=0
   * (settings 1 and 2; the handler tests the blocker before its
   * setting==1 distinction, so setting 2 slews up the same way while
   * the timer is present. Setting 1 covers all vertical layouts, plus
   * headers that opted in):
   *  - Arm once on uppercut entry, exactly like the vanilla P-meter
   *    producer (smw_00.c:4716-4719: if (!timer) timer = 80). The handler
   *    ORs it into its blocker (smw_00.c:6761) and slews the mirror up at
   *    -3/frame; on the fall its unconditional down branch slews back
   *    +5/frame to the r4w bottom stop (192 horizontal, (screens-1)<<8
   *    vertical) with no help from us. The timer decays on its own in
   *    the 20-byte block (smw_00.c:3612-3616; 0x149F is index 10 of the
   *    0x1495 block). Expiry mid-air only ends up-follow (the airborne
   *    latch return, smw_00.c:6774-6776); setting 1 has no snap path,
   *    and setting 2 then falls through to vanilla's no-blocker branches.
   *    The timer is camera-only for Richter: publish forces power-up=1
   *    below and owned frames skip vanilla physics, so the cape-physics
   *    consumer can never engage.
   *  - setting==0: write nothing. Setting 0 keeps its canonical mirror --
   *    hence its canonical pit-kill plane -- by construction on every
   *    path (grounded, platform carry, ceiling hit, pit fall, pipe exit,
   *    death), instead of depending on a restore firing on the right
   *    frame. No scroll-setting/mirror writes or restore logic are
   *    added for either nonzero setting; the no-leak/no-restore design
   *    above stays intact and the timer decays on its own.
   *
   * Accepted trade-off: in a fixed-camera level a full uppercut
   * (~260 px) rises off the top of the screen and falls back into view,
   * exactly as a vanilla cape/P-meter jump leaves a fixed view. Buying
   * visibility there means changing the level's header setting, not
   * hijacking it at runtime for one move. */
  if (s_out.state == RICH_FSM_HIGH_JUMP && !s_out.grounded && vy < 0 &&
      flag_layer1_vert_scroll_level_setting != 0 &&
      !timer_wait_before_cape_flight_begins) {
    timer_wait_before_cape_flight_begins = 80;
  }

  /* The skipped HandlePlayerPhysics normally maintains these three: the
   * power-up selects SMW's 16x32 probe set, in_air is read as a boolean by
   * collision, and ducking selects the 16px-tall crouch probes. */
  player_current_power_up = 1;
  player_facing_direction = (s_out.facing < 0) ? 0 : 1;
  player_in_air_flag = s_out.grounded ? 0 : 36;
  player_ducking_flag = (s_out.state == RICH_FSM_SLIDE ||
                        s_out.state == RICH_FSM_SLIDE_KICK ||
                        s_out.state == RICH_FSM_CROUCH) ? 4 : 0;

  s_owns = 1;
}

static int32_t rich_smw_x_q16(void) {
  /* Exact inverse of publish -8; subpixel bits are untouched. */
  return (((int32_t)(int16_t)player_xpos + 8) << 16) |
         ((int32_t)player_sub_xpos << 8);
}

static int32_t rich_smw_y_q16(void) {
  return (((int32_t)(int16_t)player_ypos + 8) << 16) |
         ((int32_t)player_sub_ypos << 8);
}

/* ---- SotN eject state machine (decomp EntityPrizeDrop steps 7/3/4) -----
 * When a pickup replaces a held subweapon, the OLD item ejects behind the
 * player as a real recollectible: flight (vy=-2.5, gravity 0.25, terminal
 * 6.0, no wall/ceiling stop, white-strobe while flash>=0x18) -> 32-tick
 * sparkle (sprite hidden, expanding square drawn by richter_draw.c) ->
 * settle 208 ticks -> blink 80 ticks.  Touch in settle/blink swaps back
 * (the touched slot transforms into an eject of the just-held item).
 * Positions/velocities are Q8 world px / px-per-tick.  Two slots; a third
 * spawn replaces the oldest.  Ticked only on gated gameplay ticks (pause /
 * message / freeze / sprite-lock freeze it like everything else). */
typedef struct {
  uint8_t  plw;      /* 0 = free; else ejected PLW 1..9 */
  uint8_t  phase;    /* RICH_EJECT_* */
  uint8_t  flash;    /* unk6D analogue: 0x60 at spawn, counts down */
  uint8_t  sparkle;  /* 5 at spawn: counts down in flight, up 1..32 in sparkle */
  uint8_t  dot;      /* flight dot ready: set the tick after sparkle hits 0 */
  uint16_t alive;    /* 208 settle / 80 blink countdown */
  int32_t  x, y;     /* centre pivot, Q8 world px */
  int32_t  vx, vy;   /* Q8 px/frame */
  uint32_t seq;      /* spawn order (replace oldest when full) */
} RichEject;
static RichEject s_eject[2];
static uint32_t s_ejectSeq;

static void rich_eject_clear_all(void) {
  memset(s_eject, 0, sizeof(s_eject));
}

/* Floor probe mirror of vib_probe (rich_vibhuti_normal.c): tilting branch
 * via RichSub_TiltingSolid, map16 read through the special-blocks hook with
 * the 0x1693/0x1423 scratch save/restore, RichTerrain_TileSolid classify.
 * Returns 1 when solid; *topY (world px) = tile top (snap target). */
static int rich_eject_probe(int32_t wx, int32_t wy, int32_t *topY) {
  uint16_t px, py, addr, max_y;
  uint8_t lo, hi;
  int32_t surf;
  if (topY) *topY = wy - (wy & 15);
  if (misc_game_mode != 20u) return 0;
  if (RichSub_TiltingSolid(wx, wy, &surf)) {
    if (topY) *topY = surf;
    return 1;
  }
  if (wx < 0 || wy < 0 || wx > 0xFFFF || wy > 0xFFFF) return 0;
  px = (uint16_t)wx;
  py = (uint16_t)wy;
  {
    uint8_t r0 = (uint8_t)((py & 0xF0u) | ((px >> 4) & 0x0Fu));
    if ((misc_level_layout_flags & 1u) != 0u) { /* vertical */
      if ((py >> 8) >= 28u || (px >> 8) >= 2u) return 0;
      addr = (uint16_t)(GetLevelLayoutPtr_Vertical((int)(py >> 8)) +
                        (uint16_t)(((uint16_t)(uint8_t)(px >> 8) << 8) | r0));
    } else {                                    /* horizontal */
      uint8_t sx = (uint8_t)(px >> 8);
      max_y = g_lunar_magic ? lm_level_height : (uint16_t)0x1B0u;
      if (py >= max_y || sx >= misc_screens_in_lvl || sx >= 32u) return 0;
      addr = (uint16_t)(GetLevelLayoutPtr_Horizontal((int)sx) +
                        (uint16_t)(((uint16_t)(uint8_t)(py >> 8) << 8) | r0));
    }
  }
  {
    uint8_t oldLo = g_ram[0x1693];
    uint8_t oldPal = g_ram[0x1423];
    g_ram[0x1693] = g_ram[addr];
    hi = LmHook_ModifyMap16IDForSpecialBlocks(g_ram[(uint32_t)addr + 0x10000u]);
    lo = g_ram[0x1693];
    g_ram[0x1693] = oldLo;
    g_ram[0x1423] = oldPal;
  }
  return RichTerrain_TileSolid(hi, lo);
}

static void rich_eject_spawn_into(uint8_t slot, uint8_t oldPlw) {
  RichEject *e = &s_eject[slot];
  e->plw = oldPlw;
  e->phase = RICH_EJECT_FLIGHT;
  e->flash = 0x60u;
  e->sparkle = 5u;
  e->dot = 0u;
  e->alive = 0u;
  e->x = rich_smw_x_q16() >> 8;
  e->y = (rich_smw_y_q16() >> 8) + (12 << 8);
  e->vy = -0x280; /* -2.5 px/f */
  /* Behind the player: facing right (1) -> vx -2.0; facing left -> +2.0. */
  e->vx = (rich_step_draw_facing() != 0u) ? -0x200 : 0x200;
  e->seq = ++s_ejectSeq;
}

static void rich_eject_spawn(uint8_t oldPlw) {
  uint8_t slot, pick = 0u;
  int found = 0;
  uint32_t best = 0xFFFFFFFFu;
  if (!rich_plw_mapped(oldPlw)) return;
  for (slot = 0; slot < 2u; slot++) {
    if (s_eject[slot].plw == 0u) { pick = slot; found = 1; break; }
    if (s_eject[slot].seq < best) { best = s_eject[slot].seq; pick = slot; }
  }
  (void)found;
  rich_eject_spawn_into(pick, oldPlw);
}

/* PrizeDropFall2 settle probe: solid -> stop + snap to the tile top;
 * floor gone -> keep falling (gravity, terminal 6.0). */
static void rich_eject_settle_probe(RichEject *e) {
  int32_t topY;
  int32_t probeY = (e->y >> 8) + 7;
  if (rich_eject_probe(e->x >> 8, probeY, &topY)) {
    e->vx = 0;
    e->vy = 0;
    e->y = (topY - 7) << 8;
  } else {
    if (e->vy < 0x600) {
      e->vy += 0x40;
      if (e->vy > 0x600) e->vy = 0x600;
    }
    e->y += e->vy;
  }
}

static void rich_eject_tick(void) {
  uint8_t i;
  if (player_current_character != 0u) return; /* inert off character 0 */
  for (i = 0; i < 2u; i++) {
    RichEject *e = &s_eject[i];
    int32_t relX, relY, topY, cx, cy;
    if (e->plw == 0u) continue;
    if (e->flash > 0u) e->flash--;
    /* Offscreen safety (pit falls): clear well past the viewport. */
    cx = e->x >> 8;
    cy = e->y >> 8;
    relX = (int32_t)(int16_t)(uint16_t)((uint16_t)cx - mirror_current_layer1_xpos);
    relY = (int32_t)(int16_t)(uint16_t)((uint16_t)cy - mirror_current_layer1_ypos);
    if (relY > 288 || relX < -128 || relX > 384) {
      uint32_t seq = e->seq;
      memset(e, 0, sizeof(*e));
      e->seq = seq;
      continue;
    }
    switch (e->phase) {
    case RICH_EJECT_FLIGHT:
      if (e->sparkle > 0u) e->sparkle--; else e->dot = 1u;
      e->x += e->vx;
      e->y += e->vy;
      if (e->vy > 0 &&
          rich_eject_probe(e->x >> 8, (e->y >> 8) + 7, &topY)) {
        e->y = (topY - 7) << 8;
        e->vx = 0;
        e->vy = 0;
        e->phase = RICH_EJECT_SPARKLE;
      } else if (e->vy < 0x600) {
        e->vy += 0x40;
        if (e->vy > 0x600) e->vy = 0x600;
      }
      break;
    case RICH_EJECT_SPARKLE:
      rich_eject_settle_probe(e);
      e->sparkle++;
      if (e->sparkle >= 32u) {
        e->alive = 208u;
        e->phase = RICH_EJECT_SETTLE;
      }
      break;
    case RICH_EJECT_SETTLE:
      rich_eject_settle_probe(e);
      if (--e->alive == 0u) {
        e->alive = 80u;
        e->phase = RICH_EJECT_BLINK;
      }
      break;
    case RICH_EJECT_BLINK:
      rich_eject_settle_probe(e);
      if (--e->alive == 0u) {
        uint32_t seq = e->seq;
        memset(e, 0, sizeof(*e));
        e->seq = seq;
        continue;
      }
      break;
    default:
      memset(e, 0, sizeof(*e));
      continue;
    }
    /* Recollect (swap-back): settle/blink only (flight/sparkle are NOT
     * collectable), centre +-8 vs player box [x+2,x+14) x [y,y+32).
     * Suppressed while a falling prize owns the world span-1 instance
     * (pending fi differs from box fi) so the player never swaps on an
     * invisible eject. */
    if (e->phase == RICH_EJECT_SETTLE || e->phase == RICH_EJECT_BLINK) {
      int32_t px0 = (int32_t)(int16_t)player_xpos + 2;
      int32_t px1 = px0 + 12;
      int32_t py0 = (int32_t)(int16_t)player_ypos;
      int32_t py1 = py0 + 32;
      int32_t ecx = e->x >> 8, ecy = e->y >> 8;
      int pendFi = rich_step_plw_hud_frame(rich_step_pending_plw());
      int boxFi = rich_step_plw_hud_frame(s_box_plw);
      int suppressed = (rich_step_pending_plw() != 0u && pendFi != boxFi);
      if (!suppressed && ecx + 8 > px0 && ecx - 8 < px1 &&
          ecy + 8 > py0 && ecy - 8 < py1) {
        uint8_t ejectPlw = e->plw;
        uint8_t old = s_box_plw
                          ? s_box_plw
                          : ((s_ready && rich_plw_mapped(s_fsm.subweapon))
                                 ? s_fsm.subweapon
                                 : 0u);
        if (s_ready) s_fsm.subweapon = ejectPlw;
        s_box_plw = ejectPlw;
        player_current_item_box = 5u;
        rich_box_neighbor_set(ejectPlw);
        io_sound_ch3 = 11;
        /* Transform this slot into an eject of the previously held item
         * (fresh flight from the current player), or clear it. */
        if (old && old != ejectPlw)
          rich_eject_spawn_into(i, old);
        else {
          uint32_t seq = e->seq;
          memset(e, 0, sizeof(*e));
          e->seq = seq;
        }
      }
    }
  }
}

uint8_t rich_step_eject_plw(uint8_t slot) {
  return slot < 2u ? s_eject[slot].plw : 0u;
}
uint8_t rich_step_eject_phase(uint8_t slot) {
  return slot < 2u ? s_eject[slot].phase : 0u;
}
uint16_t rich_step_eject_alive(uint8_t slot) {
  return slot < 2u ? s_eject[slot].alive : 0u;
}
uint8_t rich_step_eject_sparkle(uint8_t slot) {
  return slot < 2u ? s_eject[slot].sparkle : 0u;
}
int rich_step_eject_dot(uint8_t slot) {
  return (slot < 2u && s_eject[slot].plw != 0u && s_eject[slot].dot) ? 1 : 0;
}
int rich_step_eject_flash_white(uint8_t slot) {
  return (slot < 2u && s_eject[slot].plw != 0u &&
          s_eject[slot].flash >= 0x18u) ? 1 : 0;
}
void rich_step_eject_pos(uint8_t slot, int32_t *x, int32_t *y) {
  if (x) *x = slot < 2u ? s_eject[slot].x : 0;
  if (y) *y = slot < 2u ? s_eject[slot].y : 0;
}

static void rich_trace_note(const char *what, uint32_t frame);

static int rich_plat_clip_x(uint8_t k, int32_t *cx, int32_t *cw) {
  uint8_t idx = (uint8_t)(spr_property_bits1662[k] & 0x3F);
  CollInfo ci;
  if (idx >= 60) { *cx = 0; *cw = -1; return 0; } /* helper indexes [60] unchecked */
  StandardSpriteToSpriteCollisionChecks_GetSpriteClippingA(k, &ci);
  *cx = (int32_t)(int16_t)PAIR16(ci.r10, ci.r4);
  *cw = (int32_t)ci.r6;
  return 1;
}

static int rich_plat_x_overlap(int32_t cx, int32_t cw) {
  int32_t px;
  if (cw < 0) return 1;
  px = (int32_t)(int16_t)player_xpos;      /* live, published x (not snapshot) */
  return !(px + 14 < cx || cx + cw < px + 2); /* Mario clip [x+2,+14); touching passes */
}

static void rich_plat_terminate(int seed_ok) {
  if (seed_ok && s_plat.last_dy_q16 > 0)
    s_plat.lost_dy_q16 = s_plat.last_dy_q16;
  s_plat.active = 0;
}

static void rich_plat_note_miss(const char *why, uint8_t sid, int32_t fd, int32_t dd) {
  static char s_last[16];
  char note[96];
  if (!why) { s_last[0] = 0; return; }          /* reset on successful snap */
  if (!s_trace || !strcmp(s_last, why)) return; /* dedupe consecutive repeats */
  strncpy(s_last, why, sizeof(s_last) - 1);
  s_last[sizeof(s_last) - 1] = 0;
  snprintf(note, sizeof(note), "plat miss %s sid=%02x slot=%u fd=%d dd=%d",
           why, sid, s_plat_note_slot, (int)fd, (int)dd);
  rich_trace_note(note, s_frame);
}

void RichStep_PlatNoteSnapRect(uint8_t k, int32_t clip_x, int32_t clip_w) {
  int32_t top, dy = 0;
  int same;
  if (s_water) return;
  same = s_plat.active && s_plat.slot == k && s_plat.sid == spr_spriteid[k];
  /* Acquire only when owned. But refresh an already-tracked slot even
   * while unowned (carry/Yoshi spells): vanilla still snaps the player
   * there, and a frozen surf_top makes the regain tick's feet window
   * measure against a top the platform left dy*spell frames ago. */
  if (!s_owns && !same) return;
  /* Post-snap sprite top. Vanilla Solid uses +47 on Yoshi, +31 else;
   * owned Richter is never on Yoshi, but the unowned refresh path is. */
  top = (int32_t)(int16_t)player_ypos +
        (player_riding_yoshi_flag ? 47 : 31);
  if (same) {
    dy = top - s_plat.surf_top;
    if (dy > 32) dy = 32; else if (dy < -32) dy = -32; /* $8F end switch guard */
  }
  s_plat.surf_top = top; s_plat.slot = k; s_plat.sid = spr_spriteid[k];
  s_plat.last_dy_q16 = dy << 16;
  s_plat.lost_dy_q16 = 0;
  s_plat.clip_x = clip_x; s_plat.clip_w = clip_w;
  s_plat.active = 1;
}

void RichStep_PlatNoteSnap(uint8_t k) {
  int32_t cx, cw;
  (void)rich_plat_clip_x(k, &cx, &cw);
  RichStep_PlatNoteSnapRect(k, cx, cw);
}

int RichStep_PlatTryCarrySnap(uint8_t k) {
  int32_t feet, fd, cur, dd, cx, cw, fdcur;
  int grounded, acquire;
  uint8_t sid_note;
  s_plat_note_slot = k;
  acquire = !s_plat.active || s_plat.slot != k;
  if (!acquire && s_plat.sid == 0x8F) return 0;   /* scale continuation: never force */
  if (acquire) {
    if (spr_current_status[k] != 8) return 0;
    if ((spr_property_bits167a[k] & 0x80) == 0) return 0;  /* platform/contact sprites only */
    if (spr_spriteid[k] == 0x8F) return 0;                  /* scale acquire: never */
  }
  sid_note = acquire ? spr_spriteid[k] : s_plat.sid;
  /* Frame-validity transients (support retained). These must precede
   * any trust in s_out, which is stale/shadow when unowned. */
  if (!s_owns || s_water || flag_sprites_locked ||
      player_current_state != 0 || player_riding_yoshi_flag) {
    rich_plat_note_miss("valid", sid_note, 0, 0);
    return 0;
  }
  if (!acquire && (spr_current_status[k] != 8 || spr_spriteid[k] != s_plat.sid)) {
    rich_plat_terminate(s_out.grounded && (player_yspeed & 0x80) == 0);
    rich_plat_note_miss("ident", sid_note, 0, 0);
    return 0;
  }
  cur = (int32_t)(int16_t)GetSprYPos(k);            /* Solid-time (temp-safe) */
  dd = 0;
  if (!acquire) {
    dd = cur - s_plat.surf_top;
    /* Escape hatch BEFORE the missable transients: if a transient would
     * skip every frame (shaft ceiling probe, persistent misc claim),
     * the tick keeps planing at the stale feet forever. Bound the
     * hover-stand to one platform-step of 32 px, then terminate+seed. */
    if (dd < -32 || dd > 32) {
      rich_plat_terminate(s_out.grounded);
      rich_plat_note_miss("dd32", sid_note, 0, dd);
      return 0;
    }
  }
  if (misc_player_on_solid_sprite != 0) {             /* claimed this Process */
    rich_plat_note_miss("misc", sid_note, 0, dd);
    return 0;
  }
  feet = (int32_t)(int16_t)player_ypos + 32;          /* live (post-collision) feet */
  /* Grounded branch trusts this tick's publish, not this frame's
   * recomputed yspeed/blocked (HandlePlayerLevelCollision rewrites
   * both between publish and Process). Jump-off is excluded by
   * grounded==0 + vy<0 + jump-family states, checked here. */
  grounded = s_out.grounded && s_out.vy_q16 == 0 &&
             s_out.state != RICH_FSM_JUMP &&
             s_out.state != RICH_FSM_HIGH_JUMP &&
             s_out.state != RICH_FSM_BACKFLIP &&
             s_out.state != RICH_FSM_SLIDE_KICK_AIR;
  if (acquire) {
    fdcur = feet - cur;   /* vs post-move top this Process */
    if (grounded) {
      if ((player_blocked_flags & 4) != 0) {
        rich_plat_note_miss("acq-tile", sid_note, fdcur, 0);
        return 0;
      }
      if (fdcur < -16 || fdcur > 6) {
        rich_plat_note_miss("acq-fd", sid_note, fdcur, 0);
        return 0;
      }
    } else {
      if ((player_yspeed & 0x80) != 0) {
        rich_plat_note_miss("acq-rise", sid_note, fdcur, 0);
        return 0;
      }
      if ((player_blocked_flags & 8) != 0) {
        rich_plat_note_miss("acq-ceil", sid_note, fdcur, 0);
        return 0;
      }
      if (fdcur < -8 || fdcur > 6) {          /* C4: covers dy5 first contact
                                                  (fdcur=1-dy>=-4) + anti-tunnel */
        rich_plat_note_miss("acq-fdair", sid_note, fdcur, 0);
        return 0;
      }
    }
    if (rich_plat_clip_x(k, &cx, &cw) && !rich_plat_x_overlap(cx, cw)) {
      rich_plat_note_miss("acq-x", sid_note, fdcur, 0);
      return 0;                               /* never terminate another slot */
    }
    /* Vanilla-identical absolute snap + subpixel fix (same as continuation). */
    player_yspeed = 16;
    misc_player_on_solid_sprite = 1;
    player_ypos = (uint16)(int16)(cur - 31);
    player_sub_ypos = spr_sub_ypos[k];
    if ((player_blocked_flags & 3) == 0)
      player_xpos = (uint16)(int16)((int16_t)player_xpos + (int8_t)spr_table1528[k]);
    RichStep_PlatNoteSnap(k);   /* fresh acquire: last_dy=0, lost_dy cleared */
    {
      char note[96];
      s_plat_carry_count++;
      snprintf(note, sizeof(note), "plat acquire #%lu sid=%02x fdcur=%d slot=%u",
               (unsigned long)s_plat_carry_count, s_plat.sid, (int)fdcur, k);
      rich_trace_note(note, s_frame);
    }
    rich_plat_note_miss(NULL, sid_note, 0, 0);
    return 1;
  }
  fd = feet - s_plat.surf_top;
  if (grounded) {
    if (dd < 0) {
      /* Rising platform: keep vanilla's ceiling skip and tight window
       * (never snap up into a ceiling probe). */
      if ((player_blocked_flags & 8) != 0) {
        rich_plat_note_miss("ceil-rise", sid_note, fd, dd);
        return 0;
      }
      if (fd < -2 || fd > 4) {
        rich_plat_note_miss("fd-rise", sid_note, fd, dd);
        return 0;
      }
    } else {
      /* Descending/stationary: tolerate one tile push-out either way
       * (floor snap up, ceiling/slope snap down; budgets <=15 px). */
      if (fd < -8 || fd > 12) {
        rich_plat_note_miss("fd", sid_note, fd, dd);
        return 0;
      }
    }
  } else {
    /* Landing assist for a falling/aborted rider: exact vanilla parity
     * (smw_01.c:4350) — rising or ceiling-contact never grabs. */
    if ((player_yspeed & 0x80) != 0) {
      rich_plat_note_miss("rise", sid_note, fd, dd);
      return 0;
    }
    if ((player_blocked_flags & 8) != 0) {
      rich_plat_note_miss("ceil", sid_note, fd, dd);
      return 0;
    }
    if (fd < -2 || fd > 4) {
      rich_plat_note_miss("fd-air", sid_note, fd, dd);
      return 0;
    }
  }
  if (rich_plat_clip_x(k, &cx, &cw) && !rich_plat_x_overlap(cx, cw)) {
    rich_plat_terminate(s_out.grounded);              /* walked off the edge */
    rich_plat_note_miss("x-edge", sid_note, fd, dd);
    return 0;
  }
  /* Vanilla-identical absolute snap (smw_01.c:4348-4353) + subpixel fix. */
  player_yspeed = 16;
  misc_player_on_solid_sprite = 1;
  player_ypos = (uint16)(int16)(cur - 31);
  player_sub_ypos = spr_sub_ypos[k];
  if ((player_blocked_flags & 3) == 0)
    player_xpos = (uint16)(int16)((int16_t)player_xpos + (int8_t)spr_table1528[k]);
  {
    char note[96];
    s_plat_carry_count++;
    snprintf(note, sizeof(note), "plat carry snap #%lu sid=%02x fd=%d dd=%d",
             (unsigned long)s_plat_carry_count, s_plat.sid, (int)fd, (int)dd);
    rich_trace_note(note, s_frame);
  }
  rich_plat_note_miss(NULL, sid_note, 0, 0);
  RichStep_PlatNoteSnap(k);
  return 1;
}

static int rich_plat_support_active(void) {
  int32_t feet, fd;
  if (!s_plat.active) return 0;
  if (spr_current_status[s_plat.slot] != 8 ||
      spr_spriteid[s_plat.slot] != s_plat.sid) {
    rich_plat_terminate(s_out.grounded && s_fsm.vy >= 0);
    return 0;
  }
  feet = (int32_t)(int16_t)player_ypos + 32;   /* synced, post-Process */
  fd = feet - s_plat.surf_top;
  if (fd < -32 || fd > 32) {          /* wildly stale: terminal */
    rich_plat_terminate(s_out.grounded && s_fsm.vy >= 0);
    return 0;
  }
  if (fd < -2 || fd > 4) return 0;    /* transient: retain support, no
                                         plane this tick (Branch B/legacy
                                         arbitrate; Process may re-snap) */
  /* Tick-time sprite pos is restored-real for temp callers, so x is
   * validated against the rect recorded at snap time, not the live clip. */
  if (!rich_plat_x_overlap(s_plat.clip_x, s_plat.clip_w)) {
    rich_plat_terminate(s_out.grounded && s_fsm.vy >= 0);
    return 0;
  }
  return 1;
}

static void rich_plat_consume_seed(void) {
  int32_t lost = s_plat.lost_dy_q16;
  s_plat.lost_dy_q16 = 0;                     /* one-shot, always consumed */
  if (lost <= 0 || s_water) return;
  if ((player_blocked_flags & 4) != 0) return; /* tile-grounded transition */
  if (!s_fsm.grounded || s_fsm.vy < 0 || s_fsm.unk46 != 0) return;
  if (lost > (7 << 16)) lost = 7 << 16;        /* FSM max fall (richter_fsm.c:43) */
  s_fsm.vy = lost;
  s_fsm.grounded = 0;                          /* else fsm_grounded zeroes vy (C5) */
  s_fsm.fall_jump_timer = (s_fsm.state == RICH_FSM_SLIDE) ? 0 : RICH_FSM_FALL_JUMP_WINDOW;
  s_fsm.state = RICH_FSM_FALL;
  s_fsm.step_s = 0;
  rich_anim_start(&s_fsm.anim, RICH_CLIP_FALL);
}

void rich_step_camera(int32_t *x, int32_t *y) {
  if (x) *x = (int32_t)(int16_t)mirror_current_layer1_xpos;
  if (y) *y = (int32_t)(int16_t)mirror_current_layer1_ypos;
}

/* Strict gate shared by the shadow tick and ownership.  Ownership deliberately
 * does not use rich_input_is_in_level() here: a level's first owned frame is a
 * position-preserving handoff seeded from SMW, and allowing sprite-locked
 * cutscene frames into ownership is riskier than starting after the lock. */
static int rich_step_gate(void) {
  return rich_input_is_gameplay_active(
      (uint8_t)misc_game_mode, (uint8_t)misc_display_message,
      (uint8_t)flag_pause, (uint8_t)player_freeze_player_flag,
      (uint8_t)flag_sprites_locked, (uint8_t)timer_end_level,
      (uint8_t)player_current_state);
}

/* Ownership-only handoff guard (BRIDGE_DESIGN section 5.2).  The FSM may keep
 * observing these modes in shadow, but SMW must stay authoritative until the
 * mode is left; otherwise swim/climb/Yoshi/platform motion would be replaced
 * by ground physics.  The strict gate above already excludes pause, death,
 * messages, pipes and end-of-level. */
static int rich_step_own_allowed(void) {
  if (!rich_step_own_mode()) return 0;
  if (timer_stun_player) return 0;
  if (timer_inflate_from_pballoon) return 0;
  if (flag_player_climb_on_air) return 0;
  if (player_climbing_flag) return 0;
  /* Vine/net climb starts in PlayerState00_00CD39 from this exact tile +
   * input state.  Detect it before publishing so the FSM never owns the
   * frame that starts the climb.  Otherwise the owned frame sets
   * player_climbing_flag, the next frame hands back, vanilla clears it, and
   * ownership flaps every frame - running two physics systems alternately. */
  if ((player_collision_var8b & 0x1B) == 27 &&
      (io_controller_hold1 & 0x0C) != 0) return 0;
  if (flag_underwater_level) return 0;
  if (player_swimming_flag) return 0;
  if (player_riding_yoshi_flag) return 0;
  if (player_carrying_something_flag2) return 0;
  if (player_wall_walk_status) return 0;
  if (misc_player_on_solid_sprite == 2) return 0;
  /* Mode-7 boss rooms: 0x80-only (Iggy/Larry tilting platform) stays
   * unowned (water-style combat overlay keeps vanilla tilting physics);
   * 0xC0 rooms (Morton/Roy/Ludwig/Wendy) may own - 00CCE0 skips vanilla
   * UpdatePlayerSpritePosition/glue for owned 0xC0 frames. 0xC1 (Reznor)
   * already passes this gate. */
  if ((misc_nmito_use_flag & 0x80) && !(misc_nmito_use_flag & 1) &&
      !(misc_nmito_use_flag & 0x40)) return 0;
  return 1;
}

/* ---- trace ------------------------------------------------------------ */

static void rich_trace_init(void) {
  const char *path;
  if (s_trace_tried) return;
  s_trace_tried = 1;
  path = getenv("RICHTER_TRACE");
  if (!path || !*path) return;
  s_trace = fopen(path, "w");
  if (!s_trace) {
    fprintf(stderr, "richter_step: cannot open RICHTER_TRACE=%s\n", path);
    return;
  }
  setvbuf(s_trace, NULL, _IONBF, 0);
  fprintf(s_trace,
      "frame,hold1,press1,hold2,press2,ap_index,game_mode,player_state,"
      "smw_x,smw_y,smw_sub_x,smw_sub_y,smw_xspeed,smw_yspeed,"
      "fsm_state,clip,pose,anim_step,fsm_x_q16,fsm_y_q16,fsm_vx_q16,"
      "fsm_vy_q16,grounded,unk46,blade_stage,blade_timer,high_stage,"
      "high_timer,doubletap_timer,jump_age,hearts,subweapon,in_air,"
      "smw_pmeter,rich_gate,spin_flag,power_up,ducking,blocked,"
      "whip_live,whip_step,whip_aim,whip_arm,"
      "whip_fx0,whip_fy0,whip_fx1,whip_fy1,whip_fx2,whip_fy2,"
      "whip_fx3,whip_fy3,whip_fx4,whip_fy4,whip_fx5,whip_fy5,"
      "whip_fx6,whip_fy6,whip_fx7,whip_fy7,whip_fx8,whip_fy8,"
      "whip_fx9,whip_fy9,whip_fx10,whip_fy10,whip_fx11,whip_fy11,"
      "whip_fx12,whip_fy12,whip_fx13,whip_fy13,whip_fx14,whip_fy14,"
      "cam_x,cam_y,scr_x,scr_y,fall_jump_timer,unk44,misc,layout,l2y,touched,plane_src,b_surf\n");
  fflush(s_trace);
}

static void rich_trace_start_marker(uint32_t frame) {
  if (!s_trace || s_start_marker) return;
  s_start_marker = 1;
  if (s_ap_enabled)
    fprintf(s_trace, "# AUTOPILOT_START frame=%lu table=%s rows=%lu\n",
            (unsigned long)frame, s_ap_path, (unsigned long)s_ap_count);
  else
    fprintf(s_trace, "# AUTOPILOT_START frame=%lu table=none rows=0\n",
            (unsigned long)frame);
}

static void rich_finish(uint32_t fsm_frame) {
  if (s_finished) return;
  s_finished = 1;
  if (s_trace) {
    fprintf(s_trace, "# AUTOPILOT_END ap_index=%lu fsm_frame=%lu\n",
            (unsigned long)s_ap_next, (unsigned long)fsm_frame);
    if (s_aborted)
      fprintf(s_trace, "SHADOW INVARIANT ABORT frame=%lu\n",
              (unsigned long)fsm_frame);
    else if (s_ap_enabled)
      fprintf(s_trace, "AUTOPILOT DONE frames=%lu\n",
              (unsigned long)s_ap_count);
    fflush(s_trace);
    fclose(s_trace);
    s_trace = NULL;
  }
}

static void rich_trace_note(const char *what, uint32_t frame) {
  if (!s_trace) return;
  fprintf(s_trace, "# SHADOW NOTE frame=%lu %s\n",
          (unsigned long)frame, what);
}

static void rich_trace_invariant(uint32_t frame, const char *what) {
  if (!s_trace) return;
  fprintf(s_trace, "# SHADOW INVARIANT frame=%lu %s\n",
          (unsigned long)frame, what);
}

void rich_step_trace(uint32_t frame) {
  const char *st;
  const RichInput *ri;
  int32_t wfx[15], wfy[15];
  int32_t wstep = 0, waim = 0, warm = 0;
  int wlive;

  rich_trace_init();
  if (!s_trace) return;

  rich_trace_start_marker(frame);
  ri = rich_input_get();
  st = rich_fsm_state_name(s_out.state);
  if (!st) st = "?";
  wlive = rich_step_whip_segs(wfx, wfy, &wstep, &waim, &warm);

  fprintf(s_trace,
      "%lu,%02x,%02x,%02x,%02x,%ld,%u,%u,%d,%d,%u,%u,%d,%d,"
      "%s,%u,%u,%u,%ld,%ld,%ld,%ld,%u,%u,%u,%d,%u,%d,%u,%u,%u,%u,%u,%u,"
      "%u,%u,%u,%u,%u,%d,%d,%d,%d,"
      "%ld,%ld,%ld,%ld,%ld,%ld,%ld,%ld,%ld,%ld,%ld,%ld,%ld,%ld,"
      "%ld,%ld,%ld,%ld,%ld,%ld,%ld,%ld,%ld,%ld,%ld,%ld,%ld,%ld,"
      "%ld,%ld,%d,%d,%d,%d,%u,%u,%u,%u,%d,%u,%u,%ld\n",
      (unsigned long)frame,
      (unsigned)(ri ? ri->hold1 : 0), (unsigned)(ri ? ri->press1 : 0),
      (unsigned)(ri ? ri->hold2 : 0), (unsigned)(ri ? ri->press2 : 0),
      (long)s_ap_latched,
      (unsigned)misc_game_mode, (unsigned)player_current_state,
      (int)(int16_t)player_xpos, (int)(int16_t)player_ypos,
      (unsigned)player_sub_xpos, (unsigned)player_sub_ypos,
      (int)(int8_t)player_xspeed, (int)(int8_t)player_yspeed,
      st, (unsigned)s_out.clip, (unsigned)s_out.pose,
      (unsigned)s_out.anim_step,
      (long)s_fsm.x, (long)s_fsm.y,
      (long)s_out.vx_q16, (long)s_out.vy_q16,
      (unsigned)(s_out.grounded != 0), (unsigned)s_fsm.unk46,
      (unsigned)s_fsm.blade_stage, (int)s_fsm.blade_timer,
      (unsigned)s_fsm.high_stage, (int)s_fsm.high_timer,
      (unsigned)s_fsm.double_tap_timer, (unsigned)s_fsm.jump_age,
      (unsigned)s_out.hearts, (unsigned)s_out.subweapon,
      (unsigned)(player_in_air_flag != 0), (unsigned)player_pmeter,
      (unsigned)(rich_step_gate() != 0), (unsigned)player_spin_jump_flag,
      (unsigned)player_current_power_up, (unsigned)player_ducking_flag,
      (unsigned)player_blocked_flags,
      wlive, (int)wstep, (int)waim, (int)warm,
      (long)wfx[0], (long)wfy[0], (long)wfx[1], (long)wfy[1],
      (long)wfx[2], (long)wfy[2], (long)wfx[3], (long)wfy[3],
      (long)wfx[4], (long)wfy[4], (long)wfx[5], (long)wfy[5],
      (long)wfx[6], (long)wfy[6], (long)wfx[7], (long)wfy[7],
      (long)wfx[8], (long)wfy[8], (long)wfx[9], (long)wfy[9],
      (long)wfx[10], (long)wfy[10], (long)wfx[11], (long)wfy[11],
      (long)wfx[12], (long)wfy[12], (long)wfx[13], (long)wfy[13],
      (long)wfx[14], (long)wfy[14],
      (int)(int16_t)mirror_current_layer1_xpos,
      (int)(int16_t)mirror_current_layer1_ypos,
      (int)(int16_t)player_on_screen_pos_x,
      (int)(int16_t)player_on_screen_pos_y,
      (unsigned)s_fsm.fall_jump_timer, (unsigned)s_fsm.unk44,
      (unsigned)misc_player_on_solid_sprite, (unsigned)misc_level_layout_flags,
      (int)(int16_t)misc_second_level_layer_ypos,
      (unsigned)sprites_layer2_is_touched_flag, (unsigned)s_plane_src,
      (long)s_branch_surf);
  fflush(s_trace);
}

/* ---- autopilot parser ------------------------------------------------- */

static int rich_parse_num(const char *s, int *out) {
  const char *p = s;
  const char *q;
  char *end;
  long v;
  int base = 10;

  if (!s || !*s) return 0;
  while (*p == ' ' || *p == '\t') p++;
  if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
    base = 16;
  } else {
    for (q = p; *q; q++) {
      if ((*q >= 'a' && *q <= 'f') || (*q >= 'A' && *q <= 'F')) {
        base = 16;
        break;
      }
    }
  }
  v = strtol(p, &end, base);
  if (end == p) return 0;
  while (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n')
    end++;
  if (*end != 0) return 0;
  *out = (int)v;
  return 1;
}

static void rich_ap_error(const char *path, int line, const char *why) {
  FILE *f;
  fprintf(stderr, "richter_step: RICHTER_AUTOPILOT rejected at line %d: %s\n",
          line, why);
  f = fopen("richter_autopilot_error.txt", "w");
  if (f) {
    fprintf(f, "RICHTER_AUTOPILOT=%s\nline=%d\n%s\n", path, line, why);
    fclose(f);
  }
  if (s_trace) {
    fprintf(s_trace, "# AUTOPILOT_ERROR line=%d %s\n", line, why);
    fflush(s_trace);
  }
}

static void rich_ap_load(void) {
  const char *path;
  FILE *f;
  char line[RICH_AP_LINE];
  int lineno = 0;
  uint32_t expected = 0;
  uint8_t prev_p1 = 0, prev_p2 = 0;

  s_ap_loaded = 1;
  s_ap_latched = -1;
  path = getenv("RICHTER_AUTOPILOT");
  if (!path || !*path) return;

  strncpy(s_ap_path, path, sizeof(s_ap_path) - 1);
  s_ap_path[sizeof(s_ap_path) - 1] = 0;

  f = fopen(path, "r");
  if (!f) {
    rich_ap_error(path, 0, "cannot open file");
    return;
  }

  while (fgets(line, sizeof(line), f)) {
    char *hash;
    char *tok[6];
    int ntok, frame, v[4], i;
    lineno++;

    hash = strchr(line, '#');
    if (hash) *hash = 0;

    ntok = 0;
    tok[ntok] = strtok(line, " \t,\r\n");
    while (tok[ntok] && ntok < 5) {
      ntok++;
      tok[ntok] = strtok(NULL, " \t,\r\n");
    }
    if (ntok == 0) continue;
    if (ntok != 5) {
      rich_ap_error(path, lineno, "expected 5 columns: frame hold1 press1 hold2 press2");
      fclose(f);
      return;
    }
    if (!rich_parse_num(tok[0], &frame)) {
      rich_ap_error(path, lineno, "bad frame column");
      fclose(f);
      return;
    }
    for (i = 0; i < 4; i++) {
      if (!rich_parse_num(tok[i + 1], &v[i]) || v[i] < 0 || v[i] > 255) {
        rich_ap_error(path, lineno, "input byte out of range 0..255");
        fclose(f);
        return;
      }
    }
    if (frame < 0 || (uint32_t)frame != expected) {
      rich_ap_error(path, lineno, "frame must start at 0 and increase by 1");
      fclose(f);
      return;
    }
    if ((v[1] & ~v[0]) != 0 || (v[3] & ~v[2]) != 0) {
      rich_ap_error(path, lineno, "press bit is not also set in hold");
      fclose(f);
      return;
    }
    if (((uint8_t)v[1] & prev_p1) != 0 || ((uint8_t)v[3] & prev_p2) != 0) {
      rich_ap_error(path, lineno, "press bit set on two consecutive frames (double edge)");
      fclose(f);
      return;
    }
    if (expected >= RICH_AP_MAX_ROWS) {
      rich_ap_error(path, lineno, "table exceeds RICH_AP_MAX_ROWS");
      fclose(f);
      return;
    }
    s_ap_rows[expected].hold1 = (uint8_t)v[0];
    s_ap_rows[expected].press1 = (uint8_t)v[1];
    s_ap_rows[expected].hold2 = (uint8_t)v[2];
    s_ap_rows[expected].press2 = (uint8_t)v[3];
    prev_p1 = (uint8_t)v[1];
    prev_p2 = (uint8_t)v[3];
    expected++;
  }
  fclose(f);

  if (expected == 0) {
    rich_ap_error(path, 0, "table has no rows");
    return;
  }
  s_ap_count = expected;
  s_ap_enabled = 1;
  fprintf(stderr, "richter_step: autopilot loaded %s rows=%lu\n",
          s_ap_path, (unsigned long)s_ap_count);
}

void rich_autopilot_inject(uint8_t *hold1, uint8_t *press1,
                           uint8_t *hold2, uint8_t *press2) {
  const RichApRow *row;
  static uint8_t s_gate_noted;

  rich_trace_init();
  {
    static uint8_t s_last_mode = 0xFF;
    if (s_trace && misc_game_mode != s_last_mode) {
      s_last_mode = misc_game_mode;
      fprintf(s_trace, "# MODE game_mode=%u state=%u msg=%u pause=%u freeze=%u lock=%u end=%u\n",
              (unsigned)misc_game_mode, (unsigned)player_current_state,
              (unsigned)misc_display_message, (unsigned)flag_pause,
              (unsigned)player_freeze_player_flag, (unsigned)flag_sprites_locked,
              (unsigned)timer_end_level);
      fflush(s_trace);
    }
  }
  if (!s_ap_loaded) rich_ap_load();
  if (!s_ap_enabled || s_ap_pending_done || s_finished) return;
  if (!rich_step_gate()) {
    /* One line of evidence if the game is in-level but the M2 gate is shut.
     * This is how a paused/message/locked first frame is distinguished from
     * "the level never started". */
    if (misc_game_mode == 20 && !s_gate_noted && s_trace) {
      s_gate_noted = 1;
      fprintf(s_trace,
          "# GATE CLOSED mode=%u state=%u msg=%u pause=%u freeze=%u lock=%u end=%u\n",
          (unsigned)misc_game_mode, (unsigned)player_current_state,
          (unsigned)misc_display_message, (unsigned)flag_pause,
          (unsigned)player_freeze_player_flag, (unsigned)flag_sprites_locked,
          (unsigned)timer_end_level);
      fflush(s_trace);
    }
    return;
  }
  if (s_ap_next >= s_ap_count) {
    s_ap_pending_done = 1;
    return;
  }

  row = &s_ap_rows[s_ap_next];
  if (hold1) *hold1 = row->hold1;
  if (press1) *press1 = row->press1;
  if (hold2) *hold2 = row->hold2;
  if (press2) *press2 = row->press2;
  s_ap_latched = (int32_t)s_ap_next;
  s_ap_next++;
  if (s_ap_next >= s_ap_count) s_ap_pending_done = 1;
}

/* Only an autopilot run may end the process.  The shadow-invariant diagnostic
 * used to set s_finished too, so an in-air whip landing (legitimately still
 * "fall" while the action lock is held) closed the game like a crash. */
int rich_autopilot_finished(void) { return (s_finished && s_ap_enabled) ? 1 : 0; }

/* ---- FSM tick --------------------------------------------------------- */

/* Test-only env hooks.  Unset in normal play; they only choose the loadout
 * and inject throw/crash edges for headless verification. */
static uint8_t s_dbg_done, s_dbg_plw, s_dbg_throw, s_dbg_crash;
#define RICH_DBG_HOLD_MAX 16
typedef struct RichDbgHold { uint32_t start, end; } RichDbgHold;
static RichDbgHold s_dbg_hold[RICH_DBG_HOLD_MAX];
static int s_dbg_hold_n;
static uint32_t s_dbg_crash_at[RICH_DBG_HOLD_MAX];
static int s_dbg_crash_at_n;
static uint8_t s_dbg_dummy, s_dbg_dummy_x_set, s_dbg_dummy_y_set;
static int32_t s_dbg_dummy_x, s_dbg_dummy_y, s_dbg_dummy_hp;

static void rich_dbg_parse_hold(const char *s) {
  /* RICHTER_TEST_HOLD="start:len[;start:len...]" (frame indices, gated). */
  while (s && *s && s_dbg_hold_n < RICH_DBG_HOLD_MAX) {
    char *endp = 0;
    unsigned long start = strtoul(s, &endp, 10);
    unsigned long len = 0;
    if (endp == s) break;
    if (*endp == ':' || *endp == ',') {
      s = endp + 1;
      len = strtoul(s, &endp, 10);
    }
    if (len > 0) {
      s_dbg_hold[s_dbg_hold_n].start = (uint32_t)start;
      s_dbg_hold[s_dbg_hold_n].end = (uint32_t)(start + len);
      s_dbg_hold_n++;
    }
    while (endp && *endp && *endp != ';') endp++;
    if (!endp || !*endp) break;
    s = endp + 1;
  }
}

static void rich_dbg_parse_crash_at(const char *s) {
  while (s && *s && s_dbg_crash_at_n < RICH_DBG_HOLD_MAX) {
    char *endp = 0;
    unsigned long v = strtoul(s, &endp, 10);
    if (endp == s) break;
    s_dbg_crash_at[s_dbg_crash_at_n++] = (uint32_t)v;
    if (*endp != ',') break;
    s = endp + 1;
  }
}

static void rich_dbg_init(void) {
  const char *p;
  if (s_dbg_done) return;
  s_dbg_done = 1;
  p = getenv("RICHTER_FORCE_PLW");
  if (p) s_dbg_plw = (uint8_t)atoi(p);
  s_dbg_throw = getenv("RICHTER_TEST_THROW") != 0;
  s_dbg_crash = getenv("RICHTER_TEST_CRASH") != 0;
  rich_dbg_parse_hold(getenv("RICHTER_TEST_HOLD"));
  rich_dbg_parse_crash_at(getenv("RICHTER_TEST_CRASH_AT"));
  p = getenv("RICHTER_TEST_DUMMY");
  if (p && *p && strcmp(p, "0") != 0) s_dbg_dummy = 1;
  p = getenv("RICHTER_TEST_DUMMY_X");
  if (p && *p) { s_dbg_dummy_x = (int32_t)atoi(p); s_dbg_dummy_x_set = 1; }
  p = getenv("RICHTER_TEST_DUMMY_Y");
  if (p && *p) { s_dbg_dummy_y = (int32_t)atoi(p); s_dbg_dummy_y_set = 1; }
  p = getenv("RICHTER_TEST_DUMMY_HP");
  if (p && *p) s_dbg_dummy_hp = (int32_t)atoi(p);
}

void rich_step_reset(void) {
  s_frame = 0;
  s_ready = 0;
  rich_step_level_load();
}

/* A pipe/sublevel load changes the level's camera, tilemap and spawn while the
 * old FSM keeps its velocity, pose and timers.  Re-init the motion machine from
 * the new SMW position, but keep progression (subweapon; hearts are seeded
 * from the authoritative SMW coin count here). */
void rich_step_level_load(void) {
  uint8_t hearts = rich_clamp99(player_current_coin_count);
  uint8_t was_ready = s_ready;
  uint8_t prev_box_plw = s_box_plw;
  uint8_t prev_sub = s_ready ? s_fsm.subweapon : 0u;
  uint8_t sub = (s_ready && !s_new_game_seed) ? s_fsm.subweapon : 0u;
  int32_t x = rich_smw_x_q16();
  int32_t y = rich_smw_y_q16();

  RichVramPager_OnLevelLoad();

  rich_dbg_init();
  rich_fsm_init(&s_fsm, hearts, sub);
  s_new_game_seed = 0u;

  /* Item-box mirror across the load.  A falling recoverable does not
   * survive a room/pipe/death reload (its sprite unloads with the level),
   * so pending is always lost here; a held subweapon (box 5) persists
   * through pipe, death and respawn because nothing on those paths writes
   * the box.  RICHTER_FORCE_PLW is a one-shot first-init/new-game override
   * (or re-applies the plw already held in box 5): it must never resurrect
   * a subweapon that was dropped, lost falling, or replaced by a vanilla
   * box item.  Character 0 only; P2 loads leave the P1 mirror intact. */
  rich_prize_clear_all();
  rich_eject_clear_all();
  s_box_plw = 0u;
  if (player_current_character == 0u) {
    int force_ok = 0;
    if (s_dbg_plw &&
        (s_allow_force_once ||
         (prev_box_plw == s_dbg_plw && player_current_item_box == 5u)))
      force_ok = 1;
    s_allow_force_once = 0u;
    if (force_ok) {
      /* Debug override forces ONLY the subweapon. Hearts/coins stay
       * coin-authoritative (seeded above from player_current_coin_count and
       * synced per-tick), so a room change never resets the balance to 99. */
      s_fsm.subweapon = s_dbg_plw;
      if (rich_plw_mapped(s_dbg_plw)) {
        player_current_item_box = 5u;
        s_box_plw = s_dbg_plw;
        rich_box_neighbor_set(s_dbg_plw);
      } else {
        rich_box_neighbor_set(0u);
      }
    } else if (player_current_item_box == 5u) {
      uint8_t plw = prev_box_plw;
      if (!plw) {
        uint8_t nb = rich_box_neighbor();
        if (nb >= 1u && nb <= 9u) plw = nb;
      }
      if (plw && rich_plw_mapped(plw)) {
        s_fsm.subweapon = plw;
        s_box_plw = plw;
        rich_box_neighbor_set(plw);
      } else if (prev_sub && rich_plw_mapped(prev_sub)) {
        s_fsm.subweapon = prev_sub;
        s_box_plw = prev_sub;
        rich_box_neighbor_set(prev_sub);
      }
      /* else: box 5 with no identifiable plw (save edge) - leave the FSM
       * seed and box untouched; the HUD suppresses the icon (no mapping)
       * and a hit-drop falls back to vanilla sprite 120 with no pending. */
      (void)was_ready;
    } else {
      if (prev_box_plw && s_fsm.subweapon == prev_box_plw)
        s_fsm.subweapon = 0u;
    }
  } else {
    s_allow_force_once = 0u;
    s_box_plw = prev_box_plw;
  }
  RichSub_Reset();
  s_invTimer = 0; /* fresh level/pipe/death load starts without i-frames */
  rich_fsm_set_position(&s_fsm, x, y);
  rich_fsm_set_flat_ground(&s_fsm,
      ((int32_t)(int16_t)player_ypos + 32) << 16);
  if (s_dbg_dummy) {
    /* Engine createEnemy box: 8x20 half extents, 3 hp, hitboxState 2.
     * Default fixture sits 96 px ahead of the player's spawn on the floor;
     * RICHTER_TEST_DUMMY_X/Y override with absolute world px. */
    int32_t dx = s_dbg_dummy_x_set ? s_dbg_dummy_x : ((x >> 16) + 96);
    int32_t dy = s_dbg_dummy_y_set ? s_dbg_dummy_y : ((y >> 16) + 24);
    uint8_t dhp = s_dbg_dummy_hp > 0 ? (uint8_t)s_dbg_dummy_hp : 3u;
    rich_fsm_set_enemy(&s_fsm, 1, dx << 16, dy << 16, 8, 20, dhp, 2);
  }

  memset(&s_out, 0, sizeof(s_out));
  memset(&s_plat, 0, sizeof(s_plat));
  {
    int bi;
    for (bi = 0; bi < 12; bi++) {
      s_bossLastHit[bi] = s_frame - 100u;
      s_bossHurtDir[bi] = 0;
    }
  }
  s_ready = 1;
  s_owns = 0;
  s_prevOwned = 0;
  s_water = 0;
  s_wasWater = 0;
  s_pose = rich_anim_pose(&s_fsm.anim);
  s_clip = s_fsm.anim.clip;
  s_state = s_fsm.state;
  s_inv_bad_state = 0;
  s_inv_bad_ground = 0;
  s_inv_anchor_noted = 0;
  rich_whip_bridge_reset();

  /* One line per sublevel/pipe load: identifies the destination level and the
   * spawn/camera the game actually picked.  This is the evidence needed to
   * distinguish a wrong secondary entrance from a camera that never followed
   * the player up into the room. */
  {
    int idx = -1, i;
    if (ptr_layer1_data) {
      for (i = 0; i < 0x200; i++) {
        MemBlk b = FindInAssetArray(43, i);
        if (b.ptr == ptr_layer1_data) { idx = i; break; }
      }
    }
    s_current_level = idx; /* cached for rich_step_current_level() */
    if (idx == 3) s_room003_visits++; /* room-003 box-set cycling (see smw_02.c) */
    FILE *f = fopen("level_load_log.txt", "a");
    if (f) {
      fprintf(f,
          "lvl=%03x spawn=%d,%d cam=%d,%d layout=%u entrance=%u sublevels=%u "
          "tileset=%u ow=%02x side=%u vset=%u ven=%u hdr=",
          idx, (int)(int16_t)player_xpos, (int)(int16_t)player_ypos,
          (int)(int16_t)mirror_current_layer1_xpos,
          (int)(int16_t)mirror_current_layer1_ypos,
          (unsigned)misc_level_layout_flags,
          (unsigned)misc_level_header_entrance_settings,
          (unsigned)counter_sublevels_entered,
          (unsigned)misc_level_tileset_setting,
          (unsigned)ow_level_number_lo,
          (unsigned)flag_side_exits,
          (unsigned)flag_layer1_vert_scroll_level_setting,
          (unsigned)flag_enable_vert_scroll);
      if (ptr_layer1_data) {
        for (i = 0; i < 20; i++) fprintf(f, "%02x", ptr_layer1_data[i]);
      }
      fprintf(f, "\n");
      fflush(f);
      fclose(f);
    }
  }
}

void rich_step_frame_begin(void) {
  s_stepped = 0;
  /* A frame that never reaches rich_step_tick() (pause/message/end-of-level)
   * must not inherit the previous frame's skip decision or draw overlay. */
  s_owns = 0;
  s_water = 0;
}

/* Hitbox overlap test — runs after publish (s_out fresh), before
 * ProcessNormalSprites, so status=4 pre-empts vanilla 01A80F hurt.
 * Active only when attack_box_id != 0xFF (slide 2, kick 3/4, dash 5,
 * high 6). Shadow mode never mutates (s_owns==0 returns). */
static void rich_hitbox_step(void);
static uint8_t s_prevState;
static uint8_t s_wasGrounded;
/* Richter -> original SotN samples (session19/hud-demo sfx_samples).
 * IDs are hud-demo SFXREF values: 0x706 RIC_WHIP_ATTACK, 0x707 skid,
 * 0x6F9 VO_ATTACK_A, 0x6FA B, 0x6FB C, 0x647 STOMP_HARD. Voices mix
 * over SPC in AudioCallback (richter_sfx.c). One-tick events fire
 * once via state entry; shim io_sound_ch1 left for kill (hitbox) only. */
static void rich_sfx_step(void) {
  /* Water overlay keeps whip attack audio (subweapon modules play their
   * own SFX); special-move state sounds and the landing thud stay owned-only
   * because the water sandbox is grounded by construction. */
  if (!s_owns && !s_water) return;
  if (s_out.spawn_whip) RichSfxPlay(s_fsm.poison_timer > 0 ? 0x6B5 : 0x706);
  if (s_owns && s_state != s_prevState) {
    if (s_state == RICH_FSM_HIGH_JUMP) RichSfxPlay(0x6FB);
    else if (s_state == RICH_FSM_SLIDE) RichSfxPlay(0x707);
    else if (s_state == RICH_FSM_SLIDE_KICK) RichSfxPlay(0x6FA);
    else if (s_state == RICH_FSM_BLADE_DASH) RichSfxPlay(0x6FB);
    else if (s_state == RICH_FSM_WHIP) RichSfxPlay(s_fsm.poison_timer > 0 ? 0x6B5 : 0x706);
  }
  if (s_owns && !s_wasGrounded && s_out.grounded) RichSfxPlay(0x647);
  s_prevState = s_state;
  s_wasGrounded = s_out.grounded ? 1 : 0;
}
static uint8_t s_whipHit[8];

/* Block reactions from the whip/attack hitboxes.  A tile is hit at most once
 * per whip or per action-box id so a multi-frame whip cannot re-bump the same
 * block every frame. */
#define RICH_BLOCK_HIT_SLOTS 64
static uint32_t s_blkHitKey[RICH_BLOCK_HIT_SLOTS];
static uint8_t s_blkHitN;
static uint8_t s_blkBoxPrev = 0xFF;

static void rich_block_hit_once(int16_t x, int16_t y) {
  uint32_t key = (uint32_t)(uint16_t)(x & ~15) |
                 ((uint32_t)(uint16_t)(y & ~15) << 16);
  uint8_t i;
  for (i = 0; i < s_blkHitN; i++)
    if (s_blkHitKey[i] == key) return;
  if (s_blkHitN < RICH_BLOCK_HIT_SLOTS)
    s_blkHitKey[s_blkHitN++] = key;
  if (s_water) {
    /* Water overlay: vanilla swim physics runs after this tick, so a block
     * reaction must not leak its velocity/state writes into the swimmer
     * (projectiles already do the same save/restore in RichSub_HitBlock). */
    uint8_t vx = player_xspeed, vy = player_yspeed, st = player_current_state;
    (void)RichHitBlockAt(x, y);
    player_xspeed = vx;
    player_yspeed = vy;
    player_current_state = st;
  } else {
    (void)RichHitBlockAt(x, y);
  }
}

/* Sample the whole action box, not just its centre: the dash box is 40x40 and
 * the kick/uppercut boxes straddle tile edges, so a single centre point only
 * clipped some tiles (the partial behaviour reported for those moves). */
static void rich_block_hits_box(int16_t cx, int16_t cy,
                                int16_t hw, int16_t hh) {
  int16_t x, y;
  int16_t x_end = (int16_t)(cx + hw);
  int16_t y_end = (int16_t)(cy + hh);
  for (y = (int16_t)(cy - hh); ; y = (int16_t)(y + 8)) {
    if (y > y_end) y = y_end;
    for (x = (int16_t)(cx - hw); ; x = (int16_t)(x + 8)) {
      if (x > x_end) x = x_end;
      rich_block_hit_once(x, y);
      if (x >= x_end) break;
    }
    if (y >= y_end) break;
  }
}

/* Feet row is deliberately not special-cased: the down-aimed brandish and the
 * whip segments themselves already reach below Richter, so the block hitboxes
 * follow the real attack geometry instead of an improvised floor sweep. */

/* Shared enemy-rect test used by the player's action boxes and by the
 * projectile layer.  Mirrors the original inlined loop exactly, including
 * the consecutive-stomp counter and the point chain.  Geometry: strict
 * AABB overlap of the attacker box (cx±hx, cy±hy) against the victim's
 * real SMW clipping rect, built by the vanilla helper
 * StandardSpriteToSpriteCollisionChecks_GetSpriteClippingA (smw_03.c:
 * idx = spr_property_bits1662[i] & 0x3F, x0 = GetSprXPos + dispX[idx],
 * w/h from the SprClipping Width/Height tables).  idx >= 60 has no
 * in-table rect (tables hold 60 entries; vanilla never emits 60-63 for
 * live sprites and the helper indexes unchecked), so such a sprite is
 * skipped rather than tested against out-of-range data. */
/* $167A bit 7 means "custom player interaction" in vanilla SMW
 * (CheckPlayerToNormalSpriteColl_01A80F returns 1 early, smw_01.c:3373-
 * 3374) and the sprite's own routine handles Mario; it is not immunity.
 * Vanilla weapon hits (cape swing, smw_02.c:1763-1832) do not skip bit-7
 * sprites at all - their only kill gate is bit 1.  Richter's hit path
 * keeps the blanket bit-7 reject except for this whitelist of regular
 * enemies with bit 1 clear, so the mod's one-hit status-4 kill applies to
 * them like to every other enemy.  Everything else with bit 7 stays
 * immune on purpose: 0x12 unused, 0x7E 5-coin, 0x9D bubble-with-sprite,
 * 0xAC/0xAD wooden spikes, 0xBC Bowser statue.  Boss exception: sids
 * 0x29/0xA9/0xA0/0xC5 are NOT whitelisted into the status-4 kill; they are
 * handled by the boss damage adapter below (before this bit-7 test),
 * which replicates each boss's vanilla counter/state writes and never
 * sets status 4 on a boss.
 * Bit 1 is the vanilla weapon-immunity gate (cape smw_02.c:1822, fireball
 * smw_02.c:2628, star smw_01.c:3375, Yoshi smw_01.c:8621, Bob-omb
 * smw_02.c:600), now applied unconditionally via rich_sprite_weapon_immune
 * below -- not star-only -- with bosses branched to the adapter first. */
static int rich_bit7_enemy_whitelisted(uint8_t sid, uint8_t p167a) {
  if (!(p167a & 0x80) || (p167a & 2)) return 0;
  return sid == 0xAB ||                 /* Rex */
         sid == 0x46 ||                 /* Diggin' Chuck */
         sid == 0xBF ||                 /* Mega Mole */
         sid == 0x86 ||                 /* Wiggler */
         sid == 0x15 || sid == 0x16 ||  /* Cheep Cheeps */
         (sid >= 0x91 && sid <= 0x98) ||/* Chuck family */
         (sid >= 0x30 && sid <= 0x32);  /* Bony Beetles */
}

/* Indestructible stage obstacles with $167A bit 1 clear (and bit 7 clear),
 * so neither the bit-1 gate below nor the bit-7 gate covers them. Vanilla:
 * Ball 'N' Chain and the floor Grinder are spin-jump-bounce-only (slope-slide
 * / star glitches aside); Spike Ball, Falling Spike, Bowser's bowling ball
 * and Banzai Bill are fire/cape-proof hazards. Weapon immunity only --
 * player contact stays vanilla-lethal via each sprite's own handler. */
static int rich_stage_obstacle_sprite(uint8_t sid)
{
  switch (sid) {
    case 0x9E:  /* Ball 'N' Chain */
    case 0xB4:  /* Grinder (floor) */
    case 0xA4:  /* Spike Ball mine */
    case 0xB2:  /* Falling Spike */
    case 0xA1:  /* Bowser bowling ball */
    case 0x9F:  /* Banzai Bill */
      return 1;
    default:
      return 0;
  }
}

/* Shared non-boss weapon-immunity predicate (live sid + live $167A):
 *  - $167A bit 1: vanilla weapon immunity -- cape (smw_02.c:1822), fireball
 *    (smw_02.c:2628), star (smw_01.c:3375), Yoshi (smw_01.c:8621), Bob-omb
 *    (smw_02.c:600). The sid==0x2D exception mirrors the cape gate's
 *    sid==45 (decimal) bypass (smw_02.c:1820-1821); sid==0x1F (MagiKoopa,
 *    the stompable Larry/Lemmy Castle wizard enemy) is excepted likewise
 *    so whip/subweapons damage him again.
 *  - explicit indestructible-obstacle list (bit-1-clear hazards above);
 *  - decimal 53/73 skips (0x35 Yoshi, 0x49 Shifting Pipe), pre-existing;
 *  - $167A bit 7 unless whitelisted regular enemy (pre-existing rule).
 * Bosses (0x29/0xA9/0xA0/0xC5) must be branched to the boss adapter BEFORE
 * this predicate is consulted: 0x29/0xC5 carry bit 1 and all four carry
 * bit 7, so this predicate would reject every boss. The explicit obstacle
 * list is unconditional, including under star power: vanilla star destroys
 * Ball 'N' Chain only via an unintended sprite conversion, and Richter
 * under star is not a supported mode -- do not "fix" it back. */
static int rich_sprite_weapon_immune(uint8_t i)
{
  uint8_t sid = spr_spriteid[i];
  uint8_t p167a = spr_property_bits167a[i];
  if (sid == 53 || sid == 73) return 1;
  if ((p167a & 2) && sid != 0x2D && sid != 0x1F) return 1;
  if (rich_stage_obstacle_sprite(sid)) return 1;
  if ((p167a & 0x80) && !rich_bit7_enemy_whitelisted(sid, p167a)) return 1;
  return 0;
}

/* ---- boss damage adapter (Phase 1) --------------------------------------
 * Branches in rich_try_damage_sprite() after the status==8 check and
 * before the non-boss weapon-immune predicate (bit-7 whitelist / bit-1 /
 * obstacle list) (vanilla fireball/thrown paths have no star check;
 * deliberate, documented deviation from the cape path).  Replicates
 * vanilla counter/state writes only - never calls full vanilla damage routines (they consume
 * slots and bounce the player) and never sets status 4 on a boss.
 * Vanilla routines read the written state later the same frame
 * (ProcessNormalSprites runs after the player phase).  src_kind is
 * carried for future weighting; Phase 1 counts every hit as exactly 1. */
#define RICH_BOSS_NONE 0
#define RICH_BOSS_MORTON 1
#define RICH_BOSS_IGGY 2
#define RICH_BOSS_WENDY_REAL 3
#define RICH_BOSS_WENDY_DUMMY 4
#define RICH_BOSS_REZNOR 5
#define RICH_BOSS_BOWSER 6
#define RICH_BOSS_BIGBOO 7

static int rich_boss_kind_of(uint8_t i) {
  uint8_t sid = spr_spriteid[i];
  if (sid == 0x29) {
    uint8_t c = spr_table00c2[i];
    if (c <= 2) return RICH_BOSS_MORTON;
    if (c == 3 || c == 4) return RICH_BOSS_IGGY;
    if (c == 5 || c == 6)
      return spr_table1570[i] ? RICH_BOSS_WENDY_DUMMY : RICH_BOSS_WENDY_REAL;
    return RICH_BOSS_NONE;
  }
  if (sid == 0xA9) return RICH_BOSS_REZNOR;
  if (sid == 0xA0) return RICH_BOSS_BOWSER;
  if (sid == 0xC5) return RICH_BOSS_BIGBOO;
  return RICH_BOSS_NONE;
}

static int rich_boss_is_target(uint8_t i) {
  return spr_current_status[i] == 8 && rich_boss_kind_of(i) != RICH_BOSS_NONE;
}

static int rich_boss_hittable(uint8_t i) {
  switch (rich_boss_kind_of(i)) {
    case RICH_BOSS_MORTON: return spr_table151c[i] < 3;
    case RICH_BOSS_IGGY:
      return !spr_table160e[i] && !spr_decrementing_table163e[i] &&
             !spr_decrementing_table154c[i];
    case RICH_BOSS_WENDY_REAL:
    case RICH_BOSS_WENDY_DUMMY: return spr_table151c[i] == 2;
    case RICH_BOSS_REZNOR:
      return spr_table151c[i] == 0 && spr_decrementing_table1564[i] == 0;
    case RICH_BOSS_BOWSER:
      return spr_table151c[i] >= 7 && !bowserbattle_var14b5;
    case RICH_BOSS_BIGBOO: return spr_table00c2[i] == 2;
    default: return 0;
  }
}

/* World-coord boss rect.  Returns 1 for a classified boss, else 0. */
static int rich_boss_sprite_rect(uint8_t i, int32_t *x0, int32_t *y0,
                                 int32_t *w, int32_t *h) {
  CollInfo ci;
  switch (rich_boss_kind_of(i)) {
    case RICH_BOSS_MORTON:
      Spr029_KoopaKid_MortonRoyLudwig_01D40B(i, &ci);
      *x0 = (int32_t)(int16_t)PAIR16(ci.r10, ci.r4);
      *y0 = (int32_t)(int16_t)PAIR16(ci.r11, ci.r5);
      *w = (int32_t)ci.r6;
      *h = (int32_t)ci.r7;
      return 1;
    case RICH_BOSS_IGGY: {
      /* Weapon rect = drawn sprite bbox, NOT vanilla's 15x12 feet-contact
       * rect (smw_01.c:9060-9067, for Mario stomp / 8x8 fireballs).  Anchor
       * is (pt.x-8, pt.y+96) screen; walk/hurt tiles span x[-9,+25]
       * y[-16,+17] rel. anchor (both facings), so 36x36 at (-10,-20) rel.
       * anchor covers them; throwing-frame wand tips clip by <=2px.
       * 01FD50 pt is valid only in the low byte (01CB53/01CC28 negate the
       * high/low words separately); every vanilla consumer truncates to
       * uint8 (OAM smw_01.c:9203, CollInfo funcs.h:6, glue smw_00.c:7206).
       * Full uint16 pt is garbage at tilt != 0 -> rect thousands of px
       * away, hits only registered at theta == 0. */
      PointU16 pt = Spr029_KoopaKid_IggyLarry_01FD50(i);
      *x0 = (int32_t)(uint8_t)pt.x - 18 +
            (int32_t)(int16_t)mirror_current_layer1_xpos;
      *y0 = (int32_t)(uint8_t)pt.y + 96 - 20 +
            (int32_t)(int16_t)mirror_current_layer1_ypos;
      *w = 36;
      *h = 36;
      return 1;
    }
    case RICH_BOSS_WENDY_REAL:
    case RICH_BOSS_WENDY_DUMMY:
      *x0 = (int32_t)(int16_t)GetSprXPos(i) - 6;
      *y0 = (int32_t)(int16_t)GetSprYPos(i) - 10;
      *w = 28;
      *h = 28;
      return 1;
    case RICH_BOSS_REZNOR: {
      uint8_t save = spr_property_bits1662[i];
      spr_property_bits1662[i] = 40;
      StandardSpriteToSpriteCollisionChecks_GetSpriteClippingA(i, &ci);
      spr_property_bits1662[i] = save;
      *x0 = (int32_t)(int16_t)PAIR16(ci.r10, ci.r4);
      *y0 = (int32_t)(int16_t)PAIR16(ci.r11, ci.r5);
      *w = (int32_t)ci.r6;
      *h = (int32_t)ci.r7;
      return 1;
    }
    case RICH_BOSS_BOWSER: {
      uint8_t save = spr_property_bits1662[i];
      spr_property_bits1662[i] = 37;
      StandardSpriteToSpriteCollisionChecks_GetSpriteClippingA(i, &ci);
      spr_property_bits1662[i] = save;
      *x0 = (int32_t)(int16_t)PAIR16(ci.r10, ci.r4);
      *y0 = (int32_t)(int16_t)PAIR16(ci.r11, ci.r5);
      *w = (int32_t)ci.r6;
      *h = (int32_t)ci.r7;
      return 1;
    }
    case RICH_BOSS_BIGBOO: {
      uint8_t save = spr_property_bits1662[i];
      spr_property_bits1662[i] = 7;
      StandardSpriteToSpriteCollisionChecks_GetSpriteClippingA(i, &ci);
      spr_property_bits1662[i] = save;
      *x0 = (int32_t)(int16_t)PAIR16(ci.r10, ci.r4);
      *y0 = (int32_t)(int16_t)PAIR16(ci.r11, ci.r5);
      *w = (int32_t)ci.r6;
      *h = (int32_t)ci.r7;
      return 1;
    }
    default: return 0;
  }
}

/* P0-lite diagnostic: throttled Iggy/Larry reject log (gate_log.txt).
 * Read-only; fires at most once per 60 frames and only when the attack
 * is within 48px of the boss rect.  Distinguishes hittable-latch vs
 * cooldown vs geometry-miss on a failing playtest without a rebuild. */
static void rich_boss_reject_log(uint8_t i, int bk, const char *why,
                                 int16_t cx, int16_t cy, int16_t hx,
                                 int16_t hy, int src_kind)
{
  int32_t x0, y0, w, h;
  FILE *gf;

  if (bk != RICH_BOSS_IGGY) return;
  if ((s_frame - s_bossRejectLogFrame) < 60u) return;
  if (!rich_boss_sprite_rect(i, &x0, &y0, &w, &h)) return;
  if ((int32_t)cx + (int32_t)hx <= x0 - 48 ||
      (int32_t)cx - (int32_t)hx >= x0 + w + 48 ||
      (int32_t)cy + (int32_t)hy <= y0 - 48 ||
      (int32_t)cy - (int32_t)hy >= y0 + h + 48)
    return; /* attack nowhere near the sprite: not diagnostic */
  s_bossRejectLogFrame = s_frame;
  gf = fopen("gate_log.txt", "a");
  if (!gf) return;
  {
    int32_t rot9 = (int32_t)(misc_m7_rotation & 0x1FF);
    if (rot9 & 0x100) rot9 -= 0x200;
    fprintf(gf,
        "boss_reject slot=%u boss=%d why=%s src=%d frame=%u atk=%d,%d "
        "half=%d,%d rect=%d,%d,%d,%d 160e=%u 163e=%u 154c=%u 151c=%u rot=%d\n",
        (unsigned)i, bk, why, src_kind, (unsigned)s_frame,
        (int)cx, (int)cy, (int)hx, (int)hy,
        (int)x0, (int)y0, (int)w, (int)h,
        (unsigned)spr_table160e[i],
        (unsigned)spr_decrementing_table163e[i],
        (unsigned)spr_decrementing_table154c[i],
        (unsigned)spr_table151c[i], (int)rot9);
  }
  fflush(gf);
  fclose(gf);
}

static int rich_boss_try_hit(uint8_t i, int16_t cx, int16_t cy,
                             int16_t hx, int16_t hy, int src_kind) {
  int bk;
  int32_t x0, y0, w, h;
  uint32_t gap;
  if (flag_sprites_locked) return 0;
  if (player_current_state != 0) return 0;
  bk = rich_boss_kind_of(i);
  if (bk == RICH_BOSS_NONE) return 0;
  if (!rich_boss_hittable(i)) {
    rich_boss_reject_log(i, bk, "hittable", cx, cy, hx, hy, src_kind);
    return 0;
  }
  gap = (bk == RICH_BOSS_MORTON) ? 20u : 8u;
  if ((s_frame - s_bossLastHit[i]) < gap) {
    rich_boss_reject_log(i, bk, "cooldown", cx, cy, hx, hy, src_kind);
    return 0;
  }
  if (!rich_boss_sprite_rect(i, &x0, &y0, &w, &h)) return 0;
  if (!((int32_t)cx - (int32_t)hx < x0 + w && (int32_t)cx + (int32_t)hx > x0 &&
        (int32_t)cy - (int32_t)hy < y0 + h && (int32_t)cy + (int32_t)hy > y0)) {
    rich_boss_reject_log(i, bk, "miss", cx, cy, hx, hy, src_kind);
    return 0;
  }
  s_bossLastHit[i] = s_frame;
  switch (bk) {
    case RICH_BOSS_MORTON:
      io_sound_ch1 = 1;
      if (++spr_table1626[i] >= 0xC)
        Spr029_KoopaKid_MortonRoyLudwig_01CFD0(i);
      SpawnContactEffectFromSide_NoKickSound(i);
      break;
    case RICH_BOSS_IGGY: {
      /* Vanilla hurt state (154c=16, identical to Mario fireball smw_01.c:9104) plus a
       * downhill-at-hit direction latch: sign of signed 9-bit tilt at hit instant
       * (theta>0 => local +x is downhill, smw_01.c:9000-9003 branch). Theta=0 keeps the
       * handler's own +x default. Reasserted per tick by rich_boss_hurt_step(). */
      int32_t rot = (int32_t)(misc_m7_rotation & 0x1FF);
      if (rot & 0x100) rot -= 0x200;
      spr_decrementing_table154c[i] = 16;
      s_bossHurtDir[i] = (rot < 0) ? -1 : 1;
      spr_xspeed[i] = (rot < 0) ? 224 : 32; /* 224 == (uint8)-32, vanilla hurt magnitude */
      io_sound_ch1 = 1;
      SpawnContactEffectFromSide_NoKickSound(i);
      break;
    }
    case RICH_BOSS_WENDY_REAL:
      SpawnContactEffectFromAbove(i);
      GivePoints(i, 2);
      io_sound_ch3 = 40;
      if (spr_table1534[i] == 2) DespawnNonBossSprites();
      spr_table151c[i] = 4;
      spr_decrementing_table1540[i] = 80;
      break;
    case RICH_BOSS_WENDY_DUMMY:
      SpawnContactEffectFromAbove(i);
      GivePoints(i, 2);
      spr_table151c[i] = 4;
      spr_decrementing_table1540[i] = 31;
      break;
    case RICH_BOSS_REZNOR:
      spr_property_bits1662[i] = 41;
      spr_decrementing_table1564[i] = 15;
      io_sound_ch1 = 1;
      break;
    case RICH_BOSS_BOWSER:
      bowserbattle_var14b5 = 76;
      bowserbattle_var14b3 = 0;
      bowserbattle_var14b4 = spr_table151c[i];
      io_sound_ch3 = 40;
      if (spr_table151c[i] == 9 && spr_table187b[i] == 1)
        DespawnNonBossSprites();
      break;
    case RICH_BOSS_BIGBOO:
      spr_table00c2[i] = 3;
      spr_decrementing_table1540[i] = 64;
      io_sound_ch3 = 40;
      SpawnContactEffectFromSide_NoKickSound(i);
      break;
    default: break;
  }
  {
    FILE *gf = fopen("gate_log.txt", "a");
    if (gf) {
      int32_t rot9 = (int32_t)(misc_m7_rotation & 0x1FF);
      if (rot9 & 0x100) rot9 -= 0x200;
      fprintf(gf,
          "boss_hit slot=%u sid=%02x boss=%d src=%d frame=%u 151c=%u "
          "00c2=%u 1626=%u 1534=%u 154c=%u 1564=%u 14b5=%u 187b=%u hdir=%d rot=%d\n",
          (unsigned)i, (unsigned)spr_spriteid[i], bk, src_kind,
          (unsigned)s_frame, (unsigned)spr_table151c[i],
          (unsigned)spr_table00c2[i], (unsigned)spr_table1626[i],
          (unsigned)spr_table1534[i],
          (unsigned)spr_decrementing_table154c[i],
          (unsigned)spr_decrementing_table1564[i],
          (unsigned)bowserbattle_var14b5, (unsigned)spr_table187b[i],
          (bk == RICH_BOSS_IGGY) ? (int)s_bossHurtDir[i] : 0, (int)rot9);
      fflush(gf);
      fclose(gf);
    }
  }
  return 1;
}

/* Reassert the latched downhill hurt speed while the vanilla hurt timer runs.
 * Handler UpdateX (smw_01.c:8986) consumes spr_xspeed before the tilt law rewrites
 * it (:9015), so this wins every movement step; I-H3's immediate write covers the
 * hit frame for any hit source, this covers frames 2..16 (and re-covers frame 1
 * for hits fired earlier in the tick). Clears the latch at timer end / fall /
 * slot-kind change. */
static void rich_boss_hurt_step(void)
{
  int i;
  for (i = 0; i < 12; i++) {
    if (!s_bossHurtDir[i]) continue;
    if (rich_boss_kind_of((uint8_t)i) != RICH_BOSS_IGGY ||
        !spr_decrementing_table154c[i] || spr_table160e[i]) {
      s_bossHurtDir[i] = 0;
      continue;
    }
    spr_xspeed[i] = (s_bossHurtDir[i] > 0) ? 32 : 224;
  }
}

static int rich_try_damage_sprite(uint8_t i, int16_t cx, int16_t cy,
                                  int16_t hx, int16_t hy, int src_kind) {
  CollInfo ci;
  int32_t x0, y0, w, h;
  uint8_t idx;
  if (spr_current_status[i] != 8) return 0;
  if (rich_boss_is_target(i))
    return rich_boss_try_hit(i, cx, cy, hx, hy, src_kind);
  if (rich_sprite_weapon_immune(i)) return 0;
  if (flag_sprites_locked) return 0;
  if (player_current_state != 0) return 0;
  idx = (uint8_t)(spr_property_bits1662[i] & 0x3F);
  if (idx >= 60) return 0;
  StandardSpriteToSpriteCollisionChecks_GetSpriteClippingA(i, &ci);
  x0 = (int32_t)(int16_t)PAIR16(ci.r10, ci.r4);
  y0 = (int32_t)(int16_t)PAIR16(ci.r11, ci.r5);
  w = (int32_t)ci.r6;
  h = (int32_t)ci.r7;
  if ((int32_t)cx - (int32_t)hx < x0 + w && (int32_t)cx + (int32_t)hx > x0 &&
      (int32_t)cy - (int32_t)hy < y0 + h && (int32_t)cy + (int32_t)hy > y0) {
    int8_t v1 = (int8_t)(spr_table1626[i] + counter_consecutive_enemies_stomped++);
    uint8_t chain = (uint8_t)(v1 + 1);
    if (chain > 8 || (int8_t)chain < 0) chain = 8;
    SprStatus02_Dead_SetNorSprStatus04(i);
    SpawnContactEffectFromSide_NoKickSound(i);
    GivePoints(i, chain);
    io_sound_ch1 = 8;
    return 1;
  }
  return 0;
}

/* Projectile bridge: damage every live sprite overlapping the rect.  Also
 * captures the first hit's slot/centre before its status changes.  For a
 * boss first hit the captured centre is the boss-rect centre (the rect is
 * state-independent for every boss, so computing it after the counted
 * hit yields the same rect) - non-boss capture is unchanged. */
int RichSub_DamageRectTargetEx(int16_t cx, int16_t cy, int16_t hw, int16_t hh,
                               int *slot, int32_t *tx, int32_t *ty, int kind) {
  int i, n = 0, first = -1;
  int32_t fx = 0, fy = 0;
  for (i = 0; i < 12; i++) {
    uint16 bx = GetSprXPos((uint8)i);
    uint16 by = GetSprYPos((uint8)i);
    int hit = rich_try_damage_sprite((uint8_t)i, cx, cy, hw, hh, kind);
    if (hit) {
      if (first < 0) {
        first = i;
        fx = (int32_t)(int16_t)bx;
        fy = (int32_t)(int16_t)by;
        {
          int32_t bx0, by0, bw, bh;
          if (rich_boss_is_target((uint8_t)i) &&
              rich_boss_sprite_rect((uint8_t)i, &bx0, &by0, &bw, &bh)) {
            fx = bx0 + bw / 2;
            fy = by0 + bh / 2;
          }
        }
      }
      n++;
    }
  }
  if (slot) *slot = first;
  if (tx) *tx = fx;
  if (ty) *ty = fy;
  return n;
}

int RichSub_DamageRectTarget(int16_t cx, int16_t cy, int16_t hw, int16_t hh,
                             int *slot, int32_t *tx, int32_t *ty) {
  return RichSub_DamageRectTargetEx(cx, cy, hw, hh, slot, tx, ty,
                                    RICH_SUB_DMG_SUB);
}

int RichSub_DamageRectKind(int16_t cx, int16_t cy, int16_t hw, int16_t hh,
                           int kind) {
  return RichSub_DamageRectTargetEx(cx, cy, hw, hh, 0, 0, 0, kind);
}

int RichSub_DamageRect(int16_t cx, int16_t cy, int16_t hw, int16_t hh) {
  return RichSub_DamageRectKind(cx, cy, hw, hh, RICH_SUB_DMG_SUB);
}

int RichSub_GetSpriteCenter(int slot, int32_t *x, int32_t *y, int *alive) {
  int ok;
  if (slot < 0 || slot >= 12) return 0;
  if (x) *x = (int32_t)(int16_t)GetSprXPos((uint8_t)slot);
  if (y) *y = (int32_t)(int16_t)GetSprYPos((uint8_t)slot);
  if (rich_boss_is_target((uint8_t)slot)) {
    /* Boss extension: alive only in a hittable gate; centre is the
     * boss-rect centre (Iggy/Larry: projected rect).  Once the boss
     * leaves its hittable state, alive=0 and the caller's existing
     * snapshot-anchor behaviour applies unchanged. */
    ok = (rich_boss_hittable((uint8_t)slot) && !flag_sprites_locked &&
          player_current_state == 0);
    if (ok) {
      int32_t bx0, by0, bw, bh;
      if (rich_boss_sprite_rect((uint8_t)slot, &bx0, &by0, &bw, &bh)) {
        if (x) *x = bx0 + bw / 2;
        if (y) *y = by0 + bh / 2;
      } else {
        ok = 0;
      }
    }
    if (alive) *alive = ok;
    return 1;
  }
  ok = (spr_current_status[slot] == 8 &&
        !rich_sprite_weapon_immune((uint8_t)slot) &&
        !flag_sprites_locked && player_current_state == 0);
  if (alive) *alive = ok;
  return 1;
}

/* 0x80-only tilting-platform test (see rich_subweapon.h).  The platform
 * has no solid map16; vanilla ext sprites divert to
 * CheckTiltingPlatformCollision in these rooms (smw_02.c:2941-2945).
 * That function reads misc_m7_rotation without writing it (sine/cosine
 * scratch is recomputed per call), so no save/restore is needed - and
 * no negation: negation is only for sprite projection (01FD50). */
int RichSub_TiltingSolid(int32_t wx, int32_t wy, int32_t *surfWy)
{
  int32_t x = wx + 4;
  int32_t y;

  if ((misc_nmito_use_flag & 0x80) == 0 || (misc_nmito_use_flag & 0x40))
    return 0;
  if (x < 0 || x >= 256 || wy + 8 < 0 || wy + 8 >= 256)
    return 0;
  if (!CheckTiltingPlatformCollision((uint16)x,
                                     (uint16)(wy + 8)).retval)
    return 0;
  if (surfWy) {
    *surfWy = wy;
    for (y = wy - 1; y >= wy - 64; y--) {
      if (y + 8 < 0 ||
          !CheckTiltingPlatformCollision((uint16)x,
                                         (uint16)(y + 8)).retval)
        break;
      *surfWy = y;
    }
  }
  return 1;
}

/* Morton-family (0xC0) room predicate for the Cross-normal high-spill
 * gate (see rich_subweapon.h).  misc_nmito_use_flag is already visible
 * here (RichSub_TiltingSolid above). */
int RichSub_BossC0Active(void)
{
  return misc_nmito_use_flag == 0xC0;
}

/* Projectile bridge: vanilla block reaction without moving the player. */
int RichSub_HitBlock(int16_t wx, int16_t wy) {
  uint8_t vx = player_xspeed, vy = player_yspeed, st = player_current_state;
  int r = RichHitBlockAt(wx, wy);
  player_xspeed = vx;
  player_yspeed = vy;
  player_current_state = st;
  return r;
}

static void rich_whip_hitbox_step(void) {
  int32_t wx[15], wy[15];
  int live;
  int j;
  if (!s_owns && !s_water) return;
  if (s_out.spawn_whip) {
    for (j = 0; j < 8; j++) s_whipHit[j] = 0;
  }
  live = rich_step_whip_segs(wx, wy, NULL, NULL, NULL);
  if (!live) return;
  for (j = 0; j < 8; j++) {
    int16_t cx, cy;
    int16_t h;
    uint8_t i;
    if (s_whipHit[j]) continue;
    cx = (int16_t)(wx[j] >> 16);
    cy = (int16_t)(wy[j] >> 16);
    h = (j == 7) ? (int16_t)4 : (int16_t)3;
    /* Centre plus the ±h box corners, through the same tile-deduped
     * rich_block_hit_once: centre-only sampling under-reaches the native
     * segment box and can tunnel past a tile at tip speed. */
    rich_block_hit_once(cx, cy);
    rich_block_hit_once((int16_t)(cx - h), (int16_t)(cy - h));
    rich_block_hit_once((int16_t)(cx + h), (int16_t)(cy - h));
    rich_block_hit_once((int16_t)(cx - h), (int16_t)(cy + h));
    rich_block_hit_once((int16_t)(cx + h), (int16_t)(cy + h));
    for (i = 0; i < 12; i++) {
      if (rich_try_damage_sprite(i, cx, cy, h, h, RICH_SUB_DMG_WHIP)) {
        s_whipHit[j] = 1;
        break;
      }
    }
  }
}
static void rich_hitbox_step(void) {
  int16_t cx, cy, hx, hy, fx;
  uint8_t id, i;
  if (!s_owns && !s_water) return;
  if (s_out.spawn_whip || s_out.attack_box_id != s_blkBoxPrev) {
    s_blkHitN = 0;
    s_blkBoxPrev = s_out.attack_box_id;
  }
  rich_whip_hitbox_step();
  id = s_out.attack_box_id;
  if (id == 0xFF) return;
  fx = (s_out.facing < 0) ? -1 : 1;
  {
    int16_t wx = (int16_t)(s_out.x_q16 >> 16);
    int16_t wy = (int16_t)(s_out.y_q16 >> 16);
    if (id == 2) { cx = (int16_t)(wx + fx * 20); cy = (int16_t)(wy + 12); hx = 9; hy = 9; }
    else if (id == 3 || id == 4) {
      cx = (int16_t)(wx + fx * 20);
      cy = (s_out.pose == 140) ? wy : (int16_t)(wy + 12);
      hx = 9; hy = 9;
      if (id == 3 && s_out.pose != 140) { /* belt-and-braces */ }
      if (id == 4 && s_out.pose == 140) cy = wy;
    } else if (id == 5) { cx = wx; cy = wy; hx = 20; hy = 20; }
    else if (id == 6) { cx = (int16_t)(wx + fx * 12); cy = (int16_t)(wy - 26); hx = 12; hy = 12; }
    else return;
  }
  rich_block_hits_box(cx, cy, hx, hy);
  {
    int hit_any = 0;
    for (i = 0; i < 12; i++) {
      if (rich_try_damage_sprite(i, cx, cy, hx, hy, RICH_SUB_DMG_SPECIAL))
        hit_any = 1;
    }
    /* Slide-kick latch (M1), mirroring fsm_apply_special_hit
     * (richter_fsm.c): set unk44 bit 7 on any live hit this tick.
     * Bit 7 is sticky for the rest of the kick: SMW victims die on the
     * contact tick, so no overlap remains to refresh it next tick
     * as in SotN (func_80160D2C, pl_blueprints.c:773-778). Cleared by the
     * next slide-kick entry (fsm_do_slide_kick unk44=0) or overwritten
     * at the kick turn (unk44=0x0A). This runs after rich_fsm_step, so
     * fsm_slide_kick_state reads it at the top of the next tick,
     * exactly as the dummy path/engine order. */
    if (id == 3 || id == 4) {
      if (hit_any) s_fsm.unk44 |= 0x80;
    }
  }
}

/* ---- water / swim overlay ---------------------------------------------- */

/* Combat-only water mode: the level is a water level, the player is
 * swimming in water, or this is a mode-11 boss room (misc_nmito_use_flag
 * 0x80, 0x40 clear: Iggy/Larry tilting platform), and no higher-priority SMW
 * handoff mode (climb, Yoshi, carry, stun, ...) is active.  Mirrors
 * rich_step_own_allowed()'s exclusions and, like ownership, is opt-in
 * through RICHTER_OWN. */
static int rich_step_water_ok(void) {
  if (!rich_step_own_mode()) return 0;
  /* Mode-11 boss rooms (misc_nmito_use_flag 0x80, 0x40 clear) use this same
   * combat-only overlay so vanilla tilting-platform physics stays
   * authoritative while whip/brandish/subweapon run in the sandbox. */
  if (!flag_underwater_level && !player_swimming_flag &&
      ((misc_nmito_use_flag & 0x80) == 0 || (misc_nmito_use_flag & 1) ||
       (misc_nmito_use_flag & 0x40)))
    return 0;
  if (timer_stun_player) return 0;
  if (timer_inflate_from_pballoon) return 0;
  if (flag_player_climb_on_air) return 0;
  if (player_climbing_flag) return 0;
  if (player_riding_yoshi_flag) return 0;
  if (player_carrying_something_flag2) return 0;
  if (player_wall_walk_status) return 0;
  if (misc_player_on_solid_sprite == 2) return 0;
  /* 0xC0 rooms own via rich_step_own_allowed(), not this overlay (publish
   * gate !water && own_allowed would otherwise be blocked). */
  if ((misc_nmito_use_flag & 0x80) && !(misc_nmito_use_flag & 1) &&
      (misc_nmito_use_flag & 0x40)) return 0;
  return 1;
}

/* Normalize the FSM on the first tick of water mode.  Special-move and
 * crash states are cancelled to a grounded stand (specials stay disabled in
 * water); an in-progress whip/brandish/subweapon lock is kept so a swing
 * that started just before entering water finishes normally. */
static void rich_step_water_enter(void) {
  uint8_t st = s_fsm.state;
  uint8_t lock = s_fsm.unk46;
  int cancel = 0;

  if (lock == 4) cancel = 1; /* crash / item-crash lock */
  if (st == RICH_FSM_SLIDE || st == RICH_FSM_SLIDE_KICK ||
      st == RICH_FSM_SLIDE_KICK_AIR || st == RICH_FSM_BACKFLIP ||
      st == RICH_FSM_HIGH_JUMP || st == RICH_FSM_BLADE_DASH ||
      st == RICH_FSM_FLAME_WHIP || st == RICH_FSM_HYDROSTORM ||
      st == RICH_FSM_THROW_DAGGERS || st == RICH_FSM_SUBWEAPON_CRASH ||
      st == RICH_FSM_STUN)
    cancel = 1;

  if (cancel) {
    s_fsm.unk46 = 0;
    s_fsm.unk4e = 0;
    s_fsm.state = RICH_FSM_STAND;
    s_fsm.step_s = 0;
    rich_anim_start(&s_fsm.anim, RICH_CLIP_STAND);
    rich_whip_bridge_reset();
  }
  s_fsm.unk44 = 0;
  s_fsm.unk72 = 0;
  s_fsm.grounded = 1;
  s_fsm.was_grounded = 1;
  s_fsm.vx = 0;
  s_fsm.vy = 0;
  s_fsm.jump_age = 0;
  s_fsm.fall_jump_timer = 0;
  s_fsm.jump_held = 0;
  s_fsm.blade_stage = 0;
  s_fsm.blade_timer = 0;
  s_fsm.high_stage = 0;
  s_fsm.high_timer = 0;
  s_fsm.double_tap_dir = 0;
  s_fsm.double_tap_timer = 0;
  s_fsm.run_timer = 0;
  s_fsm.special_hit_done = 0;
  memset(&s_plat, 0, sizeof(s_plat));
}

/* Re-seed the FSM from vanilla motion on the first tick after water mode.
 * The common exit is the swim jump-out in a non-water-level pool: vanilla
 * left the water with yspeed = -86 (1/16 px) and in_air_flag = 11 before any
 * FSM step ran.  Adopting that velocity/state lets the regular owned publish
 * continue the leap (instead of a grounded sandbox freezing it), and keeps
 * attacks/effects visible during the jump because ownership resumes at once.
 * An in-progress whip/brandish/subweapon lock keeps its clip and just adopts
 * the vanilla air/ground velocity. */
static void rich_step_water_exit(void) {
  int8_t xv = (int8_t)player_xspeed;
  int8_t yv = (int8_t)player_yspeed;
  int airborne = (player_in_air_flag != 0 || yv != 0) ? 1 : 0;

  s_fsm.vx = (int32_t)xv << 12;
  s_fsm.vy = (int32_t)yv << 12;
  s_fsm.unk44 = 0;
  s_fsm.unk4e = 0;
  s_fsm.jump_age = 0;
  s_fsm.fall_jump_timer = 0;
  s_fsm.blade_stage = 0;
  s_fsm.blade_timer = 0;
  s_fsm.high_stage = 0;
  s_fsm.high_timer = 0;
  s_fsm.double_tap_dir = 0;
  s_fsm.double_tap_timer = 0;
  s_fsm.run_timer = 0;
  s_fsm.special_hit_done = 0;

  if (s_fsm.unk46 == 0) {
    s_fsm.step_s = 0;
    s_fsm.grounded = (uint8_t)(airborne ? 0 : 1);
    s_fsm.was_grounded = s_fsm.grounded;
    if (airborne) {
      if (yv < 0) {
        s_fsm.state = RICH_FSM_JUMP;
        rich_anim_start(&s_fsm.anim,
                        xv != 0 ? RICH_CLIP_JUMP_MOVE : RICH_CLIP_JUMP_STAND);
      } else {
        s_fsm.state = RICH_FSM_FALL;
        s_fsm.fall_jump_timer = RICH_FSM_FALL_JUMP_WINDOW;
        rich_anim_start(&s_fsm.anim, RICH_CLIP_FALL);
      }
    } else {
      s_fsm.vy = 0;
      s_fsm.state = RICH_FSM_STAND;
      rich_anim_start(&s_fsm.anim, RICH_CLIP_STAND);
    }
  } else {
    s_fsm.grounded = (uint8_t)(airborne ? 0 : 1);
    s_fsm.was_grounded = s_fsm.grounded;
    if (!airborne) s_fsm.vy = 0;
  }
}

void rich_step_tick(void) {
  RichFsmInput fin;
  RichFsmInput fin_aim;
  const RichInput *ri;
  int32_t plane;
  int water;

  if (s_stepped) return;
  s_stepped = 1;
  s_last_publish_advance_q16 = 0; s_plane_src = 6; s_branch_surf = -9999;

  if (!rich_step_gate()) {
    s_owns = 0;
    s_prevOwned = 0;
    s_water = 0;
    {
      /* Log once per change of the gate fields (not once per process), so a
       * later softlock still leaves a gate-closed line. */
      static int s_lastMode = -1, s_lastState = -1, s_lastMsg = -1;
      static int s_lastPause = -1, s_lastFreeze = -1, s_lastLock = -1;
      static int s_lastEnd = -1, s_lastPower = -1;
      if (s_lastMode != (int)misc_game_mode ||
          s_lastState != (int)player_current_state ||
          s_lastMsg != (int)misc_display_message ||
          s_lastPause != (int)flag_pause ||
          s_lastFreeze != (int)player_freeze_player_flag ||
          s_lastLock != (int)flag_sprites_locked ||
          s_lastEnd != (int)timer_end_level ||
          s_lastPower != (int)player_current_power_up) {
        FILE *gf = fopen("gate_log.txt", "a");
        if (gf) {
          fprintf(gf, "gate closed mode=%u st=%u msg=%u pause=%u freeze=%u lock=%u end=%u power=%u\n",
                  (unsigned)misc_game_mode, (unsigned)player_current_state,
                  (unsigned)misc_display_message, (unsigned)flag_pause,
                  (unsigned)player_freeze_player_flag, (unsigned)flag_sprites_locked,
                  (unsigned)timer_end_level, (unsigned)player_current_power_up);
          fflush(gf); fclose(gf);
        }
        s_lastMode = (int)misc_game_mode;
        s_lastState = (int)player_current_state;
        s_lastMsg = (int)misc_display_message;
        s_lastPause = (int)flag_pause;
        s_lastFreeze = (int)player_freeze_player_flag;
        s_lastLock = (int)flag_sprites_locked;
        s_lastEnd = (int)timer_end_level;
        s_lastPower = (int)player_current_power_up;
      }
    }
    return;
  }

  if (!s_ready) rich_step_reset();

  /* Native timer loop (pl_main.c:426-492): PL_T_INVINCIBLE decrements once
   * per player tick, before the hit gate and the step refresh below. */
  if (s_invTimer > 0) s_invTimer--;

  /* 1. sync from SMW every frame (read-only). Hearts come from the SMW coin
   * count (authoritative currency, capped 99); spent hearts are written back
   * after the FSM + subweapon steps below. Also correct on the reset path:
   * rich_step_reset()->rich_step_level_load() already seeded from coins (and
   * applied any RICHTER_FORCE_PLW subweapon override). */
  s_fsm.hearts = rich_clamp99(player_current_coin_count);
  rich_step_box_sync_tick();
  rich_eject_tick();

  /* 1b. Water overlay bookkeeping (before the FSM sync: entry normalizes
   * the FSM into the grounded sandbox; exit re-seeds it from vanilla swim
   * exit motion so the owned handoff keeps the leap instead of freezing it). */
  water = rich_step_water_ok();
  if (water) {
    if (!s_wasWater) rich_step_water_enter();
  } else if (s_wasWater) {
    rich_step_water_exit();
  }
  s_water = (uint8_t)(water != 0);
  s_wasWater = s_water;

  s_fsm.x = rich_smw_x_q16();
  s_fsm.y = rich_smw_y_q16();
  /* Re-acquire SMW velocity when ownership resumes after a shadow/unowned
   * gap.  The shadow FSM never rewrites SMW x/facing while unowned, so
   * carrying its stale vx across the handoff resurrected old leftward motion
   * on the first owned tick (phantom drift after specials).  In water the
   * sandbox keeps vx pinned to 0 (vanilla swims).
   *
   * vy + air/ground state must be re-seeded from vanilla on the first owned
   * tick too: while unowned (climbing a fence/rope/vine, Yoshi, springboard
   * body flags, ...) the shadow FSM accumulates gravity to FIX_MAX_FALL_VY
   * against the slack plane.  Vanilla sets the dismount velocity after our
   * tick (HandlePlayerPhysics_Climbing: B jump-off yspeed -80 / in_air 11,
   * side/bottom release 0), and the first owned publish would overwrite it
   * with the stale max-fall vy.  Mirror rich_step_water_exit()'s seeding.
   * Gated on rich_step_own_allowed() so pure shadow ticks (ownership off)
   * keep their exact pre-fix behaviour and timers/latches are never reset
   * mid-shadow. */
  if (!s_prevOwned && !water) {
    int8_t xv = (int8_t)player_xspeed;
    s_fsm.vx = (int32_t)xv << 12;
    if (rich_step_own_allowed()) {
      int8_t yv = (int8_t)player_yspeed;
      int airborne = (player_in_air_flag != 0 || yv != 0) ? 1 : 0;
      s_fsm.vy = (int32_t)yv << 12;
      s_fsm.unk44 = 0;
      s_fsm.unk4e = 0;
      s_fsm.jump_age = 0;
      s_fsm.fall_jump_timer = 0;
      s_fsm.blade_stage = 0;
      s_fsm.blade_timer = 0;
      s_fsm.high_stage = 0;
      s_fsm.high_timer = 0;
      s_fsm.double_tap_dir = 0;
      s_fsm.double_tap_timer = 0;
      s_fsm.run_timer = 0;
      s_fsm.special_hit_done = 0;
      if (s_fsm.unk46 == 0) {
        s_fsm.step_s = 0;
        s_fsm.grounded = (uint8_t)(airborne ? 0 : 1);
        s_fsm.was_grounded = s_fsm.grounded;
        if (airborne) {
          if (yv < 0) {
            s_fsm.state = RICH_FSM_JUMP;
            rich_anim_start(&s_fsm.anim,
                            xv != 0 ? RICH_CLIP_JUMP_MOVE : RICH_CLIP_JUMP_STAND);
          } else {
            s_fsm.state = RICH_FSM_FALL;
            s_fsm.fall_jump_timer = RICH_FSM_FALL_JUMP_WINDOW;
            rich_anim_start(&s_fsm.anim, RICH_CLIP_FALL);
          }
        } else {
          s_fsm.vy = 0;
          s_fsm.state = RICH_FSM_STAND;
          rich_anim_start(&s_fsm.anim, RICH_CLIP_STAND);
        }
      } else {
        s_fsm.grounded = (uint8_t)(airborne ? 0 : 1);
        s_fsm.was_grounded = s_fsm.grounded;
        if (!airborne) s_fsm.vy = 0;
      }
    }
  }

  /* Platform support: validate the tracked SolidSpriteBlock support
   * against the synced position (terminal loss latches lost_dy), then
   * consume any latched platform-speed seed before plane/FSM step. */
  (void)rich_plat_support_active();
  rich_plat_consume_seed();

  /* 2. ground plane.  blocked bit 2 is last frame's floor verdict, still
   * live here because HandlePlayerLevelCollision has not reset it yet.
   * In water the FSM is a grounded combat sandbox pinned to the player's
   * feet; vanilla swimming owns the real motion and collision. */
  if (water) {
    s_plane_src = 0;
    plane = s_fsm.y + RICH_STEP_FEET_DY * RICH_STEP_Q16_ONE;
  } else if ((player_blocked_flags & 4) != 0) {
    s_plane_src = 1;
    plane = ((int32_t)(int16_t)player_ypos + 32) << 16;
  } else if (rich_plat_support_active()) {
    /* Tracked SolidSpriteBlock support (vanilla or forced snap last
     * Process; validation above already ran, this re-check is
     * idempotent). Plane at feet regardless of misc/blocked — a
     * contact-failed frame (dy=4) leaves misc==0 but support valid.
     * No s_fsm.grounded test: the landing tick after a snap has
     * prev-out grounded==0 and must still plane at the feet. */
    s_plane_src = 2;
    plane = s_fsm.y + RICH_STEP_FEET_DY * RICH_STEP_Q16_ONE;
  } else if (s_prevOwned && misc_player_on_solid_sprite != 0 &&
           misc_player_on_solid_sprite != 2) {
    /* Legacy Branch A (retained): custom-snap platforms that never
     * touch SolidSpriteBlock — brown chained (misc=3), skull raft,
     * carrot lifts, turn-block bridge, winged cage, Lakitu cloud.
     * Do not remove until Phase 2 adds NoteSnap to those snap sites. */
    s_plane_src = 3;
    plane = s_fsm.y + RICH_STEP_FEET_DY * RICH_STEP_Q16_ONE;
  } else if (s_prevOwned && s_fsm.grounded && misc_player_on_solid_sprite == 0 &&
           rich_step_own_allowed()) {
    /* Descending ground retention (slopes downhill, ledges within vanilla's
     * step-down allowance): when last frame's blocked&4 cleared because the
     * flat-Y publish left the feet above the dropped surface, probe below
     * the feet.  Found -> snap the FSM onto that surface and keep the plane
     * there; not found (real ledge/pit) -> old slack plane -> FALL. */
    int surf;
    if (RichGroundBelowFeet((int)(int16_t)player_xpos,
                            (int)(int16_t)player_ypos, &surf)) {
      s_plane_src = 4;
      s_branch_surf = surf;
      s_fsm.y = ((int32_t)(surf - RICH_STEP_FEET_DY)) << 16;
      plane = (int32_t)surf << 16;
    } else {
      s_plane_src = 5;
      plane = s_fsm.y + RICH_STEP_FEET_DY * RICH_STEP_Q16_ONE
                     + RICH_STEP_PLANE_SLACK;
    }
  } else {
    s_plane_src = 6;
    plane = s_fsm.y + RICH_STEP_FEET_DY * RICH_STEP_Q16_ONE
                   + RICH_STEP_PLANE_SLACK;
  }
  rich_fsm_set_flat_ground(&s_fsm, plane);

  /* 3. ceiling flag feeds the FSM's headroom boolean (M3-A simplification:
   * no tile probe yet).  Water clears it so a low ceiling never blocks a
   * subweapon throw. */
  s_fsm.unk72 = water ? 0u : (uint8_t)((player_blocked_flags & 8) != 0);

  /* 4. last frame's wall/ceiling verdict damps the FSM velocity. */
  if (!water) {
    if ((player_blocked_flags & 3) != 0) s_fsm.vx = 0;
    if ((player_blocked_flags & 8) != 0 && s_fsm.vy < 0) s_fsm.vy = 0;
  }

  /* 5. map the real latch exactly like richter_glue.c:256-272. */
  ri = rich_input_get();
  memset(&fin, 0, sizeof(fin));
  if (ri) {
    fin.left = rich_clamp1(ri->left);
    fin.right = rich_clamp1(ri->right);
    fin.down = rich_clamp1(ri->down);
    fin.up = rich_clamp1(ri->up);
    fin.jump_held = rich_clamp1(ri->jumpHeld);
    fin.attack_held = rich_clamp1(ri->attackHeld);
    fin.left_tapped = rich_clamp1(ri->leftPressed);
    fin.right_tapped = rich_clamp1(ri->rightPressed);
    fin.down_tapped = rich_clamp1(ri->downPressed);
    fin.up_tapped = rich_clamp1(ri->upPressed);
    fin.jump_tapped = rich_clamp1(ri->jumpPressed);
    fin.attack_tapped = rich_clamp1(ri->attackPressed);
    fin.crash_tapped = rich_clamp1(ri->crashPressed);
  }
  /* Prototype shortcuts stay off: production uses the native combos. */
  fin.high_jump_tapped = 0;
  fin.blade_dash_tapped = 0;

  /* Headless verification hooks (env-gated). */
  rich_dbg_init();
  if (s_dbg_throw && (s_frame % 120u) == 60u) {
    fin.up = 1;
    fin.attack_tapped = 1;
  }
  if (s_dbg_crash && (s_frame % 200u) == 140u)
    fin.crash_tapped = 1;
  /* W4 headless held-input windows: force Up + held Attack for
   * [start, end) with a fresh Attack edge on the first frame. */
  {
    int hi;
    for (hi = 0; hi < s_dbg_hold_n; hi++) {
      if (s_frame >= s_dbg_hold[hi].start && s_frame < s_dbg_hold[hi].end) {
        fin.up = 1;
        fin.attack_held = 1;
        if (s_frame == s_dbg_hold[hi].start) fin.attack_tapped = 1;
      }
    }
    for (hi = 0; hi < s_dbg_crash_at_n; hi++) {
      if (s_frame == s_dbg_crash_at[hi]) fin.crash_tapped = 1;
    }
  }

  /* 5b. Water input shaping: keep the real directions for whip/brandish aim
   * (fin_aim), but the FSM only receives attack, Up and Down.  Jump, Left,
   * Right, slide and (in true water) crash inputs are stripped so the
   * grounded sandbox can never start a special move (specials need the
   * Left/Right + Jump combos) or a water item crash.  Facing follows the
   * held direction exactly like HandlePlayerPhysics_Swimming (right, or
   * left+right -> right; left-only -> left; no direction keeps the vanilla
   * facing) while no action lock is active.
   * Crouch (v1.1.4): Down reaches the FSM only while vanilla says Richter
   * is standing on a surface (player_in_air_flag == 0, the same grounded
   * test HandlePlayerPhysics_Swimming uses for its own ducking flag).  In
   * true water that means crouch stance, crouch-whip and crouch subweapon
   * work on the floor/platforms, while swimming freely in open water keeps
   * Down stripped (no mid-water crouch pose; vanilla swim physics still
   * owns motion and collision).  The existing rich_step_water_lock()
   * CROUCH arm draws the FSM crouch pose.  In the 0x80 (Iggy/Larry)
   * overlay the same gate keeps an airborne crouch pose from being drawn
   * mid-jump on the tilting platform.  Jump and Left/Right stay stripped
   * everywhere, so slide, blade dash and high jump remain unreachable
   * (their combos require Jump or a forward direction).
   * Phase-1 boss exception: in the 0x80 (mode-11 Iggy/Larry) overlay ONLY,
   * crash_tapped is preserved so item crashes can start on the tilting
   * platform (position resyncs from vanilla each tick and publish stays
   * off, so crash velocity writes cannot leak into tilt physics).  True
   * water/swim keeps stripping crash. */
  fin_aim = fin;
  if (water) {
    if (s_fsm.unk46 == 0) {
      if (fin.right) s_fsm.facing = 1;
      else if (fin.left) s_fsm.facing = -1;
      else s_fsm.facing = (player_facing_direction & 1) ? 1 : -1;
    }
    fin.left = 0;
    fin.right = 0;
    fin.left_tapped = 0;
    fin.right_tapped = 0;
    /* Crouch only on a surface: strip Down while vanilla says airborne /
     * swimming (player_in_air_flag != 0).  Same gate for true water and
     * the 0x80 overlay. */
    if (player_in_air_flag != 0) {
      fin.down = 0;
      fin.down_tapped = 0;
    }
    fin.jump_held = 0;
    fin.jump_tapped = 0;
    if (misc_nmito_use_flag != 0x80) fin.crash_tapped = 0;
    fin.high_jump_tapped = 0;
    fin.blade_dash_tapped = 0;
    s_fsm.unk72 = 0;
  }

  /* 6. one deterministic FSM step. */
  s_xBeforeStep = s_fsm.x;
  rich_fsm_step(&s_fsm, &fin, &s_out);

  s_clip = s_out.clip;
  s_state = s_out.state;
  s_pose = s_out.pose;

  /* Whip/brandish bridge: after rich_fsm_step, before publish/hitbox/
   * trace.  Spawns iff s_out.spawn_whip && !live (T04), steps once per
   * gated tick while live (T06 step2 / T09 step1, T10 arm after rope).
   * Water mode feeds the real direction keys for brandish aim; the FSM
   * itself only saw the sanitized fin.  The anchor publish (-8) below is
   * untouched. */
  rich_whip_bridge_tick(&s_out, &s_fsm, water ? &fin_aim : &fin);

  /* Projectile/effect layer: consume this tick's spawn events, run the
   * fixed pools, and release crash locks when an effect finishes. */
  RichSub_Tick(&s_fsm, &s_out);

  /* Coins are hearts: write the post-step balance back to the authoritative
   * SMW coin count. Placed after BOTH rich_fsm_step() spends (throws/crashes
   * via rich_spend) and RichSub_Tick() (Agunea's direct hearts -= 5 waves;
   * the free wave at hearts < 5 correctly writes back the unchanged value),
   * and before any early return below, so no spend path can be lost.
   * s_out.hearts was snapshotted by rich_fsm_step() before the Agunea drain,
   * so refresh it too to keep the trace row consistent. */
  player_current_coin_count = rich_clamp99(s_fsm.hearts);
  s_out.hearts = player_current_coin_count;

  /* 7. M3-B: ownership publishes the FSM's post-step position/velocity and
   * sets the per-frame latch consumed by the PlayerState00 hooks.  Shadow
   * mode and the water overlay keep vanilla motion authoritative and
   * s_owns = 0. */
  if (!water && rich_step_own_allowed())
    rich_step_publish();
  else
    s_owns = 0;
  s_prevOwned = s_owns;

  /* Native PL_T_INVINCIBLE (crash i-frames): every crash state refreshes
   * 16 frames per tick (pl_main.c:683-690, where PL_S_FLAME_WHIP /
   * PL_S_HYDROSTORM / PL_S_THROW_DAGGERS / PL_S_SUBWPN_CRASH fall through
   * to PL_S_STAND_IN_AIR), and the pinwheel E31 blink rows 0/7 refresh 10
   * while flashing (pl_blueprints.c:2104-2106; RichSub_Tick ->
   * RichBlink_Tick reports it).  RicSetInvincibilityFrames semantics: set
   * only when the current timer is <= the new value.  Only ticks whose
   * crash is live (owned, or the 0x80/water combat overlay) refresh, so an
   * invisible shadow-mode crash cannot hand out real i-frames.  The timer
   * keeps counting down after the crash exits (native tail <= 15 ticks). */
  if (s_owns || s_water) {
    if (s_out.state == RICH_FSM_FLAME_WHIP ||
        s_out.state == RICH_FSM_HYDROSTORM ||
        s_out.state == RICH_FSM_THROW_DAGGERS ||
        s_out.state == RICH_FSM_SUBWEAPON_CRASH ||
        s_out.state == RICH_FSM_STAND_IN_AIR) {
      if (s_invTimer <= 16) s_invTimer = 16;
    }
    if (RichBlink_InvincibleRefresh() && s_invTimer <= 10)
      s_invTimer = 10;
  }

  {
    static uint8_t s_lastOwn2 = 255;
    if (s_lastOwn2 != s_owns) {
      FILE *gf = fopen("gate_log.txt", "a");
      if (gf) {
        fprintf(gf, "own=%u mode=%u st=%u wall=%u solid=%u nmito=%u ride=%u carry=%u climb=%u swim=%u stun=%u infl=%u var8b=%02x hold1=%02x\n",
                (unsigned)s_owns, (unsigned)misc_game_mode, (unsigned)player_current_state,
                (unsigned)player_wall_walk_status, (unsigned)misc_player_on_solid_sprite,
                (unsigned)misc_nmito_use_flag, (unsigned)player_riding_yoshi_flag,
                (unsigned)player_carrying_something_flag2, (unsigned)player_climbing_flag,
                (unsigned)player_swimming_flag, (unsigned)timer_stun_player,
                (unsigned)timer_inflate_from_pballoon,
                (unsigned)player_collision_var8b, (unsigned)io_controller_hold1);
        fflush(gf); fclose(gf);
      }
      s_lastOwn2 = s_owns;
    }
  }

  {
    /* Water overlay diagnostics: 1 = combat overlay, 0 = off.  Logged only
     * on change. */
    static uint8_t s_lastWaterLog = 0xFF;
    uint8_t wl = s_water ? 1u : 0u;
    if (s_lastWaterLog != wl) {
      FILE *gf = fopen("gate_log.txt", "a");
      if (gf) {
        fprintf(gf, "water=%u mode=%u st=%u swim=%u uw=%u inair=%u blocked=%02x x=%d y=%d\n",
                (unsigned)wl, (unsigned)misc_game_mode,
                (unsigned)player_current_state,
                (unsigned)player_swimming_flag,
                (unsigned)flag_underwater_level,
                (unsigned)player_in_air_flag,
                (unsigned)player_blocked_flags,
                (int)(int16_t)player_xpos, (int)(int16_t)player_ypos);
        fflush(gf); fclose(gf);
      }
      s_lastWaterLog = wl;
    }
  }

  rich_hitbox_step();
  rich_boss_hurt_step();
  rich_sfx_step();

  /* 8. evidence row. */
  rich_step_trace(s_frame);

  /* 9. cheap shadow invariants.  A state/ground contradiction for more than
   * two consecutive rows is a real finding: stop and leave the marker. */
  {
    uint8_t blocked4 = (uint8_t)((player_blocked_flags & 4) != 0);
    uint8_t bad_state = 0;
    /* Action locks (whip/brandish/subweapon/crash) deliberately keep their
     * airborne clip and `fall` state through a landing until the lock clears
     * `unk46`; session19 does the same.  Only flag the contradiction for
     * unlocked states, otherwise an ordinary air-whip landing looks like a
     * desync and used to end the process. */
    if (s_out.unk46 == 0) {
      bad_state =
          (uint8_t)((s_out.state == RICH_FSM_FALL && s_out.grounded) ||
                    (!s_out.grounded &&
                     (s_out.state == RICH_FSM_STAND ||
                      s_out.state == RICH_FSM_WALK ||
                      s_out.state == RICH_FSM_RUN ||
                      s_out.state == RICH_FSM_STOP_RUN ||
                      s_out.state == RICH_FSM_CROUCH)));
    }

    if (bad_state) {
      if (++s_inv_bad_state > 2) {
        char buf[160];
        if (!s_inv_reported) {
          s_inv_reported = 1;
          snprintf(buf, sizeof(buf),
                   "state=%s grounded=%u blocked4=%u",
                   rich_fsm_state_name(s_out.state) ? rich_fsm_state_name(s_out.state) : "?",
                   (unsigned)(s_out.grounded != 0), (unsigned)blocked4);
          rich_trace_invariant(s_frame, buf);
        }
        s_aborted = 1;
        if (s_ap_enabled) {
          /* Autopilot runs exit on a real desync so a test cannot pass
           * silently.  Normal gameplay keeps running and keeps tracing. */
          rich_finish(s_frame);
          return;
        }
        s_inv_bad_state = 0;
      }
    } else {
      s_inv_bad_state = 0;
    }

    if (!s_water && ((uint8_t)(s_out.grounded != 0) != blocked4)) {
      if (s_inv_bad_ground == 0)
        rich_trace_note("grounded does not match previous blocked&4", s_frame);
      if (s_inv_bad_ground < 255) s_inv_bad_ground++;
    } else {
      s_inv_bad_ground = 0;
    }

    if ((s_out.grounded != 0) && !s_inv_anchor_noted) {
      int32_t d = s_fsm.y - rich_smw_y_q16() + s_last_publish_advance_q16;
      if (d > RICH_STEP_Q16_ONE || d < -RICH_STEP_Q16_ONE) {
        s_inv_anchor_noted = 1;
        rich_trace_note("grounded fsm_y/smw_y anchor delta > 1 px", s_frame);
      }
    }
  }

  /* 10. after the last table row has been consumed by an active frame,
   * close the trace and ask main.c to leave its normal loop. */
  if (s_ap_pending_done && s_ap_enabled) {
    rich_finish(s_frame);
    return;
  }

  s_frame++;
}

uint8_t rich_step_owns(void) { return s_owns; }
uint8_t rich_step_clip(void) { return s_clip; }
uint8_t rich_step_state(void) { return s_state; }
uint8_t rich_step_pose(void) { return s_pose; }
uint8_t rich_step_invincible(void) { return (uint8_t)(s_invTimer != 0u); }
uint8_t rich_step_water(void) { return s_water; }
uint8_t rich_step_water_lock(void) {
  /* Action locks (whip/brandish/subweapon/crash) and the Phase-1 0x80
   * crouch stance drive the body pose in the water/0x80 overlay. */
  return (uint8_t)(s_water && (s_out.unk46 != 0 ||
                               s_out.state == RICH_FSM_CROUCH));
}
uint8_t rich_step_draw_facing(void) {
  if (s_water && s_out.unk46 != 0)
    return (uint8_t)(s_out.facing < 0 ? 0u : 1u);
  return player_facing_direction;
}

void rich_port_shutdown(void) {
  if (s_trace) {
    fflush(s_trace);
    fclose(s_trace);
    s_trace = NULL;
  }
}

#endif /* RICHTER_PORT */
