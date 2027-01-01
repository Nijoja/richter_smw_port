/* rich_rebound_normal.c - normal Rebound Stone (PL_W 7, E42, BP50).
 *
 * Tick-exact transcription of session19 updateReboundStone with native
 * 2F8E8.c as tiebreaker.  Key constants (do not retune): BP50 delay 4
 * (spawn at throw+3, step 0 + prim update same tick), base angle
 * 0xE80 (right) / 0x980 (left) + ((rand & 0x7F) - 0x40), six substeps of
 * rcos*0x10 probes, constant 4 px/tick (speed 0x400), 16 LINE_G2 prims
 * (timer 20, fade 2/step1, 4/step2, grey re-equalise), bounds
 * [-0x40, 0x140], 15 bounces -> step 2 (64-tick lifeTimer tail, hitbox off
 * at lifeTimer 0x20), spawn-inside-solid unk84 = 4 (probe-less ticks that
 * still integrate), damage box 4x4 half-extents (never latches/deflects).
 *
 * RNG: self-contained copy of the BIOS/session19 LCG
 * (state = state*0x41C64E6D + 0x3039, out = (state>>16)&0x7FFF, seed 1),
 * identical in form to rich_ag_rng_next but on this family's own stream
 * (research S4.3: each family owns its stream in the port).  Draw order:
 * (1) grunt bucket %6 on the successful-throw tick, (2) angle jitter on the
 * BP50 spawn tick, (3) one draw per BP42 child at materialisation
 * (bounce+1, +4, +7; amount 3, timerCycle 3) - debris visuals deferred.
 * RichReboundN_OnAttempt deliberately draws nothing (pre-guard hook).
 *
 * Collision probe: read-only Map16 resolution copied from the lo/hi part of
 * RichHitBlockAt (smw_00.c) with scratch save/restore, returning SotN-style
 * effect bits.  Phase 1 is flat like the live session19 host: SOLID (1) for
 * every terrain tile under the shared vanilla classification
 * (rich_terrain_probe.h, groundfix: post-Modify hi!=0 - ground tops
 * lo<0x11, full-solid lo 0x11..0x6D, and slopes lo>=0x6E all flat);
 * 0 for page-0 (hi==0) tiles.  The old range test rejected ground
 * tops such as room 003's StdObj21 surface (hi=1, lo=0x00).
 * No slope bits are produced yet, but the full native Bounce1/Bounce2 table
 * (with native X-probe masks) is carried in the core so a later slope spike
 * is a bridge-only change.  RichSub_HitBlock/RichHitBlockAt are never
 * called on this path (they are reactive block breaks).
 *
 * Spawn anchor: native/BP50 FOLLOW_PLAYER reads the player entity position
 * on the spawn tick, which in this port is out->x_q16/y_q16 converted to
 * screen Q16, then y - 16px.  (rich_fsm_hurt_center_q16 is intentionally
 * not used: Agunea's shot uses hurtCy-8, but the rebound factory anchor is
 * the entity pos, not the hurtbox centre.)
 */
#ifdef RICHTER_PORT
#include "rich_rebound_normal.h"

#include <stdbool.h>
#include <string.h>

#include "rich_subweapon.h"   /* RichSub_DamageRect, VRAM home window */
#include "rich_vram_pager.h"
#include "rich_bible_normal.h"
#include "rich_agunea_game.h" /* rich_ag_rcos / rich_ag_rsin (table-exact) */
#include "rich_oam_alloc.h"
#include "rich_palette.h"
#include "rich_terrain_probe.h" /* shared groundfix solidity classification */
#include "richter_sfx.h"       /* RichSfxPlay */

/* SMW-host bridges declared locally, mirroring rich_subweapon.c /
 * rich_agunea_draw.c, to keep this TU free of the SMW mirror headers. */
void rich_step_camera(int32_t *x, int32_t *y);
void SmwCopyToVram(uint16_t vram_addr, const uint8_t *src, int n);
uint16_t GetLevelLayoutPtr_Vertical(int i);
uint16_t GetLevelLayoutPtr_Horizontal(int i);
uint8_t LmHook_ModifyMap16IDForSpecialBlocks(uint8_t a);
extern uint8_t g_ram[0x20000];
extern bool g_lunar_magic;

#define RB_Q16_ONE      65536
#define RB_SPEED        0x400
#define RB_BP50_DELAY   4
#define RB_LIFE_TAIL    0x40
#define RB_BOUNDS_LO    (-0x40)
#define RB_BOUNDS_HI    0x140
#define RB_NFI          32

/* SotN collision effect bits (game.h:1430-1457). */
#define RB_EFF_SOLID    0x0001u
#define RB_EFF_SIDE     0x0002u
#define RB_EFF_BLOCK    0x0003u
#define RB_EFF_0800     0x0800u
#define RB_EFF_1000     0x1000u
#define RB_EFF_2000     0x2000u
#define RB_EFF_4000     0x4000u
#define RB_EFF_8000     0x8000u
#define RB_EFF_MASK     (RB_EFF_8000 | RB_EFF_4000 | RB_EFF_2000 | \
                         RB_EFF_1000 | RB_EFF_0800 | RB_EFF_BLOCK)

/* g_ram offsets (variables.h): misc_game_mode 0x100, level layout flags
 * 0x5B, screens-in-level 0x5D, map16 lo scratch 0x1693, palace-switch
 * byte 0x1423 (also written by ModifyMap16IDForSpecialBlocks; saved
 * and restored around the probe, as the Entry2-based probes do),
 * LM level height 0x13D7 (u16). */
#define RB_RAM_MODE       (g_ram[0x100])
#define RB_RAM_LVLFLAGS   (g_ram[0x5B])
#define RB_RAM_SCREENS    (g_ram[0x5D])
#define RB_RAM_MAP16LO    (g_ram[0x1693])
#define RB_RAM_PALACE     (g_ram[0x1423])
#define RB_RAM_LMHEIGHT   (*(const uint16_t *)(g_ram + 0x13D7))

typedef struct RbPrim {
  int16_t  x0, y0, x1, y1;
  uint8_t  r0, g0, b0, r1, g1, b1;
  uint16_t drawMode;  /* 0x33 visible, |0x08 hidden; 0x01 TRANSP etc. native */
  uint16_t priority;  /* native player.zPriority+2; port has no such field */
  uint16_t timer;
} RbPrim;

typedef struct RbStone {
  uint8_t  active;
  uint8_t  step;        /* 1 = flying, 2 = fade tail */
  uint8_t  hitboxState; /* 2 until lifeTimer hits 0x20 in step 2 */
  uint8_t  invuln;
  uint8_t  unk80;       /* bounce count / live prim index */
  uint8_t  unk82;       /* bounced this frame */
  uint8_t  unk84;       /* spawn-inside-solid probe-less ticks */
  uint16_t serial;
  int16_t  angle;
  int16_t  lifeTimer;
  int32_t  posX, posY;  /* screen Q16 */
  int32_t  lastOrigX, lastOrigY; /* camera origin (px) at last carry */
  uint32_t spawnTick;
  RbPrim   prims[RICH_RB_PRIMS];
} RbStone;

typedef struct RbPend {
  uint8_t  active;
  uint8_t  delay;       /* BP50 countdown, decremented incl. creation tick */
  uint32_t createdTick;
  uint32_t seq;
} RbPend;

typedef struct RbBp42 {
  uint8_t  active;
  uint8_t  remaining;   /* children left to materialise (3) */
  uint32_t createdTick;
  uint32_t nextTick;    /* next child tick: +1, then +4, +7 */
  uint32_t seq;
} RbBp42;

#define RB_MAX_PEND   4u
#define RB_MAX_BP42   24u
#define RB_POOL_MAX   64u

static RbStone  s_rbStones[RICH_RB_MAX_STONES];
static RbPend   s_rbPend[RB_MAX_PEND];
static RbBp42   s_rbBp42[RB_MAX_BP42];
static uint32_t s_rbRng;
static uint16_t s_rbNextSerial;
static uint32_t s_rbSeq;
static uint32_t s_rbPoolDrops;
static uint8_t  s_rbReady;

/* ---- draw state -------------------------------------------------------- */

#define RB_PAL_ID     3u    /* only claimed on frames that emit a tile */
#define RB_PAL_PRIO   13u   /* below Agunea 10/11/12; last-wins hazard noted */
#define RB_SNES_PRIO  3u
#define RB_MAX_ENTRIES 64   /* low OAM pool 0..63 */

/* Synthesised grey ramp: index 0 transparent, 1..15 = grey5 levels
 * 2,4,6,8,10,12,14,17,19,21,23,25,27,29,31 replicated r=g=b (BGR555). */
static const uint16_t s_rbGrey[16] = {
  0x0000, 0x0842, 0x1084, 0x18C6, 0x2108, 0x294A, 0x318C, 0x39CE,
  0x4631, 0x4E53, 0x56B5, 0x5EF7, 0x6719, 0x6F3B, 0x77BD, 0x7FFF
};

/* 33 undirected angle bases (0..90 deg in 2.8125 deg steps), trig x4096.
 * Values are rich_ag_rcos/rsin sampled every 32 angle units (2.8125 deg),
 * i.e. round(4096*cos/sin(k*2.8125deg)) — identical to the FSM tables. */
static const int16_t s_rbCos[33] = { 4096,4091,4076,4052,4017,3973,3920,3857,
  3784,3703,3612,3513,3406,3290,3166,3035,2896,2751,2598,2440,2276,2106,1931,
  1751,1567,1380,1189,995,799,601,401,201,0 };
static const int16_t s_rbSin[33] = { 0,201,401,601,799,995,1189,1380,1567,1751,
  1931,2106,2276,2440,2598,2751,2896,3035,3166,3290,3406,3513,3612,3703,3784,
  3857,3920,3973,4017,4052,4076,4091,4096 };

typedef struct RbTileReq {
  uint8_t base;   /* 0..32 */
  uint8_t level;  /* 1..15 palette index */
  int8_t  clipLo, clipHi; /* generated-tile dominant-axis interval, -8..7 */
  uint8_t domY;   /* 1 = clip axis is tile Y, 0 = tile X */
} RbTileReq;

static RbTileReq s_rbPool[RB_POOL_MAX];
static int s_rbPoolCount;
static int s_rbEntries;
static int s_rbDropped;
static uint8_t s_rbPalDone;

/* ---- small helpers ----------------------------------------------------- */

static uint16_t rb_rng_next(void)
{
  s_rbRng = (uint32_t)(s_rbRng * 0x41C64E6Du + 0x3039u);
  return (uint16_t)((s_rbRng >> 16) & 0x7FFFu);
}

/* Screen-Q16 hi word with floor semantics (FIX_TO_I), sign-exact. */
static int32_t rb_hi(int32_t q)
{
  if (q >= 0) return q >> 16;
  return -(((-q) + 0xFFFF) >> 16);
}

static int32_t rb_abs32(int32_t v) { return v < 0 ? -v : v; }

static int rb_div_round(int32_t num, int32_t den) /* den > 0 */
{
  return num >= 0 ? (int)((num + den/2) / den)
                  : -(int)((-num + den/2) / den);
}

/* ---- pure Map16 probe -------------------------------------------------- */

/* Flat SOLID-only probe (phase 1).  Read-only: copies the lo/hi resolution
 * of RichHitBlockAt (smw_00.c:6546-6576) with save/restore of the map16-lo
 * scratch, but performs no block reaction.  Layer 2 is not probed (main
 * layer only, like RichHitBlockAt). */
static uint32_t rb_probe_effects(int32_t scrX, int32_t scrY,
                                 int32_t viewX, int32_t viewY)
{
  uint16_t px, py, addr;
  uint8_t r0, sx, oldLo, oldPal, lo, hi;
  int32_t wx = scrX + viewX;
  int32_t wy = scrY + viewY;

  if (RB_RAM_MODE != 20) return 0;
  if (RichSub_TiltingSolid(wx, wy, NULL)) return RB_EFF_SOLID; /* 0x80 platform */
  px = (uint16_t)wx;
  py = (uint16_t)wy;
  r0 = (uint8_t)(py & 0xF0u);

  if ((RB_RAM_LVLFLAGS & 1u) != 0) { /* vertical level */
    if ((py >> 8) >= 28 || (px >> 8) >= 2) return 0;
    r0 = (uint8_t)(r0 | (uint8_t)((px >> 4) & 0x0Fu));
    addr = (uint16_t)(GetLevelLayoutPtr_Vertical((int)(py >> 8)) +
                      (uint16_t)(((uint16_t)(px >> 8) << 8) | r0));
  } else { /* horizontal level */
    uint16_t maxY = g_lunar_magic ? RB_RAM_LMHEIGHT : (uint16_t)0x1B0;
    sx = (uint8_t)(px >> 8);
    if (py >= maxY || sx >= RB_RAM_SCREENS || sx >= 32) return 0;
    r0 = (uint8_t)(r0 | (uint8_t)((px >> 4) & 0x0Fu));
    addr = (uint16_t)(GetLevelLayoutPtr_Horizontal((int)sx) +
                      (uint16_t)(((uint16_t)(py >> 8) << 8) | r0));
  }

  oldLo = RB_RAM_MAP16LO;
  oldPal = RB_RAM_PALACE;
  RB_RAM_MAP16LO = g_ram[addr];
  hi = LmHook_ModifyMap16IDForSpecialBlocks(g_ram[addr + 0x10000]);
  lo = RB_RAM_MAP16LO;
  RB_RAM_MAP16LO = oldLo;
  RB_RAM_PALACE = oldPal;

  /* Groundfix (rich_terrain_probe.h): every post-Modify hi!=0 tile is
   * terrain - ground tops (lo<0x11), full-solid (0x11..0x6D incl. pipe
   * lo=63) and slopes (lo>=0x6E, phase-1 flat bounce).  Page-0 tiles
   * (hi==0: background/decorative/fill) return 0. */
  if (RichTerrain_TileSolid(hi, lo)) return RB_EFF_SOLID;
  return 0;
}

/* ---- bounce helpers (rebound_stone.h) ---------------------------------- */

static void rb_bounce1(RbStone *e, int32_t bounceAngle)
{
  e->angle = (int16_t)(2 * bounceAngle - (int32_t)e->angle);
  if (e->unk82 == 0) {
    e->unk80 = (uint8_t)(e->unk80 + 1u);
    e->unk82 = (uint8_t)(e->unk82 + 1u);
  }
}

static void rb_bounce2(RbStone *e, int32_t bounceAngle)
{
  if (e->unk82 == 0) {
    e->angle = (int16_t)(2 * bounceAngle - (int32_t)e->angle);
    e->unk80 = (uint8_t)(e->unk80 + 1u);
    e->unk82 = (uint8_t)(e->unk82 + 1u);
  }
}

/* ---- prim update ------------------------------------------------------- */

/* Native bottom-of-function prim loop (2F8E8.c:266-297).  entryX/entryY are
 * the stone's screen-hi position captured at function entry (after camera
 * carry, before integration); for step 0 the caller passes the post -16
 * snapshot.  Fade rate is 4 once step == 2 (including the transition tick),
 * else 2.  Grey re-equalise happens only in the timer==0 branch, exactly as
 * native: b1 fades, then r1=g1=b1 and r0=g0=b0=b1. */
static void rb_prim_update(RbStone *e, int32_t entryX, int32_t entryY)
{
  int32_t fadeRate = (e->step == 2) ? 4 : 2;
  int i;
  for (i = 0; i < (int)RICH_RB_PRIMS; i++) {
    RbPrim *p = &e->prims[i];
    if (e->unk82 != 0 && i == (int)e->unk80) {
      p->x0 = (int16_t)entryX;
      p->y0 = (int16_t)entryY;
      p->drawMode = (uint16_t)(p->drawMode & (uint16_t)~0x08u);
    }
    if (i == (int)e->unk80) {
      p->x1 = (int16_t)rb_hi(e->posX);
      p->y1 = (int16_t)rb_hi(e->posY);
    }
    if ((p->drawMode & 0x08u) == 0) {
      if (p->timer > 0) {
        p->timer = (uint16_t)(p->timer - 1u);
      } else {
        if (fadeRate < (int32_t)p->b1) p->b1 = (uint8_t)(p->b1 - fadeRate);
        p->r1 = p->g1 = p->b1;
        p->r0 = p->g0 = p->b0 = p->b1;
      }
    }
  }
}

static void rb_despawn(RbStone *e, RichFsm *fsm)
{
  e->active = 0;
  rich_fsm_projectile_end(fsm, (uint8_t)RICH_RB_PLW); /* exactly once */
}

/* ---- BP42 factory queue ------------------------------------------------ */

/* Bounce debris factory (BP42: amount 3, timerCycle 3, delay 0, entity-
 * created): children materialise at bounce+1, +4, +7, one in-core RNG draw
 * each; the debris entity itself is deferred (trace-only degradation pool,
 * sized for bounce-every-tick worst cases). */
static void rb_queue_bp42(uint32_t tick)
{
  int i;
  for (i = 0; i < (int)RB_MAX_BP42; i++) {
    if (s_rbBp42[i].active) continue;
    memset(&s_rbBp42[i], 0, sizeof(s_rbBp42[i]));
    s_rbBp42[i].active = 1;
    s_rbBp42[i].remaining = 3;
    s_rbBp42[i].createdTick = tick;
    s_rbBp42[i].nextTick = tick + 1u;
    s_rbSeq = s_rbSeq + 1u;
    s_rbBp42[i].seq = s_rbSeq;
    return;
  }
  s_rbPoolDrops++; /* documented drop: no draw consumed for a dropped child */
}

/* ---- stone step 1 ------------------------------------------------------ */

static void rb_step1(RbStone *e, int32_t viewX, int32_t viewY, uint32_t tick)
{
  int32_t speed = RB_SPEED;
  int32_t deltaX = rich_ag_rcos(e->angle) * 0x10;
  int32_t deltaY = -rich_ag_rsin(e->angle) * 0x10;
  int32_t currX = e->posX;
  int32_t currY = e->posY;
  int32_t i;

  if (e->unk84 == 0) {
    for (i = 0; i < 6; i++) {
      uint32_t flags;
      /* Y probe at (hi(currX), hi(currY + deltaY)). */
      flags = rb_probe_effects(rb_hi(currX), rb_hi(currY + deltaY),
                               viewX, viewY) & RB_EFF_MASK;
      if ((flags & RB_EFF_SOLID) != 0) {
        flags &= 0xFF00u;
        if (deltaY > 0) {
          if (flags == 0 || (flags & RB_EFF_0800) != 0) rb_bounce1(e, 0x800);
          if (flags == RB_EFF_8000) rb_bounce2(e, 0x200);
          if (flags == RB_EFF_8000 + RB_EFF_1000) rb_bounce2(e, 0x12E);
          if (flags == RB_EFF_8000 + RB_EFF_2000) rb_bounce2(e, 0xA0);
          if (flags == RB_EFF_8000 + RB_EFF_4000) rb_bounce2(e, 0x600);
          if (flags == RB_EFF_8000 + RB_EFF_4000 + RB_EFF_1000) rb_bounce2(e, 0x6D2);
          if (flags == RB_EFF_8000 + RB_EFF_4000 + RB_EFF_2000) rb_bounce2(e, 0x760);
        }
        if (deltaY < 0) {
          if (flags == 0 || (flags & RB_EFF_8000) != 0) rb_bounce1(e, 0x800);
          if (flags == RB_EFF_0800) rb_bounce2(e, 0xE00);
          if (flags == RB_EFF_0800 + RB_EFF_1000) rb_bounce2(e, 0xED2);
          if (flags == RB_EFF_0800 + RB_EFF_2000) rb_bounce2(e, 0xF60);
          if (flags == RB_EFF_0800 + RB_EFF_4000) rb_bounce2(e, 0xA00);
          if (flags == RB_EFF_0800 + RB_EFF_4000 + RB_EFF_1000) rb_bounce2(e, 0x92E);
          if (flags == RB_EFF_0800 + RB_EFF_4000 + RB_EFF_2000) rb_bounce2(e, 0x8A0);
        }
      }
      /* X probe at (hi(currX + deltaX), hi(currY)). */
      flags = rb_probe_effects(rb_hi(currX + deltaX), rb_hi(currY),
                               viewX, viewY) & RB_EFF_MASK;
      if ((flags & RB_EFF_SOLID) != 0) {
        flags &= 0xFF00u;
        if (deltaX > 0) {
          /* Native masks (2F8E8.c:160-164); session19's 0x6000 variants
           * are a documented mistranscription - do not port them. */
          if (flags == 0 || ((flags & 0x4800u) == 0x4800u) ||
              ((flags & 0xC000u) == 0xC000u)) rb_bounce1(e, 0x400);
          if (flags == RB_EFF_0800) rb_bounce2(e, 0xE00);
          if (flags == RB_EFF_0800 + RB_EFF_1000) rb_bounce2(e, 0xED2);
          if (flags == RB_EFF_0800 + RB_EFF_2000) rb_bounce2(e, 0xF60);
          if (flags == RB_EFF_8000) rb_bounce2(e, 0x200);
          if (flags == RB_EFF_8000 + RB_EFF_1000) rb_bounce2(e, 0x12E);
          if (flags == RB_EFF_8000 + RB_EFF_2000) rb_bounce2(e, 0xA0);
        }
        if (deltaX < 0) {
          /* Native masks (2F8E8.c:190-194). */
          if (flags == 0 || ((flags & 0x4800u) == 0x0800u) ||
              ((flags & 0xC000u) == 0x8000u)) rb_bounce1(e, 0x400);
          if (flags == RB_EFF_0800 + RB_EFF_4000) rb_bounce2(e, 0xA00);
          if (flags == RB_EFF_0800 + RB_EFF_4000 + RB_EFF_1000) rb_bounce2(e, 0x92E);
          if (flags == RB_EFF_0800 + RB_EFF_4000 + RB_EFF_2000) rb_bounce2(e, 0x8A0);
          if (flags == RB_EFF_8000 + RB_EFF_4000) rb_bounce2(e, 0x600);
          if (flags == RB_EFF_8000 + RB_EFF_4000 + RB_EFF_1000) rb_bounce2(e, 0x6D2);
          if (flags == RB_EFF_8000 + RB_EFF_4000 + RB_EFF_2000) rb_bounce2(e, 0x760);
        }
      }
      if (e->unk82 != 0) break; /* goto block_93 */
      currX += deltaX;
      currY += deltaY;
    }
  } else {
    e->unk84 = (uint8_t)(e->unk84 - 1u); /* probe-less, still integrates */
  }

block_93:
  if (e->unk82 != 0) {
    rb_queue_bp42(tick);
    RichSfxPlay((uint16_t)RICH_RB_SFX_TINK);
  }
  if (rb_hi(e->posX) < RB_BOUNDS_LO || rb_hi(e->posX) > RB_BOUNDS_HI ||
      rb_hi(e->posY) < RB_BOUNDS_LO || rb_hi(e->posY) > RB_BOUNDS_HI ||
      e->unk80 == 15) {
    e->step = 2; /* no integration this tick */
  } else {
    int32_t dx = ((rich_ag_rcos(e->angle) << 4) * speed) >> 8;
    int32_t dy = -((rich_ag_rsin(e->angle) << 4) * speed) >> 8;
    e->posX += dx;
    e->posY += dy;
  }
}

/* ---- stone spawn (E42 step 0) ------------------------------------------ */

static void rb_spawn_stone(RichFsm *fsm, const RichFsmOut *out, uint32_t tick,
                           int32_t viewX, int32_t viewY)
{
  RbStone *e = 0;
  int32_t entryX, entryY;
  int i;

  for (i = 0; i < (int)RICH_RB_MAX_STONES; i++) {
    if (!s_rbStones[i].active) { e = &s_rbStones[i]; break; }
  }
  if (!e) {
    /* Pool drop: silent despawn semantics, no SFX and no jitter draw
     * (native alloc precedes the angle draw), chain slot returned once. */
    s_rbPoolDrops++;
    rich_fsm_projectile_end(fsm, (uint8_t)RICH_RB_PLW);
    return;
  }

  memset(e, 0, sizeof(*e)); /* explicit slot zero-init (verify row 9) */
  e->active = 1;
  e->step = 1; /* step 0 sets step++ before the same-tick prim update */
  e->hitboxState = 2;

  e->posX = out->x_q16 - ((int32_t)viewX << 16);
  e->posY = out->y_q16 - ((int32_t)viewY << 16);
  e->posY -= (int32_t)(0x10 << 16);
  e->lastOrigX = viewX;
  e->lastOrigY = viewY;
  e->spawnTick = tick;
  s_rbNextSerial = (uint16_t)(s_rbNextSerial + 1u);
  if (s_rbNextSerial == 0) s_rbNextSerial = 1;
  e->serial = s_rbNextSerial;

  entryX = rb_hi(e->posX);
  entryY = rb_hi(e->posY);
  for (i = 0; i < (int)RICH_RB_PRIMS; i++) {
    RbPrim *p = &e->prims[i];
    p->r0 = p->g0 = p->b0 = 0xFFu;
    p->r1 = p->g1 = p->b1 = 0xFFu;
    p->priority = 0; /* native: player.zPriority+2 (no port equivalent) */
    p->drawMode = (uint16_t)(0x33u | (i != 0 ? 0x08u : 0u));
    p->x0 = p->x1 = (int16_t)entryX;
    p->y0 = p->y1 = (int16_t)entryY;
    p->timer = 20;
  }

  e->angle = (int16_t)((out->facing < 0 ? 0x980 : 0xE80) +
                       ((int32_t)(rb_rng_next() & 0x7Fu) - 0x40));
  e->lifeTimer = RB_LIFE_TAIL;
  e->unk80 = 0;
  e->unk82 = 0;
  if ((rb_probe_effects(rb_hi(e->posX), rb_hi(e->posY), viewX, viewY) &
       RB_EFF_SOLID) != 0) {
    e->unk84 = 4;
  }
  RichSfxPlay((uint16_t)RICH_RB_SFX_SWISH);
  rb_prim_update(e, entryX, entryY); /* step-0 fallthrough, same tick */
}

/* ---- per-stone update --------------------------------------------------- */

/* Returns 1 if the stone died this tick (despawn already reported). */
static int rb_update_stone(RbStone *e, RichFsm *fsm,
                           uint32_t tick, int32_t viewX, int32_t viewY)
{
  /* Camera carry (single carry, E42 + its prims, before the step):
   * keep the world position fixed as the camera moves. */
  {
    int32_t dBx = e->lastOrigX - viewX;
    int32_t dBy = e->lastOrigY - viewY;
    int i;
    if (dBx != 0 || dBy != 0) {
      e->posX += (dBx << 16);
      e->posY += (dBy << 16);
      for (i = 0; i < (int)RICH_RB_PRIMS; i++) {
        e->prims[i].x0 = (int16_t)(e->prims[i].x0 + dBx);
        e->prims[i].x1 = (int16_t)(e->prims[i].x1 + dBx);
        e->prims[i].y0 = (int16_t)(e->prims[i].y0 + dBy);
        e->prims[i].y1 = (int16_t)(e->prims[i].y1 + dBy);
      }
    }
    e->lastOrigX = viewX;
    e->lastOrigY = viewY;
  }

  {
    int32_t entryX = rb_hi(e->posX);
    int32_t entryY = rb_hi(e->posY);
    int i;

    e->unk82 = 0; /* reset every call (native 2F8E8.c:25) */
    if (e->step == 1) {
      rb_step1(e, viewX, viewY, tick);
    } else if (e->step == 2) {
      e->lifeTimer = (int16_t)(e->lifeTimer - 1);
      if (e->lifeTimer == 0) {
        rb_despawn(e, fsm); /* prim update skipped on the death tick */
        return 1;
      }
      if (e->lifeTimer == 0x20) e->hitboxState = 0;
      for (i = 0; i < (int)RICH_RB_PRIMS; i++) e->prims[i].timer = 0;
    }
    rb_prim_update(e, entryX, entryY);
  }

  /* Post-move hit test (never on the spawn tick).  Containers are stubbed
   * off in phase 1 (no block reaction, cf. research S4.3); sprites only
   * while invuln == 0.  A hit sets invuln = nFI (32) and nothing else:
   * hits never stop, latch or deflect the stone. */
  if (e->hitboxState != 0 && e->invuln == 0 && e->spawnTick != tick) {
    int32_t cx = rb_hi(e->posX) + viewX;
    int32_t cy = rb_hi(e->posY) + viewY;
    if (RichSub_DamageRect((int16_t)cx, (int16_t)cy, 4, 4) > 0) {
      e->invuln = RB_NFI;
    }
  }
  return 0;
}

/* ---- public API --------------------------------------------------------- */

void RichReboundN_Reset(void)
{
  memset(s_rbStones, 0, sizeof(s_rbStones));
  memset(s_rbPend, 0, sizeof(s_rbPend));
  memset(s_rbBp42, 0, sizeof(s_rbBp42));
  memset(s_rbPool, 0, sizeof(s_rbPool));
  s_rbRng = 1u;
  s_rbNextSerial = 0;
  s_rbSeq = 0;
  s_rbPoolDrops = 0;
  s_rbPoolCount = 0;
  s_rbEntries = 0;
  s_rbDropped = 0;
  s_rbPalDone = 0;
  s_rbReady = 1;
}

void RichReboundN_OnAttempt(void)
{
  /* Deliberate no-op (verify row 12): the grunt draw fires on the
   * successful-throw event in RichReboundN_Tick, never on this pre-guard
   * attempt hook, so rejected throws consume no RNG. */
}

int RichReboundN_Count(void)
{
  int i, n = 0;
  for (i = 0; i < (int)RICH_RB_MAX_STONES; i++)
    if (s_rbStones[i].active) n++;
  return n;
}

void RichReboundN_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick)
{
  int32_t viewX = 0, viewY = 0;
  int i;

  if (!s_rbReady) RichReboundN_Reset();
  if (!fsm || !out) return;
  rich_step_camera(&viewX, &viewY);

  /* 1. invuln-- for pre-existing stones (spawned before this tick). */
  for (i = 0; i < (int)RICH_RB_MAX_STONES; i++) {
    RbStone *e = &s_rbStones[i];
    if (e->active && e->spawnTick != tick && e->invuln > 0)
      e->invuln = (uint8_t)(e->invuln - 1u);
  }

  /* 2. Update existing stones in reverse serial order (newest first). */
  {
    RbStone *order[RICH_RB_MAX_STONES];
    int n = 0, a, b;
    for (i = 0; i < (int)RICH_RB_MAX_STONES; i++) {
      if (s_rbStones[i].active && s_rbStones[i].spawnTick != tick)
        order[n++] = &s_rbStones[i];
    }
    for (a = 0; a < n; a++)
      for (b = a + 1; b < n; b++)
        if (order[b]->serial > order[a]->serial) {
          RbStone *t = order[a]; order[a] = order[b]; order[b] = t;
        }
    for (i = 0; i < n; i++) {
      if (order[i]->active)
        (void)rb_update_stone(order[i], fsm, tick, viewX, viewY);
    }
  }

  /* 3. Throw attempt event: grunt draw + arm BP50 (delay 4). */
  if (out->spawn_subweapon == (uint8_t)RICH_RB_PLW) {
    uint32_t bucket = (uint32_t)(rb_rng_next() % 6u);
    RbPend *pend = 0;
    if (bucket == 0) RichSfxPlay((uint16_t)RICH_RB_SFX_VO_A);
    else if (bucket == 1) RichSfxPlay((uint16_t)RICH_RB_SFX_VO_B);
    else if (bucket == 2) RichSfxPlay((uint16_t)RICH_RB_SFX_VO_C);
    for (i = 0; i < (int)RB_MAX_PEND; i++) {
      if (!s_rbPend[i].active) { pend = &s_rbPend[i]; break; }
    }
    if (!pend) {
      s_rbPoolDrops++;
      rich_fsm_projectile_end(fsm, (uint8_t)RICH_RB_PLW);
    } else {
      memset(pend, 0, sizeof(*pend));
      pend->active = 1;
      pend->delay = RB_BP50_DELAY;
      pend->createdTick = tick;
      s_rbSeq = s_rbSeq + 1u;
      pend->seq = s_rbSeq;
    }
  }

  /* 4. Factories in reverse creation order (newest seq first), unified
   * across BP50 spawns and BP42 materialisations so same-tick RNG draws
   * interleave exactly like session19's reverse factory walk: a BP42
   * created after a BP50 consumes its child draw before that BP50's
   * spawn-jitter draw on a shared due tick.  BP50 countdowns decrement
   * incl. the creation tick first (delay 4 -> spawn at throw+3). */
  for (i = 0; i < (int)RB_MAX_PEND; i++) {
    if (s_rbPend[i].active && s_rbPend[i].delay > 0)
      s_rbPend[i].delay = (uint8_t)(s_rbPend[i].delay - 1u);
  }
  for (;;) {
    RbPend *bestPend = 0;
    RbBp42 *bestBp42 = 0;
    for (i = 0; i < (int)RB_MAX_PEND; i++) {
      RbPend *p = &s_rbPend[i];
      if (!p->active || p->delay != 0) continue;
      if (!bestPend || p->seq > bestPend->seq) bestPend = p;
    }
    for (i = 0; i < (int)RB_MAX_BP42; i++) {
      RbBp42 *f = &s_rbBp42[i];
      if (!f->active) continue;
      if ((int32_t)(tick - f->nextTick) < 0) continue;
      if (!bestBp42 || f->seq > bestBp42->seq) bestBp42 = f;
    }
    if (!bestPend && !bestBp42) break;
    if (bestBp42 && (!bestPend || bestBp42->seq > bestPend->seq)) {
      (void)rb_rng_next(); /* BP42 child draw; debris entity deferred */
      bestBp42->remaining = (uint8_t)(bestBp42->remaining - 1u);
      if (bestBp42->remaining == 0) bestBp42->active = 0;
      else bestBp42->nextTick = bestBp42->nextTick + 3u;
    } else {
      bestPend->active = 0;
      rb_spawn_stone(fsm, out, tick, viewX, viewY);
    }
  }
}

/* ---- rendering ---------------------------------------------------------- */

/* Pool slot -> 16x16 home (slot index in the 0x6000 OBJ page).  Cells are
 * allocated bank-0 rows 6..14 first, then bank-1 rows 0.. - the same cell
 * order as Agunea's layout - so every home is >= RICH_SUB_HOME_FIRST slot
 * (0x52) and, with at most 64 pool slots (last home 0x14E, members to
 * 0x15F), far below the HUD span (slots 0x1EA..0x1FF).  Homes overlap
 * Agunea's, which is why upload/draw must be gated to one family per
 * frame (see header). */
static uint16_t rb_pool_home(int slot)
{
  int row, col;
  if (slot < 40) {
    row = 6 + (slot / 8) * 2;
    col = (slot % 8) * 2;
    return (uint16_t)(row * 16 + col);
  }
  slot -= 40;
  row = (slot / 8) * 2;
  col = (slot % 8) * 2;
  return (uint16_t)(0x100u + (uint16_t)(row * 16 + col));
}

/* Undirected-slope quantiser (0..90 deg in 2.8125 deg steps, 33 bases). */
static void rb_orientation(int dvx, int dvy, int *baseIdx, uint8_t *flips)
{
  static const int kTanBnd[16] = { 245, 738, 1233, 1735, 2246, 2767, 3304, 3857, 4433, 5034, 5665, 6332, 7043, 7804, 8626, 9521 }; /* x10000, tan((k+1/2)*2.8125deg) */
  int adx = dvx < 0 ? -dvx : dvx;
  int ady = dvy < 0 ? -dvy : dvy;
  int a = adx >= ady ? adx : ady;
  int b = adx >= ady ? ady : adx;
  int k = 0, i;
  if (a > 0) {
    int r = (b * 10000) / a;
    for (i = 0; i < 16; i++)
      if (r > kTanBnd[i]) k++;
  }
  *flips = 0u;
  if (adx >= ady) *baseIdx = k;
  else *baseIdx = 32 - k;
  if (dvx * dvy < 0) *flips = (uint8_t)RICH_OAM_FLIP_V;
}

/* Dedupe a (base, level, clipLo, clipHi, domY) request into the pool
 * (first-use order).  Returns the pool slot, or -1 when the 64-home pool
 * is exhausted. */
static int rb_pool_find(int base, int level, int clipLo, int clipHi, int domY)
{
  int i;
  for (i = 0; i < s_rbPoolCount; i++) {
    if (s_rbPool[i].base == (uint8_t)base &&
        s_rbPool[i].level == (uint8_t)level &&
        s_rbPool[i].clipLo == (int8_t)clipLo &&
        s_rbPool[i].clipHi == (int8_t)clipHi &&
        s_rbPool[i].domY == (uint8_t)domY)
      return i;
  }
  if (s_rbPoolCount >= (int)RB_POOL_MAX) return -1;
  s_rbPool[s_rbPoolCount].base = (uint8_t)base;
  s_rbPool[s_rbPoolCount].level = (uint8_t)level;
  s_rbPool[s_rbPoolCount].clipLo = (int8_t)clipLo;
  s_rbPool[s_rbPoolCount].clipHi = (int8_t)clipHi;
  s_rbPool[s_rbPoolCount].domY = (uint8_t)domY;
  return s_rbPoolCount++;
}

/* One 8x8 quadrant of the procedurally generated thin-line tile for
 * (base, level): a 1-px streak through the 16x16 tile centre along the
 * base angle, generated by inverse rotation about the centre (the
 * Agunea ag_rot_tile_bytes technique on an ideal line source).  Pixel
 * index = level (1..15) on the streak, 0 transparent elsewhere.  The
 * across band is (-0.5, +0.5] px (one tie side), so horizontal/vertical
 * bases are exactly 1 px; worst-case deviation from the true segment is
 * the Agunea-documented <1.1 px inside a tile. */
static void rb_tile_quadrant(int base, int level, int quad, int clipLo, int clipHi,
                             int domY, uint8_t out[32])
{
  int32_t cosA = s_rbCos[base];
  int32_t sinA = s_rbSin[base];
  int ox = (quad & 1) * 8;
  int oy = (quad >> 1) * 8;
  int r, c, plane;

  memset(out, 0, 32);
  for (r = 0; r < 8; r++) {
    for (c = 0; c < 8; c++) {
      int32_t X = 2 * (ox + c) - 15;
      int32_t Y = 2 * (oy + r) - 15;
      int domOff = domY ? (oy + r) - 8 : (ox + c) - 8;
      if (domOff < clipLo || domOff > clipHi) continue;
      int32_t across = -sinA * X + cosA * Y; /* x8192 per px */
      if (across <= -4096 || across > 4096) continue;
      for (plane = 0; plane < 4; plane++) {
        if ((level >> plane) & 1) {
          out[(plane >> 1) * 16 + r * 2 + (plane & 1)] |=
            (uint8_t)(1u << (7 - c));
        }
      }
    }
  }
}

static void rb_emit_tile(int sx, int sy, int base, int level, uint8_t flips,
                         int clipLo, int clipHi, int domY)
{
  uint8_t slot;
  int poolSlot;
  uint16_t home;
  /* Offscreen tiles are culled silently (Agunea convention) and must not
   * consume a pool home. */
  if (sx < -16 || sx > 255 || sy < 0 || sy >= 224) return;
  if (s_rbEntries >= RB_MAX_ENTRIES) { s_rbDropped++; return; }
  poolSlot = rb_pool_find(base, level, clipLo, clipHi, domY);
  if (poolSlot < 0) { s_rbDropped++; return; }
  home = rb_pool_home(poolSlot);
  if ((RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE() &&
      RICH_SUB_BIBLE_STRIP_RESERVE_HOME(home)) ||
      (RICH_SPARK_DISC_ACTIVE() && RICH_SPARK_DISC_HOME(home))) { s_rbDropped++; return; }
  if (RichOam_AllocLow(&slot, 1) < 1) { s_rbDropped++; return; }
  /* Palette policy (verify row 4): logical id 3 is also the ghost dim-fade
   * stage.  Like Agunea's flash id-6 gating, claim it only on frames that
   * actually emit a rebound tile, at weapon priority 13 (below Agunea's
   * 10/11/12).  Same-frame ghost entries staged at id 3 (r0 < 88) will be
   * tinted with the grey ramp for that frame - accepted/documented; base
   * (non-SotN) sprites are never recoloured by the pager.  Frames with no
   * rebound tile leave the ghost row untouched. */
  if (!s_rbPalDone) {
    RichPal_Register((uint8_t)RB_PAL_ID, s_rbGrey, (uint8_t)RB_PAL_PRIO);
    s_rbPalDone = 1;
  }
  RichOam_WriteEx(slot, sx, sy, home,
                  (uint8_t)RB_PAL_ID, (uint8_t)RB_SNES_PRIO, flips, 1u);
  s_rbEntries++;
}

/* Fade grey (0..255, r=g=b) -> ramp index 1..15 (research quantisation). */
static int rb_grey_level(int grey)
{
  int idx = 1 + ((grey * 14) + 127) / 255;
  if (idx < 1) idx = 1;
  if (idx > 15) idx = 15;
  return idx;
}

void RichReboundN_Draw(void)
{
  RbStone *order[RICH_RB_MAX_STONES];
  int n = 0, i, a, b, ordinal;

  s_rbEntries = 0;
  s_rbDropped = 0;
  s_rbPalDone = 0;
  s_rbPoolCount = 0; /* pool is rebuilt (first-use order) every frame */
  if (!s_rbReady) return;

  for (i = 0; i < (int)RICH_RB_MAX_STONES; i++)
    if (s_rbStones[i].active) order[n++] = &s_rbStones[i];
  for (a = 0; a < n; a++)
    for (b = a + 1; b < n; b++)
      if (order[b]->serial > order[a]->serial) {
        RbStone *t = order[a]; order[a] = order[b]; order[b] = t;
      }

  /* Round-robin by tile ordinal across stones (newest first) and segments
   * (live segment unk80 first, then frozen bounce segments newest ->
   * oldest).  Ordinal 0 is the tile at the segment's x1 (head/vertex) end,
   * so every segment keeps a stub at its vertex before any segment is
   * drawn completely (research S5.2). */
  for (ordinal = 0; ordinal < 64; ordinal++) {
    int any = 0;
    for (i = 0; i < n; i++) {
      RbStone *e = order[i];
      int seg;
      for (seg = (int)e->unk80; seg >= 0; seg--) {
        RbPrim *p = &e->prims[seg];
        int dx, dy, cheby, tiles, fromStart, num, den, cx, cy, base, level;
        int domY, clipLo, clipHi;
        uint8_t flips;
        int grey;
        if ((p->drawMode & 0x08u) != 0) continue; /* hidden prim */
        dx = (int)p->x1 - (int)p->x0;
        dy = (int)p->y1 - (int)p->y0;
        if (rb_abs32(dx) + rb_abs32(dy) < 2) continue; /* speckle gate */
        if (p->b0 == 0 && p->b1 == 0) continue; /* fully faded: invisible */
        cheby = rb_abs32(dx) > rb_abs32(dy) ? rb_abs32(dx) : rb_abs32(dy);
        tiles = (cheby + 15) / 16;
        if (tiles < 1) tiles = 1;
        if (ordinal >= tiles) continue;
        any = 1;
        fromStart = tiles - 1 - ordinal; /* ordinal 0 = head (x1) tile */
        num = 2 * fromStart + 1;
        den = 2 * tiles;
        cx = (int)p->x0 + rb_div_round(dx * num, den);
        cy = (int)p->y0 + rb_div_round(dy * num, den);
        grey = (int)p->b0 + (((int)p->b1 - (int)p->b0) * num) / den; /* unchanged */
        level = rb_grey_level(grey);
        rb_orientation(dx, dy, &base, &flips);
        domY = rb_abs32(dy) > rb_abs32(dx);
        clipLo = domY ? (p->y0 < p->y1 ? p->y0 - cy : p->y1 - cy)
                      : (p->x0 < p->x1 ? p->x0 - cx : p->x1 - cx);
        clipHi = domY ? (p->y0 > p->y1 ? p->y0 - cy : p->y1 - cy)
                      : (p->x0 > p->x1 ? p->x0 - cx : p->x1 - cx);
        if (clipLo < -8) clipLo = -8;
        if (clipHi > 7) clipHi = 7;
        if (domY && (flips & RICH_OAM_FLIP_V)) {
          int t = clipLo; clipLo = -1 - clipHi; clipHi = -1 - t;
        }
        if (clipLo > clipHi) /* unreachable guard (C2) */
          clipLo = clipHi = (domY && (flips & RICH_OAM_FLIP_V)) ? -1 : 0;
        rb_emit_tile(cx - 8, cy - 8, base, level, flips,
                     clipLo, clipHi, domY);
      }
    }
    if (!any) break;
  }
}

void RichReboundN_Upload(void)
{
  static const uint16_t kOff[4] = { 0u, 1u, 16u, 17u }; /* TL,TR,BL,BR */
  uint16_t slotLo, slotHi;
  int i, k;

  /* Upload only while active: no pool requests recorded by the last Draw
   * means no rebound entries reference these homes this frame.  Tiles are
   * re-DMA'd every upload while live (cached RAM bitmaps only) because
   * the pager/base uploads clobber shared OBJ rows between frames. */
  if (!s_rbReady || s_rbPoolCount <= 0) return;

  slotLo = (uint16_t)((RICH_SUB_HOME_FIRST - 0x6000u) / 0x10u);  /* 0x52 */
  slotHi = (uint16_t)((RICH_SUB_HOME_LIMIT - 0x6000u) / 0x10u);  /* 0x1FF */

  for (i = 0; i < s_rbPoolCount; i++) {
    uint16_t home = rb_pool_home(i);
    if ((RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE() &&
        RICH_SUB_BIBLE_STRIP_RESERVE_HOME(home)) ||
        (RICH_SPARK_DISC_ACTIVE() && RICH_SPARK_DISC_HOME(home))) continue;
    if (home < slotLo || home > slotHi) continue;
    if ((uint32_t)(home + 17u) > (uint32_t)slotHi) continue;
    for (k = 0; k < 4; k++) {
      uint8_t tileBytes[32];
      rb_tile_quadrant(s_rbPool[i].base, s_rbPool[i].level, k,
                       s_rbPool[i].clipLo, s_rbPool[i].clipHi, s_rbPool[i].domY, tileBytes);
      SmwCopyToVram((uint16_t)(0x6000u +
                               (uint16_t)((home + kOff[k]) << 4)),
                    tileBytes, 32);
    }
  }
}

#endif /* RICHTER_PORT */
