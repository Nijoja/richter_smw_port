/* rich_axe_normal.c - normal Axe (PLW 2) game + render, self-contained.
 *
 * Implements session19 updateAxe/spawnFactoryChild(ENT_AXE)/axeTrail in Q16
 * integer arithmetic (research_w10_axe.md SS2, verify_w10_axe.md SS7) and
 * draws the W3 32-angle bakes (axe_frames[32]/axe_tiles[326]/axe_pal[2])
 * through a per-frame streaming VRAM home allocator.  See
 * rich_axe_normal.h for the integration contract.  Whole file is guarded
 * by RICHTER_PORT like the Agunea modules.
 *
 * Tick order inside RichAxeN_Tick (session19 stepPlayer order):
 *   1. snapshot (tick/view), clear attempt marker
 *   2. projectile phase (reverse slot order): invuln--, handler
 *      (spin/swish/gravity/move, head corners, trail capture, screen-Y
 *      death, bounce conversion), container stub (0), dummy/SPM hit test,
 *      despawn bookkeeping
 *   3. factory phase: append this tick's pending (delay 8) and process ALL
 *      pendings including the new one (follow player, stun-cancel,
 *      decrement; spawn at delay 0 at end of T+7, newborns do not update)
 */
#ifdef RICHTER_PORT
#include "rich_axe_normal.h"

#include <string.h>

#include "rich_subweapon_art.h"
#include "rich_oam_alloc.h"
#include "rich_palette.h"
#include "rich_subweapon.h"     /* RICH_SUB_HOME_FIRST, RichSub_DamageRect */
#include "rich_vram_pager.h"
#include "rich_bible_normal.h"
#include "rich_agunea_game.h"   /* rich_ag_rcos / rich_ag_rsin tables */
#include "rich_agunea_draw.h"   /* RichAgDraw_LastEntries (arbitration) */
#include "richter_sfx.h"

/* Defined in richter_step.c / common_rtl.c; local declarations keep this
 * TU free of the SMW mirror headers (rich_subweapon.c pattern). */
void rich_step_camera(int32_t *x, int32_t *y);
void SmwCopyToVram(uint16_t vram_addr, const uint8_t *src, int n);

/* ---- render constants --------------------------------------------------- */

#define AXE_N_PAL_HEAD   4u    /* logical ids shared with Agunea (gated) */
#define AXE_N_PAL_GHOST_YOUNG 5u
#define AXE_N_PAL_GHOST_OLD   6u
#define AXE_N_PAL_PRIO_HEAD   10u
#define AXE_N_PAL_PRIO_YOUNG  11u
#define AXE_N_PAL_PRIO_OLD    12u
#define AXE_N_OBJ_PRIO   3u    /* AG_PRIO pattern: above background; kept at 3:
                                  behind-body by OAM index, not priority bits
                                  (see rich_axe_crash.h RICH_AXEC_PRIO note) */
#define AXE_N_MAX_DRAW   64    /* internal emit counter cap; the high pool (74..127, shared) is the real limit */
#define AXE_N_POOL_CELLS 101   /* Agunea 100 window cells + line cell 0xE0 */

/* Ghost tint bands are a chosen SNES quantisation of the D_80155E70
 * 10-step fade (verify correction 10: values are mid-step choices, not
 * derived means): young rgbIdx 0..4 <- (71,71,87), old 5..9 <- (39,39,111),
 * applied per channel as c*rgb_c/128 clamped to 31, index 0 stays 0. */
#define AXE_N_GHOST_YOUNG_R 71
#define AXE_N_GHOST_YOUNG_G 71
#define AXE_N_GHOST_YOUNG_B 87
#define AXE_N_GHOST_OLD_R   39
#define AXE_N_GHOST_OLD_G   39
#define AXE_N_GHOST_OLD_B   111

/* ---- state --------------------------------------------------------------- */

typedef struct RichAxeNTrail {
  uint8_t  active;
  uint8_t  rgbIdx;    /* session19 t.c: next fade idx (post-incremented) */
  uint8_t  lastIdx;   /* idx published on the last tick (draw band/sort) */
  uint8_t  frameJ;    /* frozen bake frame (selection at capture tick) */
  uint8_t  flip;      /* frozen bake hflip (0/1) */
  int16_t  xy[8];     /* frozen head corners, world px (record parity) */
  int32_t  fx_q16, fy_q16; /* frozen centre (draw anchor) */
} RichAxeNTrail;

typedef struct RichAxeNEnt {
  uint8_t  active, dead, step;
  uint8_t  axeFacingLeft; /* 1 = player threw right (session19 naming) */
  uint8_t  hitboxState, hitEnemy, hitFlags, invuln;
  uint8_t  pose, poseTimer;
  int16_t  halfW, halfH;
  int32_t  x_q16, y_q16, vx_q16, vy_q16;
  int32_t  boxCx_q16, boxCy_q16; /* handler-tail centre (stale on death) */
  uint16_t spin;                 /* unk7C / pr.angle, &0xFFF */
  int16_t  axeVol;               /* unk98 envelope state, 0..127 */
  uint32_t factoryTick;
  int16_t  curXy[8];             /* this tick's head corners */
  RichAxeNTrail trail[RICH_AXE_N_TRAIL_SLOTS];
} RichAxeNEnt;

typedef struct RichAxeNPend {
  uint8_t  active;
  uint8_t  delay;     /* BP19 delay: 8 at creation, decrements same tick */
  int8_t   facing;    /* frozen at throw tick */
  int32_t  x_q16, y_q16; /* origin-3 follow snapshot */
} RichAxeNPend;

static RichAxeNEnt  s_ent[RICH_AXE_N_MAX_ENT];
static RichAxeNPend s_pend[RICH_AXE_N_MAX_PEND];
static uint32_t s_lastTick;
static int32_t  s_viewX, s_viewY;
static uint32_t s_rng;
static uint8_t  s_ready;
static uint8_t  s_attemptPending;

/* Per-frame stream map: (frame j, group g) -> borrowed home cell.  Dedupe
 * ignores the bake flip because flip is an OAM bit only and the tile bytes
 * (hence the pager fetch group, keyed by home) are identical. */
static uint8_t  s_streamJ[RICH_AXE_N_STREAM_CELLS];
static uint8_t  s_streamG[RICH_AXE_N_STREAM_CELLS];
static uint16_t s_streamHome[RICH_AXE_N_STREAM_CELLS];
static uint16_t s_streamTiles[RICH_AXE_N_STREAM_CELLS][4];
static int      s_streamCount;
static uint8_t  s_streamValid;

static int      s_entries, s_dropped;
static uint16_t s_palYoung[16], s_palOld[16];
static uint8_t  s_headPalDone, s_youngPalDone, s_oldPalDone;

/* ---- small helpers ------------------------------------------------------- */

static void axe_ensure_init(void)
{
  if (!s_ready) {
    s_ready = 1;
    s_rng = 1u;
  }
}

/* BIOS LCG copy (engine.js:1305-1308 formula); axe-local stream, see the
 * RNG note in rich_axe_normal.h.  Used only for the throw-grunt bucket. */
static uint16_t axe_rng_next(void)
{
  s_rng = (uint32_t)(s_rng * 0x41C64E6Du + 0x3039u);
  return (uint16_t)((s_rng >> 16) & 0x7FFFu);
}

static void axe_grunt(void)
{
  uint16_t b = (uint16_t)(axe_rng_next() % 6u);
  if (b == 0u) RichSfxPlay((uint16_t)RICH_AXE_N_SFX_VO_A);
  else if (b == 1u) RichSfxPlay((uint16_t)RICH_AXE_N_SFX_VO_B);
  else if (b == 2u) RichSfxPlay((uint16_t)RICH_AXE_N_SFX_VO_C);
  /* buckets 3..5 silent (session19 SGrunt) */
}

/* 32-angle bake selection (research SS5.2).  Bounce odd angles truncate
 * via >>7 to the lower even bake (<=5.625 deg error). */
static void axe_bake(const RichAxeNEnt *e, uint8_t *j, uint8_t *flip)
{
  if (e->axeFacingLeft) {
    *j = (uint8_t)((e->spin >> 7) & 31u);
    *flip = 0u;
  } else {
    *j = (uint8_t)((((uint32_t)(0u - (uint32_t)e->spin) & 0xFFFu) >> 7));
    *flip = 1u;
  }
}

/* axeQuads (engine.js:4106-4131): radius-21 corners from spin + facing
 * base angles, using the frozen table trig (rcosF/rsinF) exactly. */
static void axe_compute_corners(RichAxeNEnt *e)
{
  uint16_t a[4];
  int32_t x = e->x_q16 >> 16;
  int32_t y = e->y_q16 >> 16;
  int i;
  if (e->axeFacingLeft) {
    a[0] = 0x560u; a[1] = 0x2A0u; a[2] = 0xAA0u; a[3] = 0xD60u;
  } else {
    a[0] = 0x2A0u; a[1] = 0x560u; a[2] = 0xD60u; a[3] = 0xAA0u;
  }
  for (i = 0; i < 4; i++) {
    uint32_t ang = (uint32_t)(a[i] + e->spin) & 0xFFFu;
    e->curXy[i * 2]     = (int16_t)(x + (int32_t)(((rich_ag_rcos((int32_t)ang) << 4) * 21) >> 16));
    e->curXy[i * 2 + 1] = (int16_t)(y - (int32_t)(((rich_ag_rsin((int32_t)ang) << 4) * 21) >> 16));
  }
}

/* axeTrail (engine.js:4440-4472): capture every 3rd tick.  Caller must
 * compute head corners FIRST this tick (P1b: capture this tick's pose).
 * Post-increment publish: idx = rgbIdx++ this tick; idx<10 visible, else
 * deactivate - a ghost lives exactly 10 ticks including its capture tick. */
static void axe_trail(RichAxeNEnt *e)
{
  int i;
  if (e->poseTimer == 0u) {
    RichAxeNTrail *t = &e->trail[e->pose & 3u];
    uint8_t j, flip;
    memcpy(t->xy, e->curXy, sizeof(t->xy));
    t->fx_q16 = e->x_q16;
    t->fy_q16 = e->y_q16;
    axe_bake(e, &j, &flip);
    t->frameJ = j;
    t->flip = flip;
    t->rgbIdx = 0u;
    t->lastIdx = 0u;
    t->active = 1u;
    e->pose = (uint8_t)((e->pose + 1u) & 3u);
    e->poseTimer = 2u;
  } else {
    e->poseTimer = (uint8_t)(e->poseTimer - 1u);
  }
  for (i = 0; i < RICH_AXE_N_TRAIL_SLOTS; i++) {
    RichAxeNTrail *t = &e->trail[i];
    uint8_t idx;
    if (!t->active) continue;
    idx = t->rgbIdx;
    t->rgbIdx = (uint8_t)(t->rgbIdx + 1u);
    t->lastIdx = idx;
    if (idx >= RICH_AXE_N_TRAIL_LIFE) t->active = 0u;
  }
}

static int axe_screen_y_dead(const RichAxeNEnt *e)
{
  /* Screen-Y > 0x100 in Q16 (session19 world float - view, exact). */
  return (e->y_q16 - (s_viewY << 16)) > (256 << 16);
}

/* ---- projectile hit test -------------------------------------------------- */
/* Order mirrors engine projectileHit: containers first (stubbed 0 - no
 * SMW container pass for projectiles yet, W14), then the invuln gate, then
 * the persistent dummy (FSM fields), then live SMW sprites via the shared
 * corrected AABB bridge.  Reflect is permanently 0 live (verify SS1 #8
 * decision (b): RichFsm exposes no hitEffect/flags), so hitFlags=1 on any
 * enemy hit and the 0x611 clang never plays; axes never die from hitting. */
static void axe_hit_test(RichAxeNEnt *e, RichFsm *fsm)
{
  int32_t bx, by, x0, y0, x1, y1;
  if (e->invuln > 0u) return;
  bx = e->boxCx_q16 >> 16;
  by = e->boxCy_q16 >> 16;
  x0 = bx - (int32_t)e->halfW;
  y0 = by - (int32_t)e->halfH;
  x1 = bx + (int32_t)e->halfW;
  y1 = by + (int32_t)e->halfH;

  if (fsm && fsm->enemy_enabled && !fsm->enemy_dead &&
      fsm->enemy_hitbox_state) {
    int32_t e_cx = fsm->enemy_cx >> 16;
    int32_t e_bottom = fsm->enemy_bottom >> 16;
    int32_t ex0 = e_cx - (int32_t)fsm->enemy_half_w;
    int32_t ey0 = e_bottom - 2 * (int32_t)fsm->enemy_half_h;
    int32_t ex1 = e_cx + (int32_t)fsm->enemy_half_w;
    int32_t ey1 = e_bottom;
    if (x0 < ex1 && x1 > ex0 && y0 < ey1 && y1 > ey0) {
      e->invuln = (uint8_t)RICH_AXE_N_NFI;
      if (fsm->enemy_hp > 0u) fsm->enemy_hp = (uint8_t)(fsm->enemy_hp - 1u);
      fsm->enemy_flash = 12u;
      if (fsm->enemy_hp == 0u) fsm->enemy_dead = 1u;
      e->hitEnemy = 1u;
      e->hitFlags = 1u;
      return;
    }
  }

  if (RichSub_DamageRect((int16_t)bx, (int16_t)by, e->halfW, e->halfH) > 0) {
    e->invuln = (uint8_t)RICH_AXE_N_NFI;
    e->hitEnemy = 1u;
    e->hitFlags = 1u;
  }
}

/* ---- per-entity handler (updateAxe) --------------------------------------- */

static void axe_update_ent(RichAxeNEnt *e)
{
  e->dead = 0u;
  if (e->step == 1u) {
    int32_t spin;
    spin = (int32_t)e->spin + (e->axeFacingLeft ? -0x80 : 0x80);
    e->spin = (uint16_t)(spin & 0xFFF);
    if ((e->spin & 0x3FFu) == 0u) {
      /* SVP(0x60C, axeVol) then vol = max(0, vol-8).  No volume API on
       * RichSfxPlay: fixed volume, envelope state kept exact (SS4.5). */
      RichSfxPlay((uint16_t)RICH_AXE_N_SFX_SWISH);
      e->axeVol = (e->axeVol > 8) ? (int16_t)(e->axeVol - 8) : 0;
    }
    e->vy_q16 += RICH_AXE_N_GRAV1_Q16;
    if (e->vy_q16 > RICH_AXE_N_VYMAX_Q16) e->vy_q16 = RICH_AXE_N_VYMAX_Q16;
    e->x_q16 += e->vx_q16;
    e->y_q16 += e->vy_q16;
    axe_compute_corners(e);
    axe_trail(e);
    if (axe_screen_y_dead(e)) {
      e->dead = 1u;
      return; /* early return: box-centre update below is skipped */
    }
    if (e->hitFlags == 2u) { /* sticky from last tick's hit test */
      e->hitboxState = 0u;
      e->halfW = 0;
      e->halfH = 0;
      e->vx_q16 = -e->vx_q16 / 2;
      e->vy_q16 = RICH_AXE_N_BOUNCE_VY_Q16;
      e->step = 2u;
    }
  } else if (e->step == 2u) {
    int32_t spin;
    spin = (int32_t)e->spin + (e->axeFacingLeft ? 0xC0 : -0xC0);
    e->spin = (uint16_t)(spin & 0xFFF);
    /* No swish in step 2 (verify: RES02 step-2 swish claim is wrong). */
    e->vy_q16 += RICH_AXE_N_GRAV2_Q16;
    if (e->vy_q16 > RICH_AXE_N_VYMAX_Q16) e->vy_q16 = RICH_AXE_N_VYMAX_Q16;
    e->x_q16 += e->vx_q16;
    e->y_q16 += e->vy_q16;
    axe_compute_corners(e);
    axe_trail(e);
    if (axe_screen_y_dead(e)) e->dead = 1u;
  }
  e->boxCx_q16 = e->x_q16;
  e->boxCy_q16 = e->y_q16;
}

/* ---- factory spawn --------------------------------------------------------- */

static RichAxeNEnt *axe_ent_alloc(void)
{
  int i;
  for (i = 0; i < RICH_AXE_N_MAX_ENT; i++)
    if (!s_ent[i].active) return &s_ent[i];
  return 0;
}

static RichAxeNPend *axe_pend_alloc(void)
{
  int i;
  for (i = 0; i < RICH_AXE_N_MAX_PEND; i++)
    if (!s_pend[i].active) return &s_pend[i];
  return 0;
}

/* spawnFactoryChild ENT_AXE (engine.js:4201-4208).  Pool-full is the
 * port analog of native prim/slot scarcity: cancel + balance the FSM
 * chain increment made at throw tick T (no spawn swish). */
static void axe_spawn_child(RichFsm *fsm, const RichAxeNPend *p, uint32_t tick)
{
  RichAxeNEnt *e = axe_ent_alloc();
  if (!e) {
    rich_fsm_projectile_end(fsm, (uint8_t)RICH_AXE_N_PLW);
    return;
  }
  memset(e, 0, sizeof(*e));
  e->active = 1u;
  e->step = 1u;
  e->hitboxState = 2u;
  e->halfW = (int16_t)RICH_AXE_N_HALF;
  e->halfH = (int16_t)RICH_AXE_N_HALF;
  e->axeFacingLeft = (p->facing >= 0) ? 1u : 0u;
  e->spin = e->axeFacingLeft ? 0x400u : 0xC00u;
  e->vx_q16 = (int32_t)p->facing * RICH_AXE_N_VX0_Q16;
  e->vy_q16 = RICH_AXE_N_VY0_Q16;
  e->x_q16 = p->x_q16;
  e->y_q16 = p->y_q16 - ((int32_t)RICH_AXE_N_HALF << 16);
  e->axeVol = 0x7F;
  e->factoryTick = tick;
  e->boxCx_q16 = e->x_q16;
  e->boxCy_q16 = e->y_q16;
  axe_compute_corners(e); /* spawn quads; no trail capture until update 1 */
  RichSfxPlay((uint16_t)RICH_AXE_N_SFX_SWISH);
}

/* ---- public tick ------------------------------------------------------------ */

void RichAxeN_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick)
{
  int i;
  if (!fsm || !out) return;
  axe_ensure_init();
  s_lastTick = tick;
  rich_step_camera(&s_viewX, &s_viewY);
  s_attemptPending = 0u; /* marker only; grunt draw below is the sole draw */

  /* 2. Projectile phase: reverse slot order (session19 reverse array). */
  for (i = RICH_AXE_N_MAX_ENT - 1; i >= 0; i--) {
    RichAxeNEnt *e = &s_ent[i];
    if (!e->active) continue;
    if (e->invuln > 0u) e->invuln = (uint8_t)(e->invuln - 1u);
    axe_update_ent(e);
    if (e->dead) {
      rich_fsm_projectile_end(fsm, (uint8_t)RICH_AXE_N_PLW);
      e->active = 0u;
      continue;
    }
    if (e->hitboxState != 0u && e->halfW > 0 && e->halfH > 0)
      axe_hit_test(e, fsm);
  }

  /* 3a. Factory append on the successful-throw tick (grunt is post-guard
   * success-only for the axe: session19 SGrunt at trySubweapon). */
  if (out->spawn_subweapon == (uint8_t)RICH_AXE_N_PLW) {
    RichAxeNPend *p;
    axe_grunt();
    p = axe_pend_alloc();
    if (!p) {
      rich_fsm_projectile_end(fsm, (uint8_t)RICH_AXE_N_PLW);
    } else {
      memset(p, 0, sizeof(*p));
      p->active = 1u;
      p->delay = (uint8_t)RICH_AXE_N_DELAY;
      p->facing = out->facing;
      p->x_q16 = out->x_q16;
      p->y_q16 = out->y_q16;
    }
  }

  /* 3b. Factory phase (INCLUDING a pending appended this tick): origin-3
   * follow + stun cancel, then decrement; spawn when delay reaches 0. */
  for (i = 0; i < RICH_AXE_N_MAX_PEND; i++) {
    RichAxeNPend *p = &s_pend[i];
    if (!p->active) continue;
    if (fsm->state == (uint8_t)RICH_FSM_STUN) {
      p->active = 0u;
      rich_fsm_projectile_end(fsm, (uint8_t)RICH_AXE_N_PLW);
      continue;
    }
    p->x_q16 = out->x_q16;
    p->y_q16 = out->y_q16;
    if (p->delay > 0u) p->delay = (uint8_t)(p->delay - 1u);
    if (p->delay == 0u) {
      RichAxeNPend spawn = *p;
      p->active = 0u;
      axe_spawn_child(fsm, &spawn, tick);
    }
  }
}

/* ---- VRAM streaming pool -----------------------------------------------------
 * Borrowed homes, reconstructed set-identical to Agunea's layout universe
 * minus the HUD span (rich_agunea_draw.c ag_next_home enumeration; verify
 * correction 9's RichAgDraw_CellHomes export does not exist yet - when
 * integration adds it, this enumeration must be swapped for that accessor
 * and kept in sync).  Order: bank-0 cells (rows 6..14 even cols, skipping
 * the row14/col0 line cell 0xE0) = indices 0..38, bank-1 cells (rows
 * 0..14 even cols) 0..60 = indices 39..99 (HUD cells 61..63 at homes
 * 0x1EA/0x1EC/0x1EE are never issued), index 100 = line cell 0xE0.  The
 * stream cap (40) binds long before the line cell is reached.  Every home
 * is >= RICH_SUB_HOME_FIRST slot (0x52) with +17 members in-page. */
static uint16_t axe_pool_home(int idx)
{
  int cell;
  if (idx >= 27 && idx <= 30 && RICH_SPARK_DISC_ACTIVE())
    return 0xFFFFu; /* eject sparkle disc reserve (bank-0 cells 27-30) */
  if (idx >= 31 && RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE())
    return 0xFFFFu; /* Bible strip reserve; idx>=39 are bank-1 (hidden anyway) */
  if (idx >= 39 && idx < 100) {
    cell = idx - 39;
    return (uint16_t)(0x100u + (uint16_t)(((cell / 8) * 2) * 16 + (cell % 8) * 2));
  }
  if (idx == 100) return 0xE0u;
  if (idx < 0 || idx >= 39) return 0xFFFFu;
  cell = idx;
  if (cell >= 32) cell++; /* skip bank-0 cell 32 (home 0xE0 line cell) */
  return (uint16_t)(((6 + (cell / 8) * 2) * 16) + (cell % 8) * 2);
}

static int axe_stream_find(int j, int g)
{
  int i;
  for (i = 0; i < s_streamCount; i++)
    if (s_streamJ[i] == (uint8_t)j && s_streamG[i] == (uint8_t)g) return i;
  return -1;
}

static int axe_stream_alloc(int j, int g, const RichSubGroup *grp)
{
  int i = axe_stream_find(j, g);
  uint16_t home;
  if (i >= 0) return i;
  if (s_streamCount >= RICH_AXE_N_STREAM_CELLS) return -1;
  home = axe_pool_home(s_streamCount);
  if (home == 0xFFFFu) return -1;
  if (home < (uint16_t)((RICH_SUB_HOME_FIRST - 0x6000u) / 0x10u) ||
      home > (uint16_t)((RICH_SUB_HOME_LIMIT - 0x6000u) / 0x10u) - 17u)
    return -1;
  i = s_streamCount++;
  s_streamJ[i] = (uint8_t)j;
  s_streamG[i] = (uint8_t)g;
  s_streamHome[i] = home;
  s_streamTiles[i][0] = grp->tile[0];
  s_streamTiles[i][1] = grp->tile[1];
  s_streamTiles[i][2] = grp->tile[2];
  s_streamTiles[i][3] = grp->tile[3];
  return i;
}

/* ---- draw helpers ------------------------------------------------------------ */

/* Resolve one bake group to a screen position (pre-cull).  Returns 1 for a
 * drawable (valid, non-blank) group.  Bake flip mirrors the group column
 * (gx -> -gx-w) and sets the OAM hflip bit, Agunea ag_draw_group pattern. */
static int axe_group_pos(int j, int bakeFlip, int g, int csx, int csy,
                         int *sx, int *sy, uint8_t *flips,
                         const RichSubGroup **outGrp)
{
  const RichSubFrame *fr;
  const RichSubGroup *grp;
  uint8_t both, fl;
  int gx, gy, mh;
  if (j < 0 || j >= 32) return 0;
  fr = &axe_frames[j];
  if (!fr->groups || g < 0 || g >= (int)fr->groupCount || g >= 4) return 0;
  grp = &fr->groups[g];
  if (grp->flags & RICH_SUB_F_BLANK) return 0;
  if (grp->w != 16u || grp->h != 16u) return 0;
  if (grp->tile[0] == RICH_SUB_BLANK_TILE && grp->tile[1] == RICH_SUB_BLANK_TILE &&
      grp->tile[2] == RICH_SUB_BLANK_TILE && grp->tile[3] == RICH_SUB_BLANK_TILE)
    return 0;
  gx = grp->x;
  gy = grp->y;
  fl = 0u;
  both = (uint8_t)(fr->flags | grp->flags);
  mh = bakeFlip ^ ((both & RICH_SUB_F_HFLIP) ? 1 : 0);
  if (mh) {
    gx = -(int)grp->x - (int)grp->w;
    fl = (uint8_t)(fl | RICH_OAM_FLIP_H);
  }
  if (both & RICH_SUB_F_VFLIP) {
    gy = -(int)grp->y - (int)grp->h;
    fl = (uint8_t)(fl | RICH_OAM_FLIP_V);
  }
  *sx = csx + gx;
  *sy = csy + gy;
  *flips = fl;
  *outGrp = grp;
  return 1;
}

/* Agunea-rule cull (verify correction 4): sy<0 groups vanish whole and are
 * NOT counted dropped; RichOam_WriteEx would hide them anyway. */
static int axe_culled(int sx, int sy)
{
  return sx < -16 || sx > 255 || sy < 0 || sy >= 224;
}

static int axe_visible_now(const RichAxeNEnt *e)
{
  /* Draw gate: skip on factoryTick and factoryTick+1 (first visible T+9). */
  return s_lastTick != e->factoryTick && s_lastTick != e->factoryTick + 1u;
}

static int axe_emit(int sx, int sy, uint16_t home, uint8_t pal, uint8_t flips)
{
  uint8_t slot;
  if (axe_culled(sx, sy)) return 0; /* silent; callers pre-cull */
  if (s_entries >= AXE_N_MAX_DRAW) {
    s_dropped++;
    return 0;
  }
  if (RichOam_AllocHighAsc(&slot, 1) < 1) {
    s_dropped++;
    return 0;
  }
  RichOam_WriteEx(slot, sx, sy, home, pal, (uint8_t)AXE_N_OBJ_PRIO, flips, 1u);
  s_entries++;
  return 1;
}

static void axe_build_ghost_pal(uint16_t dst[16], int rs, int gs, int bs)
{
  const uint16_t *src = axe_pal[(s_lastTick >> 1) & 1u];
  int k;
  dst[0] = 0u;
  for (k = 1; k < 16; k++) {
    uint16_t w = src[k];
    int r = (int)(w & 31u);
    int g = (int)((w >> 5) & 31u);
    int b = (int)((w >> 10) & 31u);
    r = (r * rs) / 128; if (r > 31) r = 31;
    g = (g * gs) / 128; if (g > 31) g = 31;
    b = (b * bs) / 128; if (b > 31) b = 31;
    dst[k] = (uint16_t)((b << 10) | (g << 5) | r);
  }
}

static void axe_register_head_pal(void)
{
  if (!s_headPalDone) {
    RichPal_Register((uint8_t)AXE_N_PAL_HEAD,
                     axe_pal[(s_lastTick >> 1) & 1u],
                     (uint8_t)AXE_N_PAL_PRIO_HEAD);
    s_headPalDone = 1u;
  }
}

static void axe_register_ghost_pal(int oldBand)
{
  if (!oldBand && !s_youngPalDone) {
    axe_build_ghost_pal(s_palYoung, AXE_N_GHOST_YOUNG_R,
                        AXE_N_GHOST_YOUNG_G, AXE_N_GHOST_YOUNG_B);
    RichPal_Register((uint8_t)AXE_N_PAL_GHOST_YOUNG, s_palYoung,
                     (uint8_t)AXE_N_PAL_PRIO_YOUNG);
    s_youngPalDone = 1u;
  } else if (oldBand && !s_oldPalDone) {
    axe_build_ghost_pal(s_palOld, AXE_N_GHOST_OLD_R,
                        AXE_N_GHOST_OLD_G, AXE_N_GHOST_OLD_B);
    RichPal_Register((uint8_t)AXE_N_PAL_GHOST_OLD, s_palOld,
                     (uint8_t)AXE_N_PAL_PRIO_OLD);
    s_oldPalDone = 1u;
  }
}

/* Heads first, head-atomic over stream cells: if the cap cannot cover a
 * full (visible part of a) head, drop that whole head, counted. */
static void axe_draw_head(RichAxeNEnt *e)
{
  int gx[4], gy[4], gg[4];
  uint8_t gf[4];
  int nvis = 0, needed = 0, k, g;
  uint8_t j, flip;
  int csx, csy;
  axe_bake(e, &j, &flip);
  csx = (int)(e->x_q16 >> 16) - (int)s_viewX;
  csy = (int)(e->y_q16 >> 16) - (int)s_viewY;
  for (g = 0; g < 4; g++) {
    int sx, sy;
    uint8_t fl;
    const RichSubGroup *grp;
    if (!axe_group_pos((int)j, (int)flip, g, csx, csy, &sx, &sy, &fl, &grp))
      continue;
    if (axe_culled(sx, sy)) continue;
    gx[nvis] = sx; gy[nvis] = sy; gg[nvis] = g; gf[nvis] = fl;
    nvis++;
  }
  if (nvis == 0) return;
  for (k = 0; k < nvis; k++)
    if (axe_stream_find((int)j, gg[k]) < 0) needed++;
  if (s_streamCount + needed > RICH_AXE_N_STREAM_CELLS) {
    s_dropped += nvis;
    return;
  }
  for (k = 0; k < nvis; k++) {
    const RichSubGroup *grp = &axe_frames[j].groups[gg[k]];
    int idx = axe_stream_alloc((int)j, gg[k], grp);
    if (idx < 0) { /* unreachable after the atomic check */
      s_dropped++;
      continue;
    }
    axe_register_head_pal();
    axe_emit(gx[k], gy[k], s_streamHome[idx],
             (uint8_t)AXE_N_PAL_HEAD, gf[k]);
  }
}

/* One frozen ghost: budget-fill (per group), band by last fade idx. */
static void axe_draw_ghost(const RichAxeNTrail *t)
{
  int csx = (int)(t->fx_q16 >> 16) - (int)s_viewX;
  int csy = (int)(t->fy_q16 >> 16) - (int)s_viewY;
  int oldBand = (t->lastIdx > 4u) ? 1 : 0;
  uint8_t pal = oldBand ? (uint8_t)AXE_N_PAL_GHOST_OLD
                        : (uint8_t)AXE_N_PAL_GHOST_YOUNG;
  int g;
  for (g = 0; g < 4; g++) {
    int sx, sy, idx;
    uint8_t fl;
    const RichSubGroup *grp;
    if (!axe_group_pos((int)t->frameJ, (int)t->flip, g, csx, csy,
                       &sx, &sy, &fl, &grp))
      continue;
    if (axe_culled(sx, sy)) continue;
    idx = axe_stream_find((int)t->frameJ, g);
    if (idx < 0) idx = axe_stream_alloc((int)t->frameJ, g, grp);
    if (idx < 0) {
      s_dropped++; /* stream cap: ghost budget-fill ends here */
      continue;
    }
    axe_register_ghost_pal(oldBand);
    axe_emit(sx, sy, s_streamHome[idx], pal, fl);
  }
}

/* Count (head+ghost) non-culled groups for the Agunea-blocked frame so the
 * drop is visible in diagnostics; emits nothing, registers nothing. */
static void axe_count_blocked(void)
{
  int i, g, s;
  for (i = 0; i < RICH_AXE_N_MAX_ENT; i++) {
    RichAxeNEnt *e = &s_ent[i];
    uint8_t j, flip;
    int csx, csy;
    if (!e->active || e->dead || !axe_visible_now(e)) continue;
    axe_bake(e, &j, &flip);
    csx = (int)(e->x_q16 >> 16) - (int)s_viewX;
    csy = (int)(e->y_q16 >> 16) - (int)s_viewY;
    for (g = 0; g < 4; g++) {
      int sx, sy;
      uint8_t fl;
      const RichSubGroup *grp;
      if (axe_group_pos((int)j, (int)flip, g, csx, csy, &sx, &sy, &fl, &grp) &&
          !axe_culled(sx, sy))
        s_dropped++;
    }
    for (s = 0; s < RICH_AXE_N_TRAIL_SLOTS; s++) {
      RichAxeNTrail *t = &e->trail[s];
      int gsx, gsy;
      if (!t->active) continue;
      gsx = (int)(t->fx_q16 >> 16) - (int)s_viewX;
      gsy = (int)(t->fy_q16 >> 16) - (int)s_viewY;
      for (g = 0; g < 4; g++) {
        int sx, sy;
        uint8_t fl;
        const RichSubGroup *grp;
        if (axe_group_pos((int)t->frameJ, (int)t->flip, g, gsx, gsy,
                          &sx, &sy, &fl, &grp) &&
            !axe_culled(sx, sy))
          s_dropped++;
      }
    }
  }
}

/* ---- public draw / upload / misc ------------------------------------------- */

void RichAxeN_Draw(void)
{
  int i;
  s_entries = 0;
  s_dropped = 0;
  s_streamCount = 0;
  s_streamValid = 0u;
  s_headPalDone = 0u;
  s_youngPalDone = 0u;
  s_oldPalDone = 0u;

  /* Agunea arbitration (verify corrections 1+2): while Agunea emitted any
   * entry this frame there are no free window cells and palette ids 4/5/6
   * belong to Agunea - the axe is invisible and registers nothing.  This
   * reads the Agunea frame that must run immediately before this call. */
  if (RichAgDraw_LastEntries() > 0) {
    axe_count_blocked();
    return;
  }

  /* Heads (slot order), then ghosts youngest-first per axe. */
  for (i = 0; i < RICH_AXE_N_MAX_ENT; i++) {
    RichAxeNEnt *e = &s_ent[i];
    if (!e->active || e->dead || !axe_visible_now(e)) continue;
    axe_draw_head(e);
  }
  for (i = 0; i < RICH_AXE_N_MAX_ENT; i++) {
    RichAxeNEnt *e = &s_ent[i];
    int order[RICH_AXE_N_TRAIL_SLOTS];
    int n = 0, a, b;
    if (!e->active || e->dead || !axe_visible_now(e)) continue;
    for (a = 0; a < RICH_AXE_N_TRAIL_SLOTS; a++)
      if (e->trail[a].active) order[n++] = a;
    for (a = 0; a < n; a++)
      for (b = a + 1; b < n; b++)
        if (e->trail[order[b]].lastIdx < e->trail[order[a]].lastIdx) {
          int tmp = order[a];
          order[a] = order[b];
          order[b] = tmp;
        }
    for (a = 0; a < n; a++)
      axe_draw_ghost(&e->trail[order[a]]);
  }
  s_streamValid = (s_streamCount > 0) ? 1u : 0u;
}

void RichAxeN_Upload(void)
{
  static const uint16_t kOff[4] = { 0u, 1u, 16u, 17u }; /* TL,TR,BL,BR */
  int i, k;
  if (!s_streamValid) return;
  for (i = 0; i < s_streamCount; i++) {
    uint16_t home = s_streamHome[i];
    if (home == 0xFFFFu) continue;
    if (home < (uint16_t)((RICH_SUB_HOME_FIRST - 0x6000u) / 0x10u) ||
        home > (uint16_t)((RICH_SUB_HOME_LIMIT - 0x6000u) / 0x10u) - 17u)
      continue;
    for (k = 0; k < 4; k++) {
      uint16_t ti = s_streamTiles[i][k];
      const uint8_t *src = RICH_SUB_ZERO_TILE;
      uint16_t slot = (uint16_t)(home + kOff[k]);
      if (ti != RICH_SUB_BLANK_TILE && ti < 326u)
        src = axe_tiles[ti];
      SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(slot << 4)), src, 32);
    }
  }
  s_streamValid = 0u; /* consumed; a stale second call is a no-op */
}

int RichAxeN_Count(void)
{
  int i, n = 0;
  for (i = 0; i < RICH_AXE_N_MAX_ENT; i++)
    if (s_ent[i].active) n++;
  return n;
}

void RichAxeN_OnAttempt(void)
{
  /* Pre-guard PLW2 attempt marker only.  No RNG draw here (session19 axe
   * grunt is success-only, unlike Agunea's pre-guard draw) and no SFX:
   * RichAxeN_Tick draws/plays at the spawn_subweapon==2 success point.
   * Safe to call from RichSub_OnSubweaponAttempt or not at all. */
  axe_ensure_init();
  s_attemptPending = 1u;
}

int RichAxeN_LastEntries(void) { return s_entries; }
int RichAxeN_LastDropped(void) { return s_dropped; }

void RichAxeN_Reset(void)
{
  memset(s_ent, 0, sizeof(s_ent));
  memset(s_pend, 0, sizeof(s_pend));
  s_lastTick = 0u;
  s_viewX = 0;
  s_viewY = 0;
  s_rng = 1u;
  s_ready = 1u;
  s_attemptPending = 0u;
  s_streamCount = 0;
  s_streamValid = 0u;
  s_entries = 0;
  s_dropped = 0;
  s_headPalDone = 0u;
  s_youngPalDone = 0u;
  s_oldPalDone = 0u;
}

#endif /* RICHTER_PORT */
