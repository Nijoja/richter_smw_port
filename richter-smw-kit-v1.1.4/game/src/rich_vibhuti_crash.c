/* rich_vibhuti_crash.c - Vibhuti crash (id 24) spark controller + clouds.
 *
 * Tick-exact transcription of session19 engine.js updateCrashVibhuti
 * (8712-8812) + updateVibhutiCrashCloud (8818-8866) == native
 * DEC ric/2F8E8.c:845-941 (E46) and :790-838 (E47), as specified by
 * research_w11_vibhuti.md SS2.4/SS5/SS6 with verify_w11_vibhuti.md
 * corrections C4/C5/C8/C9/C10 applied.  Whole file is RICHTER_PORT-only.
 *
 * Timeline (press = C, the Tick call whose out->spawn_crash == 24):
 *   BP54 delay 18 -> E46 step 0 at C+17 (shared sweep timer reset there);
 *   step-1 ticks C+18.. : unk7E parity quirk spawns spark #k at C+17+2k
 *   (k=1..48, C+19..C+113), spawned on the even-unk7E tick only while
 *   live < 8; spark delay 16 is decremented in the shared body on the
 *   spawn tick itself (fallthrough), so spark spawned at s expires,
 *   without moving, at s+15 and writes the pending-cloud stash
 *   (pos + facingLeft = !(vx > 0)); shared static sweep timer increments
 *   every step-1/step-2 tick, SFX 0x672 when timer % 8 == 0 (13 plays,
 *   C+25+8k).  Last expiry C+128 -> step 3 -> latch via
 *   rich_fsm_crash_latch at C+129 (FSM exits C+130); cloud step 0s run
 *   expiry+1 (factory miss-tick skip), so the last cloud is born in the
 *   C+129 step-0 phase AFTER the controller latched/died -- the pending
 *   stash therefore outlives the controller slot (verify C9).
 *   Clouds draw 39 ticks (step 0 pose 1, then 38 step-1 ticks), poses
 *   1..13 x 3 ticks, die on unk7C reaching 39 with no move/hit that
 *   tick; the last cloud dies C+168, ~38 ticks after the latch.
 *
 * Damage: sparks have NO hitbox in native/oracle (E46 never calls
 * RicSetSubweaponParams; hitboxState stays 0) -- do not invent one.
 * Clouds carry the crash-24 params: +-8 px box, per-cloud invuln 32,
 * hit through RichSub_DamageRect (live SMW sprites; the FSM training
 * dummy is honoured first, Agunea projectileHit order, for harnesses).
 * Containers/blocks stay the documented Agunea stub gap (no call here).
 *
 * RNG: self-contained copy of the BIOS LCG (seed 1, state =
 * state*0x41C64E6D + 0x3039, out = (state >> 16) & 0x7FFF), drawn ONLY
 * by spark spawns (angle, magnitude) and cloud step 0s (angle) -- 144
 * draws per full crash, in tick order.  This is a second stream beside
 * Agunea's (both seed 1): held-switch interleaving diverges from the
 * oracle single stream, the accepted dual-stream delta (research SS6).
 * Trig uses rich_agunea_math_tables.h (RICH_AG_RCOS/RSIN, same
 * round(cos*0x1000) table as RV rcosF/rsinF) through local wrappers.
 *
 * Clock: Tick is called once per gameplay tick after the FSM, so all
 * scheduling counts Tick calls (s_now); the `tick` argument is stored
 * for diagnostics only.  Pause therefore freezes implicitly.
 *
 * Render (see header for wiring order):
 *   - Sparks: 1x1 white prim -> hand-built 8x8 tile, single index-15
 *     pixel at the tile top-left (native corner anchor), logical
 *     palette id 4 (index 15 = white under Ag/VibhutiN/dagger_pal[0]/
 *     axe_pal[0], pale under axe parity-1; this module never registers
 *     id 4 -- precondition: Draw runs after RichAgDraw_Frame, verify C13).
 *   - Clouds: vibhuti_frames[pose+1] groups at the centre pivot,
 *     HFLIP when facingLeft (research D5), logical palette id 5 =
 *     synthesised row from vibhuti_pal[0] (native 0x19E grey ramp,
 *     weight 0.75 at VIB_CLOUD_LIFT 10) registered at prio 11 ONLY on
 *     frames where >= 1 cloud entry is actually emitted (verify:
 *     never grey-out Agunea's white row unconditionally; if Agunea is
 *     live the same frame its white-phase entries take the cloud row
 *     for that frame -- documented cosmetic edge).
 *   - OAM (low pool 0..63 via RichOam_AllocLow/RichOam_WriteEx):
 *     reservation policy sparks > clouds (the crash-only slice of
 *     verify C4's shards > sparks > clouds-newest-fill; shards belong
 *     to the normal wave).  Sparks (<= 8) emit first; clouds then fill
 *     the remainder newest-born first, WHOLE clouds only: a cloud's
 *     emittable (non-blank, valid-home, on-screen) groups are counted
 *     first and emitted only if that many low entries are free, else
 *     the whole cloud is dropped (counters below).  Peak gross is
 *     140 group records / 117 emit-ready (verify C4) vs <= 64 pool.
 *   - VRAM: time-multiplex of the Agunea cell pool (only one weapon
 *     live at a time).  Builder assigns the 40 unique 16x16 quads to
 *     Agunea's cell enumeration (bank-0 rows 6..14 even cols, 39 usable
 *     after skipping the 0xE0 line-single cell, + bank-1 cell 0),
 *     the 37 unique 8x8 singles + 1 spark tile to the lowest free
 *     slots, all inside slots 0x52..0x1E9 -- the HUD icon span
 *     0x1EA..0x1FF is EXCLUDED (verify C5; RichHudItem_Upload runs
 *     after RichSub_Upload and owns it) and Agunea line slots
 *     0xE0/0xE1 are reserved, plus Vibhuti-normal solid homes
 *     0xF0/0xF1.  Upload overwrites the shared cells
 *     after Agunea's upload and only while Count() > 0; when inactive
 *     Agunea tiles stay valid.  Ag-live + Vib-live same frame shows
 *     Vib tiles on Ag entries (documented held-switch edge).
 */
#ifdef RICHTER_PORT
#include "rich_vibhuti_crash.h"

#include <string.h>

#include "rich_agunea_math_tables.h"
#include "rich_oam_alloc.h"
#include "rich_palette.h"
#include "rich_subweapon.h"
#include "rich_vram_pager.h"
#include "rich_bible_normal.h"
#include "rich_subweapon_art.h"
#include "richter_sfx.h"
#include "richter_step.h"

/* SmwCopyToVram(uint16, const uint8*, int) lives in common_rtl.c
 * (declared in smw_rtl.h); same local-prototype pattern as Agunea draw
 * to keep this TU free of the SMW mirror headers. */
void SmwCopyToVram(uint16_t vram_addr, const uint8_t *src, int n);

#define VIB_Q16            65536
#define VIB_CTRL_SLOTS     2      /* crash lock serialises; headroom slot */
#define VIB_MAX_SPARKS     9
#define VIB_CLOUD_SLOTS    32     /* 20 concurrent by cadence +overlap */
#define VIB_BP54_DELAY     17     /* step 0 at press+17 (delay 18 factory) */
#define VIB_SPAWN_TOTAL    48     /* unk80 >= 0x30 */
#define VIB_SPAWN_LIVE_MAX 8      /* ext.timer < 8 gate */
#define VIB_SPARK_DELAY    16     /* 0x10, decremented on the spawn tick */
#define VIB_GRAVITY_QTR    16384  /* RV_FIX_QUARTER = 0.25 px/t^2 */
#define VIB_CLOUD_TICKS    39     /* unk7C >= 39 dies */
#define VIB_CLOUD_BOX      8      /* +-8 hitbox */
#define VIB_CLOUD_NFI      32     /* defOf(24).nfi */
#define VIB_PAL_CLOUD      5u     /* synthesised from vibhuti_pal[0] 0x19E, prio 11 */
#define VIB_PAL_SPARK      4u     /* index 15 white/pale under all id-4 rows */
#define VIB_PRIO           3u

typedef struct VibSpark {
  int32_t posX, posY;   /* Q16 world px */
  int32_t vx, vy;       /* Q16 px/tick */
  int32_t delay;        /* fuse ticks remaining */
  uint8_t hidden;
  uint8_t pad[3];
} VibSpark;

typedef struct VibCtrl {
  uint8_t  active;
  uint8_t  step;        /* 0 ready, 1 spawning, 2 draining, 3 latch-due */
  uint8_t  hasPend;     /* pending-cloud stash valid (survives death) */
  uint8_t  pendFacingLeft;
  uint8_t  spawned;     /* unk80 */
  int16_t  live;        /* ext.timer: visible sparks */
  uint16_t unk7E;       /* parity spawn counter */
  uint32_t readyTick;   /* s_now of step 0 */
  uint32_t pendReadyTick; /* s_now of cloud step 0 (expiry+1) */
  int32_t  pendX, pendY;  /* shared-ext stash at spark expiry (Q16) */
  VibSpark sparks[VIB_MAX_SPARKS];
} VibCtrl;

typedef struct VibCloud {
  uint8_t  active;
  uint8_t  facingLeft;
  uint8_t  pose;        /* 1..13 */
  uint8_t  animCur;     /* 0..12 */
  uint8_t  poseTimer;   /* 3 ticks per pose */
  uint8_t  unk7C;       /* step-1 tick counter, dies at 39 */
  uint8_t  invuln;      /* per-cloud, nFI 32 */
  uint8_t  pad;
  int32_t  posX, posY;  /* Q16 world px (centre) */
  int32_t  vx, vy;      /* Q16 px/tick */
  uint32_t bornSeq;     /* newest-first draw order */
} VibCloud;

static VibCtrl  s_ctrl[VIB_CTRL_SLOTS];
static VibCloud s_cloud[VIB_CLOUD_SLOTS];
static uint32_t s_rng;
static uint32_t s_sweepTimer;   /* native static crashVibhutiTimer */
static uint32_t s_now;          /* Tick-call clock */
static uint32_t s_tickParam;    /* last tick argument (diagnostic) */
static uint32_t s_seq;
static int32_t  s_playerX, s_playerY; /* Q16, last Tick snapshot */
static int32_t  s_viewX, s_viewY;     /* px, last Tick camera snapshot */
static uint8_t  s_readyFlag;

/* ---- VRAM layout cache -------------------------------------------------- */

#define VIB_SLOT_LO   0x52u   /* (RICH_SUB_HOME_FIRST - 0x6000) / 16 */
#define VIB_SLOT_HI   0x1E9u  /* HUD span 0x1EA..0x1FF excluded (C5) */
#define VIB_SLOT_COUNT (VIB_SLOT_HI - VIB_SLOT_LO + 1u)
#define VIB_MAX_UNIQ_QUAD 64
#define VIB_MAX_UNIQ_SINGLE 64

static uint8_t  s_occ[VIB_SLOT_COUNT];
static uint16_t s_quadHome[15][16];
static uint16_t s_singleHome[15][16];
static uint16_t s_uniqQuadTile[VIB_MAX_UNIQ_QUAD][4];
static uint16_t s_uniqQuadHome[VIB_MAX_UNIQ_QUAD];
static int      s_uniqQuadCount;
static uint16_t s_uniqSingleTile[VIB_MAX_UNIQ_SINGLE];
static uint16_t s_uniqSingleHome[VIB_MAX_UNIQ_SINGLE];
static int      s_uniqSingleCount;
static uint16_t s_sparkHome;
static int      s_layoutReady;

/* 1x1 spark tile: one index-15 pixel at tile top-left (row 0, col 0).
 * SNES 4bpp planar row-interleaved: plane0 byte0, plane1 byte1,
 * plane2 byte16, plane3 byte17 all set (0x80) -> index 15.
 * Index 15 is white (0x7FFF) under Ag/VibhutiN/dagger_pal[0]/axe_pal[0]
 * and pale (0x6AF7) under axe parity-1 rows; no id-4 registration. */
static const uint8_t s_sparkTile[32] = {
  0x80,0x80, 0,0, 0,0, 0,0, 0,0, 0,0, 0,0, 0,0,
  0x80,0x80, 0,0, 0,0, 0,0, 0,0, 0,0, 0,0, 0,0
};

/* Cloud palette row synthesised from vibhuti_pal[0] (native 0x19E grey
 * ramp): native E47 is BLEND_TRANSP|BLEND_ADD, opacity 0x60, i.e.
 * out = min(31, bg + texel*0x60/128) per channel (2F8E8.c:816-820;
 * 4B758.c:295-319). SNES OBJ has no per-sprite additive, so evaluate the
 * formula at a fixed reference backdrop VIB_CLOUD_LIFT (10/31) and draw
 * the result opaque (Holy-crash/Bible-crash synthesised-row precedent).
 * (3t+2)>>2 == round(0.75t). Retune: LIFT only (see verify report S2). */
#define VIB_CLOUD_LIFT 10u
static uint16_t s_vibCloudPal[16];
static uint8_t  s_vibCloudPalReady;

static void vib_build_cloud_pal(void)
{
  int i;
  if (s_vibCloudPalReady) return;
  s_vibCloudPal[0] = 0;
  for (i = 1; i < 16; i++) {
    uint16_t w = vibhuti_pal[0][i];
    int r = (int)(w & 31u);
    int g = (int)((w >> 5) & 31u);
    int b = (int)((w >> 10) & 31u);
    r = (int)VIB_CLOUD_LIFT + ((3 * r + 2) >> 2); if (r > 31) r = 31;
    g = (int)VIB_CLOUD_LIFT + ((3 * g + 2) >> 2); if (g > 31) g = 31;
    b = (int)VIB_CLOUD_LIFT + ((3 * b + 2) >> 2); if (b > 31) b = 31;
    s_vibCloudPal[i] = (uint16_t)(r | (g << 5) | (b << 10));
  }
  s_vibCloudPalReady = 1u;
}

/* ---- per-frame draw diagnostics (internal counters) --------------------- */

static int s_lastEntries;
static int s_lastDropped;        /* wanted entries shed (budget) */
static int s_lastDroppedClouds;  /* whole clouds shed */

/* ---- RNG + trig (self-contained copies, see header comment) ------------- */

static uint16_t vib_rng_next(void)
{
  s_rng = (uint32_t)(s_rng * 0x41C64E6Du + 0x3039u);
  return (uint16_t)((s_rng >> 16) & 0x7FFFu);
}

static int32_t vib_rcos(int32_t a)
{
  a &= 0xFFF;
  return (int32_t)RICH_AG_RCOS[a];
}

static int32_t vib_rsin(int32_t a)
{
  a &= 0xFFF;
  return (int32_t)RICH_AG_RSIN[a];
}

/* ---- layout builder ----------------------------------------------------- */

static int vib_group_blank(const RichSubGroup *grp)
{
  if (grp->flags & RICH_SUB_F_BLANK) return 1;
  if (grp->w == 16 && grp->h == 16)
    return grp->tile[0] == RICH_SUB_BLANK_TILE &&
           grp->tile[1] == RICH_SUB_BLANK_TILE &&
           grp->tile[2] == RICH_SUB_BLANK_TILE &&
           grp->tile[3] == RICH_SUB_BLANK_TILE;
  return grp->tile[0] == RICH_SUB_BLANK_TILE;
}

/* Next 2x2 cell home in the Agunea enumeration: bank-0 cells (rows
 * 6,8,10,12,14, even cols; the row-14 col-0 cell at 0xE0 holds the
 * Agunea line singles and is skipped), then bank-1 cells (rows 0..14
 * step 2).  Homes past VIB_SLOT_HI (HUD span) are never returned. */
static uint16_t vib_next_quad_home(int *cell)
{
  while (*cell < 40) {
    int c = (*cell)++;
    uint16_t home = (uint16_t)((6 + (c / 8) * 2) * 16 + (c % 8) * 2);
    if (home == 0xE0u) continue;
    if (home < VIB_SLOT_LO || home > VIB_SLOT_HI) continue;
    return home;
  }
  while (*cell < 40 + 64) {
    int c = (*cell)++ - 40;
    uint16_t home = (uint16_t)(0x100u + (uint16_t)(((c / 8) * 2) * 16 + (c % 8) * 2));
    if (home < VIB_SLOT_LO || home > VIB_SLOT_HI) continue;
    return home;
  }
  return 0xFFFFu;
}

static void vib_mark_quad(uint16_t home)
{
  static const uint16_t kOff[4] = { 0u, 1u, 16u, 17u };
  int k;
  for (k = 0; k < 4; k++) {
    uint16_t s = (uint16_t)(home + kOff[k]);
    if (s >= VIB_SLOT_LO && s <= VIB_SLOT_HI) s_occ[s - VIB_SLOT_LO] = 1u;
  }
}

static void vib_build_layout(void)
{
  int f, g, cell, cursor, k;

  if (s_layoutReady) return;
  memset(s_occ, 0, sizeof(s_occ));
  s_occ[0xE0u - VIB_SLOT_LO] = 1u;  /* Agunea line-single homes reserved */
  s_occ[0xE1u - VIB_SLOT_LO] = 1u;
  s_occ[0xF0u - VIB_SLOT_LO] = 1u;  /* Vibhuti normal solid homes */
  s_occ[0xF1u - VIB_SLOT_LO] = 1u;
  { int hs;
    for (hs = (int)RICH_HUD2_FIRST; hs <= (int)RICH_HUD2_SPARKLE_HOME; hs++)
      s_occ[hs - (int)VIB_SLOT_LO] = 1u;   /* HUD world span 0x56..0x5F: never */
  }
  memset(s_quadHome, 0xFF, sizeof(s_quadHome));
  memset(s_singleHome, 0xFF, sizeof(s_singleHome));
  s_uniqQuadCount = 0;
  s_uniqSingleCount = 0;
  s_sparkHome = 0xFFFFu;
  cell = 0;

  /* Pass 1: unique 16x16 quads (40 expected, deduped by tile quad). */
  for (f = 2; f < 15; f++) {
    const RichSubFrame *fr = &vibhuti_frames[f];
    int ng = (int)fr->groupCount;
    if (!fr->groups) continue;
    if (ng > 16) ng = 16;
    for (g = 0; g < ng; g++) {
      const RichSubGroup *grp = &fr->groups[g];
      uint16_t home = 0xFFFFu;
      int found = -1;
      if (vib_group_blank(grp)) continue;
      if (grp->w != 16 || grp->h != 16) continue;
      for (k = 0; k < s_uniqQuadCount; k++) {
        if (s_uniqQuadTile[k][0] == grp->tile[0] &&
            s_uniqQuadTile[k][1] == grp->tile[1] &&
            s_uniqQuadTile[k][2] == grp->tile[2] &&
            s_uniqQuadTile[k][3] == grp->tile[3]) {
          found = k;
          break;
        }
      }
      if (found >= 0) {
        home = s_uniqQuadHome[found];
      } else {
        if (s_uniqQuadCount >= VIB_MAX_UNIQ_QUAD) continue;
        home = vib_next_quad_home(&cell);
        if (home == 0xFFFFu) continue;
        s_uniqQuadTile[s_uniqQuadCount][0] = grp->tile[0];
        s_uniqQuadTile[s_uniqQuadCount][1] = grp->tile[1];
        s_uniqQuadTile[s_uniqQuadCount][2] = grp->tile[2];
        s_uniqQuadTile[s_uniqQuadCount][3] = grp->tile[3];
        s_uniqQuadHome[s_uniqQuadCount] = home;
        s_uniqQuadCount++;
        vib_mark_quad(home);
      }
      s_quadHome[f][g] = home;
    }
  }

  /* Pass 2: unique 8x8 singles (37 expected) in lowest free slots. */
  cursor = (int)VIB_SLOT_LO;
  for (f = 2; f < 15; f++) {
    const RichSubFrame *fr = &vibhuti_frames[f];
    int ng = (int)fr->groupCount;
    if (!fr->groups) continue;
    if (ng > 16) ng = 16;
    for (g = 0; g < ng; g++) {
      const RichSubGroup *grp = &fr->groups[g];
      uint16_t home = 0xFFFFu;
      int found = -1;
      if (vib_group_blank(grp)) continue;
      if (grp->w != 8 || grp->h != 8) continue;
      for (k = 0; k < s_uniqSingleCount; k++) {
        if (s_uniqSingleTile[k] == grp->tile[0]) {
          found = k;
          break;
        }
      }
      if (found >= 0) {
        home = s_uniqSingleHome[found];
      } else {
        if (s_uniqSingleCount >= VIB_MAX_UNIQ_SINGLE) continue;
        while (cursor <= (int)VIB_SLOT_HI && s_occ[cursor - (int)VIB_SLOT_LO])
          cursor++;
        if (cursor > (int)VIB_SLOT_HI) continue;
        home = (uint16_t)cursor++;
        s_occ[home - VIB_SLOT_LO] = 1u;
        s_uniqSingleTile[s_uniqSingleCount] = grp->tile[0];
        s_uniqSingleHome[s_uniqSingleCount] = home;
        s_uniqSingleCount++;
      }
      s_singleHome[f][g] = home;
    }
  }

  /* Spark solid single: next free slot after the cloud singles. */
  while (cursor <= (int)VIB_SLOT_HI && s_occ[cursor - (int)VIB_SLOT_LO])
    cursor++;
  if (cursor <= (int)VIB_SLOT_HI) {
    s_sparkHome = (uint16_t)cursor;
    s_occ[cursor - (int)VIB_SLOT_LO] = 1u;
  }
  s_layoutReady = 1;
}

/* ---- public reset / attempt --------------------------------------------- */

void RichVibhutiC_Reset(void)
{
  memset(s_ctrl, 0, sizeof(s_ctrl));
  memset(s_cloud, 0, sizeof(s_cloud));
  s_rng = 1u;
  s_sweepTimer = 0;
  s_now = 0;
  s_tickParam = 0;
  s_seq = 0;
  s_playerX = 0;
  s_playerY = 0;
  s_viewX = 0;
  s_viewY = 0;
  s_layoutReady = 0;
  s_vibCloudPalReady = 0u;  /* force cloud palette rebuild */
  s_uniqQuadCount = 0;
  s_uniqSingleCount = 0;
  s_sparkHome = 0xFFFFu;
  memset(s_quadHome, 0xFF, sizeof(s_quadHome));
  memset(s_singleHome, 0xFF, sizeof(s_singleHome));
  memset(s_occ, 0, sizeof(s_occ));
  s_lastEntries = 0;
  s_lastDropped = 0;
  s_lastDroppedClouds = 0;
  s_readyFlag = 1u;
}

void RichVibhutiC_OnAttempt(void)
{
  /* Documented no-op (see header): no pre-guard RNG draw exists for the
   * Vibhuti crash.  Lazy-init only, so an attempt-hook call before the
   * first Reset/Tick can never leave stale state behind. */
  if (!s_readyFlag) RichVibhutiC_Reset();
}

int RichVibhutiC_Count(void)
{
  int i, n = 0;
  for (i = 0; i < VIB_CTRL_SLOTS; i++) {
    if (s_ctrl[i].active) n++;
    if (s_ctrl[i].hasPend) n++;
  }
  for (i = 0; i < VIB_CLOUD_SLOTS; i++)
    if (s_cloud[i].active) n++;
  return n;
}

/* ---- damage -------------------------------------------------------------- */

/* FSM training dummy (harness parity with Agunea projectileHit): strict
 * AABB of the +-8 cloud box vs the dummy box on the tick the cloud is
 * invuln-free.  Sets the cloud's invuln 32 on a hit. */
static int vib_cloud_dummy_hit(RichFsm *fsm, VibCloud *c, int32_t cx, int32_t cy)
{
  int32_t x0, y0, x1, y1, ex0, ey0, ex1, ey1;
  if (!fsm || !fsm->enemy_enabled || fsm->enemy_dead ||
      !fsm->enemy_hitbox_state)
    return 0;
  x0 = cx - VIB_CLOUD_BOX;
  y0 = cy - VIB_CLOUD_BOX;
  x1 = cx + VIB_CLOUD_BOX;
  y1 = cy + VIB_CLOUD_BOX;
  ex0 = (fsm->enemy_cx >> 16) - (int32_t)fsm->enemy_half_w;
  ey0 = (fsm->enemy_bottom >> 16) - 2 * (int32_t)fsm->enemy_half_h;
  ex1 = (fsm->enemy_cx >> 16) + (int32_t)fsm->enemy_half_w;
  ey1 = (fsm->enemy_bottom >> 16);
  if (x0 < ex1 && x1 > ex0 && y0 < ey1 && y1 > ey0) {
    if (fsm->enemy_hp > 0u) fsm->enemy_hp = (uint8_t)(fsm->enemy_hp - 1u);
    fsm->enemy_flash = 12u;
    if (fsm->enemy_hp == 0u) fsm->enemy_dead = 1u;
    c->invuln = (uint8_t)VIB_CLOUD_NFI;
    return 1;
  }
  return 0;
}

/* rvOffCameraKill box (strict): screen px outside kills clouds; sparks
 * and the controller are KEEP_ALIVE_OFFCAMERA and never culled. */
static int vib_offscreen(int32_t sx, int32_t sy)
{
  return sx > 288 || sx < -32 || sy > 256 || sy < -16;
}

/* ---- tick ---------------------------------------------------------------- */

void RichVibhutiC_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick)
{
  int i;
  int spawnCrash;

  if (!s_readyFlag) RichVibhutiC_Reset();
  s_now++;
  s_tickParam = tick;
  if (out) {
    s_playerX = out->x_q16;
    s_playerY = out->y_q16;
  }
  rich_step_camera(&s_viewX, &s_viewY);
  spawnCrash = (out && out->spawn_crash == RICH_VIBHUTI_C_CRASH_ID);

  /* Phase 1: per-cloud invuln decrement (pre-existing clouds only; born
   * this tick in phase 4 are untouched, matching the oracle order). */
  for (i = 0; i < VIB_CLOUD_SLOTS; i++)
    if (s_cloud[i].active && s_cloud[i].invuln > 0u) s_cloud[i].invuln--;

  /* Phase 2: cloud updates, newest-born first (oracle reverse order).
   * Selection loop over bornSeq, pool is tiny. */
  {
    uint32_t lastSeq = 0xFFFFFFFFu;
    int guard;
    for (guard = 0; guard < VIB_CLOUD_SLOTS; guard++) {
      VibCloud *best = NULL;
      uint32_t bestSeq = 0;
      int32_t cx, cy, sx, sy;
      for (i = 0; i < VIB_CLOUD_SLOTS; i++) {
        VibCloud *c = &s_cloud[i];
        if (!c->active) continue;
        if (c->bornSeq >= lastSeq) continue;
        if (!best || c->bornSeq > bestSeq) {
          best = c;
          bestSeq = c->bornSeq;
        }
      }
      if (!best) break;
      lastSeq = bestSeq;
      /* E47 step 1: ageing precedes movement; reaching 39 dies with no
       * move and no hit test that tick. */
      best->unk7C++;
      if (best->unk7C >= VIB_CLOUD_TICKS) {
        best->active = 0u;
        continue;
      }
      best->posX += best->vx;
      best->posY += best->vy;
      if (--best->poseTimer == 0) {
        best->animCur++;
        if (best->animCur > 12u) best->animCur = 0u;
        best->pose = (uint8_t)(best->animCur + 1u);
        best->poseTimer = 3u;
      }
      cx = best->posX >> 16;
      cy = best->posY >> 16;
      sx = cx - s_viewX;
      sy = cy - s_viewY;
      if (vib_offscreen(sx, sy)) {   /* culled: no hit test this tick */
        best->active = 0u;
        continue;
      }
      if (best->invuln == 0u) {
        if (!vib_cloud_dummy_hit(fsm, best, cx, cy) &&
            RichSub_DamageRectKind((int16_t)cx, (int16_t)cy,
                               (int16_t)VIB_CLOUD_BOX,
                               (int16_t)VIB_CLOUD_BOX,
                               RICH_SUB_DMG_CRASH) > 0)
          best->invuln = (uint8_t)VIB_CLOUD_NFI;
      }
    }
  }

  /* Phase 3: controller updates in slot order.  Step 1 spawn block,
   * then the shared body exactly once (fallthrough semantics: the tick
   * that flips step 1 -> 2 mid-spawn still runs the body once). */
  for (i = 0; i < VIB_CTRL_SLOTS; i++) {
    VibCtrl *ct = &s_ctrl[i];
    int j;
    if (!ct->active) continue;
    if (ct->step == 0) continue;        /* step 0 runs in phase 4 */
    if (ct->step == 3) {
      /* Latch tick: controller dies but its pending stash is retained
       * for this tick's phase-4 cloud step 0 (verify C9). */
      if (fsm) rich_fsm_crash_latch(fsm);
      ct->active = 0u;
      continue;
    }
    if (ct->step == 1) {
      ct->unk7E++;
      if ((ct->unk7E & 1u) == 0u && ct->live < VIB_SPAWN_LIVE_MAX) {
        VibSpark *sp = NULL;
        ct->live++;
        ct->spawned++;
        if (ct->spawned >= VIB_SPAWN_TOTAL) ct->step = 2u;
        for (j = 0; j < VIB_MAX_SPARKS; j++) {
          if (ct->sparks[j].hidden) {
            sp = &ct->sparks[j];
            break;
          }
        }
        /* live < 8 with 9 prims guarantees a hidden slot; the guard
         * only prevents the native unconditional deref (verify C6). */
        if (sp) {
          int32_t angle, magnitude;
          sp->posX = s_playerX;
          sp->posY = s_playerY - (24 * VIB_Q16);
          angle = (int32_t)(vib_rng_next() % 0x200u) + 0x300;
          magnitude = (int32_t)(vib_rng_next() % 24u) + 0x20;
          sp->vx = vib_rcos(angle) * magnitude;
          sp->vy = -vib_rsin(angle) * magnitude;
          sp->hidden = 0u;
          sp->delay = VIB_SPARK_DELAY;
        }
      }
    }
    /* Shared body (step-1 fallthrough + step 2). */
    s_sweepTimer++;
    if ((s_sweepTimer % 8u) == 0u)
      RichSfxPlay((uint16_t)RICH_VIBHUTI_C_SFX_SWEEP);
    for (j = 0; j < VIB_MAX_SPARKS; j++) {
      VibSpark *sp = &ct->sparks[j];
      if (sp->hidden) continue;
      if (--sp->delay == 0) {
        sp->hidden = 1u;
        ct->live--;
        ct->pendX = sp->posX;
        ct->pendY = sp->posY;
        ct->pendFacingLeft = (sp->vx > 0) ? 0u : 1u;
        ct->hasPend = 1u;
        ct->pendReadyTick = s_now + 1u;   /* factory miss-tick skip */
      } else {
        sp->posX += sp->vx;
        sp->posY += sp->vy;
        sp->vy += VIB_GRAVITY_QTR;
      }
    }
    if (ct->step == 2 && ct->live == 0) ct->step = 3u;
  }

  /* Phase 4a: this tick's press event (oracle player phase, after the
   * projectile updates): yell + BP54 pending controller. */
  if (spawnCrash) {
    VibCtrl *slot = NULL;
    RichSfxPlay((uint16_t)RICH_VIBHUTI_C_SFX_YELL);
    for (i = 0; i < VIB_CTRL_SLOTS; i++) {
      if (!s_ctrl[i].active && !s_ctrl[i].hasPend) {
        slot = &s_ctrl[i];
        break;
      }
    }
    if (!slot) {
      /* Unreachable under the FSM crash lock (pools are sized with
       * headroom); fail-safe latch so the lock can never wedge. */
      if (fsm) rich_fsm_crash_latch(fsm);
    } else {
      int j;
      memset(slot, 0, sizeof(*slot));
      slot->active = 1u;
      slot->step = 0u;
      slot->readyTick = s_now + VIB_BP54_DELAY;
      for (j = 0; j < VIB_MAX_SPARKS; j++) slot->sparks[j].hidden = 1u;
    }
  }

  /* Phase 4b: step-0s due this tick (oracle factories phase).  No hit
   * tests for step-0 entities this tick; spawn-tick cull applies to
   * clouds (verify C8), never to the KEEP_ALIVE controller. */
  for (i = 0; i < VIB_CTRL_SLOTS; i++) {
    VibCtrl *ct = &s_ctrl[i];
    int j;
    if (ct->active && ct->step == 0 && s_now >= ct->readyTick) {
      for (j = 0; j < VIB_MAX_SPARKS; j++) {
        ct->sparks[j].hidden = 1u;
        ct->sparks[j].delay = 0;
      }
      s_sweepTimer = 0;                 /* native static reset */
      ct->step = 1u;
    }
  }
  for (i = 0; i < VIB_CTRL_SLOTS; i++) {
    VibCtrl *ct = &s_ctrl[i];
    VibCloud *slot = NULL;
    int j;
    if (!ct->hasPend || s_now < ct->pendReadyTick) continue;
    ct->hasPend = 0u;                   /* consumed even on alloc fail */
    for (j = 0; j < VIB_CLOUD_SLOTS; j++) {
      if (!s_cloud[j].active) {
        slot = &s_cloud[j];
        break;
      }
    }
    if (!slot) {
      /* Pool-full cloud is dropped silently: no RNG draw (alloc-fail
       * precedes the draw in native), never a latch (verify C9). */
      continue;
    }
    {
      int32_t angle, sx, sy;
      memset(slot, 0, sizeof(*slot));
      slot->active = 1u;
      slot->facingLeft = ct->pendFacingLeft;
      slot->posX = ct->pendX;
      slot->posY = ct->pendY;
      slot->pose = 1u;
      slot->animCur = 0u;
      slot->poseTimer = 3u;
      slot->unk7C = 0u;
      slot->invuln = 0u;
      angle = (int32_t)(vib_rng_next() % 512u) + 0x300;
      slot->vx = vib_rcos(angle) * 32;
      slot->vy = -vib_rsin(angle) * 32;
      slot->bornSeq = ++s_seq;
      sx = (slot->posX >> 16) - s_viewX;
      sy = (slot->posY >> 16) - s_viewY;
      if (vib_offscreen(sx, sy)) slot->active = 0u;  /* spawn-tick cull */
    }
  }
  (void)s_tickParam;
}

/* ---- draw ----------------------------------------------------------------- */

typedef struct VibEntry {
  int      sx, sy;
  uint16_t home;
  uint8_t  flips;
  uint8_t  is16;
} VibEntry;

/* One cloud group at the centre pivot.  Returns 1 when the group is
 * emittable (non-blank, valid home, entry not culled by the Ag emit
 * top-left rules); fills *e with screen top-left/home/flips. */
static int vib_cloud_group_entry(const VibCloud *c, int gi, VibEntry *e)
{
  const RichSubFrame *fr;
  const RichSubGroup *grp;
  uint8_t both, fl;
  int frameIdx, gx, gy, hflip, vflip, sx, sy;
  uint16_t home;

  frameIdx = (int)c->pose + 1;          /* pose 1..13 -> frames 2..14 */
  if (frameIdx < 2 || frameIdx >= 15) return 0;
  if (gi < 0 || gi >= 16) return 0;
  fr = &vibhuti_frames[frameIdx];
  if (!fr->groups || gi >= (int)fr->groupCount) return 0;
  grp = &fr->groups[gi];
  if (vib_group_blank(grp)) return 0;

  gx = grp->x;
  gy = grp->y;
  fl = 0u;
  both = (uint8_t)(fr->flags | grp->flags);
  hflip = c->facingLeft ^ ((both & RICH_SUB_F_HFLIP) != 0);
  vflip = (both & RICH_SUB_F_VFLIP) != 0;
  if (hflip) {
    gx = -(int)grp->x - (int)grp->w;
    fl = (uint8_t)(fl | RICH_OAM_FLIP_H);
  }
  if (vflip) {
    gy = -(int)grp->y - (int)grp->h;
    fl = (uint8_t)(fl | RICH_OAM_FLIP_V);
  }
  sx = (int)((c->posX >> 16) - s_viewX) + gx;
  sy = (int)((c->posY >> 16) - s_viewY) + gy;

  if (grp->w == 16 && grp->h == 16) {
    home = s_quadHome[frameIdx][gi];
    if (home == 0xFFFFu) return 0;
    if ((RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE() &&
        RICH_SUB_BIBLE_STRIP_RESERVE_HOME(home)) ||
        (RICH_SPARK_DISC_ACTIVE() && RICH_SPARK_DISC_HOME(home))) return 0;
    if (sx < -16 || sx > 255 || sy < 0 || sy >= 224) return 0;
    e->is16 = 1u;
  } else if (grp->w == 8 && grp->h == 8) {
    home = s_singleHome[frameIdx][gi];
    if (home == 0xFFFFu) return 0;
    if ((RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE() &&
        RICH_SUB_BIBLE_STRIP_RESERVE_SLOT(home)) ||
        (RICH_SPARK_DISC_ACTIVE() && RICH_SPARK_DISC_SLOT(home))) return 0;
    if (sx < -8 || sx > 255 || sy < 0 || sy > 0xEF) return 0;
    e->is16 = 0u;
  } else {
    return 0;
  }
  e->sx = sx;
  e->sy = sy;
  e->home = home;
  e->flips = fl;
  return 1;
}

/* Whole-cloud emit: pre-count emittable groups and take that many low
 * entries at once (RichOam_AllocLow claims nothing until written, so a
 * short allocation drops the whole cloud cleanly).  Palette id 5 is
 * registered lazily on the first emitted cloud entry of the frame. */
static void vib_draw_cloud(const VibCloud *c, uint8_t *palDone)
{
  VibEntry ents[16];
  uint8_t idx[16];
  int gi, need = 0, n, k;

  for (gi = 0; gi < 16; gi++) {
    if (vib_cloud_group_entry(c, gi, &ents[need])) need++;
  }
  if (need == 0) return;
  n = RichOam_AllocLow(idx, need);
  if (n < need) {
    s_lastDropped += need;
    s_lastDroppedClouds++;
    return;
  }
  if (!*palDone) {
    vib_build_cloud_pal();
    RichPal_Register((uint8_t)VIB_PAL_CLOUD, s_vibCloudPal, 11u);
    *palDone = 1u;
  }
  for (k = 0; k < need; k++) {
    RichOam_WriteEx(idx[k], ents[k].sx, ents[k].sy, ents[k].home,
                    (uint8_t)VIB_PAL_CLOUD, (uint8_t)VIB_PRIO,
                    ents[k].flips, ents[k].is16);
    s_lastEntries++;
  }
}

void RichVibhutiC_Draw(void)
{
  int i, j;
  uint8_t palDone = 0u;

  s_lastEntries = 0;
  s_lastDropped = 0;
  s_lastDroppedClouds = 0;
  if (RichVibhutiC_Count() <= 0) return;
  vib_build_layout();

  /* Reservation 1: sparks (visible prims, any live controller).  1x1
   * white pixel at the native corner anchor, palette id 4 index 15. */
  for (i = 0; i < VIB_CTRL_SLOTS; i++) {
    for (j = 0; j < VIB_MAX_SPARKS; j++) {
      const VibSpark *sp = &s_ctrl[i].sparks[j];
      uint8_t slot;
      int sx, sy;
      if (sp->hidden) continue;
      if (s_sparkHome == 0xFFFFu ||
          (RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE() &&
           RICH_SUB_BIBLE_STRIP_RESERVE_SLOT(s_sparkHome)) ||
          (RICH_SPARK_DISC_ACTIVE() && RICH_SPARK_DISC_SLOT(s_sparkHome))) {
        s_lastDropped++;
        continue;
      }
      sx = (int)((sp->posX >> 16) - s_viewX);
      sy = (int)((sp->posY >> 16) - s_viewY);
      if (sx < -8 || sx > 255 || sy < 0 || sy > 0xEF) continue;
      if (RichOam_AllocLow(&slot, 1) < 1) {
        s_lastDropped++;
        continue;
      }
      RichOam_WriteEx(slot, sx, sy, s_sparkHome, (uint8_t)VIB_PAL_SPARK,
                      (uint8_t)VIB_PRIO, 0u, 0u);
      s_lastEntries++;
    }
  }

  /* Reservation 2: clouds newest-first, whole clouds only. */
  {
    uint32_t lastSeq = 0xFFFFFFFFu;
    int guard;
    for (guard = 0; guard < VIB_CLOUD_SLOTS; guard++) {
      const VibCloud *best = NULL;
      uint32_t bestSeq = 0;
      for (i = 0; i < VIB_CLOUD_SLOTS; i++) {
        const VibCloud *c = &s_cloud[i];
        if (!c->active) continue;
        if (c->bornSeq >= lastSeq) continue;
        if (!best || c->bornSeq > bestSeq) {
          best = c;
          bestSeq = c->bornSeq;
        }
      }
      if (!best) break;
      lastSeq = bestSeq;
      vib_draw_cloud(best, &palDone);
    }
  }
}

/* ---- upload ---------------------------------------------------------------- */

void RichVibhutiC_Upload(void)
{
  static const uint16_t kOff[4] = { 0u, 1u, 16u, 17u };
  int i, k;

  /* Gated on live crash/cloud state; the mode-20 gate itself lives at
   * the single RichSub_Upload call site in smw_rtl.c.  Must run AFTER
   * RichAgDraw_Upload so Vib tiles win the shared cells (mux). */
  if (RichVibhutiC_Count() <= 0) return;
  vib_build_layout();

  for (i = 0; i < s_uniqQuadCount; i++) {
    uint16_t home = s_uniqQuadHome[i];
    if ((RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE() &&
        RICH_SUB_BIBLE_STRIP_RESERVE_HOME(home)) ||
        (RICH_SPARK_DISC_ACTIVE() && RICH_SPARK_DISC_HOME(home))) continue;
    for (k = 0; k < 4; k++) {
      uint16_t ti = s_uniqQuadTile[i][k];
      const uint8_t *src = RICH_SUB_ZERO_TILE;
      uint16_t slot = (uint16_t)(home + kOff[k]);
      if (ti != RICH_SUB_BLANK_TILE && ti < 185u)
        src = vibhuti_tiles[ti];
      SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(slot << 4)), src, 32);
    }
  }
  for (i = 0; i < s_uniqSingleCount; i++) {
    uint16_t ti = s_uniqSingleTile[i];
    const uint8_t *src = RICH_SUB_ZERO_TILE;
    if ((RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE() &&
        RICH_SUB_BIBLE_STRIP_RESERVE_SLOT(s_uniqSingleHome[i])) ||
        (RICH_SPARK_DISC_ACTIVE() && RICH_SPARK_DISC_SLOT(s_uniqSingleHome[i]))) continue;
    if (ti != RICH_SUB_BLANK_TILE && ti < 185u)
      src = vibhuti_tiles[ti];
    SmwCopyToVram((uint16_t)(0x6000u +
                             (uint16_t)(s_uniqSingleHome[i] << 4)), src, 32);
  }
  if (s_sparkHome != 0xFFFFu &&
      !(RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE() &&
        RICH_SUB_BIBLE_STRIP_RESERVE_SLOT(s_sparkHome)) &&
      !(RICH_SPARK_DISC_ACTIVE() && RICH_SPARK_DISC_SLOT(s_sparkHome)))
    SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(s_sparkHome << 4)),
                  s_sparkTile, 32);
}

#endif /* RICHTER_PORT */
