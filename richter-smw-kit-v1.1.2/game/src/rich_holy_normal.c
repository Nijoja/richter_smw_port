/* rich_holy_normal.c - Holy Water normal (PLW 3) behaviour.
 *
 * Implements native pl_subweapon_holywater.c E007/E008/E035 + E005
 * variant 3 (pl_blueprints.c) for the NORMAL projectile only, per
 * research_w9_holy_hydro.md + verify_w9_holy_hydro.md (C1-C6 + SS5).
 * Crash Hydro Storm (E011) is a separate module.
 *
 * Coordinates are SCREEN-space Q16 (hi = screen px): the native core is
 * camera-locked, so spawn captures player screen pos (world - view<<16)
 * and each update first applies the camera delta since the entity's
 * last tick (pos -= viewDelta<<16).  Draw therefore never subtracts the
 * view (no double subtraction); collision probes add the view exactly
 * once to recover world px.  See rich_holy_normal.h for the contract.
 *
 * Collision probe (read-only flat interim, verify SS5.7): the SMW map16
 * tile at a world point is resolved exactly like RichVibhutiN's probe
 * (RichHitBlockAt address half, read through
 * LmHook_ModifyMap16IDForSpecialBlocks with scratch save/restore, and
 * classified by the shared vanilla terrain rule -
 * rich_terrain_probe.h, groundfix) and reported with native Collider
 * offsets (unk14/unk18/unk1C relative to the probe point, tile edges
 * [top,top+16) convention).  SOLID|SIDE inside any terrain tile
 * (ground tops lo<0x11, full-solid lo 0x11..0x6D, pipe lo=63, and
 * slopes lo>=0x6E as flat solid - slope nibble in the ground probe
 * stays 0 until the shared slope spike; the step-3 slope scaling
 * code is present and activates unchanged then), else 0 for page-0
 * (hi==0) tiles.  The old lo-range test rejected ground tops such
 * as room 003's StdObj21 surface (hi=1, lo=0x00), so vials fell
 * through the floor.  The mutating RichSub_HitBlock is deliberately
 * never called (containers stubbed v1).
 *
 * Tick/draw/upload order, pools, RNG ledger, VRAM/palette/OAM plans:
 * see rich_holy_normal.h.  Flame art is the rebuilt GT4 slice bake in
 * rich_holy_extra_art.c; embers consume native RNG/logic but draw no
 * OAM in v1 (documented stub).
 */
#ifdef RICHTER_PORT
#include "rich_holy_normal.h"

#include <stdbool.h>
#include <string.h>

#include "rich_agunea_draw.h"      /* RichAgDraw_LastEntries (gate) */
#include "rich_agunea_math_tables.h" /* RICH_AG_RCOS/RSIN */
#include "rich_holy_extra_art.h"   /* rebuilt flame/glass tiles */
#include "rich_oam_alloc.h"
#include "rich_palette.h"
#include "rich_subweapon.h"        /* RichSub_DamageRect, RICH_SUB_HOME_* */
#include "rich_vram_pager.h"
#include "rich_bible_normal.h"
#include "rich_terrain_probe.h"    /* shared groundfix solidity classification */
#include "rich_subweapon_art.h"    /* holy_water_tiles/pal */
#include "richter_sfx.h"
#include "richter_step.h"          /* rich_step_camera */

/* SMW host symbols used read-only by the probe / VRAM upload (vibhuti
 * pattern).  g_ram offsets: misc_game_mode 0x100,
 * misc_level_layout_flags 0x5B, misc_screens_in_lvl 0x5D,
 * lm_level_height 0x13D7 (uint16). */
extern uint8_t g_ram[0x20000];
extern bool g_lunar_magic;
uint16_t GetLevelLayoutPtr_Horizontal(int i);
uint16_t GetLevelLayoutPtr_Vertical(int i);
uint8_t LmHook_ModifyMap16IDForSpecialBlocks(uint8_t a);
void SmwCopyToVram(uint16_t vram_addr, const uint8_t *src, int n);

#define HOLY_Q16             65536
#define HOLY_EFF_SOLID       1u
#define HOLY_EFF_SIDE        2u
#define HOLY_FIX_0_25        16384
#define HOLY_FIX_2_5         163840
#define HOLY_FIX_12_128      6144     /* tail-fall gravity per tick */
#define HOLY_FIX_4           262144   /* tail-fall vy cap */
#define HOLY_FIX_36_128      18432    /* glass gravity per tick */
#define HOLY_FIX_NEG_0_75    (-49152) /* ember tile vy base */

/* VRAM homes (slots, 0x6000-page relative; verify C3).  Flame cells are
 * the first 32 Agunea-layout 2x2 cells (aligned, starting slot 0x60);
 * vial/glass singles sit in row 14.  Max member slot 0xEB - all inside
 * RICH_SUB_HOME_FIRST..LIMIT slots (0x52..0x1FF) and never in the HUD
 * prize-icon span 0x1EA..0x1FF. */
#define HOLY_HOME_VIAL       0xE2u
#define HOLY_HOME_GLASS0     0xE4u    /* + shape*2+shade, 8 singles */

static uint16_t holy_flame_home(int phase, int slice)
{
  int idx = phase * 4 + slice;              /* 0..31 */
  int row = 6 + (idx / 8) * 2;
  int col = (idx % 8) * 2;
  return (uint16_t)(row * 16 + col);
}

/* Glass triangle offsets D_80155D64 (x0,y0,x1,y1,x2,y2; x3=x2,y3=y2). */
static const int16_t s_glassOff[4][6] = {
  { 2, -2, 0, -4, 0, 0 },
  { -3, -3, -1, 1, 2, 0 },
  { -4, -3, 2, -2, -2, 2 },
  { -1, 0, 0, -4, 3, 3 }
};

/* ---- entity state -------------------------------------------------------- */

typedef struct RichHolyVial {
  uint8_t  active;
  uint8_t  step;            /* 1 flight, 3 roll, 4 fall, 5 tombstone */
  uint8_t  capturedLeft;    /* factory facing frozen at throw */
  uint8_t  hitFlags;        /* set by tick-start pre-hit (C2) */
  uint8_t  invuln;          /* tracked; pre-hit ignores it (C2) */
  int16_t  timer;           /* tail timer 0x50 -> dead at <0 */
  uint16_t unk82;           /* flame variant counter */
  uint32_t bornSeq;
  int32_t  posX, posY;      /* screen Q16 */
  int32_t  velX, velY;      /* Q16 px/tick (FIX) */
  int32_t  lastViewX, lastViewY;
} RichHolyVial;

typedef struct RichHolyFlame {
  uint8_t  active;
  uint8_t  step;            /* 0 arming-draw, 1 queue-ember, 2 live */
  uint8_t  facingLeft;      /* inherited from vial factory facing */
  uint8_t  hitboxState;     /* 2 when gate passes, else 0 */
  uint8_t  hitboxSaved;     /* row-11 saved state (2) */
  uint8_t  invuln;          /* nFI 16 */
  uint8_t  cooling;         /* fade active (draw palette select) */
  uint8_t  hasQuads;        /* step 2 has written sp10/sp20 (draw gate) */
  uint8_t  pad[2];
  int16_t  timer;
  uint16_t variant;         /* factory param (vial unk82) */
  uint16_t angle;           /* swirl angle, +0xC0 per step-2 tick */
  uint16_t unk80;           /* height base 18..33 */
  uint32_t bornSeq;
  int32_t  posX, posY;      /* screen Q16 */
  int32_t  lastViewX, lastViewY;
  int16_t  sp10[5];         /* per-quad centre-x wobble (screen hi) */
  int16_t  sp20[5];         /* per-quad edge-y (screen hi) */
  int16_t  height;          /* last flameHeight (draw/record) */
  int16_t  halfH;           /* height>>1 */
  int16_t  offY;            /* (-height)>>1 */
  uint8_t  rgbR[4], rgbG[4], rgbB[4]; /* per-prim v0 (fade state) */
} RichHolyFlame;

typedef struct RichHolyGlassCarrier {
  int32_t fakeX, fakeY;     /* screen Q16 */
  int32_t velX, velY;       /* FIX px/tick */
} RichHolyGlassCarrier;

typedef struct RichHolyGlassShard {
  uint8_t shape;            /* offset-table index (native u0) */
  uint8_t bright;           /* drawMode TRANSP bit -> bright tile */
  uint8_t r, g, b;          /* recorded step-0 draws */
  uint8_t pad;
  int16_t vert[6];          /* rebuilt verts x0,y0,x1,y1,x2,y2 (record) */
} RichHolyGlassShard;

typedef struct RichHolyGlass {
  uint8_t  active;
  uint8_t  step;            /* 0 just spawned, 1 live */
  int16_t  timer;           /* 20 -> 0 */
  uint32_t bornSeq;
  int32_t  posX, posY;      /* screen Q16 spawn origin (cull anchor) */
  int32_t  lastViewX, lastViewY;
  RichHolyGlassCarrier car[8];
  RichHolyGlassShard   sh[8];
} RichHolyGlass;

typedef struct RichHolyEmberTile {
  int32_t posX, posY;       /* screen Q16 */
  int32_t vx, vy;           /* vx = parent (flame) velocityX = 0 */
  int16_t delay;
  uint8_t hidden;
  uint8_t pad[3];
} RichHolyEmberTile;

typedef struct RichHolyEmber {
  uint8_t  active;
  uint8_t  step;            /* 0 just spawned, 1 live */
  int16_t  unk7C;           /* 0x1F, double-decremented (C4) */
  uint32_t bornSeq;
  int32_t  lastViewX, lastViewY;
  RichHolyEmberTile tile[6];
} RichHolyEmber;

typedef struct RichHolyFactory {
  uint8_t  active;
  uint8_t  bp;              /* 6 vial, 7 flame, 40 glass, 4 ember */
  uint8_t  entityCreated;   /* 1: skip creation tick (oracle rule) */
  uint8_t  facingLeft;      /* captured at creation */
  int16_t  delay;
  uint16_t param;           /* vial 0, flame variant, ember 3 */
  uint32_t createdTick;
  uint32_t seq;
  int32_t  x, y;            /* screen hi px (BP6 follows player) */
} RichHolyFactory;

static RichHolyVial    s_vial[RICH_HOLYN_MAX_VIAL];
static RichHolyFlame   s_flame[RICH_HOLYN_MAX_FLAME];
static RichHolyGlass   s_glass[RICH_HOLYN_MAX_GLASS];
static RichHolyEmber   s_ember[RICH_HOLYN_MAX_EMBER];
static RichHolyFactory s_fac[RICH_HOLYN_MAX_FACTORY];

static uint32_t s_rng;
static uint32_t s_seq;
static uint32_t s_fseq;
static uint32_t s_lastTick;
static int32_t  s_viewX, s_viewY;
static int32_t  s_playerScrX, s_playerScrY; /* screen hi px, this tick */
static uint8_t  s_liveLeft;                 /* out->facing<0, this tick */
static uint8_t  s_ready;
static int      s_entries, s_dropped;
static uint16_t s_palFaded[16];
static uint8_t  s_fadedReady;

/* ---- small helpers ------------------------------------------------------- */

static int32_t holy_hi(int32_t v) { return v >> 16; }

static int32_t holy_set_hi(int32_t v, int32_t newHi)
{
  uint32_t r = ((uint32_t)newHi << 16) | ((uint32_t)v & 0xFFFFu);
  return (int32_t)r;
}

static uint16_t holy_rng_next(void)
{
  s_rng = (uint32_t)(s_rng * 0x41C64E6Du + 0x3039u);
  return (uint16_t)((s_rng >> 16) & 0x7FFFu);
}

static int32_t holy_rcos(int32_t a) { return (int32_t)RICH_AG_RCOS[a & 0xFFF]; }
static int32_t holy_rsin(int32_t a) { return (int32_t)RICH_AG_RSIN[a & 0xFFF]; }

/* Native HolyOffscreenOobCulled bounds on screen hi (strict). */
static int holy_offscreen(int32_t sx, int32_t sy)
{
  return (sx > 288 || sx < -32 || sy > 256 || sy < -16);
}

static void holy_vial_kill(RichFsm *fsm, int idx)
{
  if (!s_vial[idx].active) return;
  s_vial[idx].active = 0u;
  rich_fsm_projectile_end(fsm, (uint8_t)RICH_HOLYN_PLW); /* exactly once */
}

/* ---- read-only flat terrain probe (see file header) ---------------------- */

static uint32_t holy_probe_world(int32_t wx, int32_t wy,
                                 int32_t *unk14, int32_t *unk18,
                                 int32_t *unk1C)
{
  uint16_t px, py, addr, max_y;
  uint8_t r0, lo, hi;
  int32_t tx, ty;

  if (unk14) *unk14 = -(int32_t)((uint32_t)wx & 15u);
  if (unk18) *unk18 = -(int32_t)((uint32_t)wy & 15u);
  if (unk1C) *unk1C = 15 - (int32_t)((uint32_t)wx & 15u);
  if (g_ram[0x100] != 20u) return 0u; /* misc_game_mode != 20: no level */
  { /* 0x80 tilting platform (world point; no-op in other rooms): SOLID
     * only - no SIDE, since unk14/unk1C tile-edge snaps are meaningless
     * on the rotated platform (holy_wall_col stays inert for tilting;
     * ground probes run first at every call site).  unk18 = surf - wy
     * (<= 0) matches the map16 tile-top convention below. */
    int32_t surf;
    if (RichSub_TiltingSolid(wx, wy, &surf)) {
      if (unk18) *unk18 = surf - wy;
      return HOLY_EFF_SOLID;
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
   * ground tops, full-solid, pipe walls and slopes (flat) all report
   * SOLID|SIDE; page-0 tiles return no bits (slope spike pending). */
  if (RichTerrain_TileSolid(hi, lo)) {
    tx = (int32_t)(px & 0xFFF0u);
    ty = (int32_t)(py & 0xFFF0u);
    if (unk14) *unk14 = tx - wx;
    if (unk18) *unk18 = ty - wy;
    if (unk1C) *unk1C = (tx + 16) - wx;
    return HOLY_EFF_SOLID | HOLY_EFF_SIDE;
  }
  return 0u;
}

/* Native RicCheckHolyWaterCollision(baseY, baseX) on screen Q16 pos:
 * the probe point is screen hi + base (view added once inside), snapping
 * posY.hi exactly as native.  Returns the native colRes (1 on ground
 * contact; slope nibble bits pass through when a future probe sets them). */
static int32_t holy_ground_col(int32_t *posX, int32_t *posY,
                               int32_t baseY, int32_t baseX)
{
  int32_t xscr = holy_hi(*posX) + baseX;
  int32_t yscr = holy_hi(*posY) + baseY;
  int32_t u14 = 0, u18 = 0, u1c = 0, u14b = 0, u18b = 0, u1cb = 0;
  int32_t newY;
  uint32_t eff1 = holy_probe_world(xscr + s_viewX, yscr + s_viewY,
                                   &u14, &u18, &u1c);
  uint32_t coll = eff1 & 0xF801u; /* EFFECT full set used by native */

  newY = baseY + holy_hi(*posY) + u18;
  if (((coll & 0x8801u) == 1u) || ((coll & 0x8801u) == 0x801u)) {
    uint32_t eff2 = holy_probe_world(xscr + s_viewX,
                                     (yscr - 1 + u18) + s_viewY,
                                     &u14b, &u18b, &u1cb);
    uint32_t coll2 = eff2 & 0xF001u; /* colSetNo800 */
    if ((coll2 & 1u) == 0u) {
      *posY = holy_set_hi(*posY, newY);
      return 1;
    }
    if ((eff2 & 0x8001u) == 0x8001u) {
      *posY = holy_set_hi(*posY, newY - 1 + u18b);
      return (int32_t)coll2;
    }
    return 0;
  }
  if ((coll & 0x8001u) == 0x8001u) {
    *posY = holy_set_hi(*posY, newY);
    return (int32_t)(coll & 0xF001u);
  }
  return 0;
}

/* Native func_8016840C(y, x): SIDE probe shifted ahead of motion.
 * Returns 2 on wall contact (posX.hi shifted to the tile edge, lo=0). */
static int32_t holy_wall_col(int32_t *posX, int32_t posY,
                             int32_t velX, int32_t yOff, int32_t xOff)
{
  int32_t u14 = 0, u18 = 0, u1c = 0;
  uint32_t eff;
  if (velX == 0) return 0;
  eff = holy_probe_world(holy_hi(*posX) + xOff + s_viewX,
                         holy_hi(posY) + yOff + s_viewY, &u14, &u18, &u1c);
  if (eff & HOLY_EFF_SIDE) {
    int32_t shift = (velX > 0) ? u14 : u1c;
    *posX = (holy_hi(*posX) + shift) * HOLY_Q16; /* hi shift, lo = 0 */
    return 2;
  }
  return 0;
}

/* ---- damage helpers ------------------------------------------------------ */

/* Exact-once vial pre-hit / flame post-hit damage: persistent FSM dummy
 * first (harness parity with the other modules), then live SMW sprites
 * via the shared corrected AABB bridge (world centre + native halves).
 * Containers are stubbed v1 (documented deviation, research SS4.6). */
static int holy_damage_at(RichFsm *fsm, int32_t wcx, int32_t wcy,
                          int32_t hw, int32_t hh)
{
  if (fsm && fsm->enemy_enabled && !fsm->enemy_dead &&
      fsm->enemy_hitbox_state) {
    int32_t e_cx = fsm->enemy_cx >> 16;
    int32_t e_bottom = fsm->enemy_bottom >> 16;
    int32_t ex0 = e_cx - (int32_t)fsm->enemy_half_w;
    int32_t ey0 = e_bottom - 2 * (int32_t)fsm->enemy_half_h;
    int32_t ex1 = e_cx + (int32_t)fsm->enemy_half_w;
    int32_t ey1 = e_bottom;
    if (wcx - hw < ex1 && wcx + hw > ex0 && wcy - hh < ey1 && wcy + hh > ey0) {
      if (fsm->enemy_hp > 0u) fsm->enemy_hp = (uint8_t)(fsm->enemy_hp - 1u);
      fsm->enemy_flash = 12u;
      if (fsm->enemy_hp == 0u) fsm->enemy_dead = 1u;
      return 1;
    }
  }
  return RichSub_DamageRect((int16_t)wcx, (int16_t)wcy,
                            (int16_t)hw, (int16_t)hh) > 0;
}

/* ---- factory queue ------------------------------------------------------- */

static RichHolyFactory *holy_fac_alloc(void)
{
  int i;
  for (i = 0; i < RICH_HOLYN_MAX_FACTORY; i++)
    if (!s_fac[i].active) return &s_fac[i];
  return 0;
}

/* Queue a child factory (BP6 is player-created; the rest are
 * entity-created and skip the creation tick in the factory pass).
 * Position is the live screen hi at queue time (flame spawns in vial
 * steps 3/4 therefore include the +5 entry offset, glass the shatter
 * hi - verify C14).  Returns 1 on queue success. */
static int holy_queue_factory(uint8_t bp, uint16_t param,
                              int32_t x, int32_t y, uint8_t facingLeft,
                              uint8_t entityCreated, uint32_t tick)
{
  RichHolyFactory *f = holy_fac_alloc();
  if (!f) return 0;
  memset(f, 0, sizeof(*f));
  f->active = 1u;
  f->bp = bp;
  f->param = param;
  f->x = x;
  f->y = y;
  f->facingLeft = facingLeft;
  f->entityCreated = entityCreated;
  f->createdTick = tick;
  f->seq = ++s_fseq;
  f->delay = (bp == RICH_HOLYN_BP_VIAL) ? 8 : 0;
  return 1;
}

/* ---- step 0 spawns (factory pass) ---------------------------------------- */

static void holy_spawn_vial(RichFsm *fsm, const RichHolyFactory *f)
{
  RichHolyVial *v = 0;
  int i;
  for (i = 0; i < RICH_HOLYN_MAX_VIAL; i++)
    if (!s_vial[i].active) { v = &s_vial[i]; break; }
  if (!v) { /* pool full: balance the throw count exactly once */
    rich_fsm_projectile_end(fsm, (uint8_t)RICH_HOLYN_PLW);
    return;
  }
  memset(v, 0, sizeof(*v));
  v->active = 1u;
  v->step = 1u;
  v->capturedLeft = f->facingLeft;
  v->bornSeq = ++s_seq;
  v->posX = f->x * HOLY_Q16;
  v->posY = (f->y - 16) * HOLY_Q16; /* native posY.hi -= 16; xMod 0 no-op */
  v->lastViewX = s_viewX;
  v->lastViewY = s_viewY;
  {
    int32_t angle = (int32_t)(holy_rng_next() & 0x7Fu) + 0xDC0; /* right */
    if (s_liveLeft) /* live facing at step-0 tick; 2nd draw, 1st discarded */
      angle = (int32_t)(holy_rng_next() & 0x7Fu) + 0x9C0;
    v->velX = ((holy_rcos(angle) << 4) * 0x600) >> 8;
    v->velY = -(((holy_rsin(angle) << 4) * 0x600) >> 8);
  }
  if (fsm) fsm->pl_t3 = 2u;
  if (holy_offscreen(holy_hi(v->posX), holy_hi(v->posY)))
    holy_vial_kill(fsm, (int)(v - s_vial)); /* spawn-tick cull */
}

static void holy_spawn_flame(RichFsm *fsm, const RichHolyFactory *f)
{
  RichHolyFlame *fl = 0;
  int i;
  uint8_t r, g, b;
  for (i = 0; i < RICH_HOLYN_MAX_FLAME; i++)
    if (!s_flame[i].active) { fl = &s_flame[i]; break; }
  if (!fl) return; /* non-critical pool-full: factory dies silently */
  r = (uint8_t)((holy_rng_next() & 0x3Fu) + 0x2Fu);
  g = (uint8_t)((holy_rng_next() & 0x3Fu) + 0x6Fu);
  b = (uint8_t)((holy_rng_next() & 0x7Fu) + 0x6Fu);
  memset(fl, 0, sizeof(*fl));
  fl->active = 1u;
  fl->step = 1u;
  fl->facingLeft = f->facingLeft;
  fl->variant = f->param;
  fl->timer = 1;
  fl->bornSeq = ++s_seq;
  fl->posX = f->x * HOLY_Q16;
  fl->posY = f->y * HOLY_Q16;
  fl->lastViewX = s_viewX;
  fl->lastViewY = s_viewY;
  for (i = 0; i < 4; i++) {
    fl->rgbR[i] = r;
    fl->rgbG[i] = g;
    fl->rgbB[i] = b;
  }
  fl->rgbR[0] = fl->rgbG[0] = fl->rgbB[0] = 0u; /* black tip verts 0/1 */
  if (fsm) fsm->pl_t3 = 2u;
  if (holy_offscreen(f->x, f->y)) fl->active = 0u; /* spawn cull */
}

static void holy_spawn_glass(const RichHolyFactory *f)
{
  RichHolyGlass *gl = 0;
  int i;
  for (i = 0; i < RICH_HOLYN_MAX_GLASS; i++)
    if (!s_glass[i].active) { gl = &s_glass[i]; break; }
  if (!gl) return; /* non-critical pool-full: no draws consumed */
  memset(gl, 0, sizeof(*gl));
  gl->active = 1u;
  gl->step = 1u;
  gl->timer = 20;
  gl->bornSeq = ++s_seq;
  gl->posX = f->x * HOLY_Q16;
  gl->posY = f->y * HOLY_Q16;
  gl->lastViewX = s_viewX;
  gl->lastViewY = s_viewY;
  /* 48 draws in prim order: 8 carriers (velX, velY), then 8 shards
   * (r, b, g, drawMode). */
  for (i = 0; i < 8; i++) {
    RichHolyGlassCarrier *c = &gl->car[i];
    int32_t vx = (int32_t)(holy_rng_next() & 0x3FFFu) + HOLY_FIX_0_25;
    if (i & 1) vx = -vx;
    c->velX = vx;
    c->velY = -((int32_t)(holy_rng_next() * 2u) + HOLY_FIX_2_5);
    c->fakeX = gl->posX;
    c->fakeY = gl->posY;
  }
  for (i = 0; i < 8; i++) {
    RichHolyGlassShard *sh = &gl->sh[i];
    int k;
    sh->shape = (uint8_t)(i & 3);
    sh->r = (uint8_t)((holy_rng_next() & 0xFu) + 0x30u);
    sh->b = (uint8_t)((holy_rng_next() & 0x7Fu) + 0x80u);
    sh->g = (uint8_t)((holy_rng_next() & 0x1Fu) + 0x30u);
    sh->bright = (holy_rng_next() & 1u) ? 1u : 0u; /* 0x37 vs 0x06 */
    for (k = 0; k < 6; k++)
      sh->vert[k] = (int16_t)(((k & 1) ? f->y : f->x) +
                              s_glassOff[sh->shape][k]);
  }
  if (holy_offscreen(f->x, f->y)) gl->active = 0u; /* spawn cull */
}

static void holy_spawn_ember(const RichHolyFactory *f)
{
  RichHolyEmber *em = 0;
  int i, k;
  for (i = 0; i < RICH_HOLYN_MAX_EMBER; i++)
    if (!s_ember[i].active) { em = &s_ember[i]; break; }
  if (!em) return; /* pool-full: no draws consumed (documented) */
  memset(em, 0, sizeof(*em));
  em->active = 1u;
  em->step = 1u;
  em->unk7C = 0x1F;
  em->bornSeq = ++s_seq;
  em->lastViewX = s_viewX;
  em->lastViewY = s_viewY;
  for (k = 0; k < 6; k++) { /* 24 draws: x, y, vy, delay per tile */
    RichHolyEmberTile *t = &em->tile[k];
    int32_t xo = (int32_t)(holy_rng_next() & 0xFu) - 7;
    int32_t yo = -(int32_t)(holy_rng_next() & 0xFu);
    int32_t vyraw = (int32_t)(holy_rng_next() & 0x7FFFu);
    t->posX = (f->x + xo) * HOLY_Q16;
    t->posY = (f->y + yo) * HOLY_Q16;
    t->vy = HOLY_FIX_NEG_0_75 - vyraw;
    t->vx = 0; /* parent flame velocityX (flames never set it) */
    t->delay = (int16_t)((holy_rng_next() & 0xFu) + 0x10u);
    t->hidden = 0u;
  }
  /* No spawn cull for embers (research SS2.9: life-only despawn). */
}

/* Factory pass: creation order; entity-created skip their creation
 * tick; BP6 origin-3 follow/cancel before the delay decrement;
 * decrement-then-spawn-if-zero (throw+7 vial).  Newborns run step 0
 * here and get no update/hit test this tick. */
static void holy_factory_pass(RichFsm *fsm, uint32_t tick)
{
  int order[RICH_HOLYN_MAX_FACTORY];
  int i, j, n = 0;
  for (i = 0; i < RICH_HOLYN_MAX_FACTORY; i++)
    if (s_fac[i].active) order[n++] = i;
  for (i = 0; i < n; i++)
    for (j = i + 1; j < n; j++)
      if (s_fac[order[j]].seq < s_fac[order[i]].seq) {
        int t = order[i]; order[i] = order[j]; order[j] = t;
      }
  for (i = 0; i < n; i++) {
    RichHolyFactory *f = &s_fac[order[i]];
    RichHolyFactory spawn;
    if (!f->active) continue;
    if (f->entityCreated && f->createdTick == tick) continue;
    if (f->bp == RICH_HOLYN_BP_VIAL) {
      if (fsm && fsm->state == (uint8_t)RICH_FSM_STUN) {
        f->active = 0u; /* origin-3 cancel: balance exactly once */
        rich_fsm_projectile_end(fsm, (uint8_t)RICH_HOLYN_PLW);
        continue;
      }
      f->x = s_playerScrX;
      f->y = s_playerScrY;
    }
    if (f->delay > 0) f->delay = (int16_t)(f->delay - 1);
    if (f->delay > 0) continue;
    spawn = *f;
    f->active = 0u;
    switch (spawn.bp) {
      case RICH_HOLYN_BP_VIAL:  holy_spawn_vial(fsm, &spawn);  break;
      case RICH_HOLYN_BP_FLAME: holy_spawn_flame(fsm, &spawn); break;
      case RICH_HOLYN_BP_GLASS: holy_spawn_glass(&spawn);      break;
      case RICH_HOLYN_BP_EMBER: holy_spawn_ember(&spawn);      break;
      default: break;
    }
  }
}

/* ---- per-entity updates -------------------------------------------------- */
/* Each returns 1 while still active after the update, 0 when the entity
 * died this call (slot already deactivated; vial death also fired
 * projectile_end).  The wrapper then applies the offscreen cull and the
 * post-update hit test (flames only; vial suppressed per C2). */

static int holy_update_vial(RichFsm *fsm, int idx)
{
  RichHolyVial *v = &s_vial[idx];
  int32_t colRes = 0;

  if (v->step > 2u) v->posY += (5 * HOLY_Q16); /* entry +5 (probes low) */
  switch (v->step) {
    case 1: { /* flight: no gravity */
      int32_t xMod;
      v->posY += v->velY;
      colRes = holy_ground_col(&v->posX, &v->posY, 0, 0);
      v->posX += v->velX;
      xMod = (v->velX < 0) ? -4 : 4;
      colRes |= holy_wall_col(&v->posX, v->posY, v->velX, -7, xMod);
      if (colRes & 2) { /* C1: wall flip AND shatter same tick */
        v->velX = -v->velX;
        colRes = 1;
      }
      if ((colRes & 1) || v->hitFlags) {
        holy_queue_factory(RICH_HOLYN_BP_GLASS, 0, holy_hi(v->posX),
                           holy_hi(v->posY), v->capturedLeft, 1u,
                           s_lastTick);
        RichSfxPlay((uint16_t)RICH_HOLYN_SFX_SHATTER);
        v->velX >>= 2;
        v->timer = 0x50;
        v->step = 3u;
      }
      break;
    }
    case 2: /* unreachable in native control flow; ported verbatim */
      if (--v->timer == 0) {
        v->velX >>= 2;
        v->timer = 0x50;
        v->step++;
      }
      break;
    case 3: { /* tail roll */
      int32_t velocity;
      int32_t xMod;
      if ((v->timer & 3) == 0) {
        holy_queue_factory(RICH_HOLYN_BP_FLAME, v->unk82,
                           holy_hi(v->posX), holy_hi(v->posY),
                           v->capturedLeft, 1u, s_lastTick);
        v->unk82 = (uint16_t)(v->unk82 + 1u);
        v->velX -= v->velX / 32; /* trunc toward zero (C) */
      }
      colRes = holy_ground_col(&v->posX, &v->posY, 6, 0);
      velocity = v->velX;
      if (v->velX < 0) {
        if ((colRes & 0xF000) == 0xC000) velocity = velocity * 10 / 16;
        if ((colRes & 0xF000) == 0xD000) velocity = velocity * 13 / 16;
      }
      if (v->velX > 0) {
        if ((colRes & 0xF000) == 0x8000) velocity = velocity * 10 / 16;
        if ((colRes & 0xF000) == 0x9000) velocity = velocity * 13 / 16;
      }
      v->posX += velocity;
      xMod = (v->velX < 0) ? -4 : 4;
      colRes |= holy_wall_col(&v->posX, v->posY, v->velX, -7, xMod);
      if (!(colRes & 1)) { /* tail wall probes never shatter (C1) */
        v->velX >>= 1;
        v->step++;
      }
      break;
    }
    case 4: { /* tail fall */
      int32_t xMod;
      if ((v->timer & 3) == 0) {
        holy_queue_factory(RICH_HOLYN_BP_FLAME, v->unk82,
                           holy_hi(v->posX), holy_hi(v->posY),
                           v->capturedLeft, 1u, s_lastTick);
        v->unk82 = (uint16_t)(v->unk82 + 1u);
      }
      v->velY += HOLY_FIX_12_128;
      if (v->velY > HOLY_FIX_4) v->velY = HOLY_FIX_4;
      v->posY += v->velY;
      colRes = holy_ground_col(&v->posX, &v->posY, 0, 0);
      v->posX += v->velX;
      xMod = (v->velX < 0) ? -4 : 4;
      colRes |= holy_wall_col(&v->posX, v->posY, v->velX, -7, xMod);
      if (colRes & 1) {
        v->velX <<= 1;
        v->step--;
      }
      break;
    }
    case 5:
    default:
      break; /* tombstone: post block below still ticks the timer */
  }
  if (v->step > 2u) {
    v->timer = (int16_t)(v->timer - 1);
    if (v->timer < 0) { /* death call: no pl_t3 write (native return) */
      holy_vial_kill(fsm, idx);
      return 0;
    }
    if (v->timer == 2) v->step = 5u;
    v->posY -= (5 * HOLY_Q16); /* cancel entry offset; sprite invisible */
  }
  v->hitFlags = 0u; /* this tick's pre-hit consumed by step 1 */
  if (fsm) fsm->pl_t3 = 2u;
  return 1;
}

static int holy_update_flame(RichFsm *fsm, int idx)
{
  RichHolyFlame *fl = &s_flame[idx];

  if (fl->step == 1u) {
    if (--fl->timer == 0) {
      fl->hitboxSaved = 2u;
      fl->hitboxState = 2u;
      holy_queue_factory(RICH_HOLYN_BP_EMBER, 3, holy_hi(fl->posX),
                         holy_hi(fl->posY) - 10, fl->facingLeft, 1u,
                         s_lastTick);
      fl->timer = 0x50;
      fl->unk80 = (uint16_t)((holy_rng_next() & 0xFu) + 0x12u);
      fl->angle = (uint16_t)(holy_rng_next() & 0xFFFu);
      fl->step = 2u;
    }
    if (fsm) fsm->pl_t3 = 2u;
    return 1;
  }
  if (fl->step != 2u) {
    if (fsm) fsm->pl_t3 = 2u;
    return 1;
  }
  { /* step 2 */
    int32_t xMod = fl->facingLeft ? 1 : -1;
    uint16_t angSnap = fl->angle;
    int32_t angleH;
    int32_t height;
    int i;

    fl->angle = (uint16_t)(fl->angle + 0xC0u);
    for (i = 0; i < 4; i++)
      fl->sp10[i] = (int16_t)(holy_hi(fl->posX) +
                              (holy_rsin((int32_t)angSnap + i * 1024) >> 10));
    fl->sp10[4] = (int16_t)holy_hi(fl->posX);
    fl->sp10[0] = (int16_t)(holy_hi(fl->posX) + xMod); /* tip pin */
    angleH = ((int32_t)fl->timer - 16) * 64 + 0xC00;
    height = ((holy_rsin(angleH) >> 8) + (int32_t)fl->unk80) * 3 >> 1;
    fl->height = (int16_t)height;
    fl->sp20[0] = (int16_t)(holy_hi(fl->posY) - height);
    fl->sp20[4] = (int16_t)holy_hi(fl->posY);
    fl->sp20[2] = (int16_t)((fl->sp20[0] + fl->sp20[4]) / 2);
    fl->sp20[1] = (int16_t)((fl->sp20[0] + fl->sp20[2]) / 2);
    fl->sp20[3] = (int16_t)((fl->sp20[2] + fl->sp20[4]) / 2);

    fl->timer = (int16_t)(fl->timer - 1);
    if (fl->timer < 0) { /* death call: no pl_t3 write */
      fl->active = 0u;
      return 0;
    }
    fl->hitboxState = (fl->timer & 3) ? 0u : fl->hitboxSaved;
    if (fl->timer < 0x15) fl->hitboxState = 0u;
    fl->cooling = (fl->timer <= (int16_t)(fl->variant * 2u + 0x18u)) ? 1u : 0u;
    for (i = 0; i < 4; i++) {
      if (fl->cooling) { /* native per-prim v0 fade, floored, copy v0->all */
        if (fl->rgbG[i] >= 10u) fl->rgbG[i] = (uint8_t)(fl->rgbG[i] - 5u);
        if (fl->rgbB[i] >= 10u) fl->rgbB[i] = (uint8_t)(fl->rgbB[i] - 5u);
        if (fl->rgbR[i] >= 16u) fl->rgbR[i] = (uint8_t)(fl->rgbR[i] - 8u);
        /* prim 0 v0 is 0, so its whole quad stays black (quirk kept) */
      }
      /* quad i verts/UV written here in native order */
      if (height < 7) { /* mid-loop kill: no pl_t3 write this call */
        fl->active = 0u;
        return 0;
      }
    }
    fl->halfH = (int16_t)(height >> 1);
    fl->offY = (int16_t)((-height) >> 1);
    fl->hasQuads = 1u;
    if (fsm) fsm->pl_t3 = 2u;
    return 1;
  }
}

static int holy_update_glass(int idx)
{
  RichHolyGlass *gl = &s_glass[idx];
  int i, k;

  gl->timer = (int16_t)(gl->timer - 1);
  if (gl->timer == 0) { /* death tick: no integration this call */
    gl->active = 0u;
    return 0;
  }
  gl->step = 1u;
  for (i = 0; i < 8; i++) {
    RichHolyGlassCarrier *c = &gl->car[i];
    /* Native hi-restore (pos.hi = x0) is the identity in this Q16
     * screen model once camera compensation is applied separately. */
    c->fakeX += c->velX;
    c->fakeY += c->velY;
    c->velY += HOLY_FIX_36_128;
  }
  for (i = 0; i < 8; i++) { /* shards rebuilt from carrier hi + offsets */
    RichHolyGlassShard *sh = &gl->sh[i];
    int32_t cx = holy_hi(gl->car[i].fakeX);
    int32_t cy = holy_hi(gl->car[i].fakeY);
    for (k = 0; k < 6; k++)
      sh->vert[k] = (int16_t)(((k & 1) ? cy : cx) +
                              s_glassOff[sh->shape][k]);
  }
  return 1; /* glass never writes pl_t3 */
}

static int holy_update_ember(int idx)
{
  RichHolyEmber *em = &s_ember[idx];
  int k;

  /* C4 native double-decrement: variant-3 case falls through into
   * case 4, decrementing unk7C twice per step-1 tick -> destroyed on
   * step-1 tick 16 (0x1F), not 31.  Movement runs only on ticks that
   * survive both decrements. */
  em->unk7C = (int16_t)(em->unk7C - 1);
  if (em->unk7C == 0) { em->active = 0u; return 0; }
  em->unk7C = (int16_t)(em->unk7C - 1);
  if (em->unk7C == 0) { em->active = 0u; return 0; }
  em->step = 1u;
  for (k = 0; k < 6; k++) {
    RichHolyEmberTile *t = &em->tile[k];
    t->posY += t->vy; /* step-1 case 3: posY += vy only (vx = 0) */
    t->posX += t->vx;
    t->delay = (int16_t)(t->delay - 1);
    if (t->delay < 0) t->hidden = 1u;
  }
  return 1;
}

/* ---- camera compensation ------------------------------------------------- */

static void holy_comp_pos(int32_t *posX, int32_t *posY,
                          int32_t *lastVX, int32_t *lastVY)
{
  int32_t dx = s_viewX - *lastVX;
  int32_t dy = s_viewY - *lastVY;
  if (dx != 0) *posX -= dx * HOLY_Q16;
  if (dy != 0) *posY -= dy * HOLY_Q16;
  *lastVX = s_viewX;
  *lastVY = s_viewY;
}

/* ---- public interface ---------------------------------------------------- */

void RichHolyN_Reset(void)
{
  memset(s_vial, 0, sizeof(s_vial));
  memset(s_flame, 0, sizeof(s_flame));
  memset(s_glass, 0, sizeof(s_glass));
  memset(s_ember, 0, sizeof(s_ember));
  memset(s_fac, 0, sizeof(s_fac));
  s_rng = 1u;
  s_seq = 0u;
  s_fseq = 0u;
  s_lastTick = 0u;
  s_viewX = 0;
  s_viewY = 0;
  s_playerScrX = 0;
  s_playerScrY = 0;
  s_liveLeft = 0u;
  s_ready = 1u;
  s_entries = 0;
  s_dropped = 0;
}

void RichHolyN_OnAttempt(void)
{
  if (!s_ready) RichHolyN_Reset(); /* no draw, no SFX (see header) */
}

int RichHolyN_Count(void)
{
  int i, n = 0;
  for (i = 0; i < RICH_HOLYN_MAX_VIAL; i++) if (s_vial[i].active) n++;
  for (i = 0; i < RICH_HOLYN_MAX_FLAME; i++) if (s_flame[i].active) n++;
  for (i = 0; i < RICH_HOLYN_MAX_GLASS; i++) if (s_glass[i].active) n++;
  for (i = 0; i < RICH_HOLYN_MAX_EMBER; i++) if (s_ember[i].active) n++;
  for (i = 0; i < RICH_HOLYN_MAX_FACTORY; i++) if (s_fac[i].active) n++;
  return n;
}

void RichHolyN_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick)
{
  int orderKind[40];
  int orderIdx[40];
  uint32_t orderSeq[40];
  int i, j, n = 0;

  if (!s_ready) RichHolyN_Reset();
  s_lastTick = tick;
  rich_step_camera(&s_viewX, &s_viewY);
  if (!out) return;
  s_playerScrX = (out->x_q16 >> 16) - s_viewX;
  s_playerScrY = (out->y_q16 >> 16) - s_viewY;
  s_liveLeft = (out->facing < 0) ? 1u : 0u;

  /* 1. Spawn event (C6/SS5.6): grunt draw + BP6 creation first. */
  if (out->spawn_subweapon == (uint8_t)RICH_HOLYN_PLW) {
    uint16_t grunt = holy_rng_next();
    uint32_t bucket = (uint32_t)grunt % 6u;
    if (bucket == 0u) RichSfxPlay((uint16_t)RICH_HOLYN_SFX_GRUNT_A);
    else if (bucket == 1u) RichSfxPlay((uint16_t)RICH_HOLYN_SFX_GRUNT_B);
    else if (bucket == 2u) RichSfxPlay((uint16_t)RICH_HOLYN_SFX_GRUNT_C);
    if (!holy_queue_factory(RICH_HOLYN_BP_VIAL, 0, s_playerScrX,
                            s_playerScrY, s_liveLeft, 0u, tick)) {
      rich_fsm_projectile_end(fsm, (uint8_t)RICH_HOLYN_PLW);
    }
  }

  /* 2. invuln-- for pre-existing flames (vial pre-hit ignores invuln). */
  for (i = 0; i < RICH_HOLYN_MAX_FLAME; i++)
    if (s_flame[i].active && s_flame[i].invuln > 0u)
      s_flame[i].invuln = (uint8_t)(s_flame[i].invuln - 1u);

  /* 3. Vial tick-start pre-hit (C2): step-1 vial only, last-tick box,
   * exactly-once damage+shatter; post-update vial test suppressed. */
  for (i = 0; i < RICH_HOLYN_MAX_VIAL; i++) {
    RichHolyVial *v = &s_vial[i];
    if (v->active && v->step == 1u) {
      int32_t wcx = holy_hi(v->posX) + s_viewX;
      int32_t wcy = holy_hi(v->posY) + s_viewY;
      if (holy_damage_at(fsm, wcx, wcy, 4, 4)) v->hitFlags = 1u;
    }
  }

  /* 4. Entity updates, reverse spawn order (collect snapshot first so
   * entities spawned in this tick's factory pass are excluded). */
  for (i = 0; i < RICH_HOLYN_MAX_VIAL; i++)
    if (s_vial[i].active) {
      orderKind[n] = 0; orderIdx[n] = i; orderSeq[n] = s_vial[i].bornSeq; n++;
    }
  for (i = 0; i < RICH_HOLYN_MAX_FLAME; i++)
    if (s_flame[i].active) {
      orderKind[n] = 1; orderIdx[n] = i; orderSeq[n] = s_flame[i].bornSeq; n++;
    }
  for (i = 0; i < RICH_HOLYN_MAX_GLASS; i++)
    if (s_glass[i].active) {
      orderKind[n] = 2; orderIdx[n] = i; orderSeq[n] = s_glass[i].bornSeq; n++;
    }
  for (i = 0; i < RICH_HOLYN_MAX_EMBER; i++)
    if (s_ember[i].active) {
      orderKind[n] = 3; orderIdx[n] = i; orderSeq[n] = s_ember[i].bornSeq; n++;
    }
  for (i = 0; i < n; i++)
    for (j = i + 1; j < n; j++)
      if (orderSeq[j] > orderSeq[i]) {
        int tk = orderKind[i], ti = orderIdx[i];
        uint32_t ts = orderSeq[i];
        orderKind[i] = orderKind[j]; orderIdx[i] = orderIdx[j];
        orderSeq[i] = orderSeq[j];
        orderKind[j] = tk; orderIdx[j] = ti; orderSeq[j] = ts;
      }

  for (i = 0; i < n; i++) {
    int kind = orderKind[i];
    int idx = orderIdx[i];
    int alive = 1;
    if (kind == 0) {
      RichHolyVial *v;
      if (!s_vial[idx].active) continue;
      v = &s_vial[idx];
      holy_comp_pos(&v->posX, &v->posY, &v->lastViewX, &v->lastViewY);
      alive = holy_update_vial(fsm, idx);
      if (!alive) continue;
      if (holy_offscreen(holy_hi(v->posX), holy_hi(v->posY))) {
        holy_vial_kill(fsm, idx); /* culled: no post test (vial: none) */
        continue;
      }
      /* C2: no post-update hit test for the vial, ever. */
    } else if (kind == 1) {
      RichHolyFlame *fl;
      if (!s_flame[idx].active) continue;
      fl = &s_flame[idx];
      holy_comp_pos(&fl->posX, &fl->posY, &fl->lastViewX, &fl->lastViewY);
      alive = holy_update_flame(fsm, idx);
      if (!alive) continue;
      if (holy_offscreen(holy_hi(fl->posX), holy_hi(fl->posY))) {
        fl->active = 0u;
        continue;
      }
      /* Post-update flame hit (oracle order), gated by hitboxState
       * (timer%4==0 && timer>=0x15, computed in step 2) + invuln. */
      if (fl->hitboxState != 0u && fl->invuln == 0u && fl->halfH > 0) {
        int32_t wcx = holy_hi(fl->posX) + s_viewX;
        int32_t wcy = holy_hi(fl->posY) + (int32_t)fl->offY + s_viewY;
        if (holy_damage_at(fsm, wcx, wcy, 4, (int32_t)fl->halfH))
          fl->invuln = (uint8_t)RICH_HOLYN_FLAME_NFI;
      }
    } else if (kind == 2) {
      RichHolyGlass *gl;
      int k;
      int32_t dx, dy;
      if (!s_glass[idx].active) continue;
      gl = &s_glass[idx];
      /* Camera compensation in one delta application: entity origin
       * (cull anchor) and every carrier fake share the same delta
       * (native prim-vert UNK02 shift + entity POS_CAMERA_LOCKED). */
      dx = s_viewX - gl->lastViewX;
      dy = s_viewY - gl->lastViewY;
      if (dx != 0 || dy != 0) {
        gl->posX -= dx * HOLY_Q16;
        gl->posY -= dy * HOLY_Q16;
        for (k = 0; k < 8; k++) {
          gl->car[k].fakeX -= dx * HOLY_Q16;
          gl->car[k].fakeY -= dy * HOLY_Q16;
        }
        gl->lastViewX = s_viewX;
        gl->lastViewY = s_viewY;
      }
      alive = holy_update_glass(idx);
      if (!alive) continue;
      if (holy_offscreen(holy_hi(gl->posX), holy_hi(gl->posY))) {
        gl->active = 0u;
        continue;
      }
      /* glass: no hit test, no pl_t3 */
    } else {
      RichHolyEmber *em;
      int k;
      int32_t dx, dy;
      if (!s_ember[idx].active) continue;
      em = &s_ember[idx];
      dx = s_viewX - em->lastViewX;
      dy = s_viewY - em->lastViewY;
      if (dx != 0 || dy != 0) {
        for (k = 0; k < 6; k++) {
          em->tile[k].posX -= dx * HOLY_Q16;
          em->tile[k].posY -= dy * HOLY_Q16;
        }
        em->lastViewX = s_viewX;
        em->lastViewY = s_viewY;
      }
      alive = holy_update_ember(idx);
      (void)alive; /* embers: no cull, no hit test (SS2.9) */
    }
  }

  /* 5. Factory pass (spawns run step 0; no updates this tick). */
  holy_factory_pass(fsm, tick);
}

/* ---- draw ---------------------------------------------------------------- */

static void holy_build_faded_pal(void)
{
  int k;
  if (s_fadedReady) return;
  s_palFaded[0] = 0u;
  for (k = 1; k < 16; k++) {
    uint16_t w = holy_water_pal[1][k];
    int r = (int)(w & 31u) >> 1;
    int g = (int)((w >> 5) & 31u) >> 1;
    int b = (int)((w >> 10) & 31u) >> 1;
    s_palFaded[k] = (uint16_t)((b << 10) | (g << 5) | r);
  }
  s_fadedReady = 1u;
}

/* Ag-cull rules (rich_agunea_draw ag_emit/ag_emit8): clearly offscreen
 * entries are culled silently (never counted dropped). */
static int holy_culled16(int sx, int sy)
{
  return sx < -16 || sx > 255 || sy < 0 || sy >= 224;
}

static int holy_culled8(int sx, int sy)
{
  return sx < -8 || sx > 255 || sy < 0 || sy > 0xEF;
}

/* Count would-be visible entries while Agunea-blocked (diagnostics). */
static int holy_count_blocked(void)
{
  int i, k, cnt = 0;
  for (i = 0; i < RICH_HOLYN_MAX_VIAL; i++) {
    RichHolyVial *v = &s_vial[i];
    if (v->active && v->step <= 1u &&
        !holy_culled8(holy_hi(v->posX) - 4, holy_hi(v->posY) - 4))
      cnt++;
  }
  for (i = 0; i < RICH_HOLYN_MAX_GLASS; i++) {
    RichHolyGlass *gl = &s_glass[i];
    if (!gl->active) continue;
    for (k = 0; k < 8; k++) {
      if (!holy_culled8(holy_hi(gl->car[k].fakeX) - 4,
                        holy_hi(gl->car[k].fakeY) - 4))
        cnt++;
    }
  }
  for (i = 0; i < RICH_HOLYN_MAX_FLAME; i++) {
    RichHolyFlame *fl = &s_flame[i];
    if (!fl->active || fl->step != 2u || !fl->hasQuads) continue;
    for (k = 0; k < 4; k++) {
      int cx = (fl->sp10[k] + fl->sp10[k + 1]) / 2;
      int cy = (fl->sp20[k] + fl->sp20[k + 1]) / 2;
      if (!holy_culled16(cx - 8, cy - 8)) cnt++;
    }
  }
  return cnt;
}

void RichHolyN_Draw(void)
{
  int phase;
  int i, k;
  uint8_t palVialDone = 0u, palFlameDone = 0u, palFadedDone = 0u;
  int order[24];
  int nfl = 0;

  s_entries = 0;
  s_dropped = 0;
  if (!s_ready) return;

  /* Agunea gate (Axe precedent): while Agunea emitted entries this
   * frame, homes + palette ids 4/5/6 belong to it; emit/register
   * nothing and count the blocked entries as dropped.  Integration
   * should additionally suppress Agunea on holy-live frames. */
  if (RichAgDraw_LastEntries() > 0) {
    s_dropped = holy_count_blocked();
    return;
  }

  phase = (int)(s_lastTick & 7u); /* global UV phase (all flames) */

  /* 1. Vial (prio 3, over body - inferred, research SS5.2). */
  for (i = 0; i < RICH_HOLYN_MAX_VIAL; i++) {
    RichHolyVial *v = &s_vial[i];
    int sx, sy;
    uint8_t slot;
    if (!v->active || v->step > 1u) continue; /* tail is invisible */
    sx = holy_hi(v->posX) - 4; /* centred 8x8 (screen space: no view) */
    sy = holy_hi(v->posY) - 4;
    if (holy_culled8(sx, sy)) continue;
    if (RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE() &&
        RICH_SUB_BIBLE_STRIP_RESERVE_SLOT(HOLY_HOME_VIAL)) { s_dropped++; continue; }
    if (RichOam_AllocLow(&slot, 1) < 1) { s_dropped++; continue; }
    if (!palVialDone) {
      RichPal_Register((uint8_t)RICH_HOLYN_PAL_VIAL, holy_water_pal[0],
                       (uint8_t)RICH_HOLYN_PAL_PRIO_VIAL);
      palVialDone = 1u;
    }
    RichOam_WriteEx(slot, sx, sy, (uint16_t)HOLY_HOME_VIAL,
                    (uint8_t)RICH_HOLYN_PAL_VIAL,
                    (uint8_t)RICH_HOLYN_PRIO_VIAL, 0u, 0u);
    s_entries++;
  }

  /* 2. Glass shards (prio 2, behind body). */
  for (i = 0; i < RICH_HOLYN_MAX_GLASS; i++) {
    RichHolyGlass *gl = &s_glass[i];
    if (!gl->active) continue;
    for (k = 0; k < 8; k++) {
      int sx = holy_hi(gl->car[k].fakeX) - 4;
      int sy = holy_hi(gl->car[k].fakeY) - 4;
      uint8_t slot;
      uint16_t home;
      if (holy_culled8(sx, sy)) continue;
      home = (uint16_t)(HOLY_HOME_GLASS0 +
                        (uint16_t)(gl->sh[k].shape * 2u + gl->sh[k].bright));
      if (RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE() &&
          RICH_SUB_BIBLE_STRIP_RESERVE_SLOT(home)) { s_dropped++; continue; }
      if (RichOam_AllocLow(&slot, 1) < 1) { s_dropped++; continue; }
      if (!palFlameDone) {
        RichPal_Register((uint8_t)RICH_HOLYN_PAL_FLAME, holy_water_pal[1],
                         (uint8_t)RICH_HOLYN_PAL_PRIO_FLAME);
        palFlameDone = 1u;
      }
      RichOam_WriteEx(slot, sx, sy, home, (uint8_t)RICH_HOLYN_PAL_FLAME,
                      (uint8_t)RICH_HOLYN_PRIO_BEHIND, 0u, 0u);
      s_entries++;
    }
  }

  /* 3. Flames oldest-first, whole-flame atomic, bottom quad first
   * (C5 drop order; 20-flame worst case 89 entries > 64 pool). */
  for (i = 0; i < RICH_HOLYN_MAX_FLAME; i++)
    if (s_flame[i].active && s_flame[i].step == 2u && s_flame[i].hasQuads)
      order[nfl++] = i;
  for (i = 0; i < nfl; i++)
    for (k = i + 1; k < nfl; k++)
      if (s_flame[order[k]].bornSeq < s_flame[order[i]].bornSeq) {
        int t = order[i]; order[i] = order[k]; order[k] = t;
      }
  for (i = 0; i < nfl; i++) {
    RichHolyFlame *fl = &s_flame[order[i]];
    int qx[4], qy[4], vis[4], nvis = 0, need = 0;
    uint8_t idx[4];
    int got;
    for (k = 0; k < 4; k++) {
      int cx = (fl->sp10[k] + fl->sp10[k + 1]) / 2;
      int cy = (fl->sp20[k] + fl->sp20[k + 1]) / 2;
      qx[k] = cx - 8; /* 16x16 centre-anchored */
      qy[k] = cy - 8;
      vis[k] = !holy_culled16(qx[k], qy[k]);
      if (vis[k] && ((RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE() &&
          RICH_SUB_BIBLE_STRIP_RESERVE_HOME(holy_flame_home(phase,k))) ||
          (RICH_SPARK_DISC_ACTIVE() && RICH_SPARK_DISC_HOME(holy_flame_home(phase,k))))) vis[k]=0;
      if (vis[k]) nvis++;
    }
    if (nvis == 0) continue;
    got = RichOam_AllocLow(idx, nvis);
    if (got < nvis) { /* whole flame dropped (never partial) */
      s_dropped += nvis;
      continue;
    }
    if (fl->cooling) {
      if (!palFadedDone) {
        holy_build_faded_pal();
        RichPal_Register((uint8_t)RICH_HOLYN_PAL_FADED, s_palFaded,
                         (uint8_t)RICH_HOLYN_PAL_PRIO_FADED);
        palFadedDone = 1u;
      }
    } else if (!palFlameDone) {
      RichPal_Register((uint8_t)RICH_HOLYN_PAL_FLAME, holy_water_pal[1],
                       (uint8_t)RICH_HOLYN_PAL_PRIO_FLAME);
      palFlameDone = 1u;
    }
    need = 0;
    for (k = 3; k >= 0; k--) { /* bottom quad (slice 3) first */
      uint8_t pal;
      if (!vis[k]) continue;
      pal = fl->cooling ? (uint8_t)RICH_HOLYN_PAL_FADED
                        : (uint8_t)RICH_HOLYN_PAL_FLAME;
      RichOam_WriteEx(idx[need++], qx[k], qy[k],
                      holy_flame_home(phase, k), pal,
                      (uint8_t)RICH_HOLYN_PRIO_BEHIND, 0u, 1u);
      s_entries++;
    }
  }
}

void RichHolyN_Upload(void)
{
  static const uint16_t kOff[4] = { 0u, 1u, 16u, 17u }; /* TL,TR,BL,BR */
  int i, k, phase;

  if (!s_ready || RichHolyN_Count() <= 0) return; /* gated; mode-20 host gate */
  phase = (int)(s_lastTick & 7u);

  /* Homes are compile-time constants in [0x60,0xEB] slots: inside
   * RICH_SUB_HOME_FIRST..LIMIT and outside HUD 0x1EA..0x1FF (C3). */
  if (!RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE()) {
    for (i = 0; i < RICH_HOLYN_MAX_VIAL; i++) {
      if (s_vial[i].active && s_vial[i].step <= 1u) {
        SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(HOLY_HOME_VIAL << 4)),
                      holy_water_tiles[0], 32);
        break;
      }
    }
  }
  for (i = 0; i < RICH_HOLYN_MAX_FLAME; i++) {
    if (s_flame[i].active && s_flame[i].step == 2u && s_flame[i].hasQuads) {
      int sl;
      for (sl = 0; sl < 4; sl++) {
        uint16_t home = holy_flame_home(phase, sl);
        if ((RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE() &&
            RICH_SUB_BIBLE_STRIP_RESERVE_HOME(home)) ||
            (RICH_SPARK_DISC_ACTIVE() && RICH_SPARK_DISC_HOME(home))) continue;
        for (k = 0; k < 4; k++) {
          uint16_t slot = (uint16_t)(home + kOff[k]);
          if (slot >= 0x1EAu) continue; /* HUD span guard (never fires) */
          SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(slot << 4)),
                        rich_holy_flame_tiles[phase * 4 + sl][k], 32);
        }
      }
      break;
    }
  }
  if (!RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE()) {
    for (i = 0; i < RICH_HOLYN_MAX_GLASS; i++) {
      if (s_glass[i].active) {
        int s;
        for (s = 0; s < 8; s++) {
          uint16_t home = (uint16_t)(HOLY_HOME_GLASS0 + (uint16_t)s);
          if (home >= 0x1EAu) continue;
          SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(home << 4)),
                        rich_holy_glass_tiles[s], 32);
        }
        break;
      }
    }
  }
}

int RichHolyN_LastEntries(void) { return s_entries; }
int RichHolyN_LastDropped(void) { return s_dropped; }

#endif /* RICHTER_PORT */
