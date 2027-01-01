/* richter_draw.c - P3a: draw Richter from the atlas + anim tables.
 *
 * Replaces Mario's two player hooks behind RICHTER_PORT:
 *   RichPlayerDraw()  <- PlayerDraw()      (OAM, entries 64..73)
 *   RichUploadPlayer()<- UploadPlayerGFX() (OBJ tiles at 0x6000)
 *
 * Geometry (port/CONTRACT.md, out/anim/feet.json):
 *   the pose canvas pixel (32,40) sits on the player position; hurtboxes use
 *   the same origin. Do not add the alpha-bbox anchor or FEET_DY here.
 *
 * OAM: entries 0..63 are used in-level by item box/smoke/coins etc, and sprites
 * start at 74. The window 64..73 is ours. Emit is capped at 10 entries; after
 * the alias 147->146 the worst used pose needs 9.
 *
 * VRAM: the player owns 0x6000..0x61FF (32 slots). The merged 16x16 layout
 * needs up to 36, so this writes 0x6000..0x623F (see out/oam/OAM_EMISSION.md).
 */
#ifdef RICHTER_PORT

#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#include "consts.h"
#include "funcs.h"
#include "variables.h"
#include "common_rtl.h"
#include "smw_rtl.h"

#include "richter_atlas.h"
#include "richter_anim.h"
#include "richter_fsm.h"
#include "richter_step.h"
#include "rich_whip_bridge.h"
#include "rich_oam_emit.h"
#include "rich_whip_emit.h"
#include "rich_whip_sprites.h"
#include "rich_render_policy.h"
#include "rich_vram_pager.h"
#include "rich_palette.h"
#include "rich_oam_alloc.h"
#include "rich_subweapon.h"
#include "rich_blink.h"
#include "rich_cross_crash.h"
#include "rich_flame_fx.h"
#include "rich_subweapon_art.h"
#include "snes/snes.h" /* complete Ppu (g_ppu->vram/oam) for the mode-14 HUD path */

#define RICH_VRAM_BASE   0x6000u
#define RICH_VRAM_SLOTS  36u
#define RICH_OAM_FIRST   64u
#define RICH_OAM_MAX     10u
/* Per-ghost VRAM (true-pose). Slot bases keep the 0x6000 tile window for
 * player+whip (0..43). G0=44, G1=84, G2=124, each 36 slots (to 159).
 * Addresses 0x62C0..0x69F0; sprite-tile writes at 0x67F0 are bypassed
 * under RICHTER_PORT (UploadPlayerGFX early return). */
#define RICH_AI_TRACK_SLOTS 40u
#define RICH_AI_SLOT_BASE(g) ((uint16_t)(44u + (uint16_t)(g) * 40u))
#define RICH_AI_VRAM_BASE(g) ((uint16_t)(RICH_VRAM_BASE + RICH_AI_SLOT_BASE(g) * 0x10u))

void RichPlayerDraw(void);
void RichUploadPlayer(void);
void RichFixPalette(void);
void RichAfterimageEmit(void);
void RichWhipEmit(void);
void RichWhipUpload(void);
extern bool g_new_ppu; /* new-renderer dispatch (main.c); emit keys pal/tags off it */

static RichAnim s_anim;
static uint8_t s_pose;
static uint8_t s_uploaded;
static uint8_t s_ready;
static uint8_t s_palDone;

static uint8_t s_clipStand, s_clipWalk, s_clipRun;
static uint8_t s_clipCrouchHold, s_poseCrouchHold;
static uint8_t s_clipJump, s_clipFall, s_clipWhip;
static uint8_t s_whipTicks;
static int16_t s_wcamX, s_wcamY;

/* ---- Afterimage (native: hud-demo/runtime/engine.js Session14,
 * hud-demo/data/afterimage.json; NOT identical bitmap logic).
 * Port adaptation for SMW OAM (see docs below):
 *   - 6 prim slots -> 6 historic snapshots, published as 3 ghosts (i>>1)
 *   - capture every 3rd call (pose countdown 2), life walk 58f
 *   - fade tables D_801545C4/D4 drive r0 life only (SNES has no
 *     per-sprite PCOL blend; r0/b0 blue chase kept for parity)
 *   - draw order: ghosts at OAM 74+ (behind player at 64..73).
 *     SMW sprite range starts ~74, so ghosts may be partially
 *     overwritten by sprite pass on some frames (documented risk).
 *   - VRAM holds current pose tiles only: ghosts emit s_pose at
 *     historic positions. Correct for dash/slide/high-jump where
 *     pose is stable; otherwise positional trail only.
 *   - parity (i ^ frame)&1 as native. */
#define RICH_AI_SLOTS 6
#define RICH_AI_GHOSTS 3
#define RICH_AI_IDX_MAX 10
#define RICH_AI_RGB 128
static const uint8_t kAiCount[20] = {
  10, 8, 8, 6, 6, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 255, 255, 0, 0
};
static const uint8_t kAiDec[16] = {
  4, 4, 4, 4, 6, 6, 6, 6, 8, 8, 16, 16, 16, 16, 16, 16
};
static const uint8_t kAiFloor[16] = {
  8, 12, 16, 20, 24, 28, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32
};
#define RICH_AI_GHOST_FIRST 74u
#define RICH_AI_GHOST_MAX 10u
typedef struct RichAiPrim {
  uint8_t r0, g0, b0;
  uint16_t x, y; /* world px at capture */
  uint8_t pose;  /* animCurFrame at capture */
  uint8_t facingLeft;
  uint8_t blend; /* 16 faint (50% blend), 0 normal; carried to ghost at publish */
} RichAiPrim;
typedef struct RichAiGhost {
  uint16_t x, y; /* world px */
  uint8_t pose;
  uint8_t facingLeft;
  uint8_t r0, b0, blend; /* blend: 16 faint (50% average), 0 normal */
} RichAiGhost;
/* Frozen-frame ghost retag snapshot: last emitted set of tagged ghost
 * entries (OAM entry + 4 OAM bytes + fade colours).  Reset at every
 * RichAfterimageEmit entry (its only caller runs only on live,
 * non-paused/no-message frames, so frozen frames never destroy it);
 * consumed by RichAfterimage_RetagForFrozenFrame on pause/message/fade
 * frames where emit does not run.  Mirrors RichVramPager_SnapshotTagged. */
typedef struct RichGhostSnap {
  uint8_t entry;
  uint8_t oam[4];
  uint8_t r0, b0, blend;
} RichGhostSnap;
static RichGhostSnap s_ghostSnap[27];
static uint8_t s_ghostSnapCnt;
static RichAiPrim s_aiRing[RICH_AI_SLOTS];
static RichAiGhost s_aiGhost[RICH_AI_GHOSTS];
static uint8_t s_aiDisable, s_aiReset, s_aiIndex, s_aiPoseCd;
static uint8_t s_aiEntity;
static uint16_t s_aiTimer;
static uint8_t s_aiLock; /* PL_T_AFTERIMAGE_DISABLE 4f */
static uint32_t s_aiFrame;
static uint8_t s_aiPrevState;
/* Render origin (FSM O) in screen space.  Kept separate from
 * player_on_screen_pos_x/y because the rest of the game reads those as the
 * vanilla 16x32 collision-box left/top. */
static int16_t s_drawX, s_drawY;

static void rich_ai_enable(void) {
  s_aiDisable = 0; s_aiReset = 0; s_aiIndex = 0; s_aiTimer = 0;
}
static void rich_ai_disable(uint8_t resetAnims, uint8_t setLock) {
  int i;
  if (resetAnims) {
    s_aiReset = 1;
    for (i = 0; i < RICH_AI_GHOSTS; i++) s_aiGhost[i].pose = 0;
    for (i = 0; i < RICH_AI_SLOTS; i++) s_aiRing[i].pose = 0;
  }
  s_aiDisable = 1; s_aiIndex = RICH_AI_IDX_MAX;
  if (setLock) s_aiLock = 4;
}
static uint8_t rich_ai_eligible(uint8_t st) {
  return (st == RICH_FSM_RUN || st == RICH_FSM_STOP_RUN ||
          st == RICH_FSM_SLIDE || st == RICH_FSM_SLIDE_KICK ||
          st == RICH_FSM_HIGH_JUMP || st == RICH_FSM_BLADE_DASH ||
          st == RICH_FSM_STAND_IN_AIR);
}
static uint8_t rich_ai_off(uint8_t st) {
  return (st == RICH_FSM_STAND || st == RICH_FSM_WALK ||
          st == RICH_FSM_CROUCH || st == RICH_FSM_JUMP ||
          st == RICH_FSM_FALL || st == RICH_FSM_BACKFLIP ||
          st == RICH_FSM_SLIDE_KICK_AIR || st == RICH_FSM_STUN ||
          st == RICH_FSM_WHIP || st == RICH_FSM_BRANDISH ||
          st == RICH_FSM_SUBWEAPON_THROW || st == RICH_FSM_THROW_DAGGERS ||
          st == RICH_FSM_FLAME_WHIP || st == RICH_FSM_HYDROSTORM ||
          st == RICH_FSM_SUBWEAPON_CRASH);
}
static void rich_ai_tick(uint8_t st) {
  int i;
  uint8_t dec, floor;
  int8_t vy;
  s_aiFrame++;
  if (!rich_step_owns()) {
    if (!s_aiDisable) rich_ai_disable(1, 0);
    s_aiPrevState = st;
    return;
  }
  if (s_aiLock > 0) {
    rich_ai_disable(0, 0);
    s_aiLock--;
    if (s_aiLock == 0) rich_ai_enable();
  }
  if (rich_ai_off(st)) {
    rich_ai_disable(1, 1);
  } else if (rich_ai_eligible(st)) {
    uint8_t prevOff = rich_ai_off(s_aiPrevState) || !rich_ai_eligible(s_aiPrevState);
    if (prevOff) {
      if (st != RICH_FSM_RUN && st != RICH_FSM_STOP_RUN) rich_ai_enable();
      else if (s_aiLock == 0) rich_ai_enable();
    }
  }
  /* InitRicAfterImage capture (tapped resets walk; native GAMEBUTTONS
   * edges + vy>FIX(0.5); SNES press latch is the tap source here) */
  if (!s_aiDisable) {
    vy = (int8_t)player_yspeed;
    if (io_controller_press1 != 0 || vy > 8) { s_aiIndex = 0; s_aiTimer = 0; }
    else {
      if (s_aiIndex < RICH_AI_IDX_MAX) {
        if (s_aiTimer == 0) s_aiTimer = kAiCount[s_aiIndex];
        if (--s_aiTimer == 0) {
          s_aiIndex++;
          if (s_aiIndex < 20) s_aiTimer = kAiCount[s_aiIndex];
        }
      }
    }
    if (s_aiIndex < RICH_AI_IDX_MAX) {
      if (s_aiPoseCd) { s_aiPoseCd--; }
      else {
        RichAiPrim *pr = &s_aiRing[s_aiEntity];
        pr->r0 = pr->g0 = pr->b0 = RICH_AI_RGB;
        pr->x = player_xpos; pr->y = player_ypos;
        pr->pose = s_pose;
        pr->facingLeft = (player_facing_direction & 1u) ? 0u : 1u;
        pr->blend = 0;
        s_aiPoseCd = 2;
        s_aiEntity = (uint8_t)((s_aiEntity + 1u) % RICH_AI_SLOTS);
      }
    }
  }
  /* DrawRicAfterImage fade + publish (parity + ghost i/2) */
  dec = kAiDec[s_aiIndex < 16 ? s_aiIndex : 15];
  floor = kAiFloor[s_aiIndex < 16 ? s_aiIndex : 15];
  for (i = 0; i < RICH_AI_SLOTS; i++) {
    RichAiPrim *pr = &s_aiRing[i];
    RichAiGhost *g;
    if (pr->r0 > floor) pr->r0 = (uint8_t)(pr->r0 - dec);
    if (pr->r0 < 112 && pr->b0 < 240) pr->b0 = (uint8_t)(pr->b0 + 6);
    pr->blend = (pr->r0 < 88) ? 16u : 0u;
    if (pr->r0 <= floor) pr->pose = 0;
    if ((((uint32_t)i ^ s_aiFrame) & 1u) == 0u) {
      g = &s_aiGhost[i >> 1];
      if (s_aiReset) { g->pose = 0; pr->pose = 0; }
      else {
        g->x = pr->x; g->y = pr->y; g->pose = pr->pose;
        g->facingLeft = pr->facingLeft;
        g->r0 = pr->r0; g->b0 = pr->b0; g->blend = pr->blend;
      }
    }
  }
}


static const uint8_t kZeroTile[32] = {0};

/* Called from UpdateEntirePalette() before it copies the mirror to CGRAM, so
 * the Richter colours survive level loads (BufferPalettesRoutines_Levels
 * rewrites mirror[0x82..0x87] on every load) and every screen transition.
 * Also writes ghost CGRAM rows 7/6/3 (0xF0/0xE0/0xB0) as rich_pal-derived
 * faded copies of the same BGR palette (correct BGR: r|g<<5|b<<10 per atlas).
 * Those rows are the OLD-renderer fallback only (rich_ai_ghost_pal by r0):
 * on the new renderer ghosts emit palette 0 (body row) and carry
 * r0/b0/blend as PPU side-channel tags (RichPpuGhost_Set) modulated and
 * 50%-averaged in PpuDrawWholeLine.  When no ghost is live the vanilla
 * level rows are restored from cache so sprite palettes are only tinted
 * while ghosts live ("SFX-timed batch palette updates" SNES_PSX_DESIGN SS3). */
static uint8_t rich_ai_ghost_pal(uint8_t r0, uint8_t b0);
static uint8_t rich_ai_ghost_pal(uint8_t r0, uint8_t b0) {
  (void)b0;
  if (r0 >= 112) return 7;
  if (r0 >= 88) return 6;
  return 3;
}
static uint16_t s_palVanilla[8][16];
static uint8_t s_palVanillaValid[8];
static uint8_t s_palTouched[8];
static uint8_t s_fadeRow[8];
static uint8_t s_fadeRowValid;

void RichPalette_ResetCache(void) {
  int i;
  s_fadeRowValid = 0;
  for (i = 0; i < 8; i++) {
    s_palVanillaValid[i] = 0;
    s_palTouched[i] = 0;
  }
}

/* Per-frame OBJ palette pager.
 *
 * The previous version permanently overwrote rows 0/1/2 (body/arm/rope) and,
 * while afterimages were live, rows 3/6/7, and it ran on the overworld too.
 * That recoloured any vanilla sprite using those rows (coins, item box,
 * smoke, map sprites).  Now SotN may only take a palette row that no visible
 * base-owned OAM entry is using this frame; rows are restored when no longer
 * needed, and a non-body SotN element that cannot get a free row is hidden
 * rather than stealing a base row ("cap SotN, never corrupt base"). */
/* ---- W2: logical palette registry + weapon OAM allocator --------------- */

static const uint16_t *s_palSrc[8];
static uint8_t s_palPrio[8];
static uint8_t s_palWeaponMask;

void RichPal_BeginFrame(void) {
  int i;
  s_palWeaponMask = 0;
  for (i = 0; i < 8; i++) {
    s_palSrc[i] = 0;
    s_palPrio[i] = 0xFF;
  }
}

void RichPal_Register(uint8_t id, const uint16_t *words, uint8_t priority) {
  if (id >= 8 || !words) return;
  s_palSrc[id] = words;
  s_palPrio[id] = priority;
  s_palWeaponMask |= (uint8_t)(1u << id);
}

uint16_t RichPal_WeaponMask(void) { return s_palWeaponMask; }

int RichOam_AllocLow(uint8_t *idx, int want) {
  int i, n = 0;
  if (!idx || want <= 0) return 0;
  for (i = 0; i < 64 && n < want; i++)
    if (((uint8_t *)oam_buf)[i * 4 + 1] == 0xF0) idx[n++] = (uint8_t)i;
  return n;
}

int RichOam_AllocHigh(uint8_t *idx, int want) {
  int i, n = 0;
  if (!idx || want <= 0) return 0;
  for (i = 127; i >= 74 && n < want; i--)
    if (((uint8_t *)oam_buf)[i * 4 + 1] == 0xF0) idx[n++] = (uint8_t)i;
  return n;
}

int RichOam_AllocHighAsc(uint8_t *idx, int want) {
  int i, n = 0;
  if (!idx || want <= 0) return 0;
  for (i = 74; i < 128 && n < want; i++)
    if (((uint8_t *)oam_buf)[i * 4 + 1] == 0xF0) idx[n++] = (uint8_t)i;
  return n;
}

void RichOam_Write(uint8_t idx, int x, int y, uint16_t tile,
                   uint8_t pal, uint8_t prio, uint8_t flip) {
  uint8_t *dst = (uint8_t *)oam_buf + (uint16_t)idx * 4u;
  uint8_t fl = (uint8_t)((prio & 3u) << 4);
  dst[0] = (uint8_t)x;
  dst[1] = (uint8_t)y;
  dst[2] = (uint8_t)(tile & 0xFFu);
  if (flip & 1u) fl |= 0x40u;
  if (tile & 0x100u) fl |= 0x01u;
  dst[3] = (uint8_t)(fl | ((pal & 7u) << 1));
  sprites_oamtile_size_buffer[idx] = (uint8_t)(((uint32_t)x >> 8) & 1u);
  if (RichVramPager_BossStripActive() && !RichVramPager_StripCaptureActive() && (tile & 0x100u)) {
    dst[1] = 0xF0u; /* bank-1 home in a strip room: BG1 char data lives
                       there; hide exactly like WriteEx's hidden path */
    sprites_oamtile_size_buffer[idx] &= (uint8_t)~0x01u;
  }
  RichVramPager_Tag((int)idx);
}

/* W4: full 8x8/16x16 SotN entry writer.  Same layout RichOam_Emit uses:
 * OAM flags bit0 = tile bit8, bits1-3 = logical palette, bits4-5 = prio,
 * bit6 = hflip, bit7 = vflip; size buffer bit0 = x bit8, bit1 = 16x16. */
void RichOam_WriteEx(uint8_t idx, int x, int y, uint16_t home,
                     uint8_t pal, uint8_t prio, uint8_t flip, uint8_t is16) {
  uint8_t *dst = (uint8_t *)oam_buf + (uint16_t)idx * 4u;
  uint8_t fl = (uint8_t)((prio & 3u) << 4);
  /* Bank-1 homes are BG1 strip chars in 0xC0/0x80; the upload guard
   * blocks the tiles, this hides the entry (pager never registers it). */
  int hidden = (y < 0 || y > 0xEF || x < -0x80 || x > 0x17F)
            || (RichVramPager_BossStripActive() && !RichVramPager_StripCaptureActive() && (home & 0x100u));
  dst[0] = (uint8_t)x;
  dst[1] = hidden ? 0xF0u : (uint8_t)y;
  dst[2] = (uint8_t)(home & 0xFFu);
  if (flip & RICH_OAM_FLIP_H) fl |= 0x40u;
  if (flip & RICH_OAM_FLIP_V) fl |= 0x80u;
  if (home & 0x100u) fl |= 0x01u;
  dst[3] = (uint8_t)(fl | ((pal & 7u) << 1));
  sprites_oamtile_size_buffer[idx] = (uint8_t)(
      ((uint32_t)x >> 8) & 1u) | (is16 ? 0x02u : 0u);
  if (hidden) sprites_oamtile_size_buffer[idx] &= (uint8_t)~0x01u;
  RichVramPager_Tag((int)idx);
}

/* ---- SMW item-window HUD icon / falling prize (box value 5) -------------
 *
 * Draws the mapped SotN prize frame (PLW 9 -> prize_item22: 21x19 px,
 * items_pal[1], items_frames[8]; 9 tile positions / 6 groups, one blank)
 * at full fidelity: the 120,15 item window in level (mode 20) and on the
 * overworld (mode 14), plus the falling recoverable sprite 120 in level.
 *
 * VRAM homes (dedicated HUD span, NOT weapon-effect homes): bank-1 cells
 * 61..63 (tile slots 0x1EA..0x1FF, word 0x6000 page) are the three 2x2
 * cells the Agunea layout leaves spare (rich_agunea_draw.c: bank-1 hit
 * homes end at cell 60, last member slot 0x1F9).  One quad group takes a
 * cell, singles take slots of the remaining cells; assignment is
 * deterministic per frame (cached below).  All slots are inside
 * RICH_SUB_HOME_FIRST..LIMIT (0x1EA >= 0x52, members <= 0x1FF).
 *
 * Mode 20: entries are SotN-tagged free low OAM entries; RichSub_Upload's
 * mode gate and the fetch-group pager are untouched - the HUD upload runs
 * right after RichSub_Upload in SmwDrawPpuFrame and the pager relocates
 * base groups from the pristine shadow and HUD groups from live VRAM as
 * usual.  Palette: entries are emitted with a placeholder logical id and
 * RichHudItem_Finish20 (end of RichAfterimageEmit, after whip/weapons/
 * ghosts) rewrites them to a logical id no other visible SotN entry uses
 * this frame and registers items_pal[frame.pal] at weapon priority 13;
 * RichFixPalette then assigns a physical row no base entry uses, or hides
 * the icon if none is free (never steals a base row).
 *
 * Mode 14 (overworld): the pager and RichFixPalette are mode-20-only by
 * locked contract, and vanilla never draws the item box there
 * (UpdateStatusBarCounters has no overworld caller). -confined path:
 * RichHudItem_DrawOverworld claims free low entries during GameMode0E;
 * RichHudItem_FrameMode14 (SmwDrawPpuFrame, mode 14 only) then
 *   1. scans visible base entries and picks a CGRAM OBJ row none uses
 *      (snapshotting/restoring that single row; hide-icon if none free),
 *   2. stashes live tiles of any base fetch group intersecting the HUD
 *      slots and relocates exactly those groups (PPU OAM copy only) to
 *      unreferenced slots, pixel-identical copies from pre-overwrite VRAM,
 *   3. uploads the prize tiles to the HUD slots and points the PPU OAM
 *      copy's HUD entries at them with the chosen palette row.
 * No weapon-effect VRAM is written outside mode 20 (RichSub_Upload gate
 * unchanged), no base entry is hidden or recoloured, and base VRAM slots
 * outside the HUD span and the unreferenced relocation destinations are
 * never written.  If relocation cannot be allocated the icon is hidden
 * for that frame and base art is left entirely untouched. */
#define RICH_HUD_BOX_VALUE 5u
#define RICH_HUD_WIN_CX 128 /* vanilla 16x16 icon at (120,15): centre */
#define RICH_HUD_WIN_CY 23
#define RICH_HUD_MAX_GROUPS 8
#define RICH_HUD_MAX_ENTS 32   /* was 16: box icon + same-fi legacy prizes */
static const uint16_t kHudQuadHomes[3] = { 0x1EAu, 0x1ECu, 0x1EEu }; /* bank1 cells 61,62,63 */
static const uint16_t kHudMemberOff[4] = { 0u, 1u, 16u, 17u };

static uint16_t s_hudHome[9][RICH_HUD_MAX_GROUPS];
static uint8_t s_hudHomeReady[9];
static uint8_t s_hudEnt[RICH_HUD_MAX_ENTS];
static int s_hudEntN;
static uint8_t s_hudPlw;

/* Packed world instances (batch-25 merged plan): bank-0 span-1 singles
 * RICH_HUD2_FIRST..RICH_HUD2_LAST (0x56..0x5E), then unused span-0 slots
 * (bank-1 cells 61-63 members the box frame does not use; strip rooms get
 * bank-0 only).  Deduped by fi; prize priority = HUD-primary first, then
 * ascending slot (promotion order); eject last.  Instances' fi/home and
 * the sparkle mode/pcol survive Finish20 (which clears only entry lists)
 * so RichHudItem_Upload can still upload after the palette finish;
 * BeginFrame resets everything each in-level frame. */
#define RICH_WORLD_MAX_INST 6        /* <=5 distinct-fi instances fit pool 21/4 + eject */
#define RICH_WORLD_MAX_ENTS 48       /* per instance; dedup serves N same-fi sprites */
typedef struct {
  uint8_t  ent[RICH_WORLD_MAX_ENTS];
  uint8_t  n;
  int      fi;          /* items_frames idx 0..8 */
  uint8_t  palKind;     /* 0 normal / 1 white flash (sprite only) */
  uint8_t  quadOnly;    /* 1 = first canonical group only (4 tiles) */
  uint16_t home[9];
  uint8_t  nHome;       /* == hud2_tile_count(fi), or 4 when quadOnly */
} HudWorldInst;
static HudWorldInst s_worldInst[RICH_WORLD_MAX_INST];
static int     s_worldInstN;
static int     s_ejectInst;      /* index or -1 */
static int     s_ejectSlot;      /* sprite slot owning s_ejectInst, or -1 */
static uint8_t s_planReady;
static int     s_planFiBox;      /* effective (strip-adjusted) box fi snapshot */
static uint8_t s_planBoxPlw;     /* box plw snapshot at plan build */
static const uint16_t kHudSpan0Slots[12] = {
  0x1EAu, 0x1EBu, 0x1FAu, 0x1FBu, 0x1ECu, 0x1EDu, 0x1FCu, 0x1FDu,
  0x1EEu, 0x1EFu, 0x1FEu, 0x1FFu };
static const uint16_t kHudWhitePal[16] = {
  0u, 0x7FFFu, 0x7FFFu, 0x7FFFu, 0x7FFFu, 0x7FFFu, 0x7FFFu, 0x7FFFu,
  0x7FFFu, 0x7FFFu, 0x7FFFu, 0x7FFFu, 0x7FFFu, 0x7FFFu, 0x7FFFu, 0x7FFFu
};
/* Split sparkle (native PCOL law): separate entry list finished last
 * with a computed palette.  RichPal_Register stores a pointer, so the
 * computed words MUST live in this static storage, never a stack local. */
static uint8_t s_sparkEnt[16];
static int s_sparkN;
static uint8_t s_sparkMode;      /* 0 none, 1 flight-dot pattern, 2 solid square */
static uint8_t s_sparkPcol;      /* native PCOL 0..128 */
static uint16_t s_sparkPal[16];
/* Native sparkle disc mask: page-8 UV 0..32 of effect_pages.bin (tpage 0x1A,
 * e_collect.h:605-618); only idx 0/15 occur (712 px).  Bit x set = texel x
 * is index 15.  Rows y0/y31 empty. */
static const uint32_t kSparkDiscRow[32] = {
  0x00000000u, 0x000FF000u, 0x007FFE00u, 0x01FFFF80u,
  0x03FFFFC0u, 0x07FFFFE0u, 0x0FFFFFF0u, 0x0FFFFFF0u,
  0x1FFFFFF8u, 0x1FFFFFF8u, 0x3FFFFFFCu, 0x3FFFFFFCu,
  0x3FFFFFFCu, 0x7FFFFFFEu, 0x7FFFFFFEu, 0x7FFFFFFEu,
  0x7FFFFFFEu, 0x7FFFFFFEu, 0x7FFFFFFEu, 0x3FFFFFFCu,
  0x3FFFFFFCu, 0x3FFFFFFCu, 0x1FFFFFF8u, 0x1FFFFFF8u,
  0x0FFFFFF0u, 0x0FFFFFF0u, 0x07FFFFE0u, 0x03FFFFC0u,
  0x01FFFF80u, 0x007FFE00u, 0x000FF000u, 0x00000000u
};
/* Reserved disc-pattern homes: member slots of bank-0 cells 27-30.
 * Solid tiles reuse RICH_HUD2_SPARKLE_HOME (0x5F). */
static const uint16_t kSparkDiscHomes[16] = {
  0xC6u,0xC7u,0xD6u,0xD7u, 0xC8u,0xC9u,0xD8u,0xD9u,
  0xCAu,0xCBu,0xDAu,0xDBU, 0xCCu,0xCDu,0xDCu,0xDDu
};
static uint8_t s_sparkDiscPat[16][32];
static int     s_sparkDiscPatN;
static uint8_t s_sparkDiscActive;
int RichHudItem_SparkDiscActive(void) { return s_sparkDiscActive ? 1 : 0; }

void RichHudItem_BeginFrame(void) {
  int i;
  s_hudEntN = 0;
  s_hudPlw = 0u;
  s_worldInstN = 0;
  s_ejectInst = -1;
  s_ejectSlot = -1;
  s_planReady = 0u;
  s_planFiBox = -1;
  s_planBoxPlw = 0u;
  s_sparkN = 0;
  s_sparkMode = 0u;
  s_sparkPcol = 0u;
  s_sparkDiscPatN = 0;
  /* Keep the disc reserve latched on frozen/fade frames so family uploads
   * stay suppressed while the pager retags disc entries (disc VRAM must
   * survive; RichHudItem_Upload uploads nothing while mode==0). */
  if (!flag_pause && !misc_display_message && !RichVramPager_InRichterFade())
    s_sparkDiscActive = 0u;
  for (i = 0; i < RICH_WORLD_MAX_INST; i++) s_worldInst[i].n = 0u;
}

static int hud_ent_contains(int e) {
  int i;
  for (i = 0; i < s_hudEntN; i++)
    if (s_hudEnt[i] == (uint8_t)e) return 1;
  return 0;
}

static int hud_world_contains(int e) { /* scans every instance + spark list */
  int i, j;
  for (i = 0; i < s_worldInstN; i++)
    for (j = 0; j < s_worldInst[i].n; j++)
      if (s_worldInst[i].ent[j] == (uint8_t)e) return 1;
  for (i = 0; i < s_sparkN; i++)
    if (s_sparkEnt[i] == (uint8_t)e) return 1;
  return 0;
}

static int hud_group_blank(const RichSubGroup *grp) {
  if (grp->flags & RICH_SUB_F_BLANK) return 1;
  return grp->tile[0] == RICH_SUB_BLANK_TILE &&
         grp->tile[1] == RICH_SUB_BLANK_TILE &&
         grp->tile[2] == RICH_SUB_BLANK_TILE &&
         grp->tile[3] == RICH_SUB_BLANK_TILE;
}

static void hud_assign_frame(int fi) {
  const RichSubFrame *fr;
  int g, ng, nquad = 0, nsingle = 0;
  uint16_t singlePool[12];
  int npool = 0, cell;
  if (fi < 0 || fi >= 9 || s_hudHomeReady[fi]) return;
  fr = &items_frames[fi];
  ng = (int)fr->groupCount;
  if (ng > RICH_HUD_MAX_GROUPS) ng = RICH_HUD_MAX_GROUPS;
  for (g = 0; g < RICH_HUD_MAX_GROUPS; g++) s_hudHome[fi][g] = 0xFFFFu;
  /* Pass 1: quad groups take whole HUD cells. */
  for (g = 0; g < ng; g++) {
    const RichSubGroup *grp = &fr->groups[g];
    if (hud_group_blank(grp) || grp->w != 16u || grp->h != 16u) continue;
    if (nquad < 3) s_hudHome[fi][g] = kHudQuadHomes[nquad++];
  }
  /* Pass 2: singles take member slots of cells no quad claimed. */
  for (cell = 0; cell < 3; cell++) {
    int used = 0, k;
    for (g = 0; g < ng; g++)
      if (s_hudHome[fi][g] == kHudQuadHomes[cell]) used = 1;
    if (used) continue;
    for (k = 0; k < 4; k++)
      singlePool[npool++] = (uint16_t)(kHudQuadHomes[cell] + kHudMemberOff[k]);
  }
  for (g = 0; g < ng; g++) {
    const RichSubGroup *grp = &fr->groups[g];
    if (hud_group_blank(grp) || grp->w == 16u) continue;
    if (nsingle < npool) s_hudHome[fi][g] = singlePool[nsingle++];
  }
  s_hudHomeReady[fi] = 1u;
}

static void hud_upload_frame(int fi) {
  const RichSubFrame *fr;
  int g, ng, k;
  hud_assign_frame(fi);
  if (fi < 0 || fi >= 9) return;
  fr = &items_frames[fi];
  ng = (int)fr->groupCount;
  if (ng > RICH_HUD_MAX_GROUPS) ng = RICH_HUD_MAX_GROUPS;
  for (g = 0; g < ng; g++) {
    const RichSubGroup *grp = &fr->groups[g];
    uint16_t home = s_hudHome[fi][g];
    if (home == 0xFFFFu || hud_group_blank(grp)) continue;
    if (grp->w == 16u) {
      for (k = 0; k < 4; k++) {
        uint16_t ti = grp->tile[k];
        const uint8_t *src = (ti == RICH_SUB_BLANK_TILE || ti >= 54u)
                                 ? RICH_SUB_ZERO_TILE
                                 : items_tiles[ti];
        SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)((home + kHudMemberOff[k]) << 4)),
                      src, 32);
      }
    } else {
      uint16_t ti = grp->tile[0];
      const uint8_t *src = (ti == RICH_SUB_BLANK_TILE || ti >= 54u)
                               ? RICH_SUB_ZERO_TILE
                               : items_tiles[ti];
      SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(home << 4)), src, 32);
    }
  }
}

/* Emit one prize frame with its pivot at screen (cx,cy); palette bits are
 * a placeholder (logical 0) rewritten by the mode finish step.  Returns
 * entries drawn.  prio is the SNES OBJ priority (RichOam_WriteEx bits
 * 4-5): 3 = frontmost (icon / settled / dropped item, as before), 1 =
 * vanilla rising-from-block priority (sprites_tile_priority=16, behind
 * BG1/BG2 priority-0 tiles such as the ? block). */
static int hud_emit_frame(int fi, int cx, int cy, uint8_t prio) {
  const RichSubFrame *fr;
  int g, ng, drawn = 0;
  hud_assign_frame(fi);
  if (fi < 0 || fi >= 9) return 0;
  if (misc_game_mode == 20 && RichVramPager_BossStripActive())
    return 0; /* HUD homes are bank-1 cells 61-63 (0x1EA..): hidden in
                 strip rooms.  Early-out (not WriteEx-hide) so no low
                 entry is claimed/stashed for Finish20 to mangle after a
                 later family recycles the slot this frame. */
  fr = &items_frames[fi];
  ng = (int)fr->groupCount;
  if (ng > RICH_HUD_MAX_GROUPS) ng = RICH_HUD_MAX_GROUPS;
  for (g = 0; g < ng; g++) {
    const RichSubGroup *grp = &fr->groups[g];
    uint16_t home = s_hudHome[fi][g];
    uint8_t slot, flips = 0u, both;
    int gx, gy;
    if (home == 0xFFFFu || hud_group_blank(grp)) continue;
    gx = grp->x;
    gy = grp->y;
    both = (uint8_t)(fr->flags | grp->flags);
    if (both & RICH_SUB_F_HFLIP) {
      gx = -(int)grp->x - (int)grp->w;
      flips = (uint8_t)(flips | RICH_OAM_FLIP_H);
    }
    if (both & RICH_SUB_F_VFLIP) {
      gy = -(int)grp->y - (int)grp->h;
      flips = (uint8_t)(flips | RICH_OAM_FLIP_V);
    }
    if (RichOam_AllocLow(&slot, 1) < 1) continue;
    RichOam_WriteEx(slot, cx + gx, cy + gy, home, 0u, prio, flips,
                    grp->w == 16u ? 1u : 0u);
    if (s_hudEntN < RICH_HUD_MAX_ENTS) s_hudEnt[s_hudEntN++] = slot;
    else oam_buf[slot].ypos = 0xF0u; /* list full (cannot happen: <=10) */
    drawn++;
  }
  return drawn;
}

/* ---- span-1 world instance (bank-0 singles 0x56..0x5E) -------------------
 * Canonical tile sequence per prize frame: groups in order, quad = tiles
 * 0..3, single = tile 0, blank groups skipped; slots assigned sequentially
 * from RICH_HUD2_FIRST (max frame = 9 tiles, Cross fi2). */
static uint16_t s_hud2Home[9][9];
static uint8_t s_hud2Count[9];
static uint8_t s_hud2Ready[9];

static void hud2_assign(int fi) {
  const RichSubFrame *fr;
  int g, ng, n = 0;
  if (fi < 0 || fi >= 9 || s_hud2Ready[fi]) return;
  fr = &items_frames[fi];
  ng = (int)fr->groupCount;
  if (ng > RICH_HUD_MAX_GROUPS) ng = RICH_HUD_MAX_GROUPS;
  for (g = 0; g < ng; g++) {
    const RichSubGroup *grp = &fr->groups[g];
    int nt;
    if (hud_group_blank(grp)) continue;
    nt = (grp->w == 16u) ? 4 : 1;
    while (nt-- > 0 && n < 9) {
      s_hud2Home[fi][n] = (uint16_t)(RICH_HUD2_FIRST + (uint16_t)n);
      n++;
    }
  }
  s_hud2Count[fi] = (uint8_t)n;
  s_hud2Ready[fi] = 1u;
}

static int hud2_tile_count(int fi) {
  if (fi < 0 || fi >= 9) return 0;
  hud2_assign(fi);
  return (int)s_hud2Count[fi];
}

/* Packed world plan (built lazily at the first falling/eject draw of the
 * frame; idempotent per frame).  Pool: bank-0 span-1 first, then unused
 * span-0 slots (never in strip).  Prize instances: HUD-primary first,
 * then promotion order (ascending), deduped by fi, skipping the effective
 * box fi (legacy span-0 sharing).  Eject instance last, only for the
 * first sprite-visible candidate and only when the step machine's
 * recollect suppression (RAW box fi) allows it.  A prize seeded after
 * plan build this frame joins next frame (one-frame cosmetic lag). */
static void hud_plan_build(void) {
  uint16_t pool[21];
  int nPool = 0, cur = 0, strip, k, i, j;
  int fiBox = -1, rawBoxFi, rawPendFi;
  uint8_t order[13];
  int nOrder = 0, pendSlot;
  if (s_planReady || misc_game_mode != 20) return;
  s_planReady = 1u;
  s_worldInstN = 0;
  s_ejectInst = -1;
  s_ejectSlot = -1;
  strip = RichVramPager_BossStripActive() ? 1 : 0;
  /* Effective box fi (strip: box icon hidden by design, so a same-fi
   * prize takes a packed instance, NOT the strip-early-out legacy path).
   * Snapshot plw too; assign homes before the span-0 used-mask below. */
  s_planBoxPlw = 0u;
  if (!strip && player_current_character == 0u &&
      player_current_item_box == RICH_HUD_BOX_VALUE) {
    s_planBoxPlw = rich_step_box_plw();
    fiBox = rich_step_plw_hud_frame(s_planBoxPlw);
  }
  s_planFiBox = fiBox;
  for (i = (int)RICH_HUD2_FIRST; i <= (int)RICH_HUD2_LAST; i++)
    pool[nPool++] = (uint16_t)i;      /* bank-0 first */
  if (!strip) {                       /* span-0 slots the box frame doesn't use */
    uint8_t used[12];
    memset(used, 0, sizeof(used));
    if (fiBox >= 0) {
      const RichSubFrame *fr = &items_frames[fiBox];
      int g, ng;
      hud_assign_frame(fiBox);
      ng = (int)fr->groupCount;
      if (ng > RICH_HUD_MAX_GROUPS) ng = RICH_HUD_MAX_GROUPS;
      for (g = 0; g < ng; g++) {      /* replicate assign: quad=4 slots, single=1 */
        const RichSubGroup *grp = &fr->groups[g];
        uint16_t home = s_hudHome[fiBox][g];
        int m, nt = (grp->w == 16u) ? 4 : 1;
        if (home == 0xFFFFu || hud_group_blank(grp)) continue;
        for (m = 0; m < nt; m++) {
          uint16_t s = (uint16_t)(home + ((m == 0) ? 0u : (m == 1) ? 1u :
                                            (m == 2) ? 16u : 17u));
          for (j = 0; j < 12; j++) if (kHudSpan0Slots[j] == s) used[j] = 1u;
        }
      }
    }
    for (i = 0; i < 12; i++) if (!used[i]) pool[nPool++] = kHudSpan0Slots[i];
  }
  /* Prize instances: HUD-primary slot first, then promotion order
   * (ascending).  Dedup by fi (same-fi sprites share homes+tiles).
   * Skip fi == effective fiBox (legacy span-0 sharing serves those). */
  pendSlot = rich_step_pending_slot();          /* lazily promotes */
  if (pendSlot < 12) order[nOrder++] = (uint8_t)pendSlot;
  for (k = 0; k < 12; k++) if (k != pendSlot) order[nOrder++] = (uint8_t)k;
  for (i = 0; i < nOrder; i++) {
    uint8_t plw = rich_step_prize_live_plw(order[i]);
    int fi = plw ? rich_step_plw_hud_frame(plw) : -1, need, dup = 0;
    HudWorldInst *in;
    if (fi < 0 || fi == fiBox) continue;
    for (j = 0; j < s_worldInstN; j++) if (s_worldInst[j].fi == fi) dup = 1;
    if (dup || s_worldInstN >= RICH_WORLD_MAX_INST) continue;
    need = hud2_tile_count(fi);
    in = &s_worldInst[s_worldInstN];
    if (cur + need <= nPool)      { in->fi = fi; in->quadOnly = 0u; in->nHome = (uint8_t)need; }
    else if (cur + 4 <= nPool)    { in->fi = fi; in->quadOnly = 1u; in->nHome = 4u; }
    else continue;                                /* no room: vanilla fallback */
    for (j = 0; j < in->nHome; j++) in->home[j] = pool[cur + j];
    in->n = 0u;
    in->palKind = 0u;
    s_worldInstN++;
    cur += in->nHome;
  }
  /* Eject sprite instance.  Suppression mirrors the STEP machine with the
   * RAW box fi -- never the strip-adjusted fiBox.  Cosmetics (dot/square)
   * are not collectable and draw regardless; only the sprite is gated. */
  {
    uint8_t pendPlw = rich_step_pending_plw();
    rawPendFi = rich_step_plw_hud_frame(pendPlw);
    rawBoxFi  = rich_step_plw_hud_frame(rich_step_box_plw());
    if (!(pendPlw && rawPendFi != rawBoxFi)) {
      for (i = 0; i < 2; i++) {
        uint8_t eplw = rich_step_eject_plw((uint8_t)i), ph;
        int efi, need;
        HudWorldInst *in;
        if (!eplw) continue;
        ph = rich_step_eject_phase((uint8_t)i);
        if (ph == RICH_EJECT_FLIGHT) continue;                       /* dot only */
        if (ph == RICH_EJECT_SPARKLE && rich_step_eject_sparkle((uint8_t)i) < 17) continue;
        if (ph == RICH_EJECT_BLINK && (rich_step_eject_alive((uint8_t)i) & 2u)) continue;
        efi = rich_step_plw_hud_frame(eplw);
        if (efi < 0) continue;
        if (s_worldInstN >= RICH_WORLD_MAX_INST) break;
        need = hud2_tile_count(efi);
        in = &s_worldInst[s_worldInstN];
        if (cur + need <= nPool)      { in->quadOnly = 0u; in->nHome = (uint8_t)need; }
        else if (cur + 4 <= nPool)    { in->quadOnly = 1u; in->nHome = 4u; }
        else break;                       /* first visible candidate; no room */
        in->fi = efi;
        in->n = 0u;
        in->palKind = (rich_step_eject_flash_white((uint8_t)i) &&
                       (counter_global_frames & 2u) == 0u) ? 1u : 0u;
        for (j = 0; j < in->nHome; j++) in->home[j] = pool[cur + j];
        s_ejectInst = s_worldInstN;
        s_ejectSlot = i;
        s_worldInstN++;
        cur += in->nHome;
        break;
      }
    }
  }
}

/* Emit one packed prize frame decomposed to 8x8 singles on the instance's
 * homes, pivot at screen (cx,cy); quad members swap columns/rows under
 * hflip/vflip exactly like the 16x16 entry mirrors them in hud_emit_frame.
 * quadOnly draws only the first canonical group (group 0, the 16x16 quad
 * in every frame, as its 4 singles).  No strip early-out of its own: in
 * strip the plan holds bank-0 homes only (bank-1 homes are hidden by
 * RichOam_WriteEx).  Mode-20 path only.  Returns entries drawn. */
static int hud_emit_packed(HudWorldInst *in, int cx, int cy, uint8_t prio) {
  const RichSubFrame *fr;
  int g, ng, drawn = 0, slotIdx = 0;
  if (misc_game_mode != 20) return 0;
  if (!in || in->fi < 0 || in->fi >= 9) return 0;
  fr = &items_frames[in->fi];
  ng = (int)fr->groupCount;
  if (ng > RICH_HUD_MAX_GROUPS) ng = RICH_HUD_MAX_GROUPS;
  for (g = 0; g < ng; g++) {
    const RichSubGroup *grp = &fr->groups[g];
    uint8_t flips = 0u, both;
    int gx, gy, nt, t;
    if (hud_group_blank(grp)) continue;
    gx = grp->x;
    gy = grp->y;
    both = (uint8_t)(fr->flags | grp->flags);
    if (both & RICH_SUB_F_HFLIP) {
      gx = -(int)grp->x - (int)grp->w;
      flips = (uint8_t)(flips | RICH_OAM_FLIP_H);
    }
    if (both & RICH_SUB_F_VFLIP) {
      gy = -(int)grp->y - (int)grp->h;
      flips = (uint8_t)(flips | RICH_OAM_FLIP_V);
    }
    nt = (grp->w == 16u) ? 4 : 1;
    for (t = 0; t < nt; t++) {
      uint16_t home;
      uint8_t slot;
      int mx = 8 * (t & 1), my = 8 * ((t >> 1) & 1);
      if (slotIdx >= (int)in->nHome) break;
      home = in->home[slotIdx++];
      if (both & RICH_SUB_F_HFLIP) mx = 8 - mx;
      if (both & RICH_SUB_F_VFLIP) my = 8 - my;
      if (RichOam_AllocLow(&slot, 1) < 1) continue;
      RichOam_WriteEx(slot, cx + gx + mx, cy + gy + my, home, 0u, prio,
                      flips, 0u);
      if (in->n < RICH_WORLD_MAX_ENTS) in->ent[in->n++] = slot;
      else oam_buf[slot].ypos = 0xF0u;
      drawn++;
    }
    if (in->quadOnly) break;   /* first canonical group only (= group 0 quad) */
    if (slotIdx >= (int)in->nHome) break;
  }
  return drawn;
}

/* Native flight dot / sparkle disc on the shared sparkle home 0x5F
 * (bank-0, strip-safe, zero new VRAM).  Entries go to s_sparkEnt (cap 16);
 * per-tile AllocLow failure skips that tile (starvation eats the disc,
 * never the sprite: the sprite is emitted first in DrawEject). */
static int hud_spark_dot(int cx, int cy) {
  uint8_t slot;
  if (RichOam_AllocLow(&slot, 1) < 1) return 0;
  /* Corner texels (0..1, 0..1) at origin (cx-1,cy-1) = native 2x2 quad
   * pixels (cx-1..cx, cy-1..cy); pattern bytes in RichHudItem_Upload. */
  RichOam_WriteEx(slot, cx - 1, cy - 1, RICH_HUD2_SPARKLE_HOME, 0u, 3u, 0u, 0u);
  if (s_sparkN < 16) s_sparkEnt[s_sparkN++] = slot;
  else oam_buf[slot].ypos = 0xF0u;
  s_sparkMode = 1u;
  s_sparkPcol = 0x80u;
  return 1;
}

static int hud_spark_disc(int cx, int cy, int t) {
  int r = (t < 17) ? t : 32 - t;
  int gy, gx, drawn = 0;
  if (r < 1) return 0;             /* t==0 takes the dot path; never /0 */
  s_sparkDiscPatN = 0;
  for (gy = -r; gy < r; gy += 8)
    for (gx = -r; gx < r; gx += 8) {
      uint8_t pat[32], slot;
      int px, py, home, any = 0, allff = 1, i, di = -1;
      memset(pat, 0, sizeof(pat));
      for (py = 0; py < 8; py++) {
        int dy = gy + py, mask8 = 0;
        if (dy >= -r && dy < r) {
          int v = ((2 * (dy + r) + 1) * 8) / r;
          for (px = 0; px < 8; px++) {
            int dx = gx + px;
            if (dx < -r || dx >= r) continue;
            { int u = ((2 * (dx + r) + 1) * 8) / r;
              if ((kSparkDiscRow[v] >> u) & 1u)
                mask8 |= (uint8_t)(0x80u >> px); }
          }
        }
        if (mask8) any = 1;
        if (mask8 != 0xFF) allff = 0;
        pat[py * 2] = pat[py * 2 + 1] =
          pat[16 + py * 2] = pat[16 + py * 2 + 1] = (uint8_t)mask8;
      }
      if (!any) continue;          /* empty tile: no entry, no slot spent */
      if (allff) {
        home = RICH_HUD2_SPARKLE_HOME;
      } else {
        for (i = 0; i < s_sparkDiscPatN; i++)
          if (!memcmp(s_sparkDiscPat[i], pat, 32)) { di = i; break; }
        if (di < 0) {
          if (s_sparkDiscPatN >= 16) continue;  /* unreachable: max 12 */
          di = s_sparkDiscPatN++;
          memcpy(s_sparkDiscPat[di], pat, 32);
        }
        home = kSparkDiscHomes[di];
      }
      if (RichOam_AllocLow(&slot, 1) < 1) continue;
      RichOam_WriteEx(slot, cx + gx, cy + gy, (uint16_t)home, 0u, 3u, 0u, 0u);
      if (s_sparkN < 16) s_sparkEnt[s_sparkN++] = slot;
      else oam_buf[slot].ypos = 0xF0u;
      drawn++;
    }
  if (drawn > 0) {
    s_sparkMode = 2u;
    s_sparkPcol = (uint8_t)((t < 17) ? 0x80u :
                            (0x80u - 8u * (uint8_t)(t - 16)));
    s_sparkDiscActive = 1u;
  }
  return drawn;
}

/* Native sparkle texel: CLUT 0x170 index 15 (the GT4 texture is a disc of
 * index 15 only, e_collect.h:605-618; 4DA70.c:477-480).  Phase A/B rotate
 * every 4 ticks (PAL_UNK_OP3, d_37d8.c:153-159).  GPU modulation is
 * texel*PCOL/128 clamped (4DA70.c:437 setShadeTex false; PCOL 0x80 =
 * identity), NOT PCOL/255 absolute grey.  Words are port-convention
 * (R low) as stored in RICH_PAL_0170. */
static void hud_sparkle_pal(uint8_t pcol, uint16_t out[16]) {
    uint16_t tex = RICH_PAL_0170[((counter_global_frames >> 2u) + 1u) & 1u][15];
    uint16_t r = (uint16_t)(((tex & 31u) * pcol) / 128u);
    uint16_t g = (uint16_t)((((tex >> 5) & 31u) * pcol) / 128u);
    uint16_t b = (uint16_t)((((tex >> 10) & 31u) * pcol) / 128u);
    uint16_t w;
    int k;
    if (r > 31u) r = 31u;
    if (g > 31u) g = 31u;
    if (b > 31u) b = 31u;
    w = (uint16_t)(r | (g << 5) | (b << 10));
    out[0] = 0u;
    for (k = 1; k < 16; k++) out[k] = w;
}

static int hud_active_plw(int *fiOut) {
  uint8_t plw;
  int fi;
  if (player_current_character != 0u) return 0;
  if (player_current_item_box != RICH_HUD_BOX_VALUE) return 0;
  plw = rich_step_box_plw();
  fi = rich_step_plw_hud_frame(plw);
  if (fi < 0) return 0;
  *fiOut = fi;
  s_hudPlw = plw;
  return 1;
}

/* Mode-20 box icon: emitted at the head of RichAfterimageEmit so it claims
 * low entries before weapon effects; palette finished at its tail. */
static void RichHudItem_DrawIcon20(void) {
  int fi;
  /* Box icon is emitted whenever the box is active, even while a
   * different-frame falling prize or eject draws packed instances.
   * If the packed plan was already built this frame (a falling draw ran
   * first), emit the plan's snapshot box (icon lags at most one frame on
   * the exact pickup frame; grant/SFX are immediate); else live read. */
  if (s_planReady) {
    if (s_planFiBox < 0) return;
    s_hudPlw = s_planBoxPlw;
    (void)hud_emit_frame(s_planFiBox, RICH_HUD_WIN_CX, RICH_HUD_WIN_CY, 3u);
    return;
  }
  if (!hud_active_plw(&fi)) return;
  (void)hud_emit_frame(fi, RICH_HUD_WIN_CX, RICH_HUD_WIN_CY, 3u);
}

static int hud_pick_pal_id(uint8_t used) {
  static const uint8_t kPref[7] = { 4u, 5u, 7u, 3u, 1u, 2u, 6u };
  int i;
  for (i = 0; i < 7; i++)
    if (!(used & (uint8_t)(1u << kPref[i]))) return (int)kPref[i];
  return -1;
}

static void hud_apply_pal_id(const uint8_t *ents, int n, int id) {
  int i;
  for (i = 0; i < n; i++) {
    uint8_t ent = ents[i];
    oam_buf[ent].flags =
        (uint8_t)((oam_buf[ent].flags & (uint8_t)~0x0Eu) |
                  (uint8_t)((uint8_t)id << 1));
  }
}

static void hud_hide_list(const uint8_t *ents, int n) {
  int i;
  for (i = 0; i < n; i++) oam_buf[ents[i]].ypos = 0xF0u;
}

/* Palette finish, split per instance: box (span-0) first, then packed
 * world instances in plan order, then the sparkle/dot list last.  Normal
 * instances share a logical id by palette row across earlier instances
 * (box included); otherwise each takes its own id and hides first on
 * exhaustion (box = inventory truth, sparkle = pure cosmetic).  Entry
 * lists are cleared here; plan/instance fi+homes and spark mode/pcol
 * stay for RichHudItem_Upload, which runs after this in SmwDrawPpuFrame
 * (before the pager and RichFixPalette, which dereferences the static
 * sparkle palette registered here). */
static void RichHudItem_Finish20(void) {
  uint8_t plw, used = 0u;
  int fiBox = -1, idBox = -1, e, i, anyInst = 0;
  int idByPal[3];
  for (i = 0; i < s_worldInstN; i++)
    if (s_worldInst[i].n > 0u) anyInst = 1;
  if (s_hudEntN <= 0 && !anyInst && s_sparkN <= 0) {
    s_hudEntN = 0;
    s_hudPlw = 0u;
    s_sparkN = 0;
    for (i = 0; i < RICH_WORLD_MAX_INST; i++) s_worldInst[i].n = 0u;
    return;
  }
  idByPal[0] = idByPal[1] = idByPal[2] = -1;
  plw = s_hudPlw ? s_hudPlw : rich_step_pending_plw();
  fiBox = rich_step_plw_hud_frame(plw);
  for (e = 0; e < 128; e++) {
    if (oam_buf[e].ypos >= 0xE0u) continue;
    if (!RichVramPager_IsSotn(e) || hud_ent_contains(e) ||
        hud_world_contains(e))
      continue;
    used = (uint8_t)(used | (uint8_t)(1u << ((oam_buf[e].flags >> 1) & 7u)));
  }
  /* Box first. */
  if (s_hudEntN > 0) {
    if (fiBox >= 0) idBox = hud_pick_pal_id(used);
    if (idBox < 0) {
      hud_hide_list(s_hudEnt, s_hudEntN);
    } else {
      hud_apply_pal_id(s_hudEnt, s_hudEntN, idBox);
      RichPal_Register((uint8_t)idBox, items_pal[items_frames[fiBox].pal], 13u);
      used = (uint8_t)(used | (uint8_t)(1u << idBox));
      if (fiBox >= 0) idByPal[items_frames[fiBox].pal] = idBox;
    }
  }
  /* Packed instances in plan order (prizes, then eject). */
  for (i = 0; i < s_worldInstN; i++) {
    HudWorldInst *in = &s_worldInst[i];
    const uint16_t *pal;
    int row, id = -1;
    if (in->n <= 0u) continue;
    if (in->palKind == 1u) {
      pal = kHudWhitePal;
      row = -1;
    } else {
      pal = items_pal[items_frames[in->fi].pal];
      row = (int)items_frames[in->fi].pal;
    }
    if (row >= 0 && row < 3 && idByPal[row] >= 0) {
      id = idByPal[row];   /* share: identical pal words, no re-register */
    } else {
      id = hud_pick_pal_id(used);
      if (id >= 0) {
        RichPal_Register((uint8_t)id, pal, 13u);
        used = (uint8_t)(used | (uint8_t)(1u << id));
        if (row >= 0 && row < 3) idByPal[row] = id;
      }
    }
    if (id < 0) hud_hide_list(in->ent, in->n);
    else hud_apply_pal_id(in->ent, in->n, id);
  }
  /* Sparkle/dot last (cosmetic): computed palette in static storage,
   * no-id hides the sparkle only. */
  if (s_sparkN > 0) {
    int idSpark = hud_pick_pal_id(used);
    hud_sparkle_pal(s_sparkPcol, s_sparkPal);
    if (idSpark < 0) {
      hud_hide_list(s_sparkEnt, s_sparkN);
    } else {
      hud_apply_pal_id(s_sparkEnt, s_sparkN, idSpark);
      RichPal_Register((uint8_t)idSpark, s_sparkPal, 13u);
      used = (uint8_t)(used | (uint8_t)(1u << idSpark));
    }
  }
  s_hudEntN = 0;
  s_hudPlw = 0u;
  s_sparkN = 0;
  for (i = 0; i < RICH_WORLD_MAX_INST; i++) s_worldInst[i].n = 0u;
}

/* Falling recoverable (sprite 120) custom draw for PowerUpAndItemDraw.
 * Pivot centred on the vanilla 16x16 box centre (drt.x+8, drt.y+7).
 * prio is the SNES OBJ priority from the caller: 1 while a normal
 * block item (spr_table1534==0) is rising out of the block (vanilla
 * sprites_tile_priority=16), else the existing frontmost 3.
 * Returns 1 when drawn (palette finished in RichHudItem_Finish20,
 * which rewrites only palette bits and preserves priority). */
int RichHudItem_DrawFalling(int sx, int sy, uint8_t prio, uint8_t plw) {
  int fi = rich_step_plw_hud_frame(plw), i;
  if (fi < 0) return 0;
  hud_plan_build();
  /* Same frame as the (snapshot) box: legacy span-0 sharing (one upload
   * serves both, palettes identical by bijection).  In strip s_planFiBox
   * is -1, so same-fi prizes take a packed bank-0 instance instead. */
  if (s_planFiBox >= 0 && fi == s_planFiBox) {
    s_hudPlw = plw;                                 /* == snapshot box plw */
    return hud_emit_frame(fi, sx + 8, sy + 7, prio) > 0;
  }
  /* Packed instance deduped by fi: every same-fi sprite shares it.
   * Priority is plan allocation order; no instance (pool exhausted)
   * falls back to the vanilla tile in PowerUpAndItemDraw but still
   * grants via its per-sprite seed. */
  for (i = 0; i < s_worldInstN; i++) {
    if (i == s_ejectInst) continue;    /* eject instance is DrawEject's only */
    if (s_worldInst[i].fi == fi)
      return hud_emit_packed(&s_worldInst[i], sx + 8, sy + 7, prio) > 0;
  }
  return 0;
}

/* Eject draw (RichAfterimageEmit, right after the box icon) -- native
 * visibility law: FLIGHT sprite hidden (2x2 dot once dot-ready); SPARKLE
 * sprite hidden t<17 under a filled square (radius 1..16..1, PCOL
 * 0x80-8(t-16) from t17), sprite appears t>=17 under the shrinking
 * square (emitted first, so OAM starvation eats the square); SETTLE 208
 * and BLINK (hidden on alive&2 ticks) draw the sprite, white-strobing
 * while flash is eligible.  The sprite instance was allocated by the
 * packed plan (s_ejectInst/s_ejectSlot, C3 suppression on the raw box
 * fi); dot/square cosmetics draw regardless of that allocation. */
static void RichHudItem_DrawEject(void) {
  uint8_t i;
  if (misc_game_mode != 20) return;
  if (player_current_character != 0u) return;
  hud_plan_build();
  for (i = 0; i < 2u; i++) {
    uint8_t plw = rich_step_eject_plw(i);
    uint8_t phase;
    int fi, cx, cy;
    int32_t wx, wy;
    if (!plw) continue;
    phase = rich_step_eject_phase(i);
    fi = rich_step_plw_hud_frame(plw);
    if (fi < 0) continue;
    rich_step_eject_pos(i, &wx, &wy);
    cx = (int16_t)(uint16_t)((uint16_t)(wx >> 8) - mirror_current_layer1_xpos);
    cy = (int16_t)(uint16_t)((uint16_t)(wy >> 8) - mirror_current_layer1_ypos);
    if (phase == RICH_EJECT_FLIGHT) {               /* native: no sprite */
      if (rich_step_eject_dot(i) && hud_spark_dot(cx, cy)) return;
      continue;                                     /* invisible eject */
    }
    if (phase == RICH_EJECT_SPARKLE) {
      int t = (int)rich_step_eject_sparkle(i), done = 0;
      if (t == 0) { /* landing frame: prim still in flight-dot config */
        if (hud_spark_dot(cx, cy)) return;
        continue;
      }
      if (t >= 17 && (int)i == s_ejectSlot && s_ejectInst >= 0 &&
          hud_emit_packed(&s_worldInst[s_ejectInst], cx, cy, 3u) > 0) done = 1;
      s_sparkPcol = (t < 17) ? 0x80u : (uint8_t)(0x80u - 8u * (uint8_t)(t - 16));
      if (hud_spark_disc(cx, cy, t)) done = 1;   /* sets mode 2 + PCOL */
      if (done) return;
      continue;
    }
    if (phase == RICH_EJECT_BLINK && (rich_step_eject_alive(i) & 2u)) continue;
    if ((int)i == s_ejectSlot && s_ejectInst >= 0 &&
        hud_emit_packed(&s_worldInst[s_ejectInst], cx, cy, 3u) > 0) return;
    /* No instance (pool/suppressed/C3) => nothing drawn; the recollect
     * gate in richter_step.c is the gameplay truth and is unchanged. */
  }
}

/* Upload one packed instance to its planned homes.  Canonical order is
 * identical to hud_emit_packed (groups in order, quad tiles 0..3 incl.
 * blank->ZERO_TILE, single tile 0, blank groups skipped, quadOnly stops
 * after the first group) -- emit and upload MUST stay in lockstep. */
static void hud_upload_packed(HudWorldInst *in) {
  const RichSubFrame *fr;
  int g, ng, idx = 0;
  if (!in || in->fi < 0 || in->fi >= 9) return;
  fr = &items_frames[in->fi];
  ng = (int)fr->groupCount;
  if (ng > RICH_HUD_MAX_GROUPS) ng = RICH_HUD_MAX_GROUPS;
  for (g = 0; g < ng; g++) {
    const RichSubGroup *grp = &fr->groups[g];
    int nt, t;
    if (hud_group_blank(grp)) continue;
    nt = (grp->w == 16u) ? 4 : 1;
    for (t = 0; t < nt && idx < (int)in->nHome; t++, idx++) {
      uint16_t ti = grp->tile[t];
      const uint8_t *src = (ti == RICH_SUB_BLANK_TILE || ti >= 54u)
                               ? RICH_SUB_ZERO_TILE
                               : items_tiles[ti];
      SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(in->home[idx] << 4)),
                    src, 32);
    }
    if (in->quadOnly) break;
    if (idx >= (int)in->nHome) break;
  }
}

/* Mode-20 tile upload (SmwDrawPpuFrame, after RichSub_Upload, before the
 * pager): box frame on span-0 (snapshot fi when the plan was built, else
 * live read), packed world instances, then the sparkle-home pattern
 * (flight dot or solid square).  In strip the snapshot fi is -1, so no
 * bank-1 write is attempted; packed/sparkle homes are bank-0 only. */
void RichHudItem_Upload(void) {
  int fiBox, i;
  if (s_planReady) fiBox = s_planFiBox;
  else if (player_current_character == 0u &&
           player_current_item_box == RICH_HUD_BOX_VALUE)
    fiBox = rich_step_plw_hud_frame(rich_step_box_plw());
  else fiBox = -1;
  if (fiBox >= 0) hud_upload_frame(fiBox);
  for (i = 0; i < s_worldInstN; i++) hud_upload_packed(&s_worldInst[i]);
  if (s_sparkMode == 1u) {
    uint8_t buf[32];
    /* 2x2 dot at tile texels (0..1, 0..1), index 15 -- SNES planar
     * layout: row0 plane bytes 0,1,16,17; row1 bytes 2,3,18,19; pixel x
     * -> bit (7-x).  Entry origin (cx-1,cy-1) puts pixels at
     * (cx-1..cx, cy-1..cy), the native quad.  Do not mix with the
     * centre-texel form (origin cx-4,cy-4). */
    memset(buf, 0, sizeof(buf));
    buf[0] = buf[1] = buf[16] = buf[17] = 0xC0u;
    buf[2] = buf[3] = buf[18] = buf[19] = 0xC0u;
    SmwCopyToVram((uint16_t)(0x6000u +
                             (uint16_t)(RICH_HUD2_SPARKLE_HOME << 4)),
                  buf, 32);
  } else if (s_sparkMode == 2u) {
    uint8_t solid[32];
    int i;
    memset(solid, 0xFF, sizeof(solid));   /* solid index-15 tile (0x5F) */
    SmwCopyToVram((uint16_t)(0x6000u +
                             (uint16_t)(RICH_HUD2_SPARKLE_HOME << 4)),
                  solid, 32);
    for (i = 0; i < s_sparkDiscPatN; i++)
      SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(kSparkDiscHomes[i] << 4)),
                    s_sparkDiscPat[i], 32);
  }
}

/* Mode-14 box icon emit (GameMode0E_ShowOverworld, after bank-04 draws). */
void RichHudItem_DrawOverworld(void) {
  int fi;
  if (misc_game_mode != 14) return;
  RichHudItem_BeginFrame();
  if (!hud_active_plw(&fi)) return;
  (void)hud_emit_frame(fi, RICH_HUD_WIN_CX, RICH_HUD_WIN_CY, 3u);
}

/* ---- mode-14 confined palette + relocation (see block comment above) --- */
#define HUD14_MAX_GROUPS 24
typedef struct Hud14Grp {
  uint16_t home;
  uint8_t is16;
  uint8_t src[4][32];
  uint16_t dest;
} Hud14Grp;
static Hud14Grp s_hud14Grp[HUD14_MAX_GROUPS];
static int s_hud14Row = -1;
static int s_hud14SavedRow = -1;
static uint16_t s_hud14Saved[16];

static void hud14_restore_row(void) {
  int r, k;
  if (s_hud14Row < 0) return;
  r = s_hud14Row;
  if (s_hud14SavedRow == r) {
    for (k = 0; k < 16; k++)
      palettes_palette_mirror[0x80 + r * 16 + k] = s_hud14Saved[k];
    RtlUpdatePalette(&palettes_palette_mirror[0x80 + r * 16],
                     (uint16_t)(0x80 + r * 16), 16);
    s_hud14SavedRow = -1;
  }
  s_hud14Row = -1;
}

static void hud14_take_row(int row, const uint16_t *pal) {
  int k;
  if (s_hud14Row >= 0 && s_hud14Row != row) hud14_restore_row();
  if (s_hud14SavedRow != row) {
    for (k = 0; k < 16; k++)
      s_hud14Saved[k] = palettes_palette_mirror[0x80 + row * 16 + k];
    s_hud14SavedRow = row;
  }
  for (k = 0; k < 16; k++)
    palettes_palette_mirror[0x80 + row * 16 + k] = pal[k];
  RtlUpdatePalette(&palettes_palette_mirror[0x80 + row * 16],
                   (uint16_t)(0x80 + row * 16), 16);
  s_hud14Row = row;
}

static void hud14_resync_ppu_oam(void) {
  memcpy(g_ppu->oam, g_ram + 0x200, 0x200);
  memcpy(g_ppu->highOam, g_ram + 0x400, 0x20);
}

/* Pager-identical 16x16 member computation (rich_vram_pager.c:106). */
static uint16_t hud14_member(uint16_t home, int right, int down) {
  uint16_t c = (uint16_t)(home & 0xFFu);
  int bank = (home >> 8) & 1;
  int r = (c >> 4) & 0xF;
  int col = c & 0xF;
  int ur = r + down;
  int uc = (col + right) & 0xF;
  if (ur > 15) return 0xFFFFu;
  return (uint16_t)(bank * 256 + (ur << 4) + uc);
}

static void hud14_members(uint16_t home, int is16, uint16_t m[4]) {
  if (!is16) {
    m[0] = home; m[1] = home; m[2] = home; m[3] = home;
    return;
  }
  m[0] = hud14_member(home, 0, 0);
  m[1] = hud14_member(home, 1, 0);
  m[2] = hud14_member(home, 0, 1);
  m[3] = hud14_member(home, 1, 1);
  if (m[0] == 0xFFFFu || m[1] == 0xFFFFu || m[2] == 0xFFFFu || m[3] == 0xFFFFu) {
    m[0] = home;
    m[1] = (uint16_t)(home + 1u);
    m[2] = (uint16_t)(home + 16u);
    m[3] = (uint16_t)(home + 17u);
  }
}

static uint16_t hud14_entry_home(int e) {
  return (uint16_t)((((uint16_t)oam_buf[e].flags & 1u) << 8) | oam_buf[e].charnum);
}

void RichHudItem_ExitOverworld(void) {
  int i;
  hud14_restore_row();
  s_hudEntN = 0;
  s_hudPlw = 0u;
  s_worldInstN = 0;
  s_ejectInst = -1;
  s_ejectSlot = -1;
  s_planReady = 0u;
  s_planFiBox = -1;
  s_planBoxPlw = 0u;
  s_sparkN = 0;
  s_sparkMode = 0u;
  s_sparkPcol = 0u;
  for (i = 0; i < RICH_WORLD_MAX_INST; i++) s_worldInst[i].n = 0u;
}

void RichHudItem_FrameMode14(void) {
  int fi = -1, active = 0, e, g, k, row = -1, ngrp = 0, fail = 0;
  uint8_t baseUsed[8];
  uint8_t hudSlot[512];
  uint8_t usedSlot[512];
  if (!g_ppu) return;
  if (misc_game_mode == 14 && s_hudEntN > 0 && s_hudPlw &&
      player_current_character == 0u &&
      player_current_item_box == RICH_HUD_BOX_VALUE) {
    fi = rich_step_plw_hud_frame(s_hudPlw);
    if (fi >= 0) active = 1;
  }
  if (!active) {
    hud14_restore_row();
    s_hudEntN = 0;
    s_hudPlw = 0u;
    return;
  }
  hud_assign_frame(fi);
  memset(hudSlot, 0, sizeof(hudSlot));
  for (g = 0; g < RICH_HUD_MAX_GROUPS; g++) {
    const RichSubFrame *fr = &items_frames[fi];
    const RichSubGroup *grp;
    uint16_t home = s_hudHome[fi][g];
    uint16_t m[4];
    if (g >= (int)fr->groupCount || home == 0xFFFFu) continue;
    grp = &fr->groups[g];
    if (hud_group_blank(grp)) continue;
    hud14_members(home, grp->w == 16u, m);
    for (k = 0; k < 4; k++)
      if (m[k] < 512u) hudSlot[m[k]] = 1u;
  }
  /* Free physical palette row: no visible non-HUD entry may use it. */
  for (e = 0; e < 8; e++) baseUsed[e] = 0u;
  for (e = 0; e < 128; e++) {
    if (oam_buf[e].ypos >= 0xE0u || hud_ent_contains(e)) continue;
    baseUsed[(oam_buf[e].flags >> 1) & 7u] = 1u;
  }
  for (e = 0; e < 8; e++)
    if (!baseUsed[e]) { row = e; break; }
  if (row < 0) fail = 1;
  /* Collect base groups intersecting the HUD span (stash live tiles). */
  memset(usedSlot, 0, sizeof(usedSlot));
  for (e = 0; e < 512; e++) usedSlot[e] = hudSlot[e];
  if (!fail) {
    for (e = 0; e < 128; e++) {
      uint16_t home, m[4];
      int is16, hit = 0, found = -1;
      if (oam_buf[e].ypos >= 0xE0u || hud_ent_contains(e)) continue;
      is16 = (sprites_oamtile_size_buffer[e] & 2u) ? 1 : 0;
      home = hud14_entry_home(e);
      hud14_members(home, is16, m);
      for (k = 0; k < 4; k++) {
        if (m[k] < 512u) usedSlot[m[k]] = 1u;
        if (m[k] < 512u && hudSlot[m[k]]) hit = 1;
      }
      if (!hit) continue;
      for (g = 0; g < ngrp; g++)
        if (s_hud14Grp[g].home == home && s_hud14Grp[g].is16 == (uint8_t)is16)
          found = g;
      if (found >= 0) continue;
      if (ngrp >= HUD14_MAX_GROUPS) { fail = 1; break; }
      s_hud14Grp[ngrp].home = home;
      s_hud14Grp[ngrp].is16 = (uint8_t)is16;
      s_hud14Grp[ngrp].dest = 0xFFFFu;
      for (k = 0; k < 4; k++) {
        if (m[k] < 512u)
          memcpy(s_hud14Grp[ngrp].src[k], &g_ppu->vram[0x6000u + (m[k] << 4)], 32);
        else
          memset(s_hud14Grp[ngrp].src[k], 0, 32);
      }
      ngrp++;
    }
  }
  /* Allocate relocation destinations from unreferenced slots only. */
  if (!fail) {
    int pass, cell;
    for (pass = 0; pass < 2 && !fail; pass++) {
      for (g = 0; g < ngrp; g++) {
        Hud14Grp *gr = &s_hud14Grp[g];
        int want16 = pass == 0;
        if (gr->is16 != want16 || gr->dest != 0xFFFFu) continue;
        if (gr->is16) {
          int foundCell = -1;
          for (cell = 0; cell < 128; cell++) {
            int bank = cell >> 6, ci = cell & 63;
            int r = ((ci >> 3) & 7) * 2, c = (ci & 7) * 2;
            uint16_t o = (uint16_t)(bank * 256 + r * 16 + c);
            if (!usedSlot[o] && !usedSlot[o + 1] && !usedSlot[o + 16] &&
                !usedSlot[o + 17]) { foundCell = o; break; }
          }
          if (foundCell < 0) { fail = 1; break; }
          gr->dest = (uint16_t)foundCell;
          usedSlot[gr->dest] = usedSlot[gr->dest + 1] =
              usedSlot[gr->dest + 16] = usedSlot[gr->dest + 17] = 1u;
        } else {
          int s;
          for (s = 0; s < 512; s++) if (!usedSlot[s]) break;
          if (s >= 512) { fail = 1; break; }
          gr->dest = (uint16_t)s;
          usedSlot[s] = 1u;
        }
      }
    }
  }
  if (fail) {
    /* Hide only the HUD entries in the PPU copy; base art untouched. */
    hud14_restore_row();
    hud14_resync_ppu_oam();
    for (k = 0; k < s_hudEntN; k++) RichVramPager_Hide(s_hudEnt[k]);
    s_hudEntN = 0;
    s_hudPlw = 0u;
    return;
  }
  hud14_take_row(row, items_pal[items_frames[fi].pal]);
  for (g = 0; g < ngrp; g++) {
    Hud14Grp *gr = &s_hud14Grp[g];
    if (gr->is16) {
      SmwCopyToVram((uint16_t)(0x6000u + (gr->dest << 4)), gr->src[0], 32);
      SmwCopyToVram((uint16_t)(0x6000u + ((gr->dest + 1u) << 4)), gr->src[1], 32);
      SmwCopyToVram((uint16_t)(0x6000u + ((gr->dest + 16u) << 4)), gr->src[2], 32);
      SmwCopyToVram((uint16_t)(0x6000u + ((gr->dest + 17u) << 4)), gr->src[3], 32);
    } else {
      SmwCopyToVram((uint16_t)(0x6000u + (gr->dest << 4)), gr->src[0], 32);
    }
  }
  hud_upload_frame(fi);
  hud14_resync_ppu_oam();
  for (e = 0; e < 128; e++) {
    uint16_t home;
    int is16;
    uint8_t *ent;
    if (oam_buf[e].ypos >= 0xE0u || hud_ent_contains(e)) continue;
    is16 = (sprites_oamtile_size_buffer[e] & 2u) ? 1 : 0;
    home = hud14_entry_home(e);
    for (g = 0; g < ngrp; g++) {
      if (s_hud14Grp[g].home == home && s_hud14Grp[g].is16 == (uint8_t)is16) {
        ent = (uint8_t *)g_ppu->oam + e * 4;
        ent[2] = (uint8_t)(s_hud14Grp[g].dest & 0xFFu);
        ent[3] = (uint8_t)((ent[3] & (uint8_t)~1u) |
                           (uint8_t)((s_hud14Grp[g].dest >> 8) & 1u));
        break;
      }
    }
  }
  for (k = 0; k < s_hudEntN; k++)
    RichVramPager_SetPalette(s_hudEnt[k], (uint8_t)row);
  s_hudEntN = 0;
  s_hudPlw = 0u;
}

/* Assign physical CGRAM rows from rows the base game is not using.
 * Priority: body 0, arm 5, rope 6, weapon ids 10..19, ghost fades 30..32.
 * A non-body logical with no free row is hidden, never stealing a base row.
 * Optional RICHTER_PAL_PROBE log for headless headroom checks. */
void RichFixPalette(void) {
  uint8_t baseUsed[8], logicalSeen[8], logicalRow[8];
  uint8_t order[8], norder;
  uint16_t pals[4][16];
  int e, i, j, k, l, oi;
  int assigned = 0, hidden = 0, freeRows = 0;

  if (misc_game_mode != 20 && misc_game_mode != 7) {
    int e, l;
    if (!RichVramPager_InRichterFade()) return;
    if (s_fadeRowValid) {
      /* Fade: re-apply last assignment only. No CGRAM writes (rows already
       * materialised; ScreenFxApply restore owns CGRAM after us). */
      for (e = 0; e < 128; e++) {
        if (oam_buf[e].ypos >= 0xE0 || !RichVramPager_IsSotn(e)) continue;
        l = (oam_buf[e].flags >> 1) & 7;
        if (s_fadeRow[l] != 0xFF) RichVramPager_SetPalette(e, s_fadeRow[l]);
        else if (l != 0) RichVramPager_Hide(e);
      }
      return;
    }
    /* !valid: no normal assignment since load (unreachable after frame 1);
     * fall through to the normal algorithm below. */
  }
  if (!g_richPolicy.palette_pager) return; /* safe mode: no SotN palette writes */

  for (i = 0; i < 8; i++) {
    baseUsed[i] = 0;
    logicalSeen[i] = 0;
    logicalRow[i] = 0xFF;
  }

  /* 1. Palette rows in use by visible base-owned entries. */
  for (e = 0; e < 128; e++) {
    if (oam_buf[e].ypos >= 0xE0) continue;
    if (RichVramPager_IsSotn(e)) continue;
    l = (oam_buf[e].flags >> 1) & 7;
    baseUsed[l] = 1;
  }

  /* 2. SotN logical palettes on screen: the six built-ins plus any id the
   *    weapon layer registered this frame. */
  for (e = 0; e < 128; e++) {
    if (oam_buf[e].ypos >= 0xE0) continue;
    if (!RichVramPager_IsSotn(e)) continue;
    l = (oam_buf[e].flags >> 1) & 7;
    if (l == 0 || l == 1 || l == 2 || l == 3 || l == 6 || l == 7 ||
        (s_palWeaponMask & (uint8_t)(1u << l)))
      logicalSeen[l] = 1;
  }

  /* 3. Body + ghost fade colours (same BGR math as before). */
  for (i = 0; i < 16; i++) pals[0][i] = rich_pal[i];
  for (oi = 1; oi < 4; oi++) {
    for (i = 0; i < 16; i++) {
      uint16_t w = rich_pal[i];
      uint16_t r, g, b;
      if (w == 0x0000) {
        pals[oi][i] = 0;
        continue;
      }
      r = (uint16_t)(w & 31u);
      g = (uint16_t)((w >> 5) & 31u);
      b = (uint16_t)((w >> 10) & 31u);
      if (oi == 1) {
        r = (uint16_t)((r * 11u) / 16u);
        g = (uint16_t)((g * 11u) / 16u);
        b = (uint16_t)((b * 13u) / 16u);
      }
      if (oi == 2) {
        r = (uint16_t)((r * 8u) / 16u);
        g = (uint16_t)((g * 8u) / 16u);
        b = (uint16_t)(((b * 12u) / 16u) + 6u);
        if (b > 31u) b = 31;
      }
      if (oi == 3) {
        r = (uint16_t)((r * 5u) / 16u);
        g = (uint16_t)((g * 5u) / 16u);
        b = (uint16_t)(((b * 10u) / 16u) + 10u);
        if (b > 31u) b = 31;
      }
      pals[oi][i] = (uint16_t)(r | (g << 5) | (b << 10));
    }
  }

  /* 4. Default sources for ids the weapon layer did not claim this frame. */
  if (!(s_palWeaponMask & (1u << 0))) { s_palSrc[0] = pals[0]; s_palPrio[0] = 0; }
  if (!(s_palWeaponMask & (1u << 1))) { s_palSrc[1] = RICH_PAL_0120; s_palPrio[1] = 5; }
  if (!(s_palWeaponMask & (1u << 2))) { s_palSrc[2] = RICH_PAL_0138; s_palPrio[2] = 6; }
  if (!(s_palWeaponMask & (1u << 7))) { s_palSrc[7] = pals[1]; s_palPrio[7] = 30; }
  if (!(s_palWeaponMask & (1u << 6))) { s_palSrc[6] = pals[2]; s_palPrio[6] = 31; }
  if (!(s_palWeaponMask & (1u << 3))) { s_palSrc[3] = pals[3]; s_palPrio[3] = 32; }

  /* 5. Priority order (tiny insertion sort). */
  norder = 0;
  for (l = 0; l < 8; l++)
    if (logicalSeen[l] && s_palSrc[l]) order[norder++] = (uint8_t)l;
  for (i = 1; i < (int)norder; i++) {
    uint8_t key = order[i];
    j = i - 1;
    while (j >= 0 && s_palPrio[order[j]] > s_palPrio[key]) {
      order[j + 1] = order[j];
      j--;
    }
    order[j + 1] = key;
  }

  /* 6. Assign free physical rows in priority order. */
  for (oi = 0; oi < (int)norder; oi++) {
    l = order[oi];
    for (i = 0; i < 8; i++) {
      int taken = 0;
      if (baseUsed[i]) continue;
      for (k = 0; k < 8; k++) if (logicalRow[k] == (uint8_t)i) taken = 1;
      if (!taken) {
        logicalRow[l] = (uint8_t)i;
        break;
      }
    }
  }
  /* Body must stay visible; if every row is base-owned, fall back to row 0. */
  if (logicalSeen[0] && logicalRow[0] == 0xFF) logicalRow[0] = 0;
  for (l = 0; l < 8; l++) s_fadeRow[l] = logicalRow[l];
  s_fadeRowValid = 1;

  /* 7. Materialise assigned rows; restore rows taken last frame. */
  for (i = 0; i < 8; i++) {
    const uint16_t *src = 0;
    for (l = 0; l < 8; l++) {
      if (logicalRow[l] != (uint8_t)i) continue;
      src = s_palSrc[l];
      break;
    }
    if (src) {
      if (!s_palVanillaValid[i]) {
        for (k = 0; k < 16; k++)
          s_palVanilla[i][k] = palettes_palette_mirror[0x80 + i * 16 + k];
        s_palVanillaValid[i] = 1;
      }
      for (k = 0; k < 16; k++)
        palettes_palette_mirror[0x80 + i * 16 + k] = src[k];
      RtlUpdatePalette(&palettes_palette_mirror[0x80 + i * 16],
                       (uint16_t)(0x80 + i * 16), 16);
      s_palTouched[i] = 1;
    } else if (s_palTouched[i]) {
      for (k = 0; k < 16; k++)
        palettes_palette_mirror[0x80 + i * 16 + k] = s_palVanilla[i][k];
      RtlUpdatePalette(&palettes_palette_mirror[0x80 + i * 16],
                       (uint16_t)(0x80 + i * 16), 16);
      s_palTouched[i] = 0;
      s_palVanillaValid[i] = 0;
    }
  }

  /* 8. Point SotN entries at their assigned row; hide a non-body SotN
   *    element that could not get one instead of stealing a base row. */
  for (e = 0; e < 128; e++) {
    if (oam_buf[e].ypos >= 0xE0) continue;
    if (!RichVramPager_IsSotn(e)) continue;
    l = (oam_buf[e].flags >> 1) & 7;
    if (logicalRow[l] != 0xFF)
      RichVramPager_SetPalette(e, logicalRow[l]);
    else if (l != 0) {
      RichVramPager_Hide(e);
      hidden++;
    }
  }
  for (l = 0; l < 8; l++) if (logicalRow[l] != 0xFF) assigned++;
  for (i = 0; i < 8; i++) {
    int used = 0;
    if (baseUsed[i]) continue;
    for (l = 0; l < 8; l++) if (logicalRow[l] == (uint8_t)i) used = 1;
    if (!used) freeRows++;
  }

  /* Optional headless probe (env-gated). */
  {
    static FILE *pf;
    static uint8_t ptried, pon;
    static uint32_t pframe;
    if (!ptried) {
      ptried = 1;
      pon = getenv("RICHTER_PAL_PROBE") != 0;
      if (pon) pf = fopen("pal_w2.csv", "w");
      if (pf) {
        fprintf(pf, "frame,baseMask,seenMask,physMask,assigned,hidden,freeRows\n");
        fflush(pf);
      }
    }
    if (pon && pf) {
      uint8_t bm = 0, sm = 0, pm = 0;
      for (i = 0; i < 8; i++) {
        if (baseUsed[i]) bm |= (uint8_t)(1u << i);
        if (logicalSeen[i]) sm |= (uint8_t)(1u << i);
        if (logicalRow[i] != 0xFF) pm |= (uint8_t)(1u << logicalRow[i]);
      }
      fprintf(pf, "%lu,%02x,%02x,%02x,%d,%d,%d\n",
              (unsigned long)pframe++, (unsigned)bm, (unsigned)sm,
              (unsigned)pm, assigned, hidden, freeRows);
      fflush(pf);
    }
  }
}

static uint8_t clip_named(const char *name) {
  int i;
  for (i = 0; i < RICH_ANIM_CLIP_COUNT; i++) {
    if (rich_clip_names[i].name && strcmp(rich_clip_names[i].name, name) == 0)
      return (uint8_t)i;
  }
  return 0;
}

static void rich_init(void) {
  s_clipStand = clip_named("stand");
  s_clipWalk  = clip_named("walk");
  s_clipRun   = clip_named("run");
  s_clipJump  = clip_named("jump_stand");
  s_clipFall  = clip_named("fall");
  s_clipWhip  = clip_named("whip_stand");
  s_clipCrouchHold = clip_named("crouch_hold"); /* richter_anim.c:388; id 5, richter_fsm.h:46 */
  { RichAnim tmp; rich_anim_start(&tmp, s_clipCrouchHold);
    s_poseCrouchHold = rich_anim_pose(&tmp); } /* scratch: do not disturb s_anim; pose 18 */
  rich_anim_start(&s_anim, s_clipStand);
  s_pose = rich_anim_pose(&s_anim);
  s_ready = 1;
}

/* Minimal clip chooser for the first visible build: no combat, no crouch.
 * SMW keeps its own physics; we only read the results. */
static uint8_t rich_pick_clip(void) {
  int8_t vx = (int8_t)player_xspeed;
  if (s_whipTicks > 0) return s_clipWhip;
  if (player_in_air_flag) {
    int8_t vy = (int8_t)player_yspeed;
    return (vy < 0) ? s_clipJump : s_clipFall;
  }
  if (vx != 0) {
    /* player_xspeed is in 1/16 px per frame, not px: walk peaks at
     * 20 (1.25 px) and run at 36 (2.25 px) -- kHandlePlayerPhysics_DATA_00D535
     * holds 0x14 / 0x24. The old test `vx > 1` was true for every walking
     * speed because 1 px/frame is 16, so all walking selected the run clip. */
    int8_t a = (vx < 0) ? (int8_t)(0 - vx) : vx;
    return (a > 26) ? s_clipRun : s_clipWalk;
  }
  return s_clipStand;
}

void RichPlayerDraw(void) {
  uint8_t want, n, i;
  uint8_t *ent;
  uint8_t *sz;

  if (!s_ready) rich_init();
  RichPolicy_Init();

  if (rich_step_owns() || rich_step_water_lock()) {
    /* M3-B: the FSM owns movement and the clip/pose. Do not let the old
     * vanilla physics clip picker choose jump/run for high jump, blade dash,
     * slide, slide-kick or backflip. The bridge tick has already updated
     * rich_step_pose() for this frame.  In the water overlay the FSM pose is
     * used only while a whip/brandish/subweapon lock is active; vanilla
     * swimming keeps moving the box and the legacy picker handles idle. */
    s_pose = rich_step_pose();
  } else {
    if (s_whipTicks > 0) s_whipTicks--;
    want = rich_pick_clip();
    if (want != s_anim.clip) rich_anim_start(&s_anim, want);
    rich_anim_tick(&s_anim);
    s_pose = rich_anim_pose(&s_anim);
  }

  /* SMW pipe transit (states 5/6/7: enter/exit/shoot-out, smw_00.c:87-102):
   * vanilla owns motion/timers/hide/layer here and the FSM is gated out
   * (player_state!=0, richter_input.c:165), so selection above fell back to
   * the legacy picker and drew a full-size stand/walk/jump pose (42-45px,
   * richter_atlas.c poses 1-19) into a 32px pipe mouth. Force the held
   * crouch pose instead (pose 18, 28px, same ay=63 feet anchor): it fits
   * the mouth, and the existing hide+priority code below still occludes it
   * exactly as today. Draw-only: writes no SMW/FSM state; the picker above
   * intentionally still ticks so post-pipe drawing resumes seamlessly.
   * Guard keys on the clip id (clip_named miss returns 0 = stand). */
  if ((player_current_state == 5 || player_current_state == 6 ||
       player_current_state == 7) && s_clipCrouchHold != 0 &&
      s_poseCrouchHold != 0)
    s_pose = s_poseCrouchHold;

  /* Upload every draw. Level loads, transitions and LoadStripeImage write
   * 0x6000.. and can clobber the pose tiles after they were uploaded; a
   * pose-changed gate leaves stale tiles on screen until the animation moves.
   * 36 tiles x 32 B = 1,152 B per frame, and all of it lands before the PPU
   * renders the frame. */
  RichVramPager_BeforePlayerUpload();
  RichUploadPlayer();

  /* Draw at the box centre (xpos+8); after publish -8 that is FSM origin O
   * again, so the sprite origin is O - mirror.  Keep this in private draw
   * vars: player_on_screen_pos_* are game-logic inputs (sprite platforms,
   * enemy contact, pit fall, camera) and must stay the vanilla box left/top. */
  s_drawX = (int16_t)(player_xpos + 8 - mirror_current_layer1_xpos);
  /* player_ypos is the TOP of the 16x32 player box, so the sole is
   * player_ypos + 32 (note block: smw_02.c:1545 sets py = block_y - 32;
   * platform: smw_00.c:6466 with the probe at py+32, smw_00.c:6438; clip
   * table 6+0x1A = 32, smw_03.c:3410). The pose canvas puts the sole on
   * canvas row 64 and the emitter maps canvas row c to screenY + c - 40
   * (rich_oam_emit.c:153), so the sole lands at screenY + 24. Solving
   * screenY + 24 = py + 32 gives screenY = py + 8. */
  s_drawY = (int16_t)(player_ypos
      + player_relative_yposition_during_screen_shake
      - mirror_current_layer1_ypos + 8);
  /* Vanilla values for everything that is not the Richter sprite. */
  player_on_screen_pos_x = (uint16_t)(player_xpos
      - mirror_current_layer1_xpos);
  player_on_screen_pos_y = (uint16_t)(player_ypos
      + player_relative_yposition_during_screen_shake
      - mirror_current_layer1_ypos);
  /* Falling-whip fix: stash draw-time camera; whip emit runs post-Bank02
   * after vertical scroll advances, and a late mirror read puts the rope
   * below the hand while falling. Emit uses this frame's camera. */
  s_wcamX = mirror_current_layer1_xpos;
  s_wcamY = mirror_current_layer1_ypos;

  rich_ai_tick(rich_step_owns() ? rich_step_state() : 0);

  ent = (uint8_t *)oam_buf + RICH_OAM_FIRST * 4u;
  sz  = sprites_oamtile_size_buffer + RICH_OAM_FIRST;

  n = (uint8_t)RichOam_Emit(s_drawX,
                            s_drawY,
                            s_pose,
                            /* SMW facing is 0 = left, 1 = right (kept on the
                             * FSM facing during a water action lock); the
                             * pack art already faces right, so the emitter
                             * wants the complement of SMW's flag. */
                            (uint8_t)((rich_step_draw_facing() & 1u) ^ 1u),
                            0, RICH_OAM_FIRST, ent, sz, RICH_OAM_MAX);

  for (i = n; i < RICH_OAM_MAX; i++) {
    ent[i * 4 + 1] = 0xF0;
    sz[i] = 0;
  }

  /* Vanilla PlayerDraw parity: honour last frame's hide mask and layer
   * priority (pipes, GotCape, chained platforms). 0x7F/0xFF = all tiles;
   * 0x63 hides vanilla's main body tiles (spared bits are blank).  OAM
   * priority 0x10 (layer_priority 1/2) renders behind BG1/BG2 pixels in
   * this PPU, so vertical pipes / shoot-out / horizontal-visible phase are
   * occluded by the pipe body; 0x30 stays for layer_priority >= 3. */
  {
    uint8_t h7 = (uint8_t)(player_hide_player_tile_flags & 0x7Fu);
    if (h7 == 0x7Fu || h7 == 0x63u) {
      for (i = 0; i < n; i++) { ent[i * 4 + 1] = 0xF0; sz[i] = 0; }
    }
    if (player_current_layer_priority) {
      uint8_t pr = (player_current_layer_priority >= 3) ? 0x30u : 0x10u;
      for (i = 0; i < n; i++)
        ent[i * 4 + 3] = (uint8_t)((ent[i * 4 + 3] & ~0x30u) | pr);
    }
  }

  /* Tag the player window (entries 64..73) as SotN-owned so the VRAM pager
   * relocates base sprites away from the body tiles instead of letting them
   * read Richter pixels. */
  {
    uint8_t ti;
    for (ti = 0; ti < n && ti < RICH_OAM_MAX; ti++)
      RichVramPager_Tag((int)(RICH_OAM_FIRST + ti));
  }
  RichVramPager_SnapshotWindow((int)RICH_OAM_FIRST, (int)RICH_OAM_MAX);

  /* Ghost emit is post-Bank02 (RichAfterimageEmit) so AllocFree is valid;
   * this function does capture/publish (rich_ai_tick) + player only. */

  /* Publish the size codes now. The game compiles oam_buf_ext from the size
   * buffer at points that are not guaranteed to follow PlayerDraw (the level
   * prep and title paths do not), which shows a new pose with the previous
   * pose's sizes for one frame. Idempotent: it only re-reads the buffer. */
  CompressOamEntExt();
}

/* ---- Flame whip emitted particles (BP_20 flames + BP_EMBERS embers) -----
 * File statics for the emit/finish pair below. s_flameFrame is hoisted from
 * RichWhipEmit (C14); s_flamePhase is captured pre-increment there and used
 * by rich_flame_finish to register RICH_PAL_0170[phase] at priority 26. */
static uint32_t s_flameFrame;
static uint8_t s_flamePhase;
static uint8_t s_flameEnt[RICH_FLAME_MAX];
static uint8_t s_emberEnt[RICH_FLAME_MAX_EMBER];
static int s_flameEntN, s_emberEntN;
static const uint16_t kEmberRow[16] = { 0u, RICH_EMBER_WORD };
static const uint16_t kFlameHome[4] = { 0x160u, 0x162u, 0x164u, 0x166u };

/* Claim high-half entries (rope already claimed descending from 127, so
 * flames continue lower and land in front; embers last, C8) for visible
 * particles. Edge-hidden particles consume no slot (whip_hidden style).
 * Entry indices are stashed for rich_flame_finish's palette rewrite. */
static void rich_flame_emit(int32_t ox, int32_t oy)
{
  uint8_t idx[128];
  int i, nalloc, vis, written;
  s_flameEntN = 0;
  s_emberEntN = 0;
  if (RichSub_FlameHomeBlocked()) return; /* C3: never draw over live crash/Ag art */
  vis = 0;
  for (i = 0; i < RICH_FLAME_MAX; i++) {
    int sx, sy, x0, y0;
    if (!RichFlame_SlotActive(i)) continue;
    sx = (int)((RichFlame_SlotFx(i) - ox) >> 16) + (int)s_drawX;
    sy = (int)((RichFlame_SlotFy(i) - oy) >> 16) + (int)s_drawY;
    x0 = sx - 8;
    y0 = sy - 10;
    if (x0 < 0 || x0 + 16 > 256 || y0 < 0 || y0 >= 224) continue;
    vis++;
  }
  if (vis > 0 && (!RichVramPager_BossStripActive() || RichVramPager_StripCaptureActive())) { /* flame quads are
    bank-1 homes 0x160..: skip write+stash in strip rooms unless strip
    capture is live (tiles arrive via RAM capture; VRAM bank 1 is still
    never written). Embers below, home 0x54 bank 0, still draw either way;
    when captured the entries are visible, so AllocLow/High (ypos==0xF0
    scan) cannot recycle them this frame and rich_flame_finish's palette
    hide remains a clean fallback. */
    nalloc = RichOam_AllocHigh(idx, vis);
    written = 0;
    for (i = 0; i < RICH_FLAME_MAX && written < nalloc; i++) {
      int sx, sy, x0, y0, f;
      if (!RichFlame_SlotActive(i)) continue;
      sx = (int)((RichFlame_SlotFx(i) - ox) >> 16) + (int)s_drawX;
      sy = (int)((RichFlame_SlotFy(i) - oy) >> 16) + (int)s_drawY;
      x0 = sx - 8;
      y0 = sy - 10;
      if (x0 < 0 || x0 + 16 > 256 || y0 < 0 || y0 >= 224) continue;
      f = (int)(RichFlame_SlotT(i) >> 1);
      if (f > 7) f = 7;
      RichOam_WriteEx(idx[written], sx - 8, sy - 10, kFlameHome[f >> 1],
                      0u, 3u, (f & 1) ? RICH_OAM_FLIP_H : 0u, 1u);
      s_flameEnt[s_flameEntN++] = idx[written];
      written++;
    }
  }
  vis = 0;
  for (i = 0; i < RICH_FLAME_MAX_EMBER; i++) {
    int sx, sy;
    if (!RichFlame_SlotActiveEmber(i)) continue;
    sx = (int)((RichFlame_SlotFxEmber(i) - ox) >> 16) + (int)s_drawX;
    sy = (int)((RichFlame_SlotFyEmber(i) - oy) >> 16) + (int)s_drawY;
    if (sx < 0 || sx + 1 > 256 || sy < 0 || sy >= 224) continue;
    vis++;
  }
  if (vis > 0) {
    nalloc = RichOam_AllocHigh(idx, vis);
    written = 0;
    for (i = 0; i < RICH_FLAME_MAX_EMBER && written < nalloc; i++) {
      int sx, sy;
      if (!RichFlame_SlotActiveEmber(i)) continue;
      sx = (int)((RichFlame_SlotFxEmber(i) - ox) >> 16) + (int)s_drawX;
      sy = (int)((RichFlame_SlotFyEmber(i) - oy) >> 16) + (int)s_drawY;
      if (sx < 0 || sx + 1 > 256 || sy < 0 || sy >= 224) continue;
      RichOam_WriteEx(idx[written], sx, sy, RICH_FLAME_EMBER_HOME,
                      0u, 3u, 0u, 0u);
      s_emberEnt[s_emberEntN++] = idx[written];
      written++;
    }
  }
}

/* Whip/arm emit (PACKING Bank2): feed from bridge segs, stashed draw-time
 * camera (s_wcamX/Y, falling fix), arm in lows / rope in highs. */
void RichWhipEmit(void) {
  int32_t fx[15], fy[15], step = 0, aim = 0, arm_frame = 0;
  int32_t ax = 0, ay = 0, af = 1, fr = 0;
  int32_t ox = 0, oy = 0;
  int live, armLive, flameLive;
  RichWhipEmitSeg segs[15];
  RichWhipEmitArm arm;
  RichWhipEmitLog log;
  int i;
  live = rich_step_whip_segs(fx, fy, &step, &aim, &arm_frame);
  armLive = rich_step_whip_arm(&ax, &ay, &af, &fr);
  flameLive = rich_step_whip_flame();
  /* Body-relative mapping: subtract the tick's origin, then pass the body's
   * screen origin as a negative camera so emit lands segments at
   * player_on_screen + (seg - origin). This cannot drift from the drawn
   * sprite during falls or vertical scroll. */
  rich_whip_bridge_origin(&ox, &oy);
  for (i = 0; i < 15; i++) {
    segs[i].fx = fx[i] - ox;
    segs[i].fy = fy[i] - oy;
    segs[i].palette = flameLive ? 0x160u : 0x138u;
    segs[i].opacity = 0x80u;
    segs[i].blend = 0u;
  }
  arm.active = armLive ? 1u : 0u;
  arm.facing = (int8_t)af;
  arm.x_q16 = ax - ox;
  arm.y_q16 = ay - oy;
  arm.frame = (uint8_t)fr;
  {
    uint8_t wf[128];
    int wi;
    for (wi = 0; wi < 128; wi++)
      wf[wi] = (uint8_t)(((uint8_t *)oam_buf)[wi * 4 + 1] == 0xF0);
    {
      if (flameLive) {
        uint8_t phase = (uint8_t)((s_flameFrame >> 2) % 5u); /* 4 frames/phase, engine whipFirePhase */
        /* Bible-crash beam also uses logical id 2 and draws after the whip
         * (RichSub_Draw) -- last-wins if both are ever active (practically
         * mutually exclusive due to the crash lock). */
        RichPal_Register(RICH_WHIP_EMIT_PAL_ROPE, RICH_PAL_0160[phase], 6u);
      }
      s_flamePhase = (uint8_t)(((s_flameFrame >> 2) + 1u) & 1u); /* C14: pre-increment */
      s_flameFrame++;
    }
    RichWhipEmit_Step(live ? segs : (const RichWhipEmitSeg *)0,
                      armLive ? &arm : (const RichWhipEmitArm *)0,
                      (int16_t)(-s_drawX),
                      (int16_t)(-s_drawY),
                      (uint8_t)((rich_step_draw_facing() & 1u) ^ 1u),
                      (uint8_t *)oam_buf, sprites_oamtile_size_buffer, &log);
    /* The whip/arm emitter only writes entries that were free (ypos 0xF0);
     * tag the ones it filled so the VRAM pager treats their tiles as SotN. */
    for (wi = 0; wi < 128; wi++)
      if (wf[wi] && ((uint8_t *)oam_buf)[wi * 4 + 1] != 0xF0)
        RichVramPager_Tag(wi);
    rich_flame_emit(ox, oy); /* after rope; palette finished in rich_flame_finish */
  }
}

/* Whip/arm upload: previous accepted layout — rope 2 tiles at 0x6240,
 * arm 42 tiles at 0x6280 (Bank1). Session19 bytes only. */
void RichWhipUpload(void) {
  int t;
  SmwCopyToVram(0x6240u, RICH_ROPE_TILES[0], 32);
  SmwCopyToVram(0x6250u, RICH_ROPE_TILES[1], 32);
  RichVramPager_MarkSotnSlot(36);
  RichVramPager_MarkSotnSlot(37);
  for (t = 0; t < 42; t++) {
    SmwCopyToVram((uint16_t)(0x6280u + t * 0x10u), RICH_ARM_TILES[t], 32);
    RichVramPager_MarkSotnSlot(40 + t);
  }
}

/* ---- E31 player blink overlay (crash items) ------------------------------
 * Re-emits the current body pose into free low OAM entries between the whip
 * claim and the weapon draws, then finishes their palette ids after the
 * ghost loop (dynamic spare scan; the session19 additive composite in
 * palette space, 2 spatial groups).  Envelope/octant state: rich_blink.c. */
static uint8_t s_blinkIdx[10], s_blinkBand[10], s_blinkSector[10], s_blinkN;
static uint16_t s_blinkWords[2][16];

static int blink_is_idx(int e, int n) {
  int i;
  for (i = 0; i < n; i++)
    if (s_blinkIdx[i] == (uint8_t)e) return 1;
  return 0;
}

static void rich_blink_claim(void) {
  uint8_t tmpEnt[40], tmpSz[10];
  uint8_t idx[10];
  uint8_t h7;
  uint16_t gn, i, visCount = 0, n, j;
  int emitFacing, minX = 0, maxX = 0, minY = 0, maxY = 0, first = 1;
  s_blinkN = 0;
  if (!RichBlink_AnyActive() || s_pose == 0) return;
  h7 = (uint8_t)(player_hide_player_tile_flags & 0x7Fu);
  if (h7 == 0x7Fu || h7 == 0x63u) return; /* flashes hide with the body */
  emitFacing = (rich_step_draw_facing() & 1u) ^ 1u;
  gn = RichOam_Emit(s_drawX, s_drawY, s_pose, (uint8_t)emitFacing,
                    0, 0, tmpEnt, tmpSz, 10);
  for (i = 0; i < gn; i++)
    if (tmpEnt[i * 4u + 1u] != 0xF0u) visCount++;
  if (visCount == 0) return;
  for (i = 0; i < gn; i++) {
    int x9, x, y, w;
    if (tmpEnt[i * 4u + 1u] == 0xF0u) continue;
    x9 = (int)tmpEnt[i * 4u] | ((int)(tmpSz[i] & 1u) << 8);
    x = (x9 >= 256) ? x9 - 512 : x9;
    if (x < -64) x = -64;
    if (x > 320) x = 320;
    y = (int)tmpEnt[i * 4u + 1u];
    w = (tmpSz[i] & 2u) ? 16 : 8;
    if (first) {
      minX = x; maxX = x + w - 1; minY = y; maxY = y + w - 1; first = 0;
    } else {
      if (x < minX) minX = x;
      if (x + w - 1 > maxX) maxX = x + w - 1;
      if (y < minY) minY = y;
      if (y + w - 1 > maxY) maxY = y + w - 1;
    }
  }
  n = (uint16_t)RichOam_AllocLow(idx, (int)visCount);
  if (n == 0) return;
  {
    int bboxCx = minX + (maxX - minX) / 2;
    int bboxCy = minY + (maxY - minY) / 2;
    int denomY = maxY - minY;
    int hw = (maxX - minX + 1) / 2;
    int hh = (maxY - minY + 1) / 2;
    if (denomY < 1) denomY = 1;
    j = 0;
    for (i = 0; i < gn && j < n; i++) {
      uint8_t *dst;
      int x9, x, y, is16, cx, cy, band, dx, dy, adx, ady, above, geo, sector;
      int k;
      if (tmpEnt[i * 4u + 1u] == 0xF0u) continue;
      dst = (uint8_t *)oam_buf + (uint16_t)idx[j] * 4u;
      for (k = 0; k < 4; k++) dst[k] = tmpEnt[i * 4u + (uint16_t)k];
      sprites_oamtile_size_buffer[idx[j]] = (uint8_t)(tmpSz[i] & 3u);
      RichVramPager_Tag((int)idx[j]);
      if (player_current_layer_priority) {
        uint8_t pr = (player_current_layer_priority >= 3) ? 0x30u : 0x10u;
        dst[3] = (uint8_t)((dst[3] & ~0x30u) | pr);
      }
      is16 = (tmpSz[i] & 2u) ? 1 : 0;
      x9 = (int)tmpEnt[i * 4u] | ((int)(tmpSz[i] & 1u) << 8);
      x = (x9 >= 256) ? x9 - 512 : x9;
      if (x < -64) x = -64;
      if (x > 320) x = 320;
      y = (int)tmpEnt[i * 4u + 1u];
      cx = x + (is16 ? 8 : 4);
      cy = y + (is16 ? 8 : 4);
      band = ((cy - minY) * 8) / denomY;
      if (band < 0) band = 0;
      if (band > 7) band = 7;
      dx = cx - bboxCx;
      dy = cy - bboxCy;
      adx = (dx < 0) ? -dx : dx;
      ady = (dy < 0) ? -dy : dy;
      above = (ady * hw >= adx * hh) ? 1 : 0;
      if (dx < 0 && dy < 0) geo = above ? 0 : 7;
      else if (dx >= 0 && dy < 0) geo = above ? 1 : 2;
      else if (dx >= 0 && dy >= 0) geo = above ? 4 : 3;
      else geo = above ? 5 : 6;
      sector = (emitFacing == 1) ? ((1 - geo) & 7) : geo;
      s_blinkIdx[j] = idx[j];
      s_blinkBand[j] = (uint8_t)band;
      s_blinkSector[j] = (uint8_t)sector;
      j++;
    }
    s_blinkN = (uint8_t)j;
  }
}

static void rich_blink_finish(void) {
  static const uint8_t kPref[7] = { 7u, 3u, 6u, 5u, 4u, 2u, 1u };
  uint8_t nB, used = 0u, palId[2], nId = 0u, keyArr[10];
  uint8_t cnt[2];
  uint32_t sumAdd[2][3];
  uint16_t avgAdd[2][3];
  int pinwheel, e, i, g, ch;
  if (s_blinkN == 0) return;
  nB = s_blinkN;
  s_blinkN = 0; /* every exit below leaves the claim consumed */
  for (e = 0; e < 128; e++) {
    if (oam_buf[e].ypos >= 0xE0u) continue;
    if (!RichVramPager_IsSotn(e)) continue;
    if (blink_is_idx(e, (int)nB)) continue;
    if (hud_ent_contains(e)) continue;
    used = (uint8_t)(used | (uint8_t)(1u << ((oam_buf[e].flags >> 1) & 7u)));
  }
  for (i = 0; i < 7 && nId < 2u; i++)
    if (!(used & (uint8_t)(1u << kPref[i]))) palId[nId++] = kPref[i];
  if (nId == 0) {
    for (i = 0; i < (int)nB; i++) {
      oam_buf[s_blinkIdx[i]].ypos = 0xF0u;
      sprites_oamtile_size_buffer[s_blinkIdx[i]] = 0u;
    }
    return;
  }
  pinwheel = RichBlink_AnyPinwheel();
  cnt[0] = cnt[1] = 0u;
  for (i = 0; i < (int)nB; i++) {
    uint8_t key;
    if (nId == 1u) key = 0u;
    else if (pinwheel) key = (s_blinkSector[i] >= 4u) ? 1u : 0u;
    else key = (s_blinkBand[i] >= 4u) ? 1u : 0u;
    keyArr[i] = key;
    cnt[key] = (uint8_t)(cnt[key] + 1u);
  }
  for (g = 0; g < 2; g++)
    for (ch = 0; ch < 3; ch++) { sumAdd[g][ch] = 0u; avgAdd[g][ch] = 0u; }
  for (i = 0; i < (int)nB; i++) {
    uint16_t add[3];
    RichBlink_EntryAdd((int)s_blinkBand[i], (int)s_blinkSector[i], add);
    for (ch = 0; ch < 3; ch++)
      sumAdd[keyArr[i]][ch] += add[ch];
  }
  for (g = 0; g < (int)nId; g++) {
    int c;
    if (cnt[g] == 0u) continue;
    for (ch = 0; ch < 3; ch++)
      avgAdd[g][ch] = (uint16_t)(sumAdd[g][ch] / cnt[g]);
    s_blinkWords[g][0] = 0u;
    for (c = 1; c < 16; c++) {
      uint16_t w = rich_pal[c];
      uint16_t r = (uint16_t)(w & 31u);
      uint16_t gr = (uint16_t)((w >> 5) & 31u);
      uint16_t b = (uint16_t)((w >> 10) & 31u);
      uint16_t nr = (uint16_t)(r + avgAdd[g][0]);
      uint16_t ng = (uint16_t)(gr + avgAdd[g][1]);
      uint16_t nb = (uint16_t)(b + avgAdd[g][2]);
      if (nr > 31u) nr = 31u;
      if (ng > 31u) ng = 31u;
      if (nb > 31u) nb = 31u;
      s_blinkWords[g][c] = (uint16_t)(nr | (ng << 5) | (nb << 10));
    }
    RichPal_Register(palId[g], s_blinkWords[g], 25u);
  }
  for (i = 0; i < (int)nB; i++) {
    uint8_t ent = s_blinkIdx[i];
    oam_buf[ent].flags =
        (uint8_t)((oam_buf[ent].flags & (uint8_t)~0x0Eu) |
                  (uint8_t)((uint8_t)palId[keyArr[i]] << 1));
  }
}

/* ---- Grand Cross washed body copies (verify2 D.2, Option A) -------------
 * During GC steps 2-3 (post-blink), re-emit the body pose into free low
 * OAM entries ahead of RichSub_Draw so copies sit over the column core;
 * finished after rich_blink_finish with a single paler (toward-white)
 * palette row at prio 24. Gated off while blink is active (blink copies
 * already cover the body) and in step 4 (wash whiteout covers it). */
static uint8_t  s_washIdx[10];
static uint16_t s_washWords[16];
static uint8_t  s_washN;

/* RICH_WASH_RESERVE_CORE: 1 = fund copies + full 42-cell column core or
 * skip copies entirely; 0 = copies first (default; see rich_wash_claim). */
#define RICH_WASH_RESERVE_CORE 0

static int rich_wash_ent_contains(int e, int n)
{
  int i;
  for (i = 0; i < n; i++)
    if (s_washIdx[i] == (uint8_t)e) return 1;
  return 0;
}

static void rich_wash_claim(void)
{
  uint8_t tmpEnt[40], tmpSz[10], idx[10];
  uint16_t gn, i, visCount = 0, n, j;
  uint8_t h7;
  s_washN = 0;
  if (!RichCrossC_BodyCopyActive() || RichBlink_AnyActive() || s_pose == 0) return;
  h7 = (uint8_t)(player_hide_player_tile_flags & 0x7Fu);
  if (h7 == 0x7Fu || h7 == 0x63u) return;          /* flashes hide with body */
  gn = RichOam_Emit(s_drawX, s_drawY, s_pose,
                    (uint8_t)((rich_step_draw_facing() & 1u) ^ 1u),
                    0, 0, tmpEnt, tmpSz, 10);        /* identical to blink */
  for (i = 0; i < gn; i++) if (tmpEnt[i * 4u + 1u] != 0xF0u) visCount++;
  if (!visCount) return;
  /* Reserve knob (verify3 C4): when enabled, skip copies entirely
   * unless the remaining free lows can fund the copies AND a full
   * 42-cell column core. Default OFF: in mid-density rooms the
   * pillar foot may still notch (centre-out protects the centre);
   * enable only if T+150 captures show the notch dominating the
   * bleached-body read. AllocLow is scan-only: nothing claimed yet. */
#if RICH_WASH_RESERVE_CORE
  { uint8_t probe[64]; int fr = RichOam_AllocLow(probe, 64);
    if (fr < (int)visCount + RICH_CROSSC_COL_CORE_CAP) return; }
#endif
  n = (uint16_t)RichOam_AllocLow(idx, (int)visCount);
  if (n < visCount) return;   /* all-or-nothing: no fragmented copies */
  j = 0;
  for (i = 0; i < gn && j < n; i++) {
    uint8_t *dst;
    int k;
    if (tmpEnt[i * 4u + 1u] == 0xF0u) continue;
    dst = (uint8_t *)oam_buf + (uint16_t)idx[j] * 4u;
    for (k = 0; k < 4; k++) dst[k] = tmpEnt[i * 4u + (uint16_t)k];
    sprites_oamtile_size_buffer[idx[j]] = (uint8_t)(tmpSz[i] & 3u);
    RichVramPager_Tag((int)idx[j]);
    if (player_current_layer_priority) {             /* blink verbatim */
      uint8_t pr = (player_current_layer_priority >= 3) ? 0x30u : 0x10u;
      dst[3] = (uint8_t)((dst[3] & ~0x30u) | pr);
    }
    s_washIdx[j] = idx[j];
    j++;
  }
  s_washN = (uint8_t)j;
}

static void rich_wash_finish(void)
{
  static const uint8_t kPref[3] = { 7u, 1u, 2u };
  uint8_t nW = s_washN, used = 0u; int id = -1, e, i, ch, c;
  if (!nW) return;
  s_washN = 0;                                       /* consumed on every exit */
  for (e = 0; e < 128; e++) {                        /* blink-finish scan */
    if (oam_buf[e].ypos >= 0xE0u) continue;
    if (!RichVramPager_IsSotn(e)) continue;
    if (rich_wash_ent_contains(e, (int)nW)) continue; /* own stash */
    if (hud_ent_contains(e)) continue;
    used = (uint8_t)(used | (uint8_t)(1u << ((oam_buf[e].flags >> 1) & 7u)));
  }
  for (i = 0; i < 3; i++) if (!(used & (uint8_t)(1u << kPref[i]))) { id = kPref[i]; break; }
  if (id < 0) { /* hide copies (blink no-id path) */
    for (i = 0; i < (int)nW; i++) {
      oam_buf[s_washIdx[i]].ypos = 0xF0u;
      sprites_oamtile_size_buffer[s_washIdx[i]] = 0u;
    }
    return;
  }
  s_washWords[0] = 0u;
  for (c = 1; c < 16; c++) {
    uint16_t w = rich_pal[c]; uint16_t out = 0u;
    for (ch = 0; ch < 3; ch++) {
      uint16_t v = (uint16_t)((w >> (5 * ch)) & 31u);
      v = (uint16_t)(v + (uint16_t)(((31u - v) * 128u + 127u) / 255u)); /* ~50% toward white */
      out = (uint16_t)(out | (uint16_t)(v << (5 * ch)));
    }
    s_washWords[c] = (uint16_t)((w & 0x8000u) | out);
  }
  RichPal_Register((uint8_t)id, s_washWords, 24u);
  for (i = 0; i < (int)nW; i++)
    oam_buf[s_washIdx[i]].flags =
      (uint8_t)((oam_buf[s_washIdx[i]].flags & (uint8_t)~0x0Eu) |
                (uint8_t)(((uint8_t)id) << 1));
}

static int flame_ent_contains(int e, int n)
{
  int i;
  for (i = 0; i < n; i++)
    if (s_flameEnt[i] == (uint8_t)e) return 1;
  return 0;
}

static int ember_ent_contains(int e, int n)
{
  int i;
  for (i = 0; i < n; i++)
    if (s_emberEnt[i] == (uint8_t)e) return 1;
  return 0;
}

/* Dynamic palette-id finish for flames/embers (C7): runs before
 * rich_blink_finish at BOTH RichAfterimageEmit exits, so flame entries
 * never reach the tail holding placeholder pal 0. Consumes the stashed
 * entry counts on every exit. Spares are taken in blink preference order:
 * flames first (prio 26, RICH_PAL_0170[s_flamePhase]), embers second
 * (prio 27, kEmberRow); with only one spare embers are hidden, with none
 * both are hidden. HUD entries still hold placeholder 0 here and are not
 * special-cased (id 0 is outside the preference list). */
static void rich_flame_finish(void)
{
  static const uint8_t kPref[7] = { 7u, 3u, 6u, 5u, 4u, 2u, 1u };
  int nF = s_flameEntN, nE = s_emberEntN;
  uint8_t used = 0u;
  int e, i, idF = -1, idE = -1;
  if (nF == 0 && nE == 0) return;
  s_flameEntN = 0;
  s_emberEntN = 0; /* every exit below leaves the claim consumed */
  for (e = 0; e < 128; e++) {
    if (oam_buf[e].ypos >= 0xE0u) continue;
    if (!RichVramPager_IsSotn(e)) continue;
    if (flame_ent_contains(e, nF) || ember_ent_contains(e, nE)) continue;
    used = (uint8_t)(used | (uint8_t)(1u << ((oam_buf[e].flags >> 1) & 7u)));
  }
  for (i = 0; i < 7; i++) {
    if (used & (uint8_t)(1u << kPref[i])) continue;
    if (nF > 0 && idF < 0) idF = kPref[i];
    else if (nE > 0 && idE < 0) idE = kPref[i];
    if (idF >= 0 && (nF == 0 || idE >= 0)) break;
    if (nF == 0 && idE >= 0) break;
  }
  if (idF >= 0) {
    RichPal_Register((uint8_t)idF, RICH_PAL_0170[s_flamePhase], 26u);
    for (i = 0; i < nF; i++) {
      uint8_t ent = s_flameEnt[i];
      oam_buf[ent].flags =
          (uint8_t)((oam_buf[ent].flags & (uint8_t)~0x0Eu) |
                    (uint8_t)((uint8_t)idF << 1));
    }
  } else {
    for (i = 0; i < nF; i++) {
      oam_buf[s_flameEnt[i]].ypos = 0xF0u;
      sprites_oamtile_size_buffer[s_flameEnt[i]] = 0u;
    }
  }
  if (idE >= 0) {
    RichPal_Register((uint8_t)idE, kEmberRow, 27u);
    for (i = 0; i < nE; i++) {
      uint8_t ent = s_emberEnt[i];
      oam_buf[ent].flags =
          (uint8_t)((oam_buf[ent].flags & (uint8_t)~0x0Eu) |
                    (uint8_t)((uint8_t)idE << 1));
    }
  } else {
    for (i = 0; i < nE; i++) {
      oam_buf[s_emberEnt[i]].ypos = 0xF0u;
      sprites_oamtile_size_buffer[s_emberEnt[i]] = 0u;
    }
  }
}

/* Post-Bank02 ghost emission (SNES_PSX_DESIGN SS4-SS5): high-half free
 * set from RichOam_AllocHigh, assigned reversed (g0=E1 front gets lowest
 * slice of that set, g2=E3 back highest; same entry set as before),
 * actual plan count (4-9/ghost), tileBase 0 (player
 * tiles shared, 0 ghost VRAM).  New renderer (g_new_ppu): palette 0 (body
 * row) + per-entry RichPpuGhost_Set(r0/b0/blend) side-channel tags for
 * visible entries only (hidden ypos=0xF0 skipped: evaluator uint8 row wrap
 * would spuriously capture top-edge pixels), blended in PpuDrawWholeLine.
 * Old renderer: ghost palette rows 7/6/3 by r0 (rich_ai_ghost_pal). */
void RichAfterimageEmit(void) {
  uint8_t idx[27], nfree = 0, off = 0, g, gmax;
  uint8_t tmpEnt[40], tmpSz[10];
  /* Clear the frozen-frame snapshot on every emit entry: the sole caller
   * (GameMode14_InLevel) only runs this on live frames, so pause/message
   * frames (emit skipped entirely) keep the previous snapshot for
   * RichAfterimage_RetagForFrozenFrame, while early returns below and
   * normal no-ghost frames leave no stale snapshot to retag from. */
  s_ghostSnapCnt = 0;
  if (!s_ready) return;
  if (misc_game_mode != 20) return;
  /* Item-window icon claims low entries before weapon effects flood them;
   * its palette id is finished at the tail, after whip/weapons/ghosts have
   * claimed theirs.  The icon shows even when the FSM does not own the
   * player (shadow mode), matching the vanilla status-bar draw. */
  RichHudItem_DrawIcon20();
  RichHudItem_DrawEject();
  /* Water overlay (rich_step_water) emits whip/subweapon effects the same
   * way owned frames do, while vanilla SMW keeps controlling the swim. */
  if (!rich_step_owns() && !rich_step_water()) { RichHudItem_Finish20(); return; }
  RichWhipEmit(); /* whip first */
  RichCrossC_DrawFront(); /* GC front beam claims lows ahead of body
                             copies: native front beam is topmost */
  rich_blink_claim(); /* E31 overlay claims lows ahead of weapons */
  rich_wash_claim(); /* GC washed body copies claim lows ahead of weapons */
  RichSub_Draw(); /* weapon effects claim low entries, ghosts keep highs */
  nfree = (uint8_t)RichOam_AllocHigh(idx, 27);
  if (nfree == 0) { rich_flame_finish(); rich_blink_finish(); rich_wash_finish(); RichHudItem_Finish20(); return; }
  gmax = g_richPolicy.ghost_max;
  if (gmax > RICH_AI_GHOSTS) gmax = RICH_AI_GHOSTS;
  for (g = 0; g < gmax; g++) {
    uint16_t gn, j, k;
    int16_t gx, gy;
    uint8_t emitFacing, pal;
    if (s_aiGhost[g].pose == 0) continue;
    gx = (int16_t)(s_aiGhost[g].x + 8 - mirror_current_layer1_xpos);
    gy = (int16_t)(s_aiGhost[g].y +
        player_relative_yposition_during_screen_shake -
        mirror_current_layer1_ypos + 8);
    if (gx < -48 || gx > 304 || gy < -48 || gy > 264) continue;
    pal = g_new_ppu ? 0u : rich_ai_ghost_pal(s_aiGhost[g].r0, s_aiGhost[g].b0);
    emitFacing = s_aiGhost[g].facingLeft ? 1u : 0u;
    gn = RichOam_Emit(gx, gy, s_pose, emitFacing,
                      0, 0, tmpEnt, tmpSz, (uint16_t)g_richPolicy.ghost_entries);
    if (gn > (uint16_t)(nfree - off)) gn = (uint16_t)(nfree - off);
    for (j = 0; j < gn; j++) {
      uint8_t entIdx = idx[(uint16_t)(nfree - 1 - (off + j))];
      uint8_t *dst = (uint8_t *)oam_buf + (uint16_t)entIdx * 4u;
      for (k = 0; k < 4; k++) dst[k] = tmpEnt[j * 4 + k];
      dst[3] = (uint8_t)(dst[3] | ((uint16_t)pal << 1));
      sprites_oamtile_size_buffer[entIdx] = (uint8_t)(tmpSz[j] & 3u);
      RichVramPager_Tag((int)entIdx);
      if (g_new_ppu && dst[1] != 0xF0) { /* dst[1] is ypos (OamEnt order) */
        RichGhostSnap *sn;
        RichPpuGhost_Set(g_ppu, (int)entIdx, s_aiGhost[g].r0,
                         s_aiGhost[g].b0, s_aiGhost[g].blend);
        if (s_ghostSnapCnt < 27u) {
          sn = &s_ghostSnap[s_ghostSnapCnt++];
          sn->entry = entIdx;
          sn->oam[0] = dst[0]; sn->oam[1] = dst[1];
          sn->oam[2] = dst[2]; sn->oam[3] = dst[3];
          sn->r0 = s_aiGhost[g].r0; sn->b0 = s_aiGhost[g].b0;
          sn->blend = s_aiGhost[g].blend;
        }
      }
    }
    off = (uint8_t)(off + gn);
    if (off >= nfree) break;
  }
  rich_flame_finish();
  rich_blink_finish();
  rich_wash_finish();
  RichHudItem_Finish20();
}

/* Frozen frames (pause/message/Richter fade) skip PlayerDraw and emit, but
 * the ghost OAM still draws while RichPpuGhost_ClearAll (frame start) has
 * wiped the tags: ghosts would pop to opaque body colour.  Re-apply the
 * snapshot tags whose OAM bytes are unchanged, mirroring
 * RichVramPager_RetagPreviousFrame; Set is idempotent, and emit entry
 * resets the snapshot so stale sets cannot retag.  Called from
 * SmwDrawPpuFrame right after RichVramPager_RetagPreviousFrame. */
void RichAfterimage_RetagForFrozenFrame(void) {
  int i;
  if (!g_new_ppu || !g_ppu) return;
  if (!flag_pause && !misc_display_message &&
      !RichVramPager_InRichterFade()) return;
  if (misc_game_mode != 20 && misc_game_mode != 7 &&
      !RichVramPager_InRichterFade()) return;
  for (i = 0; i < (int)s_ghostSnapCnt; i++) {
    RichGhostSnap *sn = &s_ghostSnap[i];
    if (memcmp((const uint8_t *)oam_buf + (uint16_t)sn->entry * 4u,
               sn->oam, 4) == 0)
      RichPpuGhost_Set(g_ppu, (int)sn->entry, sn->r0, sn->b0, sn->blend);
  }
}

void RichUploadPlayer(void) {
  uint16_t foot, slot;
  uint16_t ord[64];
  uint8_t plan[RICH_VRAM_SLOTS];
  uint8_t nOrd, o, k, eff;
  const RichPose *rp;

  if (!s_ready || s_pose == 0) return;
  if (misc_game_mode != 20 && misc_game_mode != 7 &&
      !RichVramPager_InRichterFade()) return;

  if (!s_palDone) {
    RichFixPalette();
    s_palDone = 1;
  }

  eff = (s_pose == RICH_OAM_ALIAS_FROM) ? (uint8_t)RICH_OAM_ALIAS_TO : s_pose;
  rp = &rich_poses[eff - 1];

  foot = RichOam_UploadPlan(s_pose, 0, plan, RICH_VRAM_SLOTS);
  if (foot > RICH_VRAM_SLOTS) foot = RICH_VRAM_SLOTS;

  /* ordinal -> atlas tile id, first appearance over the pose's OAM cells
   * (same order RichOam_UploadPlan uses) */
  nOrd = 0;
  for (o = 0; o < rp->oamCount && nOrd < 64; o++) {
    uint16_t t = rich_oam[rp->oamFirst + o].tile;
    uint8_t seen = 0;
    for (k = 0; k < nOrd; k++) {
      if (ord[k] == t) { seen = 1; break; }
    }
    if (!seen) ord[nOrd++] = t;
  }

  for (slot = 0; slot < foot; slot++) {
    uint8_t idx = plan[slot];
    const uint8_t *src = (idx == 0xFF || idx >= nOrd)
        ? kZeroTile : rich_tiles[ord[idx]];
    SmwCopyToVram((uint16_t)(RICH_VRAM_BASE + slot * 0x10u), src, 32);
    RichVramPager_MarkSotnSlot((int)slot);
  }

  s_uploaded = s_pose; /* statistics only */
  RichWhipUpload(); /* Bank2 whip/arm tiles, every draw tail */
}

#endif /* RICHTER_PORT */
