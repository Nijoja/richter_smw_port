/* rich_dagger_normal.c - normal Dagger (PL_W 1) for the SMW port.
 *
 * Rules implemented from research_w13_dagger.md as corrected by
 * verify_w13_dagger.md (C1-C9, D1/D2/D5 notes):
 *
 *  - BP43 factory: delay 8, origin 3 (follow live player, cancel on
 *    player stun).  Created on the throw tick T (delay decrements the
 *    same tick), first dagger spawns at T+7, first flight update at
 *    T+8.  Facing/position are re-read live at the spawn tick; each
 *    dagger then freezes its own facing/vx for life.
 *  - Spawn: x = player x, y = player y - 9 (engine factory follows
 *    p.x/p.y, not the hurtbox centre), vx = facing * 8 px/tick, vy = 0,
 *    step 1, timer 0, hitbox half (4,2) at (x + dir*4, y), state 2,
 *    swish SFX 0x60C.  Spawn-tick prims are hidden: the entity does not
 *    update or draw on its factory tick (D2).
 *  - Step 1 (flight): pre-move hit test first -- block probe at the
 *    box-front point (x + dir*8, y) with changed-tile detection
 *    (C4, container-first), then the sprite rect pass.  A hit freezes
 *    the dagger in step 3 (timer 4) without moving it that tick.
 *    Otherwise timer++, then 8x1px substeps; the sensor point
 *    (x +/- 8, y) after each substep is a passive read-only probe
 *    (Entry2 + shared terrain classification, groundfix).  Wall contact: timer = 64,
 *    vx = -(vx >> 3), vy = -2.5, box off, spark event + tink 0x6A4
 *    (native id, D1), step 2, prims frozen for that tick.
 *  - Step 2 (bounce): timer-- to 0 kills (63 moving updates), no
 *    floor/wall collision; x += vx, y += vy, vy += 0.125, rotate
 *    -/+0x80 by facing.  Bounce prim corners/grey follow the native
 *    formulas (D3) and are stored on the entity for trace; the live
 *    render draws upright flight tiles (rotation atlas deferred).
 *  - Step 3 (hit): timer-- to 0 kills, no motion, prims frozen.
 *  - Offscreen cull after the handler, strict bounds
 *    sx > 288 || sx < -32 || sy > 256 || sy < -16 (screen space).
 *  - Every wid-1 despawn and every factory abort calls
 *    rich_fsm_projectile_end(fsm, 1) exactly once (chainLimit).
 *
 * Host probes (no reactive RichSub_HitBlock for wall sensing):
 *  - dg_probe_tile() reads one map16 tile through
 *    GetPlayerLevelCollisionMap16ID_Entry2 with blocks_xpos/ypos and
 *    temp8e set exactly like RichPlayerWallBlocked (main 0x41 mask,
 *    layer-2 0x82 mask with layer-2 offset added, C3), saving and
 *    restoring blocks_xpos/ypos, tile-lo, palace byte and temp8e.
 *  - The block (container) probe snapshots lo/hi at the front point,
 *    calls RichSub_HitBlock once (the reactive bridge, as the whip
 *    uses it), then re-reads: changed lo/hi means the block broke and
 *    the dagger freezes (C4).  Its always-1 return is never trusted.
 *
 * Draw/upload (C1/C5):
 *  - VRAM homes are slots 0x52/0x53/0x54 (dagger tiles 0/1/2) and
 *    0x55 (trail line tile) -- addr 0x6520+, disjoint from every
 *    Agunea home (first Agunea home is slot 0x60) and from the HUD
 *    item-icon span 0x1EA..0x1FF.  Upload only while live.
 *  - Palette logical ids 4/5 carry dagger_pal[0]/[1] (native CLUT
 *    0x1AB/0x1AC flicker by ((tick >> 1) & 1)), registered last-wins
 *    only while a dagger is live.  Trail row id 6 (custom (127,63,0))
 *    is used only if Agunea's flash row did not claim id 6 this frame
 *    (RichPal_WeaponMask bit 6 check, C5); otherwise trails are
 *    suppressed for that frame.
 *  - Bodies are 3x 8x8 singles from dagger_tiles at (-12,-4), (-4,-4),
 *    (4,-4) relative to the entity px; left-facing emits [t2,t1,t0]
 *    each HFLIP.  (C9: the staged left bake may be 1 px off in row;
 *    pixel-check at live acceptance and adjust emission y if needed.)
 *    Bodies draw in ascending serial order, trails after bodies in
 *    round-robin passes capped at 6 tiles per dagger, low OAM pool
 *    0..63 only, newest entries dropped deterministically on overflow.
 *
 * RNG (self-contained, documented): grunt bucket at the successful
 * throw event uses a local LCG identical to the Agunea stream
 * (state * 0x41C64E6D + 0x3039, seed 1 on Reset).  Wall-spark draws
 * follow verifier choice (a): 3 discarded draws on the BP42 cadence
 * (bounce +1, +4, +7 ticks, entity-created factory skip included), so
 * the local stream stays oracle-synchronous in pure dagger play.
 * RichDaggerN_OnAttempt() draws nothing (see header).
 */
#ifdef RICHTER_PORT
#include "rich_dagger_normal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "richter_step.h"
#include "richter_sfx.h"
#include "rich_subweapon.h"
#include "rich_subweapon_art.h"
#include "rich_oam_alloc.h"
#include "rich_palette.h"
#include "rich_terrain_probe.h" /* shared groundfix solidity classification */
#include "rich_agunea_game.h" /* rich_ag_rcos / rich_ag_rsin (D4 tables) */
#include "funcs.h"            /* GetPlayerLevelCollisionMap16ID_Entry2, SmwCopyToVram */
#include "common_rtl.h"       /* g_ram, PairU16 (via types.h) */
#include "variables.h"        /* SMW RAM macros for the passive tile probe */

/* ---- constants (do not retune; research section 6) --------------------- */

#define DG_MAX_ENTS     32   /* native B_WEAPON_CHILDREN slots 16..47 */
#define DG_MAX_FACT     8    /* pending BP43 factories (chainLimit is 3) */
#define DG_MAX_SPARK    16   /* scheduled spark-RNG draws */
#define DG_FACT_DELAY   8    /* BP43 delay */
#define DG_HALF_W       4    /* hitbox half extents (native 4/2) */
#define DG_HALF_H       2
#define DG_BOX_OFF      4    /* hitbox centre offset in facing dir */
#define DG_SPAWN_DY     9    /* normal spawn: y -= 9 */
#define DG_BOUNCE_T     64
#define DG_HIT_T        4
#define DG_TRAIL_CAP    6    /* trail tiles per dagger per frame */

#define DG_Q16          65536
#define DG_SPAWN_VX     (8 * DG_Q16)
#define DG_BOUNCE_VY    (-163840) /* FIX(-2.5) */
#define DG_GRAVITY      8192      /* FIX(0.125) */

/* VRAM slot homes (C1): 0x52..0x55 => addr 0x6520..0x6550. */
#define DG_HOME_T0      0x52u
#define DG_HOME_T1      0x53u
#define DG_HOME_T2      0x54u
#define DG_HOME_TRAIL   0x55u

/* Logical palette ids (locked ledger 4/5/6). */
#define DG_PAL_A        4u   /* dagger_pal[0] = CLUT 0x1AB, prio 10 */
#define DG_PAL_B        5u   /* dagger_pal[1] = CLUT 0x1AC, prio 11 */
#define DG_PAL_TRAIL    6u   /* custom (127,63,0) row, prio 10 */
#define DG_OAM_PRIO     3u

#define DG_SFX_SWISH    0x60Cu
#define DG_SFX_TINK     0x6A4u /* native SFX_UI_SUBWEAPON_TINK (D1, not 0x623) */
#define DG_SFX_GRUNT_A  0x6F9u
#define DG_SFX_GRUNT_B  0x6FAu
#define DG_SFX_GRUNT_C  0x6FBu

/* Trail single: 8x8 tile whose row 3 carries palette index 1
 * (SNES 4bpp planar: row 3 plane-0 byte is offset 6). */
static const uint8_t s_dgTrailTile[32] = {
  0,0,0,0, 0,0,0xFF,0, 0,0,0,0, 0,0,0,0,
  0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0
};
/* Trail palette row: all zero (transparent index 0) except index 1 =
 * (127,63,0) in BGR555 (R15,G7,B0 => 0x00EF). */
static const uint16_t s_dgTrailPal[16] = {
  0x0000, 0x00EF, 0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0
};

/* ---- state -------------------------------------------------------------- */

typedef struct RichDgEnt {
  uint8_t  active;
  uint8_t  step;         /* 1 flying, 2 bounce, 3 hit-enemy */
  int8_t   facing;       /* frozen at spawn: -1 / +1 */
  uint8_t  hitboxState;  /* 2 live, 0 after wall/hit */
  uint8_t  primWritten;  /* a flight or bounce prim write happened */
  uint8_t  primClutBit;  /* flicker bit at last prim write (trace) */
  uint8_t  primGrey;     /* bounce grey at last write (trace) */
  uint8_t  primDrawMode; /* last prim drawMode record (trace) */
  uint16_t halfW, halfH;
  int16_t  angle;        /* bounce rotate, & 0xFFF */
  uint32_t timer;
  uint32_t serial;
  uint32_t factoryTick;  /* spawn tick: no update/draw that tick (D2) */
  int32_t  x_q16, y_q16, vx_q16, vy_q16;
  int32_t  primX, primY; /* last prim-write px (frozen pos for step 3) */
  int32_t  lineX0, lineY0, lineX1, lineY1; /* trail line record (px) */
  int32_t  bounceQuad[8];                  /* native bounce corners (trace) */
} RichDgEnt;

typedef struct RichDgFactory {
  uint8_t  active;
  uint16_t delay;
  uint32_t seq;          /* allocation order (newest processed first) */
} RichDgFactory;

typedef struct RichDgSparkDraw {
  uint8_t  active;
  uint32_t dueTick;
} RichDgSparkDraw;

static RichDgEnt       s_ent[DG_MAX_ENTS];
static RichDgFactory   s_fact[DG_MAX_FACT];
static RichDgSparkDraw s_spark[DG_MAX_SPARK];
static uint32_t s_rng;
static uint32_t s_nextSerial;
static uint32_t s_factSeq;
static uint32_t s_tickStored;
static int32_t  s_viewX, s_viewY;
static int32_t  s_hurtCx_q16, s_hurtCy_q16; /* snapshot only; factory follows player pos */
static int      s_drawEntries, s_drawDropped;
static uint8_t  s_ready;

/* RICHTER_DG_PROBE -> dg_probe.csv (diagnostics, Agunea-probe pattern). */
static FILE   *s_probe;
static uint8_t s_probeTried, s_probeOn;

/* ---- RNG (local LCG, Agunea-stream algorithm) --------------------------- */

static uint32_t dg_rng_next(void)
{
  s_rng = s_rng * 0x41C64E6Du + 0x3039u;
  return (s_rng >> 16) & 0x7FFFu;
}

/* ---- passive tile probe -------------------------------------------------- */

/* Read the map16 tile at world pixel (wx, wy) through Entry2, exactly
 * like RichPlayerWallBlocked sets up its probes: blocks_xpos/ypos are
 * the point, temp8e is the layout mask (main layer 0x41; layer 2 uses
 * 0x82 with the layer-2 offset already added by the caller).  All
 * scratch touched by Entry2/LmHook is saved and restored.  Out of
 * range returns hi == 0 (Entry2 default), which every caller treats
 * as "not solid / no block". */
static void dg_probe_tile(int32_t wx, int32_t wy, int isL2,
                          uint8_t *loOut, uint8_t *hiOut)
{
  PairU16 p;
  uint16_t sbx = blocks_xpos, sby = blocks_ypos;
  uint8_t slo = blocks_currently_processed_map16_tile_lo;
  uint8_t spal = misc_color_of_palace_switch_pressed2;
  uint8_t ste = temp8e;

  blocks_xpos = (uint16_t)wx;
  blocks_ypos = (uint16_t)wy;
  temp8e = (uint8_t)(isL2 ? (misc_level_layout_flags & 0x82)
                         : (misc_level_layout_flags & 0x41));
  p = GetPlayerLevelCollisionMap16ID_Entry2(0);
  *hiOut = (uint8_t)LOBYTE(p.first);
  *loOut = (uint8_t)p.second;

  blocks_xpos = sbx;
  blocks_ypos = sby;
  blocks_currently_processed_map16_tile_lo = slo;
  misc_color_of_palace_switch_pressed2 = spal;
  temp8e = ste;
}

/* Terrain-solid predicate (groundfix): shared vanilla classification
 * (rich_terrain_probe.h).  The old C3 range test (hi set, lo
 * 0x11..0x6D excl. 63) was RichHitBlockAt's page-1 BLOCK test, not a
 * terrain rule: it rejected ground tops (hi=1, lo<0x11, e.g. room
 * 003's StdObj21 surface (1,0x00)), slopes (lo>=0x6E) and pipe walls
 * (lo=63), so the sensor flew through ground while blocks worked.
 * Entry2 already applied ModifyMap16IDForSpecialBlocks, so hi here
 * is the post-Modify byte the classifier expects. */
static int dg_tile_solid(uint8_t lo, uint8_t hi)
{
  return RichTerrain_TileSolid(hi, lo);
}

/* Passive sensor read: main layer, plus layer 2 when the level has
 * one (misc_level_layout_flags & 0x80), mirroring RichPlayerWallBlocked. */
static int dg_point_solid(int32_t wx, int32_t wy)
{
  uint8_t lo = 0, hi = 0;
  if (misc_game_mode != 20) return 0;
  if (RichSub_TiltingSolid(wx, wy, NULL)) return 1; /* 0x80 platform */
  dg_probe_tile(wx, wy, 0, &lo, &hi);
  if (dg_tile_solid(lo, hi)) return 1;
  if ((misc_level_layout_flags & 0x80) != 0) {
    dg_probe_tile(wx + (int32_t)misc_second_level_layer_xpos,
                  wy + (int32_t)misc_second_level_layer_ypos, 1, &lo, &hi);
    if (dg_tile_solid(lo, hi)) return 1;
  }
  return 0;
}

/* Container (block) probe at the box-front point (C4): snapshot the
 * tile, run the reactive bridge once, re-read -- a changed tile means
 * the block broke/was hit and the dagger must freeze this tick. */
static int dg_hit_block_front(int32_t xPx, int32_t yPx, int dir)
{
  int32_t fx = xPx + dir * 8;
  uint8_t lo0 = 0, hi0 = 0, lo1 = 0, hi1 = 0;
  if (misc_game_mode != 20) return 0;
  dg_probe_tile(fx, yPx, 0, &lo0, &hi0);
  if (hi0 == 0) return 0; /* page 0: RichHitBlockAt never acts there */
  (void)RichSub_HitBlock((int16_t)fx, (int16_t)yPx);
  dg_probe_tile(fx, yPx, 0, &lo1, &hi1);
  return lo0 != lo1 || hi0 != hi1;
}

/* ---- spark-RNG schedule (verifier choice (a): oracle cadence) ----------- */

static void dg_spark_enqueue(uint32_t tick)
{
  static const uint32_t kOff[3] = { 1u, 4u, 7u }; /* BP42: skip creation tick, then every 3 */
  int k, i;
  for (k = 0; k < 3; k++) {
    for (i = 0; i < DG_MAX_SPARK; i++) {
      if (!s_spark[i].active) {
        s_spark[i].active = 1;
        s_spark[i].dueTick = tick + kOff[k];
        break;
      }
    }
    /* pool full: drop this draw (documented; unreachable in practice) */
  }
}

static void dg_spark_process(uint32_t tick)
{
  int i;
  for (i = 0; i < DG_MAX_SPARK; i++) {
    if (s_spark[i].active && (int32_t)(tick - s_spark[i].dueTick) >= 0) {
      s_spark[i].active = 0;
      (void)dg_rng_next(); /* E5 spark child draw: discarded, stream sync only */
    }
  }
}

/* ---- entity helpers ------------------------------------------------------ */

static void dg_kill(RichFsm *fsm, RichDgEnt *e)
{
  e->active = 0;
  rich_fsm_projectile_end(fsm, 1); /* exactly once per wid-1 dagger */
}

static int dg_offscreen(RichDgEnt *e)
{
  int32_t sx = (e->x_q16 >> 16) - s_viewX;
  int32_t sy = (e->y_q16 >> 16) - s_viewY;
  return sx > 288 || sx < -32 || sy > 256 || sy < -16;
}

/* Native bounce prim record (D3): rotating corners + grey fade.  The
 * live render ignores rotation (interim upright tiles), but the record
 * is maintained exactly so traces/goldens can compare it. */
static void dg_write_bounce_prims(RichDgEnt *e)
{
  static const int16_t kBaseR[4] = { 0x800 - 0xD2, 0xD2, 0x800 + 0xD2, -0xD2 };
  static const int16_t kBaseL[4] = { 0xD2, 0x800 - 0xD2, -0xD2, 0x800 + 0xD2 };
  const int16_t *base = (e->facing < 0) ? kBaseL : kBaseR;
  int32_t xPx = e->x_q16 >> 16;
  int32_t yPx = e->y_q16 >> 16;
  int i;
  for (i = 0; i < 4; i++) {
    int32_t ang = (base[i] + e->angle) & 0xFFF;
    int32_t modX = (rich_ag_rcos(ang) * 0xCA0) >> 20;
    int32_t modY = (-(rich_ag_rsin(ang) * 0xCA0)) >> 20;
    e->bounceQuad[i * 2] = xPx + modX;
    e->bounceQuad[i * 2 + 1] = yPx - modY;
  }
  if (e->timer > 0x20) {
    e->primGrey = 0;
    e->primDrawMode = 0x02;
  } else {
    /* timer==0x20 sets 0x60 then fades -2 the same tick => 0x5E at 32:
     * grey = 0x60 - 2*(33 - timer), clamped at 0 (timer>=1 here). */
    int32_t grey = 0x60 - 2 * (int32_t)(33u - e->timer);
    if (grey < 0) grey = 0;
    e->primGrey = (uint8_t)grey;
    e->primDrawMode = grey > 0 ? 0x37 : 0x02;
  }
  e->primClutBit = (uint8_t)((s_tickStored >> 1) & 1u);
  e->primWritten = 1;
  e->primX = xPx;
  e->primY = yPx;
}

/* ---- public API ---------------------------------------------------------- */

void RichDaggerN_OnAttempt(void)
{
  /* Intentional no-op (see header): the PLW1 grunt draw happens once
   * at the successful throw event inside RichDaggerN_Tick, never at
   * attempt time. */
}

void RichDaggerN_Reset(void)
{
  int i;
  memset(s_ent, 0, sizeof(s_ent));
  memset(s_fact, 0, sizeof(s_fact));
  memset(s_spark, 0, sizeof(s_spark));
  s_rng = 1u; /* Agunea-stream seed */
  s_nextSerial = 1u;
  s_factSeq = 0;
  s_tickStored = 0;
  s_viewX = 0;
  s_viewY = 0;
  s_hurtCx_q16 = 0;
  s_hurtCy_q16 = 0;
  s_drawEntries = 0;
  s_drawDropped = 0;
  s_ready = 1;
  if (s_probe) {
    fclose(s_probe);
    s_probe = 0;
  }
  s_probeTried = 0;
  s_probeOn = 0;
  for (i = 0; i < DG_MAX_FACT; i++) s_fact[i].delay = 0;
}

int RichDaggerN_Count(void)
{
  int i, n = 0;
  for (i = 0; i < DG_MAX_ENTS; i++)
    if (s_ent[i].active) n++;
  return n;
}

void RichDaggerN_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick)
{
  int i;
  int spawnNow = 0;
  int playerStun = 0;

  if (!s_ready) RichDaggerN_Reset();
  if (!out) return;
  s_tickStored = tick;

  /* Post-step snapshot (verifier C8): facing/pos from RichFsmOut,
   * hurt centre via the FSM helper, camera via rich_step_camera.  The
   * dagger factory follows the player position (out), like engine
   * createFactory origin 3 (f.x = p.x, f.y = p.y); the hurt centre is
   * snapshotted alongside, as in the Agunea tick context. */
  rich_step_camera(&s_viewX, &s_viewY);
  rich_fsm_hurt_center_q16(fsm, &s_hurtCx_q16, &s_hurtCy_q16);
  playerStun = (out->state == RICH_FSM_STUN);

  /* Spark-RNG draws due this tick run before this tick's grunt draw,
   * mirroring engine order (updateProjectiles before trySubweapon). */
  dg_spark_process(tick);

  /* 1. Throw event: successful PLW1 throw (FSM already spent hearts
   *    and counted the projectile).  One local grunt draw here. */
  if (out->spawn_subweapon == 1) {
    uint32_t bucket = dg_rng_next() % 6u;
    if (bucket == 0) RichSfxPlay(DG_SFX_GRUNT_A);
    else if (bucket == 1) RichSfxPlay(DG_SFX_GRUNT_B);
    else if (bucket == 2) RichSfxPlay(DG_SFX_GRUNT_C);
    spawnNow = 1;
  }
  if (spawnNow) {
    int placed = 0;
    for (i = 0; i < DG_MAX_FACT; i++) {
      if (!s_fact[i].active) {
        s_fact[i].active = 1;
        s_fact[i].delay = DG_FACT_DELAY;
        s_fact[i].seq = ++s_factSeq;
        placed = 1;
        break;
      }
    }
    if (!placed) {
      /* Factory queue full: this throw can never spawn -> free chain. */
      rich_fsm_projectile_end(fsm, 1);
    }
  }

  /* 2. Factories, newest first, each visited exactly once this tick.
   *    Origin follow/cancel uses this tick's live player snapshot; the
   *    delay decrements on the creation tick too, so a factory made
   *    at T spawns at T+7.  A snapshot list is taken first so a
   *    decrementing factory is never re-visited in the same tick. */
  {
    int factOrder[DG_MAX_FACT];
    int nFact = 0, fi, fj;
    for (i = 0; i < DG_MAX_FACT; i++)
      if (s_fact[i].active) factOrder[nFact++] = i;
    for (fi = 1; fi < nFact; fi++) {
      int v = factOrder[fi];
      fj = fi - 1;
      while (fj >= 0 && s_fact[factOrder[fj]].seq < s_fact[v].seq) {
        factOrder[fj + 1] = factOrder[fj];
        fj--;
      }
      factOrder[fj + 1] = v;
    }
    for (fi = 0; fi < nFact; fi++) {
      RichDgFactory *best = &s_fact[factOrder[fi]];
      RichDgEnt *e = 0;
      int j;
      if (!best->active) continue;
      if (playerStun) {
        /* BP43 origin-3 cancel: heart already spent, no dagger; the
         * chain slot must be freed exactly once. */
        best->active = 0;
        rich_fsm_projectile_end(fsm, 1);
        continue;
      }
      if (best->delay > 0) {
        best->delay--;
        if (best->delay > 0) continue;
        /* delay reached 0 this pass: spawn falls through */
      }
      for (j = 0; j < DG_MAX_ENTS; j++) {
        if (!s_ent[j].active) { e = &s_ent[j]; break; }
      }
      best->active = 0; /* amount == 1: factory ends whether spawn fits or not */
      if (!e) {
        /* Pool full (BP43 noncritical): no spawn, no swish; free chain. */
        rich_fsm_projectile_end(fsm, 1);
        continue;
      }
      memset(e, 0, sizeof(*e));
      e->active = 1;
      e->step = 1;
      e->facing = (int8_t)(out->facing < 0 ? -1 : 1); /* live facing, frozen now */
      e->x_q16 = out->x_q16;
      e->y_q16 = out->y_q16 - (DG_SPAWN_DY * DG_Q16);
      e->vx_q16 = (e->facing < 0) ? -DG_SPAWN_VX : DG_SPAWN_VX;
      e->vy_q16 = 0;
      e->angle = 0;
      e->timer = 0;
      e->halfW = DG_HALF_W;
      e->halfH = DG_HALF_H;
      e->hitboxState = 2;
      e->factoryTick = tick;
      e->serial = s_nextSerial++;
      e->primX = e->x_q16 >> 16; /* frozen-pos record until first prim write */
      e->primY = e->y_q16 >> 16;
      RichSfxPlay(DG_SFX_SWISH);
    }
  }

  /* 3. Entities, ascending slot order.  Factory-tick entities skip
   *    update entirely this tick (they first fly at tick+1). */
  for (i = 0; i < DG_MAX_ENTS; i++) {
    RichDgEnt *e = &s_ent[i];
    if (!e->active) continue;
    if (e->factoryTick == tick) continue;

    if (e->step == 1) {
      int32_t xPx = e->x_q16 >> 16;
      int32_t yPx = e->y_q16 >> 16;
      int32_t boxCx = xPx + (int32_t)e->facing * DG_BOX_OFF;
      int hitBlock = dg_hit_block_front(xPx, yPx, (int)e->facing);
      int hitSprite = RichSub_DamageRect((int16_t)boxCx, (int16_t)yPx,
                                           DG_HALF_W, DG_HALF_H) > 0;
      if (hitBlock || hitSprite) {
        /* Pre-move freeze (native DAGGER_FLYING hitFlags==1 return):
         * no motion, no flight timer increment, prims frozen. */
        e->step = 3;
        e->timer = DG_HIT_T;
        e->halfW = 0;
        e->halfH = 0;
        e->hitboxState = 0;
      } else {
        int xCol = e->vx_q16 > 0 ? 8 : -8;
        int bounced = 0;
        int k;
        e->timer++;
        for (k = 0; k < 8; k++) {
          int32_t probeX;
          e->x_q16 += (e->vx_q16 > 0) ? DG_Q16 : -DG_Q16;
          probeX = (e->x_q16 >> 16) + xCol;
          if (dg_point_solid(probeX, e->y_q16 >> 16)) {
            e->timer = DG_BOUNCE_T;
            e->vx_q16 = -(e->vx_q16 >> 3);
            e->vy_q16 = DG_BOUNCE_VY;
            e->halfW = 0;
            e->halfH = 0;
            e->hitboxState = 0;
            /* Spark factory position is the probe point (native
             * posX.i.hi += xCol pair around FACTORY(BP_42,2)).  The
             * spark itself is event-only (no tiles, no rasteriser);
             * its 3 oracle RNG draws are scheduled on the cadence. */
            dg_spark_enqueue(tick);
            RichSfxPlay(DG_SFX_TINK);
            e->step = 2;
            bounced = 1;
            break; /* prims frozen on the wall tick */
          }
        }
        if (!bounced) {
          /* Flight prim write (native daggerPrims step 1). */
          int32_t offX = (e->facing < 0) ? -12 : 12;
          int32_t offY = (e->facing < 0) ? -8 : 8;
          e->primX = e->x_q16 >> 16;
          e->primY = e->y_q16 >> 16;
          e->primWritten = 1;
          e->primClutBit = (uint8_t)((tick >> 1) & 1u);
          e->primDrawMode = 0x02;
          e->primGrey = 0;
          e->lineX0 = e->primX - offY;
          e->lineY0 = e->primY - 1;
          e->lineX1 = e->primX - offX * (int32_t)(e->timer / 2u);
          e->lineY1 = e->primY - 1;
        }
      }
    } else if (e->step == 2) {
      if (--e->timer == 0) {
        dg_kill(fsm, e);
        continue;
      }
      e->x_q16 += e->vx_q16;
      e->y_q16 += e->vy_q16;
      e->vy_q16 += DG_GRAVITY; /* gravity after integrate (native order) */
      e->angle = (int16_t)((e->angle + (e->facing < 0 ? 0x80 : -0x80)) & 0xFFF);
      dg_write_bounce_prims(e);
    } else if (e->step == 3) {
      if (--e->timer == 0) {
        dg_kill(fsm, e);
        continue;
      }
    } else {
      dg_kill(fsm, e); /* defensive: invalid step */
      continue;
    }

    /* Offscreen cull after the handler (dagger has no KEEP_ALIVE). */
    if (e->active && dg_offscreen(e)) dg_kill(fsm, e);
  }
}

/* ---- draw ---------------------------------------------------------------- */

static void dg_emit8(int sx, int sy, uint16_t home, uint8_t pal, uint8_t flips)
{
  uint8_t slot;
  if (sx < -8 || sx > 255 || sy < 0 || sy > 0xEF) return; /* culled, not dropped */
  if (RichOam_AllocLow(&slot, 1) < 1) {
    s_drawDropped++;
    return;
  }
  RichOam_WriteEx(slot, sx, sy, home, pal, DG_OAM_PRIO, flips, 0u);
  s_drawEntries++;
}

static void dg_probe_open(void)
{
  const char *path;
  if (s_probeTried) return;
  s_probeTried = 1;
  path = getenv("RICHTER_DG_PROBE");
  if (!path || !*path) return;
  s_probe = fopen("dg_probe.csv", "w");
  if (!s_probe) return;
  s_probeOn = 1;
  fprintf(s_probe, "tick,count,entries,dropped,hurtCxQ16,hurtCyQ16\n");
  fflush(s_probe);
}

void RichDaggerN_Draw(void)
{
  int order[DG_MAX_ENTS];
  int nEnt = 0, i, j, pass;
  uint8_t palBody;
  int trailSuppressed;

  s_drawEntries = 0;
  s_drawDropped = 0;
  if (!s_ready) RichDaggerN_Reset();
  if (RichDaggerN_Count() <= 0) return;

  /* Flicker row select shared by all live daggers (native CLUT rule
   * ((tick >> 1) & 1) + 0x1AB; absolute phase accepted, D-flicker). */
  palBody = (uint8_t)(DG_PAL_A + ((s_tickStored >> 1) & 1u));
  RichPal_Register(DG_PAL_A, dagger_pal[0], 10u);
  RichPal_Register(DG_PAL_B, dagger_pal[1], 11u);

  /* Ascending serial order (oldest bodies win the low pool). */
  for (i = 0; i < DG_MAX_ENTS; i++)
    if (s_ent[i].active) order[nEnt++] = i;
  for (i = 1; i < nEnt; i++) {
    int v = order[i];
    j = i - 1;
    while (j >= 0 && s_ent[order[j]].serial > s_ent[v].serial) {
      order[j + 1] = order[j];
      j--;
    }
    order[j + 1] = v;
  }

  /* Bodies: 3 singles per dagger.  Spawn-tick entities are suppressed
   * (D2); step-3 entities whose prims were never written (point-blank
   * freeze on the first update tick) stay hidden like native prims. */
  for (i = 0; i < nEnt; i++) {
    RichDgEnt *e = &s_ent[order[i]];
    int32_t px, py;
    int k;
    if (e->factoryTick == s_tickStored) continue;
    if (e->step == 3 && !e->primWritten) continue;
    px = e->x_q16 >> 16;
    py = e->y_q16 >> 16;
    for (k = 0; k < 3; k++) {
      int sx = (int)(px - 12 + k * 8 - s_viewX);
      int sy = (int)(py - 4 - s_viewY);
      uint16_t home = (e->facing > 0) ? (uint16_t)(DG_HOME_T0 + k)
                                      : (uint16_t)(DG_HOME_T0 + (2 - k));
      uint8_t flips = (e->facing > 0) ? 0u : (uint8_t)RICH_OAM_FLIP_H;
      dg_emit8(sx, sy, home, palBody, flips);
    }
  }

  /* Trails (step 1 only): round-robin passes after all bodies, tile
   * row 3 lands on y-1.  Suppressed wholesale when Agunea's flash row
   * claimed logical id 6 this frame (C5). */
  trailSuppressed = (RichPal_WeaponMask() & (uint16_t)(1u << DG_PAL_TRAIL)) != 0;
  if (!trailSuppressed) {
    int trailPalDone = 0;
    for (pass = 0; pass < DG_TRAIL_CAP; pass++) {
      for (i = 0; i < nEnt; i++) {
        RichDgEnt *e = &s_ent[order[i]];
        int32_t px, py, startX, endX, tx;
        if (e->step != 1) continue;
        if (e->factoryTick == s_tickStored) continue;
        px = e->x_q16 >> 16;
        py = e->y_q16 >> 16;
        startX = px - 8 * (int32_t)e->facing;
        endX = px - 12 * (int32_t)e->facing * (int32_t)(e->timer / 2u);
        tx = startX - pass * 8 * (int32_t)e->facing;
        if (e->facing > 0 ? (tx <= endX) : (tx >= endX)) continue;
        if (!trailPalDone) {
          RichPal_Register(DG_PAL_TRAIL, s_dgTrailPal, 10u);
          trailPalDone = 1;
        }
        dg_emit8((int)(tx - s_viewX), (int)(py - 1 - 3 - s_viewY),
                 DG_HOME_TRAIL, DG_PAL_TRAIL, 0u);
      }
    }
  }

  dg_probe_open();
  if (s_probeOn && s_probe) {
    fprintf(s_probe, "%lu,%d,%d,%d,%ld,%ld\n",
            (unsigned long)s_tickStored, RichDaggerN_Count(),
            s_drawEntries, s_drawDropped,
            (long)s_hurtCx_q16, (long)s_hurtCy_q16);
    fflush(s_probe);
  }
}

/* ---- upload -------------------------------------------------------------- */

void RichDaggerN_Upload(void)
{
  if (RichDaggerN_Count() <= 0) return; /* upload only while live */
  SmwCopyToVram((uint16_t)(0x6000u + (DG_HOME_T0 << 4)), dagger_tiles[0], 32);
  SmwCopyToVram((uint16_t)(0x6000u + (DG_HOME_T1 << 4)), dagger_tiles[1], 32);
  SmwCopyToVram((uint16_t)(0x6000u + (DG_HOME_T2 << 4)), dagger_tiles[2], 32);
  SmwCopyToVram((uint16_t)(0x6000u + (DG_HOME_TRAIL << 4)), s_dgTrailTile, 32);
}

#endif /* RICHTER_PORT */
