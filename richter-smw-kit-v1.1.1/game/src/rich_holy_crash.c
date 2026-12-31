/* rich_holy_crash.c - Hydro Storm crash (id 16, PLW 3 crash): BP12
 * factory + E011 LINE_G2 rain.  See rich_holy_crash.h for the full
 * integration contract, tick order, tint/latch notes (incl. the
 * documented params==1 FSM-latch divergence), damage-gate
 * approximation and Agunea arbitration requirements.
 *
 * Logic transcription (native pl_subweapon_holywater.c:111-217 ==
 * session19 engine.js:9677-9759, statement-for-statement):
 *   step 0: primcount formula (32, tapered 17..3 for params 40..47),
 *           velocity -(rcos(2944)*-16)*12 / -(rsin(2944)*16)*12
 *           = -153408 / +771264 FIX (12 px/tick, 11.25 deg left),
 *           4 RNG draws/line in x,y,delay,priority order, colours
 *           (0x1F,0x1F,0x30)->(0x3F,0x50,0x7F), params==1 tint latch,
 *           subTimer=0x160 non-kill, SFX 0x708 at params 0,4,..,28,
 *           pl_t3=16 post-switch write.
 *   step 1: precise hi/lo advance per line; phase A freezes
 *           xLength/yLength when y1>delay; phase B top follows
 *           bottom, any y0>=0xD8 -> step 2 (rest of loop still runs);
 *           subTimer++; pl_t3=16.
 *   step 2: destroy, pl_t3=16 still written; US build has no
 *           params==0x28 unk4E branch (HD/PSP only) -- not ported.
 * Factory BP12 (48 spawns, cycle 6, delay 48, origin 2, critical):
 * first spawn at activation+47, last at +329; pool-full retries the
 * same params next cycle with no RNG consumed (research 4.2).
 *
 * Rendering: LINE_G2 segments rasterised Agunea/Rebound-style as
 * procedural 16x16 thin-line tiles (9 undirected bases + VFLIP,
 * centred along each segment, per-tile gradient level from the
 * native endpoint colours interpolated at the tile centre), into a
 * per-frame dynamic pool of at most RICH_HOLYC_MAX_REQ homes from
 * aligned >=0x60 2x2 cells, never in the HUD span 0x1EA-0x1FF.
 * Tiles are regenerated and re-DMAd every upload while live; no
 * tile bytes are cached.  Emission is round-robin by tile ordinal
 * across all visible lines (oldest entity first) under a strict
 * low-pool cap, so waves fade deterministically.  The blue tint
 * is tracked as exact state only (header) -- no base recolour, no
 * palette darkening, no veil draw in v1.
 */
#ifdef RICHTER_PORT
#include "rich_holy_crash.h"

#include <string.h>

#include "rich_subweapon.h"   /* RichSub_DamageRect, home limits */
#include "rich_vram_pager.h"
#include "rich_bible_normal.h"
#include "rich_oam_alloc.h"   /* RichOam_AllocLow/WriteEx, flips */
#include "rich_palette.h"     /* RichPal_Register */
#include "rich_agunea_draw.h" /* RichAgDraw_LastEntries */
#include "richter_sfx.h"      /* RichSfxPlay */

/* SmwCopyToVram is common_rtl.c (declared in smw_rtl.h, as the other
 * crash draw modules do not include the SMW mirror headers either). */
void SmwCopyToVram(uint16_t vram_addr, const uint8_t *src, int n);
void rich_step_camera(int32_t *x, int32_t *y);

#define HC_Q16_ONE        65536
#define HC_FLAG_KEEP      0x04000000u /* KEEP_ALIVE_OFFCAMERA */
#define HC_FLAG_HAS_PRIMS 0x00800000u
#define HC_FLAG_UNK20000  0x00020000u
#define HC_FLAG_CAMLOCK   0x08000000u /* POS_CAMERA_LOCKED (game.h:376;
                                       * record only, screen-space core) */
#define HC_MAX_HOMES      128
#define HC_MAX_SEGS       (RICH_HOLYC_MAX_HYDRO * RICH_HOLYC_MAX_LINES)
#define HC_HOME_MIN       0x60u       /* first aligned 2x2 cell home */
#define HC_HUD_FIRST      0x1EAu      /* HUD icon span 0x1EA..0x1FF */

/* ---- state -------------------------------------------------------------- */

typedef struct HcLine {
  int16_t x0, y0, x1, y1;       /* screen hi endpoints (top, bottom) */
  int32_t px, py;               /* precise Q16 (bottom tracker) */
  int32_t velX, velY;           /* FIX per tick (native per-prim) */
  int16_t xLen, yLen;           /* frozen top-bottom offset bytes */
  uint8_t delay;                /* phase-A freeze threshold (12..27) */
  uint8_t timer;                /* 0 = phase A, >0 = phase B */
  uint8_t prioFlag;             /* native zPriority +/-2 record */
  uint8_t pad;
} HcLine;

typedef struct HcEnt {
  uint8_t  active;
  uint8_t  step;                /* 1 live, 2 destroy-next-tick */
  uint8_t  params;              /* factory spawn index 0..47 */
  uint8_t  primcount;           /* lines this entity (tapered) */
  uint8_t  invuln;              /* per-entity nfi counter (32) */
  uint8_t  pad[3];
  uint32_t serial, born, done;
  uint32_t flags;
  int32_t  subTimer;            /* 0x160 seed, increments, never kills */
  int32_t  posX, posY;          /* screen Q16 spawn snapshot (unused
                                   by the rain, native-identical) */
  HcLine   lines[RICH_HOLYC_MAX_LINES];
} HcEnt;

typedef struct HcPend {         /* BP12 factory pending */
  uint8_t  active;
  uint8_t  spawnIndex;          /* next params to spawn (0..48) */
  uint16_t delay;               /* ticks until next spawn attempt */
  uint32_t serial;
  int32_t  sx, sy;              /* origin-2 follow snapshot, scr Q16 */
} HcPend;

typedef struct HcReq {          /* dynamic tile-variant record */
  uint8_t  base;                /* 0..8 undirected angle base */
  uint8_t  level;               /* palette index 1..15 (ramp step) */
  uint16_t home;
} HcReq;

static HcEnt  s_ent[RICH_HOLYC_MAX_HYDRO];
static HcPend s_pend[RICH_HOLYC_MAX_PEND];

static uint8_t  s_ready;
static uint32_t s_rng;              /* BIOS LCG, seed 1 (documented copy) */
static uint32_t s_tickLocal;        /* gameplay ticks since Reset */
static uint32_t s_tickParam;        /* last tick argument (diagnostic) */
static uint32_t s_nextSerial;
static uint32_t s_nextPendSerial;
static int32_t  s_viewX, s_viewY;
static int32_t  s_playerScrX, s_playerScrY; /* screen Q16 snapshot */

static int32_t  s_dropPend;         /* no factory slot (unreachable) */
static int32_t  s_retryCount;       /* critical factory retries */

/* Blue-tint state (exact timeline in header; bridge is a no-op). */
static uint8_t  s_tintActive;
static uint8_t  s_tintLevel;
static uint32_t s_tintStart;        /* s_tickLocal of params==1 spawn */

/* Draw/upload state. */
static uint16_t s_hcPal[16];        /* synthesised blue ramp (built once) */
static uint8_t  s_palBuilt;
static uint16_t s_poolHome[HC_MAX_HOMES];
static int      s_poolCount;
static HcReq    s_req[RICH_HOLYC_MAX_REQ];
static int      s_reqCount;
static int      s_entries, s_dropped, s_palDone, s_streamValid;

/* ---- small helpers ------------------------------------------------------ */

static uint16_t hc_rng_next(void)
{
  /* engine.js createPsxRng (9141-9149): shared-stream copy owned by
   * this module; drawn only by E011 step 0, 4 draws per line in
   * native order (research 2.8). */
  s_rng = (uint32_t)(s_rng * 0x41C64E6Du + 0x3039u);
  return (uint16_t)((s_rng >> 16) & 0x7FFFu);
}

static int32_t hc_abs32(int32_t v) { return v < 0 ? -v : v; }

static uint8_t hc_tint_level(uint32_t age)
{
  if (age <= RICH_HOLYC_TINT_RAMP_END) return (uint8_t)age;
  if (age <= RICH_HOLYC_TINT_HOLD_END) return 31u;
  if (age <= RICH_HOLYC_TINT_DECAY_END) return (uint8_t)(224u - age);
  return 0u;
}

/* ---- spawn (E011 step 0) ------------------------------------------------ */

static int hc_primcount(uint8_t params)
{
  /* Native formula verbatim (params 40..47 -> 17,15,13,11,9,7,5,3). */
  if (params < 40u) return RICH_HOLYC_MAX_LINES;
  return 33 - ((int)params - 32) * 2;
}

static HcEnt *hc_alloc_ent(void)
{
  int i;
  for (i = 0; i < RICH_HOLYC_MAX_HYDRO; i++)
    if (!s_ent[i].active) return &s_ent[i];
  return 0;
}

/* Run E011 step 0 for params = pend->spawnIndex.  Returns 1 on
 * success; 0 when no entity slot is free (the caller then applies
 * the native critical retry -- no draws, no pl_t3 write: no entity
 * was ever created, the documented port adaptation of the native
 * prim-alloc-fail path). */
static int hc_spawn_ent(HcPend *pend, RichFsm *fsm)
{
  HcEnt *e = hc_alloc_ent();
  int n, i;
  if (!e) return 0;
  memset(e, 0, sizeof(*e));
  e->active = 1u;
  e->step = 1u;                 /* step 0 completes below, this tick */
  e->params = pend->spawnIndex;
  e->serial = ++s_nextSerial;
  e->born = s_tickLocal;
  e->done = s_tickLocal;
  e->flags = HC_FLAG_CAMLOCK | HC_FLAG_KEEP | HC_FLAG_HAS_PRIMS |
             HC_FLAG_UNK20000;
  e->posX = pend->sx;
  e->posY = pend->sy;
  n = hc_primcount(e->params);
  e->primcount = (uint8_t)n;
  for (i = 0; i < n; i++) {
    HcLine *ln = &e->lines[i];
    uint16_t d0, d1, d2, d3;
    /* Native draw order (pl_subweapon_holywater.c:142-163):
     * x0, y0, delay, priority.  Velocity assignment between draws
     * consumes no RNG. */
    d0 = hc_rng_next();
    ln->x0 = ln->x1 = (int16_t)(d0 & 0x1FFu);
    d1 = hc_rng_next();
    ln->y0 = ln->y1 = (int16_t)(-(int32_t)(d1 & 0xFu));
    ln->px = (int32_t)ln->x1 * HC_Q16_ONE;   /* hi=x1, lo=0 */
    ln->py = (int32_t)ln->y1 * HC_Q16_ONE;
    ln->velX = RICH_HOLYC_VEL_X_FIX;
    ln->velY = RICH_HOLYC_VEL_Y_FIX;
    ln->timer = 0u;
    d2 = hc_rng_next();
    ln->delay = (uint8_t)((d2 & 0xFu) + RICH_HOLYC_DELAY_MIN);
    d3 = hc_rng_next();
    ln->prioFlag = (uint8_t)(d3 & 1u);       /* playerZ +/-2; draw-ignored */
    ln->xLen = 0;
    ln->yLen = 0;
  }
  if (e->params == 1u) {
    /* Native: SetFadeMode(FADE_BLUE_TINT) latch (age 0 = this tick)
     * plus the task-spec FSM latch call (inert in the hydrostorm
     * FSM branch -- see header "Latch at params==1"). */
    s_tintActive = 1u;
    s_tintStart = s_tickLocal;
    s_tintLevel = 0u;
    if (fsm) rich_fsm_crash_latch(fsm);
  }
  e->subTimer = RICH_HOLYC_SUBTIMER_INIT;
  if (e->params < 32u && (e->params & 3u) == 0u)
    RichSfxPlay((uint16_t)RICH_HOLYC_SFX_RAIN);
  if (fsm) fsm->pl_t3 = 16u;    /* post-switch write, step 0 success */
  return 1;
}

/* BP12 factory pass: origin-2 follow, delay decrement, then one
 * spawn per pend whose delay reached 0 (nPerCycle 1).  Success
 * re-arms delay=timerCycle (6); pool-full is the native critical
 * retry (same delay, spawnIndex kept). */
static void hc_process_pends(RichFsm *fsm)
{
  int pi;
  for (pi = 0; pi < RICH_HOLYC_MAX_PEND; pi++) {
    HcPend *p = &s_pend[pi];
    if (!p->active) continue;
    p->sx = s_playerScrX;       /* origin 2: follow player */
    p->sy = s_playerScrY;
    if (p->delay > 0u) {
      p->delay = (uint16_t)(p->delay - 1u);
      if (p->delay > 0u) continue;
    }
    if (p->spawnIndex >= RICH_HOLYC_CAST_SPAWNS) {
      p->active = 0u;
      continue;
    }
    if (!hc_spawn_ent(p, fsm)) {
      s_retryCount++;
      p->delay = (uint16_t)RICH_HOLYC_FACTORY_CYCLE; /* critical retry */
      continue;
    }
    p->spawnIndex = (uint8_t)(p->spawnIndex + 1u);
    if (p->spawnIndex >= RICH_HOLYC_CAST_SPAWNS) p->active = 0u;
    else p->delay = (uint16_t)RICH_HOLYC_FACTORY_CYCLE;
  }
}

/* ---- E011 step 1 / step 2 ---------------------------------------------- */

/* One step-1 update (all lines, index order -- the loop runs to
 * completion even after a line sets step 2, native-identical), or
 * the step-2 destroy tick.  Returns 1 while the entity stays live
 * for the post-update hit test (step 1, incl. the tick that flips
 * step to 2), 0 when destroyed this tick. */
static int hc_update_ent(HcEnt *e, RichFsm *fsm)
{
  int i;
  if (e->step == 2u) {
    e->active = 0u;             /* DestroyEntity */
    if (fsm) fsm->pl_t3 = 16u;  /* post-switch write runs on destroy */
    return 0;
  }
  for (i = 0; i < (int)e->primcount; i++) {
    HcLine *ln = &e->lines[i];
    uint32_t ux, uy;
    /* preciseX.i.hi = x1 (lo preserved), then val += velocity. */
    ux = (uint32_t)ln->px;
    uy = (uint32_t)ln->py;
    ln->px = (int32_t)(((uint32_t)(uint16_t)ln->x1 << 16) | (ux & 0xFFFFu));
    ln->py = (int32_t)(((uint32_t)(uint16_t)ln->y1 << 16) | (uy & 0xFFFFu));
    ln->px += ln->velX;
    ln->py += ln->velY;
    ln->x1 = (int16_t)(ln->px >> 16);
    ln->y1 = (int16_t)(ln->py >> 16);
    if (ln->timer == 0u) {
      /* Phase A: point at (x0,y0) until y1 > delay, then freeze. */
      if (ln->y1 > (int16_t)ln->delay) {
        ln->timer = (uint8_t)(ln->timer + 1u);
        ln->xLen = (int16_t)(ln->x0 - ln->x1);
        ln->yLen = (int16_t)(ln->y0 - ln->y1);
      }
    } else {
      /* Phase B: top follows bottom at the frozen offset. */
      ln->y0 = (int16_t)(ln->y1 + ln->yLen);
      ln->x0 = (int16_t)(ln->x1 + ln->xLen);
      if (ln->y0 >= RICH_HOLYC_KILL_Y0) e->step = 2u;
    }
  }
  e->subTimer++;                /* never a kill condition (native) */
  if (fsm) fsm->pl_t3 = 16u;
  return 1;
}

/* Post-update screen-gate hit test (0x82 semantics approximated by
 * one gate-rect RichSub_DamageRect -- header).  Containers are the
 * documented v1 stub (no call). */
static void hc_hit_ent(HcEnt *e)
{
  int32_t cx, cy;
  if (!e->active || e->invuln > 0u) return;
  cx = (int32_t)RICH_HOLYC_GATE_CX + s_viewX;
  cy = (int32_t)RICH_HOLYC_GATE_CY + s_viewY;
  if (RichSub_DamageRectKind((int16_t)cx, (int16_t)cy,
                         (int16_t)RICH_HOLYC_GATE_HW,
                         (int16_t)RICH_HOLYC_GATE_HH,
                         RICH_SUB_DMG_CRASH) > 0) {
    e->invuln = (uint8_t)RICH_HOLYC_NFI;
  }
}

/* ---- reset / init ------------------------------------------------------- */

static void hc_build_homes(void)
{
  int idx = 0, rowB, colCell;
  uint16_t slotHi;
  if (s_poolCount > 0) return;
  slotHi = (uint16_t)((RICH_SUB_HOME_LIMIT - 0x6000u) / 0x10u); /* 0x1FF */
  /* Bank-0 cells (rows 6..14 step 2, even cols), skipping the row-14
   * col-0 cell (0xE0) Agunea uses for its shot-line singles.  All
   * homes are cell-aligned >= 0x60 (verify C3). */
  for (rowB = 0; rowB < 5 && idx < HC_MAX_HOMES; rowB++) {
    int row = 6 + rowB * 2;
    for (colCell = 0; colCell < 8 && idx < HC_MAX_HOMES; colCell++) {
      int home = row * 16 + colCell * 2;
      if (home == 0xE0) continue;
      if (home < (int)HC_HOME_MIN) continue;
      if (home > (int)slotHi) continue;
      s_poolHome[idx++] = (uint16_t)home;
    }
  }
  /* Bank-1 cells (rows 0..14 step 2).  A home is accepted only when
   * all four member slots stay below the HUD span 0x1EA..0x1FF. */
  for (rowB = 0; rowB < 8 && idx < HC_MAX_HOMES; rowB++) {
    int row = rowB * 2;
    for (colCell = 0; colCell < 8 && idx < HC_MAX_HOMES; colCell++) {
      int home = 0x100 + row * 16 + colCell * 2;
      if (home + 17 >= (int)HC_HUD_FIRST) continue;
      if (home < (int)HC_HOME_MIN) continue;
      if (home > (int)slotHi) continue;
      s_poolHome[idx++] = (uint16_t)home;
    }
  }
  s_poolCount = idx;
}

/* Synthesised blue ramp (palette id 5): native LINE_G2 endpoints
 * top (0x1F,0x1F,0x30) -> bottom (0x3F,0x50,0x7F) interpolated in
 * 8-bit, converted to 5-bit (round(v*31/255)), then doubled and
 * clamped to 31.  The doubling compensates the loss of native
 * ABR-1 additive blending on opaque SNES pixels (Agunea lesson:
 * honest-but-dark rows read as invisible).  Index 0 transparent,
 * 1 = top colour, 15 = bottom colour.  One place to retune. */
static void hc_build_pal(void)
{
  int k;
  if (s_palBuilt) return;
  memset(s_hcPal, 0, sizeof(s_hcPal));
  for (k = 1; k <= 15; k++) {
    int f = k - 1;                    /* 0..14 */
    int r8 = (0x1F * (14 - f) + 0x3F * f) / 14;
    int g8 = (0x1F * (14 - f) + 0x50 * f) / 14;
    int b8 = (0x30 * (14 - f) + 0x7F * f) / 14;
    int r5 = ((r8 * 31 + 127) / 255) * 2;
    int g5 = ((g8 * 31 + 127) / 255) * 2;
    int b5 = ((b8 * 31 + 127) / 255) * 2;
    if (r5 > 31) r5 = 31;
    if (g5 > 31) g5 = 31;
    if (b5 > 31) b5 = 31;
    s_hcPal[k] = (uint16_t)(r5 | (g5 << 5) | (b5 << 10));
  }
  s_palBuilt = 1u;
}

static void hc_reset_internal(void)
{
  memset(s_ent, 0, sizeof(s_ent));
  memset(s_pend, 0, sizeof(s_pend));
  memset(s_req, 0, sizeof(s_req));
  s_rng = 1u;
  s_tickLocal = 0;
  s_tickParam = 0;
  s_nextSerial = 0;
  s_nextPendSerial = 0;
  s_viewX = 0; s_viewY = 0;
  s_playerScrX = 0; s_playerScrY = 0;
  s_dropPend = 0;
  s_retryCount = 0;
  s_tintActive = 0u;
  s_tintLevel = 0u;
  s_tintStart = 0;
  s_reqCount = 0;
  s_entries = 0; s_dropped = 0; s_palDone = 0; s_streamValid = 0;
  s_poolCount = 0;
  s_ready = 1u;
}

static void hc_ensure_init(void)
{
  if (!s_ready) hc_reset_internal();
}

void RichHolyC_Reset(void)
{
  hc_reset_internal();
}

int RichHolyC_Count(void)
{
  int i, n = 0;
  for (i = 0; i < RICH_HOLYC_MAX_HYDRO; i++)
    if (s_ent[i].active) n++;
  for (i = 0; i < RICH_HOLYC_MAX_PEND; i++) /* factories count: the
                                             * suppression/upload key
                                             * is live from activation */
    if (s_pend[i].active) n++;
  return n;
}

void RichHolyC_OnAttempt(void)
{
  /* Intentionally a no-op.  There is no pre-guard RNG/grunt draw in
   * the hydro crash family (native tryCrash draws nothing; the
   * voice 0x700 is fixed and plays on the successful spawn event
   * in Tick).  Integration may call this from the attempt hook for
   * symmetry with Agunea; it must not draw.  Lazy-init only, so an
   * attempt-hook call before the first Reset/Tick can never leave
   * stale state behind. */
  hc_ensure_init();
}

/* ---- tick --------------------------------------------------------------- */

void RichHolyC_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick)
{
  int i;
  uint32_t age;
  hc_ensure_init();
  if (!fsm || !out) return;
  s_tickParam = tick;
  s_tickLocal++;
  rich_step_camera(&s_viewX, &s_viewY);
  /* Screen-space basis (verify C1): the core works in screen hi;
   * view enters only as the damage-centre offset below and in
   * this spawn snapshot.  Line coords are never view-shifted. */
  s_playerScrX = (int32_t)((int64_t)out->x_q16 - ((int64_t)s_viewX << 16));
  s_playerScrY = (int32_t)((int64_t)out->y_q16 - ((int64_t)s_viewY << 16));

  /* Blue-tint timeline state (no-op bridge: tracked, never drawn). */
  if (s_tintActive) {
    age = s_tickLocal - s_tintStart;
    s_tintLevel = hc_tint_level(age);
    if (age > RICH_HOLYC_TINT_DECAY_END) s_tintActive = 0u;
  }

  /* 1. invuln-- for pre-existing entities only (entities born this
   *    tick in phase 4 are created after this phase). */
  for (i = 0; i < RICH_HOLYC_MAX_HYDRO; i++)
    if (s_ent[i].active && s_ent[i].invuln > 0u) s_ent[i].invuln--;

  /* 2. Updates of existing entities, reverse spawn-serial order,
   *    post-update hit test interleaved per entity; destroy ticks
   *    (step 2) skip the hit test that tick. */
  for (;;) {
    int best = -1;
    uint32_t bestSerial = 0;
    for (i = 0; i < RICH_HOLYC_MAX_HYDRO; i++) {
      HcEnt *e = &s_ent[i];
      if (e->active && e->born < s_tickLocal &&
          e->done != s_tickLocal && e->serial > bestSerial) {
        bestSerial = e->serial;
        best = i;
      }
    }
    if (best < 0) break;
    s_ent[best].done = s_tickLocal;
    if (hc_update_ent(&s_ent[best], fsm)) hc_hit_ent(&s_ent[best]);
  }

  /* 3. Crash attempt (session19 order: projectile pass -> player
   *    crash handling -> factory pass; verify C6).  Voice plays
   *    only on successful factory allocation. */
  if ((unsigned)out->spawn_crash == RICH_HOLYC_CRASH_ID) {
    HcPend *p = 0;
    for (i = 0; i < RICH_HOLYC_MAX_PEND; i++)
      if (!s_pend[i].active) { p = &s_pend[i]; break; }
    if (!p) {
      /* Unreachable under the FSM crash lock + pl_t3 (pools carry
       * stacked-cast headroom); counted, never wedges the FSM
       * (hydro pose exits on anim/airborne regardless). */
      s_dropPend++;
    } else {
      memset(p, 0, sizeof(*p));
      p->active = 1u;
      p->spawnIndex = 0u;
      p->delay = (uint16_t)RICH_HOLYC_FACTORY_DELAY;
      p->serial = ++s_nextPendSerial;
      p->sx = s_playerScrX;
      p->sy = s_playerScrY;
      RichSfxPlay((uint16_t)RICH_HOLYC_SFX_VOICE);
    }
  }

  /* 4. Factory pass: decrement-on-creation-tick included, so the
   *    first spawn lands at activation+47 (header). */
  hc_process_pends(fsm);
  (void)s_tickParam;
}

/* ---- rendering ---------------------------------------------------------- */

static uint16_t hc_request_home(uint8_t base, uint8_t level)
{
  int i;
  for (i = 0; i < s_reqCount; i++)
    if (s_req[i].base == base && s_req[i].level == level)
      return s_req[i].home;
  if (s_reqCount >= RICH_HOLYC_MAX_REQ || s_reqCount >= s_poolCount) {
    s_dropped++;                      /* variant pool exhausted: drop */
    return 0xFFFFu;
  }
  s_req[s_reqCount].base = base;
  s_req[s_reqCount].level = level;
  s_req[s_reqCount].home = s_poolHome[s_reqCount];
  s_reqCount++;
  return s_req[s_reqCount - 1].home;
}

static void hc_emit16(int sx, int sy, uint16_t home, uint8_t flips)
{
  uint8_t slot;
  if (home == 0xFFFFu) { s_dropped++; return; }
  if ((RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE() &&
      RICH_SUB_BIBLE_STRIP_RESERVE_HOME(home)) ||
      (RICH_SPARK_DISC_ACTIVE() && RICH_SPARK_DISC_HOME(home))) { s_dropped++; return; }
  if (sx < -16 || sx > 255 || sy < 0 || sy >= 224) return; /* culled */
  if (s_entries >= RICH_HOLYC_MAX_ENTRIES) { s_dropped++; return; }
  if (RichOam_AllocLow(&slot, 1) < 1) { s_dropped++; return; }
  /* Claim logical palette id 5 only on frames that actually emit
   * (lazy, Agunea-flash precedent); never while Agunea owns it. */
  if (!s_palDone) {
    RichPal_Register((uint8_t)RICH_HOLYC_PAL_ID, s_hcPal,
                     (uint8_t)RICH_HOLYC_PAL_PRIO);
    s_palDone = 1;
  }
  RichOam_WriteEx(slot, sx, sy, home, (uint8_t)RICH_HOLYC_PAL_ID,
                  (uint8_t)RICH_HOLYC_PRIO, flips, 1u);
  s_entries++;
}

/* Segment preparation / round-robin emission (Agunea/Rebound
 * geometry: tiles centred along the segment, Chebyshev <=16 px,
 * 9 undirected angle bases + VFLIP for negative slopes). */
typedef struct HcSeg {
  int32_t x0, y0, x1, y1, n, base;
  uint8_t flips;
  uint8_t pad[3];
} HcSeg;

static HcSeg s_segs[HC_MAX_SEGS];

static const int16_t s_hcCos[RICH_HOLYC_LINE_BASES] = {
  4096, 4017, 3784, 3406, 2896, 2276, 1567, 799, 0
};
static const int16_t s_hcSin[RICH_HOLYC_LINE_BASES] = {
  0, 799, 1567, 2276, 2896, 3406, 3784, 4017, 4096
};

static void hc_bolt_orientation(int dvx, int dvy, int *baseIdx, uint8_t *flips)
{
  static const int kTanBnd[4] = { 985, 3033, 5345, 8207 }; /* x10000 */
  int adx = dvx < 0 ? -dvx : dvx;
  int ady = dvy < 0 ? -dvy : dvy;
  int a = adx >= ady ? adx : ady;
  int b = adx >= ady ? ady : adx;
  int k = 0, i;
  if (a > 0) {
    int r = (b * 10000) / a;
    for (i = 0; i < 4; i++) if (r > kTanBnd[i]) k++;
  }
  *flips = 0u;
  if (adx >= ady) *baseIdx = k;
  else *baseIdx = 8 - k;
  if (dvx * dvy < 0) *flips = (uint8_t)RICH_OAM_FLIP_V;
}

static int hc_seg_add(int count, int32_t x0, int32_t y0,
                      int32_t x1, int32_t y1)
{
  int32_t dx = x1 - x0, dy = y1 - y0, mc, n;
  if (count >= HC_MAX_SEGS) return count;
  if (hc_abs32(dx) + hc_abs32(dy) < 2) return count; /* speckle gate */
  mc = hc_abs32(dx) > hc_abs32(dy) ? hc_abs32(dx) : hc_abs32(dy);
  n = (mc + 15) / 16;
  if (n < 1) n = 1;
  if (n > 6) n = 6;
  s_segs[count].x0 = x0; s_segs[count].y0 = y0;
  s_segs[count].x1 = x1; s_segs[count].y1 = y1;
  s_segs[count].n = n;
  hc_bolt_orientation((int)dx, (int)dy, (int *)&s_segs[count].base,
                      &s_segs[count].flips);
  return count + 1;
}

static void hc_seg_emit_tile(const HcSeg *s, int ord)
{
  int32_t dx = s->x1 - s->x0, dy = s->y1 - s->y0;
  int32_t px = s->x0 + (dx * (2 * ord + 1)) / (2 * (int)s->n);
  int32_t py = s->y0 + (dy * (2 * ord + 1)) / (2 * (int)s->n);
  int level, sx, sy;
  uint16_t home;
  /* Native endpoint gradient at the tile centre, quantised to the
   * ramp: fraction (2*ord+1)/(2n) -> index 1..15 (centre-sampled,
   * so a 1-tile segment takes the mid step 8). */
  level = 1 + (((2 * ord + 1) * 14) + (int)s->n) / (2 * (int)s->n);
  if (level < 1) level = 1;
  if (level > 15) level = 15;
  sx = (int)px - 8;
  sy = (int)py - 8;
  /* Silent offscreen cull BEFORE taking a pool home (Ag emit
   * convention: culled is not dropped). */
  if (sx < -16 || sx > 255 || sy < 0 || sy >= 224) return;
  home = hc_request_home((uint8_t)s->base, (uint8_t)level);
  hc_emit16(sx, sy, home, s->flips);
}

static void hc_draw_segs_rr(int count)
{
  int ord, i, maxN = 0;
  for (i = 0; i < count; i++) if (s_segs[i].n > maxN) maxN = (int)s_segs[i].n;
  for (ord = 0; ord < maxN; ord++)
    for (i = 0; i < count; i++)
      if (ord < s_segs[i].n) hc_seg_emit_tile(&s_segs[i], ord);
}

void RichHolyC_Draw(void)
{
  int nseg = 0, i, j, totalTiles = 0;
  uint32_t lastSerial = 0;
  hc_ensure_init();
  s_entries = 0;
  s_dropped = 0;
  s_reqCount = 0;
  s_palDone = 0;
  s_streamValid = 0;
  if (RichHolyC_Count() <= 0) return;
  hc_build_homes();
  hc_build_pal();

  /* Segments: oldest entity first (serial ascending), lines in
   * index order.  Visible iff phase B (timer>0) -- phase-A points
   * are native zero-length lines and draw nothing.  Screen coords
   * pass through untouched (no view subtraction, verify C1). */
  for (;;) {
    const HcEnt *best = 0;
    uint32_t bestSerial = 0xFFFFFFFFu;
    for (i = 0; i < RICH_HOLYC_MAX_HYDRO; i++) {
      const HcEnt *e = &s_ent[i];
      if (!e->active) continue;
      if (e->serial <= lastSerial) continue;
      if (!best || e->serial < bestSerial) {
        best = e;
        bestSerial = e->serial;
      }
    }
    if (!best) break;
    lastSerial = bestSerial;
    for (j = 0; j < (int)best->primcount; j++) {
      const HcLine *ln = &best->lines[j];
      if (ln->timer == 0u) continue;
      nseg = hc_seg_add(nseg, ln->x0, ln->y0, ln->x1, ln->y1);
    }
  }
  for (i = 0; i < nseg; i++) totalTiles += (int)s_segs[i].n;

  /* Agunea arbitration (header): while Agunea drew entries this
   * frame the borrowed homes and palette id 5 are Agunea's --
   * emit nothing, register nothing, count the shed tiles. */
  if (RichAgDraw_LastEntries() > 0) {
    s_dropped += totalTiles;
    return;
  }

  hc_draw_segs_rr(nseg);
  s_streamValid = (s_reqCount > 0);
}

/* ---- upload ------------------------------------------------------------- */

static void hc_gen_tile_bytes(const HcReq *rq, int quad, uint8_t out[32])
{
  int c, r, plane;
  int ox = (quad & 1) * 8, oy = (quad >> 1) * 8; /* TL,TR,BL,BR */
  memset(out, 0, 32);
  for (r = 0; r < 8; r++) {
    for (c = 0; c < 8; c++) {
      int gx = ox + c, gy = oy + r;
      /* Thin line through the tile centre at the base angle:
       * pixel centre (doubled coords) within half a pixel of the
       * across-track axis, asymmetric tie-break (-0.5, +0.5] px so
       * axis-aligned bases light exactly one centre row/column.
       * Within-tile colour is the request's uniform ramp level. */
      int64_t X = 2 * gx - 15, Y = 2 * gy - 15;
      int64_t P = -(int64_t)s_hcSin[rq->base] * X +
                  (int64_t)s_hcCos[rq->base] * Y;
      if (P > -4096 && P <= 4096) {
        for (plane = 0; plane < 4; plane++)
          out[(plane >> 1) * 16 + r * 2 + (plane & 1)] |=
            (uint8_t)(((rq->level >> plane) & 1) << (7 - c));
      }
    }
  }
}

void RichHolyC_Upload(void)
{
  static const uint16_t kOff[4] = { 0u, 1u, 16u, 17u }; /* TL,TR,BL,BR */
  int i, k;
  hc_ensure_init();
  if (RichHolyC_Count() <= 0) return;   /* upload only while active */
  if (!s_streamValid || s_reqCount <= 0) return; /* gated/no-draw frame */
  /* Re-check the arbitration at upload time (header): if Agunea
   * drew entries, its homes are not ours; never write a stale or
   * contested stream. */
  if (RichAgDraw_LastEntries() > 0) {
    s_streamValid = 0;
    return;
  }
  for (i = 0; i < s_reqCount; i++) {
    uint16_t home = s_req[i].home;
    if ((RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE() &&
        RICH_SUB_BIBLE_STRIP_RESERVE_HOME(home)) ||
        (RICH_SPARK_DISC_ACTIVE() && RICH_SPARK_DISC_HOME(home))) continue;
    for (k = 0; k < 4; k++) {
      uint8_t tileBytes[32];
      uint16_t slot = (uint16_t)(home + kOff[k]);
      /* Defensive window check: aligned homes >= 0x60 (above the
       * RICH_SUB_HOME_FIRST slot floor 0x52) and never the HUD span
       * 0x1EA..0x1FF (verify C3); pool construction already
       * guarantees both. */
      if (slot < (uint16_t)HC_HOME_MIN || slot >= (uint16_t)HC_HUD_FIRST)
        continue;
      hc_gen_tile_bytes(&s_req[i], k, tileBytes);
      SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(slot << 4)), tileBytes, 32);
    }
  }
  s_streamValid = 0;
}

#endif /* RICHTER_PORT */
