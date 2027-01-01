/* rich_vibhuti_normal.c - Vibhuti normal (PLW 8 / BP49 -> E43) behaviour.
 *
 * Implements updateVibhuti (engine.js:8351-8449 / native 2F8E8.c:300-439)
 * for the NORMAL projectile only, in world-space Q16 (research D2: the
 * native 5087C camera carry becomes identity; stuck shards are world-
 * static by construction and probes stay world-true under a moving
 * camera). Crash E46/E47 is out of scope here.
 *
 * Tick phases inside RichVibhutiN_Tick (research SS4.1, adapted to the
 * fixed Tick(fsm,out,tick) interface):
 *   1. snapshot camera (rich_step_camera) + hurt centre, invuln--
 *      for pre-existing step-1 normals (top of their turn, oracle order)
 *   2. update pass, reverse birth order: timer-- (0 => dead, no shard
 *      loop, no hit test), shard movement/probes/carrier/hides, then
 *      offscreen cull, then the carrier-box hit test
 *   3. throw event: out->spawn_subweapon == 8 => 1 grunt RNG draw,
 *      SFX bucket voices 0x6F9..FB for buckets 0..2, alloc a pending
 *      slot (captured facing frozen now), readyTick = tick+7
 *      (BP49 delay 8 with created-tick decrement => step 0 throw+7)
 *   4. step-0 phase: pending slots due this tick run E43 step 0
 *      (live-facing +-13/-15 spawn offset, 24 interleaved RNG draws,
 *      captured-facing vx flip, swish 0x60C), spawn-tick cull (C8),
 *      no hit test this tick
 *
 * Collision probe (read-only, flat-only interim per verify C2/G2):
 * vib_probe() resolves the SMW map16 tile at a world point by copying
 * RichHitBlockAt's address resolution (smw_00.c, read-only half: no
 * block reaction, layer 2 ignored), reads it through
 * LmHook_ModifyMap16IDForSpecialBlocks with scratch save/restore
 * (groundfix), and classifies with the shared vanilla terrain rule
 * (rich_terrain_probe.h). Effects bits follow native CheckCollision
 * values for flat tiles: SOLID|SIDE (1|2) inside any terrain tile
 * (ground tops lo<0x11, full-solid lo 0x11..0x6D, pipe lo=63, and
 * slopes lo>=0x6E as flat solid), unk18 = -(wy&15) (tile-top offset);
 * page-0 tiles, out of world and non-mode-20 return effects 0 with
 * the same default unk18. Consequences, all documented limitations
 * of this interim: shards stop vx and stick on slopes as if flat
 * instead of sticking to the slope surface (slope surface-Y fidelity
 * deferred, verify gate G2), and one-way/special tiles are treated
 * as air. The old lo-range test rejected ground tops such as room
 * 003's StdObj21 surface (hi=1, lo=0x00), so shards fell through the
 * floor. RichSub_HitBlock (mutating) is deliberately never called.
 *
 * Draw/VRAM (research SS5, normal subset):
 *   - Shards are native PRIM_TILE_ALT solid blocks (vibhuti_frames[0]
 *     normal_prim 2x2 flying / w=h=3 stuck, 0 tiles in W3), rasterised
 *     as hand-built 8x8 solid tiles (Agunea line-tile precedent) with
 *     palette index 7 at the tile top-left (native corner anchor, D4:
 *     entry at hi(pos)-view).
 *   - Palette: logical id 4, index 7. The registered Agunea blue row
 *     (s_agPalBlue) already has index 7 = 0x7FFF and every Ag frame
 *     registers it (verify C13 precondition: this Draw runs after
 *     RichAgDraw_Frame). To also be correct standalone, the first
 *     shard emitted in a frame registers a row word-identical to that
 *     Ag id-4 row at prio 10, only while live/emitting - visually a
 *     no-op against Ag entries, never a base-row recolour. The 0x19E
 *     vibhuti_pal[0] row is the crash-cloud row (crash module), not
 *     used for solid-white normal shards.
 *   - VRAM homes: solid singles at slots 0xF0 (2x2 flying) and 0xF1
 *     (3x3 stuck) - the orphan BL/BR members of the Ag bank-0 cell
 *     home 0xE0 that the Agunea layout explicitly skips for its shot-
 *     line singles (0xE0/0xE1; rich_agunea_draw.c ag_next_home /
 *     budget comment). Both are inside RICH_SUB_HOME_FIRST..LIMIT
 *     slots (0x52..0x1FF), reuse the Agunea cell-pool area, and never
 *     touch the HUD span 0x1EA..0x1FF (verify C5; RichHudItem_Upload
 *     runs after RichSub_Upload and owns 0x1EA..0x1FF). Upload runs
 *     only while Count()>0 and the caller runs it after Ag upload
 *     (mode-20 gate lives in smw_rtl.c, unchanged). Cloud art census
 *     (verify C3: frames 2..14 = 40 unique quads + 37 real singles +
 *     15 blank groups, 185 unique tiles) is validated in
 *     vib_build_census() for the integration budget; cloud tiles are
 *     NOT uploaded by this normal module (crash module owns them,
 *     worst-case layout 40 cells + 37 singles + these 2 solids).
 *   - OAM: low pool 0..63 via RichOam_AllocLow/RichOam_WriteEx, prio 3,
 *     Ag emit8 culling (sx<-8||sx>255||sy<0||sy>0xEF skipped silently,
 *     budget failures counted dropped). Shards are the only entries
 *     here, so they claim before any co-live cosmetics (verify C4
 *     reservation order shards > sparks > clouds is the crash
 *     module's; normal sheds only its own tail shards, in index
 *     order, when the shared pool is exhausted).
 */
#ifdef RICHTER_PORT
#include "rich_vibhuti_normal.h"

#include <stdbool.h>
#include <string.h>

#include "rich_oam_alloc.h"
#include "rich_palette.h"
#include "rich_subweapon.h"        /* RichSub_DamageRect, RICH_SUB_HOME_* */
#include "rich_terrain_probe.h"    /* shared groundfix solidity classification */
#include "rich_subweapon_art.h"    /* vibhuti_frames[15] census */
#include "rich_agunea_math_tables.h" /* RICH_AG_RCOS/RSIN (rcosF/rsinF) */
#include "richter_sfx.h"           /* RichSfxPlay */
#include "richter_step.h"          /* rich_step_camera */

/* SMW host symbols used read-only by the terrain probe / VRAM upload.
 * Declared locally (Ag draw TU pattern) to keep this TU free of the
 * variables.h macro surface. g_ram offsets mirror variables.h:
 * misc_game_mode 0x100, misc_level_layout_flags 0x5B,
 * misc_screens_in_lvl 0x5D, lm_level_height 0x13D7 (uint16). */
extern uint8_t g_ram[0x20000];
extern bool g_lunar_magic;
uint16_t GetLevelLayoutPtr_Horizontal(int i);
uint16_t GetLevelLayoutPtr_Vertical(int i);
uint8_t LmHook_ModifyMap16IDForSpecialBlocks(uint8_t a);
void SmwCopyToVram(uint16_t vram_addr, const uint8_t *src, int n);

#define VIB_Q16_ONE        65536
#define VIB_EFF_SOLID      1u
#define VIB_EFF_SIDE       2u

/* Solid-tile VRAM homes (slots, 0x6000-page relative). See header note:
 * orphan members of Ag's skipped 0xE0 cell, >= 0x52, never HUD span. */
#define VIB_HOME_FLYING    0xF0u   /* 2x2 block, shard w=h=2 */
#define VIB_HOME_STUCK     0xF1u   /* 3x3 block, shard w=h=3 */

/* Logical palette id for shards (Ag blue row family, index 7 white). */
#define VIB_PAL_SHARD      4u
#define VIB_PRIO           3u
#define VIB_PAL_PRIO       10u

/* Hand-built 8x8 solid tiles, SNES 4bpp planar row-interleaved
 * (byte (plane>>1)*16 + row*2 + (plane&1); rich_agunea_draw.c:166-167,
 * :235-237), palette index 7 block at the tile top-left (index 7 =
 * planes 0,1,2 bits set, plane 3 clear). 2px wide = 0xC0, 3px = 0xE0. */
static const uint8_t s_vibSolid2[32] = {
  0xC0, 0xC0, 0xC0, 0xC0, 0, 0, 0, 0,
  0, 0, 0, 0, 0, 0, 0, 0,
  0xC0, 0, 0xC0, 0, 0, 0, 0, 0,
  0, 0, 0, 0, 0, 0, 0, 0 };
static const uint8_t s_vibSolid3[32] = {
  0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0, 0,
  0, 0, 0, 0, 0, 0, 0, 0,
  0xE0, 0, 0xE0, 0, 0xE0, 0, 0, 0,
  0, 0, 0, 0, 0, 0, 0, 0 };

/* Shard palette row: word-identical to the Ag id-4 blue row registered
 * by RichAgDraw_Frame (s_agPalBlue in rich_agunea_draw.c, index 7 =
 * 0x7FFF white). Registering it on first shard emission is therefore
 * a no-op against co-live Ag entries and correct standalone. */
static const uint16_t s_vibPalShard[16] = {
  0x0000, 0x015B, 0x019C, 0x121D, 0x169E, 0x2006, 0x400C, 0x7FFF,
  0x6900, 0x6D40, 0x7180, 0x7604, 0x7A85, 0x7F4B, 0x7FD5, 0x7FFF
};

typedef struct RichVibShard {
  int32_t posX, posY;   /* Q16 world px, lo preserved through stick */
  int32_t vx, vy;       /* Q16 px/tick */
  uint8_t flying;       /* native prim delay: 1 flying, 0 stuck */
  uint8_t w;            /* native prim w=h: 2 flying, 3 stuck */
  uint8_t hidden;       /* native drawMode HIDE (hit-hide / erosion) */
  uint8_t pad;
} RichVibShard;

typedef struct RichVibNormal {
  uint8_t active;       /* slot in use (pending or step-1) */
  uint8_t pending;      /* 1 until step 0 runs at readyTick */
  uint8_t step;         /* E43 step: 0 pending, 1 active */
  uint8_t capturedLeft; /* facingLeft frozen at throw (factory facing) */
  int16_t timer;        /* ext.timer, 128 -> 0 */
  uint8_t invuln;       /* per-normal nFI counter (10) */
  uint8_t hitFlags;     /* native semantics: set by hit test, consumed
                           next tick's step 1, then cleared (D1) */
  uint8_t boxHalf;      /* carrier hitbox half extent: 4 or 0 */
  int8_t boxOffY;       /* carrier hitboxOffY: 0 flying, -6 stuck */
  uint8_t pad[3];
  uint32_t readyTick;   /* step-0 due tick (pending only) */
  uint32_t bornSeq;     /* allocation order (reverse update pass) */
  int32_t carrierX, carrierY; /* Q16, hi teleports, lo from spawn pos */
  RichVibShard shards[RICH_VIBN_SHARDS];
} RichVibNormal;

static RichVibNormal s_norm[RICH_VIBN_MAX];
static uint32_t s_rng;
static uint32_t s_seq;
static uint8_t s_readyFlag;
static int32_t s_viewX, s_viewY;
static int32_t s_hurtCx, s_hurtCy; /* last hurt-centre snapshot (trace) */
static int s_entries, s_dropped;
static uint8_t s_censusReady;
static int s_censusQuads, s_censusSingles, s_censusBlanks;

/* ---- small helpers ---------------------------------------------------- */

static int32_t vib_hi(int32_t v)
{
  return v >> 16; /* arithmetic floor, as rvHi / FIX_TO_I */
}

static int32_t vib_set_hi(int32_t v, int32_t newHi)
{
  uint32_t r = ((uint32_t)newHi << 16) | ((uint32_t)v & 0xFFFFu);
  return (int32_t)r;
}

static uint16_t vib_rng_next(void)
{
  s_rng = (uint32_t)(s_rng * 0x41C64E6Du + 0x3039u);
  return (uint16_t)((s_rng >> 16) & 0x7FFFu);
}

static int32_t vib_rcos(int32_t a)
{
  return (int32_t)RICH_AG_RCOS[a & 0xFFF];
}

static int32_t vib_rsin(int32_t a)
{
  return (int32_t)RICH_AG_RSIN[a & 0xFFF];
}

/* Offscreen cull (engine.js rvOffCameraKill, strict inequalities). */
static int vib_offscreen(int32_t carrierXhi, int32_t carrierYhi)
{
  int32_t sx = carrierXhi - s_viewX;
  int32_t sy = carrierYhi - s_viewY;
  return (sx > 288 || sx < -32 || sy > 256 || sy < -16);
}

static void vib_despawn(RichFsm *fsm, int idx)
{
  s_norm[idx].active = 0u;
  s_norm[idx].pending = 0u;
  s_norm[idx].step = 0u;
  /* Exactly one chain-limit release per counted throw (incl. pending
   * alloc-fail and spawn cull paths, which balance here / in Tick). */
  rich_fsm_projectile_end(fsm, RICH_VIBN_PLW);
}

/* Collect slot indices sorted by bornSeq (pool is tiny; bubble sort).
 * step1Only skips pending slots. reverse gives oracle update order. */
static int vib_collect(int step1Only, int reverse, int *order)
{
  int i, j, n = 0;
  for (i = 0; i < RICH_VIBN_MAX; i++) {
    if (!s_norm[i].active) continue;
    if (step1Only && s_norm[i].step != 1u) continue;
    order[n++] = i;
  }
  for (i = 0; i < n; i++) {
    for (j = i + 1; j < n; j++) {
      uint32_t a = s_norm[order[i]].bornSeq;
      uint32_t b = s_norm[order[j]].bornSeq;
      if (reverse ? (b > a) : (a > b)) {
        int t = order[i];
        order[i] = order[j];
        order[j] = t;
      }
    }
  }
  return n;
}

/* ---- read-only flat terrain probe (see file header) ------------------- */

static uint32_t vib_probe(int32_t wx, int32_t wy, int32_t *unk18)
{
  uint16_t px, py, addr, max_y;
  uint8_t r0, lo, hi;
  int32_t def = -(int32_t)((uint32_t)wy & 15u);

  if (unk18) *unk18 = def;
  if (g_ram[0x100] != 20u) return 0u; /* misc_game_mode != 20: no level */
  { /* 0x80 tilting platform (world point; no-op elsewhere): SOLID|SIDE
     * like the map16 branch below; unk18 = surf - wy (<= 0). */
    int32_t surf;
    if (RichSub_TiltingSolid(wx, wy, &surf)) {
      if (unk18) *unk18 = surf - wy;
      return VIB_EFF_SOLID | VIB_EFF_SIDE;
    }
  }
  if (wx < 0 || wy < 0 || wx > 0xFFFF || wy > 0xFFFF) return 0u;
  px = (uint16_t)wx;
  py = (uint16_t)wy;
  r0 = (uint8_t)((py & 0xF0u) | ((px >> 4) & 0x0Fu));

  if ((g_ram[0x5B] & 1u) != 0u) { /* misc_level_layout_flags: vertical */
    if ((py >> 8) >= 28u || (px >> 8) >= 2u) return 0u;
    addr = (uint16_t)(GetLevelLayoutPtr_Vertical((int)(py >> 8)) +
                      (uint16_t)(((uint16_t)(uint8_t)(px >> 8) << 8) | r0));
  } else {                        /* horizontal */
    uint8_t sx = (uint8_t)(px >> 8);
    max_y = g_lunar_magic ? *(const uint16_t *)(g_ram + 0x13D7)
                          : (uint16_t)0x1B0u;
    if (py >= max_y || sx >= g_ram[0x5D] || sx >= 32u) return 0u;
    addr = (uint16_t)(GetLevelLayoutPtr_Horizontal((int)sx) +
                      (uint16_t)(((uint16_t)(uint8_t)(py >> 8) << 8) | r0));
  }

  /* Read through ModifyMap16IDForSpecialBlocks exactly like the
   * rebound/Entry2 probes (groundfix): palette-switch tiles classify
   * by their switched state, and the map16-lo scratch (0x1693) plus
   * palace byte (0x1423) that Modify touches are saved/restored. */
  {
    uint8_t oldLo = g_ram[0x1693];
    uint8_t oldPal = g_ram[0x1423];
    g_ram[0x1693] = g_ram[addr];
    hi = LmHook_ModifyMap16IDForSpecialBlocks(
             g_ram[(uint32_t)addr + 0x10000u]);
    lo = g_ram[0x1693];
    g_ram[0x1693] = oldLo;
    g_ram[0x1423] = oldPal;
  }
  /* Terrain tile (shared classification, rich_terrain_probe.h):
   * ground tops, full-solid, pipe walls and slopes (flat) stick;
   * page-0 tiles return no bits this interim. */
  if (RichTerrain_TileSolid(hi, lo))
    return VIB_EFF_SOLID | VIB_EFF_SIDE;
  return 0u;
}

/* ---- carrier hit test -------------------------------------------------- */

/* Dummy-first (FSM training target, harness parity with Ag), then live
 * SMW sprites through RichSub_DamageRect. Caller gates on invuln == 0
 * and boxHalf > 0. On a hit the caller sets invuln=10 + hitFlags. */
static int vib_hit_test(RichFsm *fsm, int32_t cx, int32_t cy)
{
  if (fsm && fsm->enemy_enabled && !fsm->enemy_dead &&
      fsm->enemy_hitbox_state) {
    int32_t e_cx = fsm->enemy_cx >> 16;
    int32_t e_bottom = fsm->enemy_bottom >> 16;
    int32_t ex0 = e_cx - (int32_t)fsm->enemy_half_w;
    int32_t ey0 = e_bottom - 2 * (int32_t)fsm->enemy_half_h;
    int32_t ex1 = e_cx + (int32_t)fsm->enemy_half_w;
    int32_t ey1 = e_bottom;
    if (cx - 4 < ex1 && cx + 4 > ex0 && cy - 4 < ey1 && cy + 4 > ey0) {
      if (fsm->enemy_hp > 0u) fsm->enemy_hp = (uint8_t)(fsm->enemy_hp - 1u);
      fsm->enemy_flash = 12u;
      if (fsm->enemy_hp == 0u) fsm->enemy_dead = 1u;
      return 1;
    }
  }
  return RichSub_DamageRect((int16_t)cx, (int16_t)cy, 4, 4) > 0;
}

/* ---- E43 step 1 -------------------------------------------------------- */

static void vib_update_normal(RichFsm *fsm, int idx)
{
  RichVibNormal *pr = &s_norm[idx];
  int32_t temp = pr->capturedLeft ? -2 : 2;
  int i;

  pr->timer = (int16_t)(pr->timer - 1);
  if (pr->timer == 0) { /* death tick: no shard loop, no hit test */
    vib_despawn(fsm, idx);
    return;
  }

  /* i = 0..11 shards; native sentinel i=12 is re-zeroed + break (no
   * shard state to model). Hi-restore (native x0/y0) is identity in
   * world Q16 given per-tick integration here (verify C12), omitted. */
  for (i = 0; i < RICH_VIBN_SHARDS; i++) {
    RichVibShard *sh = &pr->shards[i];
    if (sh->flying) {
      if (sh->vx != 0) {
        uint32_t eff;
        int32_t unk = 0;
        sh->posX += sh->vx;
        eff = vib_probe(vib_hi(sh->posX) + temp, vib_hi(sh->posY), &unk);
        if (eff & VIB_EFF_SIDE) sh->vx = 0; /* no position revert */
      }
      sh->posY += sh->vy;
      sh->vy += RICH_VIBN_GRAVITY;
      if (sh->vy > RICH_VIBN_VY_CAP) sh->vy = RICH_VIBN_VY_CAP;
      if (sh->vy > 0) { /* no SOLID probe while rising (ceiling quirk) */
        uint32_t eff;
        int32_t unk = 0;
        eff = vib_probe(vib_hi(sh->posX), vib_hi(sh->posY), &unk);
        if (eff & VIB_EFF_SOLID) {
          sh->flying = 0u;
          sh->posY += (unk - (int32_t)(i % 3 + 1)) * VIB_Q16_ONE;
          sh->w = 3u;
        }
      }
    }
    if ((pr->timer & 7) == i) { /* carrier assignment, pre-hide state */
      pr->carrierX = vib_set_hi(pr->carrierX, vib_hi(sh->posX));
      pr->carrierY = vib_set_hi(pr->carrierY, vib_hi(sh->posY));
      pr->boxHalf = sh->hidden ? 0u : 4u;
      pr->boxOffY = sh->flying ? (int8_t)0 : (int8_t)-6;
    }
    if (pr->hitFlags && ((pr->timer + 1) & 7) == i) sh->hidden = 1u;
    if ((int32_t)pr->timer - 1 == i) sh->hidden = 1u; /* erosion */
  }
  pr->hitFlags = 0u; /* previous tick's hit consumed above */

  if (vib_offscreen(vib_hi(pr->carrierX), vib_hi(pr->carrierY))) {
    vib_despawn(fsm, idx); /* culled: no hit test this tick */
    return;
  }

  if (pr->boxHalf > 0u && pr->invuln == 0u) {
    int32_t cx = vib_hi(pr->carrierX);
    int32_t cy = vib_hi(pr->carrierY) + (int32_t)pr->boxOffY;
    if (vib_hit_test(fsm, cx, cy)) {
      pr->invuln = RICH_VIBN_NFI;
      pr->hitFlags = 1u; /* consumed next tick (native D1) */
    }
  }
}

/* ---- E43 step 0 -------------------------------------------------------- */

static void vib_step0(RichFsm *fsm, const RichFsmOut *out, int idx)
{
  RichVibNormal *pr = &s_norm[idx];
  int liveLeft = (out->facing < 0);
  int32_t entX, entY, x, y;
  int i;

  /* Entity pos = live player Q16 at wrap (hi adjusted): posY -= 15,
   * posX += 13 if live facing right else -= 13 (engine.js:8363-8367). */
  entX = vib_set_hi(out->x_q16, vib_hi(out->x_q16) + (liveLeft ? -13 : 13));
  entY = vib_set_hi(out->y_q16, vib_hi(out->y_q16) - 15);
  pr->carrierX = entX;
  pr->carrierY = entY;
  pr->timer = RICH_VIBN_TIMER;
  pr->invuln = 0u;
  pr->hitFlags = 0u;
  pr->boxHalf = 4u;
  pr->boxOffY = 0;
  pr->pending = 0u;
  pr->step = 1u;

  x = vib_hi(entX);
  y = vib_hi(entY);
  for (i = 0; i < RICH_VIBN_SHARDS; i++) {
    RichVibShard *sh = &pr->shards[i];
    int32_t angle = (int32_t)(vib_rng_next() & 0xFFu) + 0x100;
    int32_t temp = (int32_t)(vib_rng_next() & 0xFFu) + 0x80;
    int32_t vx = (((vib_rcos(angle) << 4) * temp) >> 9) + RICH_VIBN_FIX_HALF;
    int32_t vy = -(((vib_rsin(angle) << 4) * temp) >> 9); /* neg after shift */
    vx = (vx * 3) >> 1;
    if (pr->capturedLeft) vx = -vx; /* captured facing, NOT live */
    memset(sh, 0, sizeof(*sh));
    sh->posX = x * VIB_Q16_ONE; /* lo = 0 at spawn */
    sh->posY = (y - 4) * VIB_Q16_ONE; /* then posY.i.hi -= 4 */
    sh->vx = vx;
    sh->vy = vy;
    sh->flying = 1u;
    sh->w = 2u;
    sh->hidden = 0u;
  }

  RichSfxPlay(RICH_VIBN_SFX_SWISH);

  /* Spawn-tick cull (verify C8): balance the chain count same tick. */
  if (vib_offscreen(x, y)) vib_despawn(fsm, idx);
}

/* ---- art census (budget validation, verify C3/C5) ---------------------- */

static void vib_build_census(void)
{
  int f, g;
  if (s_censusReady) return;
  s_censusQuads = 0;
  s_censusSingles = 0;
  s_censusBlanks = 0;
  for (f = 2; f < 15; f++) { /* cloud poses; frames 0/1 are PRIM (0 tiles) */
    const RichSubFrame *fr = &vibhuti_frames[f];
    if (!fr->groups) continue;
    for (g = 0; g < (int)fr->groupCount; g++) {
      const RichSubGroup *grp = &fr->groups[g];
      if ((grp->flags & RICH_SUB_F_BLANK) ||
          (grp->tile[0] == RICH_SUB_BLANK_TILE &&
           grp->tile[1] == RICH_SUB_BLANK_TILE &&
           grp->tile[2] == RICH_SUB_BLANK_TILE &&
           grp->tile[3] == RICH_SUB_BLANK_TILE)) {
        s_censusBlanks++;
      } else if (grp->w == 16u && grp->h == 16u) {
        s_censusQuads++;
      } else {
        s_censusSingles++;
      }
    }
  }
  /* Expected with frozen W3 art (verify C3): 40 quads + 37 singles +
   * 15 blanks = 92 group records, 185 unique tiles. The worst-case
   * shared-pool layout incl. crash clouds (40 cells + 37 singles +
   * 2 solid singles here = 200 tiles / 6400 B) fits Ag's bank-0 cells
   * (39 usable) + bank-1 cell 0, always excluding HUD 0x1EA..0x1FF.
   * Normal upload below writes only the 2 solid singles; the census
   * is kept as the integration budget proof, not uploaded here. */
  s_censusReady = 1u;
}

/* ---- public interface -------------------------------------------------- */

void RichVibhutiN_Reset(void)
{
  memset(s_norm, 0, sizeof(s_norm));
  s_rng = 1u;
  s_seq = 0u;
  s_readyFlag = 1u;
  s_viewX = 0;
  s_viewY = 0;
  s_hurtCx = 0;
  s_hurtCy = 0;
  s_entries = 0;
  s_dropped = 0;
  s_censusReady = 0u;
  s_censusQuads = 0;
  s_censusSingles = 0;
  s_censusBlanks = 0;
}

void RichVibhutiN_OnAttempt(void)
{
  /* No-op by design (see header): grunt draw happens only on the
   * successful throw event in RichVibhutiN_Tick. */
}

int RichVibhutiN_Count(void)
{
  int i, n = 0;
  for (i = 0; i < RICH_VIBN_MAX; i++)
    if (s_norm[i].active) n++;
  return n;
}

void RichVibhutiN_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick)
{
  int order[RICH_VIBN_MAX];
  int i, n;

  if (!s_readyFlag) RichVibhutiN_Reset();
  rich_step_camera(&s_viewX, &s_viewY);
  if (fsm) rich_fsm_hurt_center_q16(fsm, &s_hurtCx, &s_hurtCy);
  if (!out) return;

  /* Phase 1+2: invuln-- (pre-existing), then reverse-birth updates. */
  for (i = 0; i < RICH_VIBN_MAX; i++) {
    if (s_norm[i].active && s_norm[i].step == 1u && s_norm[i].invuln > 0u)
      s_norm[i].invuln = (uint8_t)(s_norm[i].invuln - 1u);
  }
  n = vib_collect(1, 1, order);
  for (i = 0; i < n; i++) {
    if (s_norm[order[i]].active && s_norm[order[i]].step == 1u)
      vib_update_normal(fsm, order[i]);
  }

  /* Phase 3: throw event (successful PLW 8 only; FSM already counted
   * it against chainLimit 3 and spent the heart). */
  if (out->spawn_subweapon == RICH_VIBN_PLW) {
    uint16_t grunt = vib_rng_next();
    uint32_t bucket = (uint32_t)grunt % 6u;
    int slot = -1;
    if (bucket == 0u) RichSfxPlay(RICH_VIBN_SFX_GRUNT_A);
    else if (bucket == 1u) RichSfxPlay(RICH_VIBN_SFX_GRUNT_B);
    else if (bucket == 2u) RichSfxPlay(RICH_VIBN_SFX_GRUNT_C);
    for (i = 0; i < RICH_VIBN_MAX; i++) {
      if (!s_norm[i].active) { slot = i; break; }
    }
    if (slot < 0) {
      /* Alloc-fail fail-safe (unreachable under FSM gates with pool
       * 4 > chain 3): balance the FSM count same tick. */
      rich_fsm_projectile_end(fsm, RICH_VIBN_PLW);
    } else {
      RichVibNormal *pr = &s_norm[slot];
      memset(pr, 0, sizeof(*pr));
      pr->active = 1u;
      pr->pending = 1u;
      pr->step = 0u;
      pr->capturedLeft = (out->facing < 0) ? 1u : 0u; /* frozen at throw */
      pr->readyTick = tick + RICH_VIBN_STEP0_DELAY;
      pr->bornSeq = ++s_seq;
    }
  }

  /* Phase 4: step-0 spawns due this tick (no hit test this tick). */
  for (i = 0; i < RICH_VIBN_MAX; i++) {
    if (s_norm[i].active && s_norm[i].pending &&
        (int32_t)(tick - s_norm[i].readyTick) >= 0)
      vib_step0(fsm, out, i);
  }
}

void RichVibhutiN_Draw(void)
{
  int order[RICH_VIBN_MAX];
  int i, j, n, palDone = 0;

  s_entries = 0;
  s_dropped = 0;
  if (!s_readyFlag) return;
  rich_step_camera(&s_viewX, &s_viewY);
  vib_build_census();

  n = vib_collect(1, 0, order);
  for (i = 0; i < n; i++) {
    RichVibNormal *pr = &s_norm[order[i]];
    for (j = 0; j < RICH_VIBN_SHARDS; j++) {
      RichVibShard *sh = &pr->shards[j];
      int sx, sy;
      uint8_t entIdx;
      uint16_t home;
      if (sh->hidden) continue;
      sx = vib_hi(sh->posX) - s_viewX; /* native corner anchor (D4) */
      sy = vib_hi(sh->posY) - s_viewY;
      if (sx < -8 || sx > 255 || sy < 0 || sy > 0xEF) continue; /* Ag emit8 */
      if (RichOam_AllocLow(&entIdx, 1) < 1) {
        s_dropped++;
        continue;
      }
      if (!palDone) {
        RichPal_Register((uint8_t)VIB_PAL_SHARD, s_vibPalShard,
                         (uint8_t)VIB_PAL_PRIO);
        palDone = 1;
      }
      home = (sh->w == 3u) ? (uint16_t)VIB_HOME_STUCK
                           : (uint16_t)VIB_HOME_FLYING;
      RichOam_WriteEx(entIdx, sx, sy, home, (uint8_t)VIB_PAL_SHARD,
                      (uint8_t)VIB_PRIO, 0u, 0u);
      s_entries++;
    }
  }
}

void RichVibhutiN_Upload(void)
{
  vib_build_census();
  if (RichVibhutiN_Count() <= 0) return; /* gated; also mode-20 host gate */
  /* Homes validated inside [0x52,0x1FF] and outside HUD 0x1EA..0x1FF by
   * construction (0xF0/0xF1, see file header). Word-addressed VRAM. */
  SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(VIB_HOME_FLYING << 4)),
                s_vibSolid2, 32);
  SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(VIB_HOME_STUCK << 4)),
                s_vibSolid3, 32);
}

int RichVibhutiN_LastEntries(void) { return s_entries; }
int RichVibhutiN_LastDropped(void) { return s_dropped; }

#endif /* RICHTER_PORT */
