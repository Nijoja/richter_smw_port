/* rich_dagger_crash.c - Thousand Edge crash-id-21 module (PLW1 dagger).
 *
 * Self-contained live behaviour: own factory (BP44 timing), own 128-slot
 * dagger pool, own tick counter, own read-only solid probe.  Tick-exact
 * constants from research_w13_dagger.md SSS2/SS4.5 with verify_w13_dagger
 * corrections C1 (homes 0x52-0x55), C3 (lo-byte solid predicate), C4
 * (box-front block probe with changed detection), C5 (palette id-6 guard),
 * C6/D5 (no spark RNG here; crash counter survives reset), C7/C8 (draw
 * order + post-step snapshot), C9 (left-bake 1px caveat, noted below).
 *
 * Deliberate divergences/integration notes are flagged inline with the
 * research/verify ids (D1 tink id, D2 spawn-tick hidden, D6 slopes).
 */
#include "rich_dagger_crash.h"

#ifdef RICHTER_PORT

#include <string.h>

#include "rich_subweapon.h"        /* RichSub_DamageRect / RichSub_HitBlock */
#include "rich_subweapon_art.h"    /* dagger_tiles[3], dagger_pal[2] */
#include "rich_oam_alloc.h"        /* RichOam_AllocLow / RichOam_WriteEx */
#include "rich_palette.h"          /* RichPal_Register / RichPal_WeaponMask */
#include "rich_terrain_probe.h"    /* shared groundfix solidity classification */
#include "richter_sfx.h"           /* RichSfxPlay */
#include "funcs.h"                 /* GetPlayerLevelCollisionMap16ID_Entry2 */
#include "common_rtl.h"            /* types.h + g_ram (for variables.h) */
#include "variables.h"             /* SMW map16 scratch globals (macros) */

/* Identical prototype to richter_step.h (already pulled in via
 * funcs.h -> smw_rtl.h); restated like rich_subweapon.c:17 because the
 * Agunea/dagger draw path avoids depending on that chain explicitly. */
void rich_step_camera(int32_t *x, int32_t *y);

#define RICH_DAGGERC_Q16        65536
/* VRAM homes, slots 0x52-0x55 (addr 0x6520+).  C1: contract-free
 * (>= RICH_SUB_HOME_FIRST slot 0x52, arm ends 0x51), below Agunea's first
 * home (slot 0x60), and disjoint from the HUD icon span 0x1EA-0x1FF
 * which richter_draw.c uploads after RichSub_Upload every mode-20 frame.
 * The research draft's 0x1FA-0x1FD homes are exactly that HUD span - do
 * not use them. */
#define RICH_DAGGERC_HOME_T0    0x52u
#define RICH_DAGGERC_HOME_T1    0x53u
#define RICH_DAGGERC_HOME_T2    0x54u
#define RICH_DAGGERC_HOME_TRAIL 0x55u

/* Logical palette ids: 4 = dagger_pal[0] (native CLUT 0x1AB), 5 =
 * dagger_pal[1] (0x1AC), flicker-selected per frame period 4; 6 = trail
 * row (C5: shared with Agunea flash, guarded below).  SNES OBJ prio 3
 * mirrors AG_PRIO in rich_agunea_draw.c. */
#define RICH_DAGGERC_PAL_1AB    4u
#define RICH_DAGGERC_PAL_1AC    5u
#define RICH_DAGGERC_PAL_TRAIL  6u
#define RICH_DAGGERC_OAM_PRIO   3u
#define RICH_DAGGERC_MAX_ENTRIES 64   /* low OAM pool 0..63 (shared) */

/* BP44 / flight / bounce constants (research SS2, SS4.5, SS6 do-not-retune). */
#define RICH_DAGGERC_FACTORY_DELAY   8
#define RICH_DAGGERC_FACTORY_CYCLE   4
#define RICH_DAGGERC_FACTORY_AMOUNT  128
#define RICH_DAGGERC_FLIGHT_SPEED    (8 * RICH_DAGGERC_Q16)
#define RICH_DAGGERC_FLIGHT_SUBSTEPS 8
#define RICH_DAGGERC_SENSOR_X        8
#define RICH_DAGGERC_BOUNCE_TIMER    64
#define RICH_DAGGERC_BOUNCE_VY       (-163840)  /* FIX(-2.5) Q16 */
#define RICH_DAGGERC_GRAVITY         8192       /* FIX(0.125) Q16 */
#define RICH_DAGGERC_HIT_TIMER       4
#define RICH_DAGGERC_BOX_OFF_X       4          /* centre = x + dir*4 */
/* Hitbox half-extents (4,2) for the native 8x4 box (research SS2.3 /
 * SS4.5 rule 6: centre (x+dir*4, y), half (4,2)). */
#define RICH_DAGGERC_BOX_HW          4
#define RICH_DAGGERC_BOX_HH          2
#define RICH_DAGGERC_TRAIL_MAX_TILES 6

/* Left-emission row fudge (C9): 0 = follow the research SS5 emission
 * exactly.  If live pixel-checking shows the W3 left bake sits 1 px low
 * vs native, set this to -1 (applied to sy for dir<0 bodies). */
#define RICH_DAGGERC_LEFT_DY         0

/* Native crash Y offsets D_80155E98 (engine.js:4095). */
static const int8_t kCrashOffsets[8] = { -5, -9, -3, -13, -5, 1, -7, -1 };

/* Trail raster tile: 1-px row at tile row 3, palette index 1 only.
 * SNES 4bpp planar: row 3 plane-0 byte is byte 6 (index 1 = plane0 bit).
 * Emitted at (x, y_px-4) so the row lands on native line y-1. */
static const uint8_t s_trailTile[32] = {
  0, 0, 0, 0, 0, 0, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0, 0,
  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};
/* Trail palette row (logical id 6): native LINE_G2 rgb (127,63,0) is
 * BGR555 = R15,G7,B0 = 0x00EF at index 1; index 0 transparent-black. */
static const uint16_t s_trailPal[16] = {
  0x0000, 0x00EF, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

typedef struct RichDaggerCEnt {
  uint8_t  active;
  uint8_t  step;         /* 1 flight, 2 bounce, 3 hit-freeze */
  int8_t   facing;       /* launch facing (-1/+1), immutable */
  int8_t   dir;          /* == facing sign in step 1 (draw bake select) */
  int32_t  x_q16, y_q16;
  int32_t  vx_q16, vy_q16;
  int32_t  timer;        /* flight count-up / bounce countdown / hit timer */
  uint16_t angle;        /* bounce rotate accumulator, &0xFFF (state only;
                          * interim draw is upright, research SS5/O2) */
  uint32_t factoryTick;  /* own-tick at spawn: skip update+draw (D2) */
  uint32_t serial;       /* spawn order: bodies draw oldest-first */
} RichDaggerCEnt;

static RichDaggerCEnt s_ent[RICH_DAGGERC_POOL_MAX];
static uint8_t  s_factoryActive;
static uint16_t s_factoryDelay;
static uint16_t s_factorySpawned;
/* Native D_8017588C: incremented per crash spawn, NEVER reset anywhere
 * (D5).  Kept outside every reset path on purpose; only static zero at
 * program start touches it. */
static uint32_t s_crashCounter;
static uint32_t s_nextSerial;
static uint32_t s_ownTick;
static uint32_t s_lastParamTick;
static int32_t  s_viewX, s_viewY;
static int      s_drawEntries, s_drawDropped;
static uint32_t s_wallSparks;              /* diagnostics (D8: event only) */
static int32_t  s_lastSparkX, s_lastSparkY;

/* ---- own read-only solid probe ------------------------------------------
 * Passive map16 read at an arbitrary world pixel point, mirroring
 * RichPlayerWallBlocked (smw_00.c:6393): Entry2 reads blocks_xpos/ypos
 * plus the temp8e layer byte, so set the point directly, test the C3
 * predicate, restore every scratch byte Entry2/WallRun machinery touches
 * (blocks_xpos/ypos, processed-tile lo, palace byte, temp8e).  The
 * sensor must never route through RichHitBlockAt reactions (verify S8.8):
 * this probe writes nothing but restored scratch.
 * Predicate (groundfix): shared vanilla terrain classification
 * (rich_terrain_probe.h) on the post-Modify hi byte from Entry2.
 * The old C3 range test was RichHitBlockAt's page-1 BLOCK test and
 * rejected ground tops (hi=1, lo<0x11) and slopes (lo>=0x6E).
 * Layer 2 included when the level uses it,
 * mirroring RichPlayerWallBlocked's flags&0x80 branch. */
static void dg_probe_map16(int32_t wx, int32_t wy, int layer2,
                           uint8 *hiOut, uint8 *loOut) {
  uint16 sx = blocks_xpos, sy = blocks_ypos;
  uint8 stile = blocks_currently_processed_map16_tile_lo;
  uint8 sspecial = misc_color_of_palace_switch_pressed2;
  uint8 ste = temp8e;
  PairU16 p;

  if (layer2) {
    blocks_xpos = (uint16)((uint16)(int32_t)(uint16)wx +
                           misc_second_level_layer_xpos);
    blocks_ypos = (uint16)((uint16)(int32_t)(uint16)wy +
                           misc_second_level_layer_ypos);
    temp8e = (uint8)(misc_level_layout_flags & 0x82);
  } else {
    blocks_xpos = (uint16)wx;
    blocks_ypos = (uint16)wy;
    temp8e = (uint8)(misc_level_layout_flags & 0x41);
  }
  /* Entry2's k argument is unused by its body (smw_00.c:6471); the point
   * arrives via blocks_xpos/ypos, exactly as WallRun arranges it. */
  p = GetPlayerLevelCollisionMap16ID_Entry2(0);
  *hiOut = (uint8)LOBYTE(p.first);
  *loOut = (uint8)p.second;

  blocks_xpos = sx;
  blocks_ypos = sy;
  blocks_currently_processed_map16_tile_lo = stile;
  misc_color_of_palace_switch_pressed2 = sspecial;
  temp8e = ste;
}

static int dg_is_full_solid(uint8 hi, uint8 lo) {
  return RichTerrain_TileSolid(hi, lo);
}

static int dg_point_solid(int32_t wx, int32_t wy) {
  uint8 hi, lo;
  if (RichSub_TiltingSolid(wx, wy, NULL)) return 1; /* 0x80 platform */
  dg_probe_map16(wx, wy, 0, &hi, &lo);
  if (dg_is_full_solid(hi, lo)) return 1;
  if ((misc_level_layout_flags & 0x80) != 0) {
    dg_probe_map16(wx, wy, 1, &hi, &lo);
    if (dg_is_full_solid(hi, lo)) return 1;
  }
  return 0;
}

/* Front-point block test (C4): the box-front point (x+dir*8, y) is where
 * the container-first break must win over the +8 sensor bounce in the
 * same tick.  RichHitBlockAt returns 1 for any in-range tile, so
 * "broke" means the map16 pair changed across the RichSub_HitBlock
 * reaction at the same address.  Page-0 (hi==0) points skip the call
 * entirely (RichHitBlockAt would no-op there) - also the fast path for
 * open-air probes. */
static int dg_hit_block_front(int32_t fx, int32_t fy) {
  uint8 hi0, lo0, hi1, lo1;
  dg_probe_map16(fx, fy, 0, &hi0, &lo0);
  if (hi0 == 0) return 0;
  (void)RichSub_HitBlock((int16_t)fx, (int16_t)fy);
  dg_probe_map16(fx, fy, 0, &hi1, &lo1);
  return (hi0 != hi1 || lo0 != lo1) ? 1 : 0;
}

/* ---- factory spawn --------------------------------------------------------
 * Returns 1 on spawn.  On pool-full returns 0 WITHOUT consuming the
 * crash offset counter or a spawn index (native AllocPrimitives-fail
 * ordering, research SS4.4); the caller retries after timerCycle.
 * Facing/position are the LIVE post-step player values read at this
 * spawn tick (S17 fix: never a factory snapshot). */
static int dg_try_spawn(const RichFsmOut *out) {
  int i;
  RichDaggerCEnt *e = 0;
  for (i = 0; i < RICH_DAGGERC_POOL_MAX; i++) {
    if (!s_ent[i].active) { e = &s_ent[i]; break; }
  }
  if (!e) return 0;
  memset(e, 0, sizeof(*e));
  e->active = 1;
  e->step = 1;
  e->facing = (out->facing < 0) ? -1 : 1;
  e->dir = e->facing;
  e->x_q16 = out->x_q16;
  e->y_q16 = out->y_q16 +
            ((int32_t)kCrashOffsets[s_crashCounter & 7u] << 16);
  s_crashCounter++;
  e->vx_q16 = (int32_t)e->dir * RICH_DAGGERC_FLIGHT_SPEED;
  e->vy_q16 = 0;
  e->timer = 0;
  e->angle = 0;
  e->factoryTick = s_ownTick;
  e->serial = s_nextSerial++;
  RichSfxPlay(RICH_DAGGERC_SFX_SWISH);
  return 1;
}

/* ---- public API --------------------------------------------------------- */

void RichDaggerC_Reset(void) {
  memset(s_ent, 0, sizeof(s_ent));
  s_factoryActive = 0;
  s_factoryDelay = 0;
  s_factorySpawned = 0;
  /* s_crashCounter deliberately NOT cleared (D5, see declaration). */
  s_nextSerial = 1;
  s_ownTick = 0;
  s_lastParamTick = 0;
  s_viewX = 0;
  s_viewY = 0;
  s_drawEntries = 0;
  s_drawDropped = 0;
  s_wallSparks = 0;
  s_lastSparkX = 0;
  s_lastSparkY = 0;
}

int RichDaggerC_Count(void) {
  int i, n = 0;
  for (i = 0; i < RICH_DAGGERC_POOL_MAX; i++)
    if (s_ent[i].active) n++;
  return n;
}

void RichDaggerC_OnAttempt(void) {
  /* No-op by design (see header): no attempt-time RNG draw or SFX for
   * crash 21.  The yell is played on the activation event in Tick. */
}

int RichDaggerC_LastEntries(void) { return s_drawEntries; }
int RichDaggerC_LastDropped(void) { return s_drawDropped; }

void RichDaggerC_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick) {
  int i;
  s_ownTick++;
  s_lastParamTick = tick;
  rich_step_camera(&s_viewX, &s_viewY);

  /* 1. Activation: one-tick FSM event.  Create the BP44 factory
   * (amount 128, delay 8, timerCycle 4, origin 9, paramsBase 0x100 =
   * the crash-offset arm of dg_try_spawn) and play the yell once.
   * The FSM 512-tick throw-daggers lock makes a second activation
   * while active unreachable; an already-active factory is kept. */
  if (out && out->spawn_crash == RICH_DAGGERC_CRASH_ID) {
    if (!s_factoryActive) {
      s_factoryActive = 1;
      s_factoryDelay = (uint16_t)RICH_DAGGERC_FACTORY_DELAY;
      s_factorySpawned = 0;
    }
    RichSfxPlay(RICH_DAGGERC_SFX_YELL);
  }

  /* 2. Factory pass: origin-9 cancel BEFORE the delay decrement
   * (origin follow/cancel runs first every pass, research SS2.1).
   * unk4E is read post-FSM-step from fsm directly (C8: RichFsmOut has
   * no unk4e field).  Lock sets unk4E at T0+513, cancelling the
   * factory that pass before the T0+515 spawn: 127 reachable. */
  if (s_factoryActive) {
    if (fsm && fsm->unk4e) {
      s_factoryActive = 0;
    } else {
      if (s_factoryDelay > 0) s_factoryDelay--;
      if (s_factoryDelay == 0) {
        if (out && dg_try_spawn(out)) {
          s_factorySpawned++;
          if (s_factorySpawned >= RICH_DAGGERC_FACTORY_AMOUNT)
            s_factoryActive = 0;
          else
            s_factoryDelay = (uint16_t)RICH_DAGGERC_FACTORY_CYCLE;
        } else {
          /* Pool-full retry (or missing ctx): delay=timerCycle, no
           * spawnIndex/counter consumed. */
          s_factoryDelay = (uint16_t)RICH_DAGGERC_FACTORY_CYCLE;
        }
      }
    }
  }

  /* 3. Per-ent update, ascending slot.  Spawn-tick ents skip entirely
   * (D2: no move, no hit test, no draw; first flight next tick). */
  for (i = 0; i < RICH_DAGGERC_POOL_MAX; i++) {
    RichDaggerCEnt *e = &s_ent[i];
    int32_t px, py, sx, sy;
    if (!e->active) continue;
    if (e->factoryTick == s_ownTick) continue;

    px = e->x_q16 >> 16;   /* arithmetic floor, never C division (SS4.5) */
    py = e->y_q16 >> 16;

    if (e->step == 1) {
      /* Pre-move hit test (native DAGGER_FLYING tests before moving):
       * containers first via the front point, then sprites; both run
       * (engine projectileHit order, research SS4.4). */
      int32_t boxCx = px + (int32_t)e->dir * RICH_DAGGERC_BOX_OFF_X;
      int hitBlock = dg_hit_block_front(
          px + (int32_t)e->dir * RICH_DAGGERC_SENSOR_X, py);
      int hitSprites = RichSub_DamageRectKind((int16_t)boxCx, (int16_t)py,
                                          RICH_DAGGERC_BOX_HW,
                                          RICH_DAGGERC_BOX_HH,
                                          RICH_SUB_DMG_CRASH) > 0;
      if (hitBlock || hitSprites) {
        /* Freeze: prims stay at the last flying record, box off.  The
         * freeze tick does not decrement the step-3 timer. */
        e->step = 3;
        e->timer = RICH_DAGGERC_HIT_TIMER;
      } else {
        /* Flight: 8 x 1px substeps, sensor at centre +/- 8, centre-y.
         * vx sign cannot change mid-loop except on the wall exit. */
        int dirv = (e->vx_q16 > 0) ? 1 : -1;
        int xCol = dirv * RICH_DAGGERC_SENSOR_X;
        int k;
        e->timer++;
        for (k = 0; k < RICH_DAGGERC_FLIGHT_SUBSTEPS; k++) {
          e->x_q16 += (dirv > 0) ? RICH_DAGGERC_Q16 : -RICH_DAGGERC_Q16;
          if (dg_point_solid((e->x_q16 >> 16) + xCol, e->y_q16 >> 16)) {
            e->timer = RICH_DAGGERC_BOUNCE_TIMER;
            e->vx_q16 = -(e->vx_q16 >> 3);
            e->vy_q16 = RICH_DAGGERC_BOUNCE_VY;
            e->step = 2;
            /* D8 spark: event only (probe point = x+xCol, the native
             * +=xCol/-=xCol no-op pair's only effect), no visual and
             * NO RNG draw here (C6 choice: no draws in this module;
             * oracle-sync spark draws are a golden-harness concern -
             * crash crash has no grunt stream to desync). */
            s_wallSparks++;
            s_lastSparkX = (e->x_q16 >> 16) + xCol;
            s_lastSparkY = e->y_q16 >> 16;
            RichSfxPlay(RICH_DAGGERC_SFX_TINK);  /* native 0x6A4 (D1) */
            break;  /* prims frozen at last flying record */
          }
        }
      }
    } else if (e->step == 2) {
      /* Bounce: 63 moving updates (timer 64->1), dies on the 64th.
       * No floor/wall test - falls through geometry (native quirk). */
      if (--e->timer == 0) { e->active = 0; continue; }
      e->x_q16 += e->vx_q16;
      e->y_q16 += e->vy_q16;
      e->vy_q16 += RICH_DAGGERC_GRAVITY;  /* after integrating (native) */
      e->angle = (uint16_t)(((int)e->angle +
                             (e->facing < 0 ? 0x80 : -0x80)) & 0xFFF);
    } else if (e->step == 3) {
      /* Hit-freeze: no motion, prims frozen visible until timer ends. */
      if (--e->timer == 0) { e->active = 0; continue; }
    } else {
      e->active = 0;  /* corrupt step guard; pool slot hygiene */
      continue;
    }

    /* 4. Offscreen cull, strict bounds (native after pfnUpdate).
     * Recompute pixels after any move this tick.  Wid-21 despawns
     * never call rich_fsm_projectile_end (chain gate is wid-1 only). */
    px = e->x_q16 >> 16;
    py = e->y_q16 >> 16;
    sx = px - s_viewX;
    sy = py - s_viewY;
    if (sx > 288 || sx < -32 || sy > 256 || sy < -16)
      e->active = 0;
  }
}

/* One 8x8 entry.  Returns 1 when emitted or culled, 0 on budget fail.
 * Cull mirrors ag_emit8 (clearly offscreen entries are silent, never
 * counted as dropped); budget failures count in s_drawDropped. */
static int dg_emit8(int sx, int sy, uint16_t home, uint8_t pal, uint8_t flip) {
  uint8_t slot;
  if (sx < -8 || sx > 255 || sy < 0 || sy > 0xEF) return 1;
  if (s_drawEntries >= RICH_DAGGERC_MAX_ENTRIES) {
    s_drawDropped++;
    return 0;
  }
  if (RichOam_AllocLow(&slot, 1) < 1) {
    s_drawDropped++;
    return 0;
  }
  RichOam_WriteEx(slot, sx, sy, home, pal, RICH_DAGGERC_OAM_PRIO, flip, 0u);
  s_drawEntries++;
  return 1;
}

void RichDaggerC_Draw(void) {
  RichDaggerCEnt *list[RICH_DAGGERC_POOL_MAX];
  int n = 0, i, j, idx;
  int anyDrawable = 0;
  int budgetOut = 0;
  int trailOk;
  uint8_t bodyPal;

  s_drawEntries = 0;
  s_drawDropped = 0;

  for (i = 0; i < RICH_DAGGERC_POOL_MAX; i++) {
    if (!s_ent[i].active) continue;
    list[n++] = &s_ent[i];
    if (s_ent[i].factoryTick != s_ownTick) anyDrawable = 1;
  }
  if (n == 0 || !anyDrawable) return;  /* D2 spawn-tick-only: draw nothing */

  /* Oldest-first (ascending serial) so budget exhaustion drops the
   * newest daggers - the drop tail.  Insertion sort over live ents
   * only (concurrent live is ~17 by cadence; trivial cost). */
  for (i = 1; i < n; i++) {
    RichDaggerCEnt *v = list[i];
    j = i - 1;
    while (j >= 0 && list[j]->serial > v->serial) {
      list[j + 1] = list[j];
      j--;
    }
    list[j + 1] = v;
  }

  /* Both flicker banks registered every live frame (research SS5);
   * last-wins vs Agunea ids 4/5 is safe because this runs after
   * RichAgDraw_Frame and only while a dagger is live (one-active-
   * subweapon lock; pickup-swap transient documented in research). */
  RichPal_Register(RICH_DAGGERC_PAL_1AB, dagger_pal[0], 10u);
  RichPal_Register(RICH_DAGGERC_PAL_1AC, dagger_pal[1], 11u);
  bodyPal = (uint8_t)(RICH_DAGGERC_PAL_1AB + ((s_ownTick >> 1) & 1u));

  /* C5: id 6 is Agunea's flash row (locked ledger 4/5/6).  If Agunea
   * claimed it this frame, suppress trail registration AND entries -
   * never clobber.  Runs after RichAgDraw_Frame by integration order. */
  trailOk = ((RichPal_WeaponMask() & (1u << RICH_DAGGERC_PAL_TRAIL)) == 0);

  /* Bodies: 3 singles per dagger at (x-12, y-4) stepping 8 px.
   * Right: homes T0,T1,T2 as-is.  Left: T2,T1,T0 each HFLIP (tip-left
   * bake; research SS5 + C9 caveat on RICH_DAGGERC_LEFT_DY).  Step 2
   * bounce and step 3 freeze draw the same upright flight tiles at
   * the ent position (interim render; rotation atlas deferred, O2). */
  for (idx = 0; idx < n && !budgetOut; idx++) {
    RichDaggerCEnt *e = list[idx];
    uint16_t homes[3];
    uint8_t flip;
    int bx, by, k;
    if (e->factoryTick == s_ownTick) continue;  /* D2 */
    bx = (int)(e->x_q16 >> 16) - (int)s_viewX - 12;
    by = (int)(e->y_q16 >> 16) - (int)s_viewY - 4;
    if (e->dir > 0) {
      homes[0] = RICH_DAGGERC_HOME_T0;
      homes[1] = RICH_DAGGERC_HOME_T1;
      homes[2] = RICH_DAGGERC_HOME_T2;
      flip = 0;
    } else {
      homes[0] = RICH_DAGGERC_HOME_T2;
      homes[1] = RICH_DAGGERC_HOME_T1;
      homes[2] = RICH_DAGGERC_HOME_T0;
      flip = RICH_OAM_FLIP_H;
      by += RICH_DAGGERC_LEFT_DY;
    }
    for (k = 0; k < 3; k++) {
      if (!dg_emit8(bx + k * 8, by, homes[k], bodyPal, flip)) {
        budgetOut = 1;
        break;
      }
    }
  }
  if (budgetOut) {
    /* Count the un-emitted newer bodies in the probe (3 tiles each);
     * the failing tile already counted inside dg_emit8. */
    for (idx++; idx < n; idx++)
      if (list[idx]->factoryTick != s_ownTick) s_drawDropped += 3;
    return;
  }

  /* Trails (step 1 only, native LINE_G2 from (x-dir*8, y-1) growing to
   * x-dir*12*floor(timer/2)): 8x8 singles stepping 8 px backward,
   * round-robin passes after all bodies, cap 6 tiles/dagger (48 px;
   * full-length trail is a documented visual truncation, O9). */
  if (trailOk) {
    int trailRegistered = 0;
    int pass;
    for (pass = 0; pass < RICH_DAGGERC_TRAIL_MAX_TILES && !budgetOut; pass++) {
      for (idx = 0; idx < n; idx++) {
        RichDaggerCEnt *e = list[idx];
        int32_t lenPx, tiles, txw;
        if (e->step != 1 || e->factoryTick == s_ownTick) continue;
        if (e->timer < 2) continue;  /* degenerate newborn: no trail */
        lenPx = 12 * (e->timer / 2) - 8;
        if (lenPx <= 0) continue;
        tiles = (int)((lenPx + 7) / 8);
        if (tiles > RICH_DAGGERC_TRAIL_MAX_TILES)
          tiles = RICH_DAGGERC_TRAIL_MAX_TILES;
        if (pass >= tiles) continue;
        if (!trailRegistered) {
          RichPal_Register(RICH_DAGGERC_PAL_TRAIL, s_trailPal, 10u);
          trailRegistered = 1;
        }
        txw = (e->x_q16 >> 16) - (int32_t)e->dir * (8 + pass * 8);
        if (!dg_emit8((int)(txw - s_viewX),
                      (int)(e->y_q16 >> 16) - 4 - (int)s_viewY,
                      RICH_DAGGERC_HOME_TRAIL, RICH_DAGGERC_PAL_TRAIL, 0u))
          budgetOut = 1;
      }
    }
  }
}

void RichDaggerC_Upload(void) {
  if (RichDaggerC_Count() <= 0) return;
  SmwCopyToVram((uint16_t)(0x6000u + ((uint16_t)RICH_DAGGERC_HOME_T0 << 4)),
                dagger_tiles[0], 32);
  SmwCopyToVram((uint16_t)(0x6000u + ((uint16_t)RICH_DAGGERC_HOME_T1 << 4)),
                dagger_tiles[1], 32);
  SmwCopyToVram((uint16_t)(0x6000u + ((uint16_t)RICH_DAGGERC_HOME_T2 << 4)),
                dagger_tiles[2], 32);
  SmwCopyToVram((uint16_t)(0x6000u +
                           ((uint16_t)RICH_DAGGERC_HOME_TRAIL << 4)),
                s_trailTile, 32);
}

#endif /* RICHTER_PORT */
