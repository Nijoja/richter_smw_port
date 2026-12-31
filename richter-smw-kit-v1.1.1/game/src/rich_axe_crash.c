/* rich_axe_crash.c - Spiral Axe (crash id 20) behaviour + render.
 * See rich_axe_crash.h for the full spec, tick offsets (spawn end of
 * T+31, updates T+32.., latch at spawn+49 updates = T+80, FSM release
 * T+81), the Agunea VRAM/palette arbitration rules, and the mandatory
 * integration contract.  Crash-only module: the normal axe (PLW 2)
 * and its BP19 factory are out of scope here.
 */
#include "rich_axe_crash.h"

#ifdef RICHTER_PORT

#include <string.h>

#include "rich_subweapon.h"      /* RichSub_DamageRect, RICH_SUB_HOME_FIRST */
#include "rich_subweapon_art.h"  /* axe_frames, axe_tiles, axe_pal */
#include "rich_oam_alloc.h"      /* RichOam_AllocHighAsc, RichOam_WriteEx */
#include "rich_palette.h"        /* RichPal_Register */
#include "rich_agunea_game.h"    /* rich_ag_rcos / rich_ag_rsin */
#include "rich_agunea_draw.h"    /* RichAgDraw_LastEntries */
#include "richter_sfx.h"         /* RichSfxPlay */

/* Bridges declared locally, mirroring rich_subweapon.c / rich_agunea_
 * draw.c practice (no shared header edits from this module). */
void rich_step_camera(int32_t *x, int32_t *y);
void SmwCopyToVram(uint16_t vram_addr, const uint8_t *src, int n);

/* ---- state ------------------------------------------------------------ */

typedef struct RichAxeCTrail {
  uint8_t  active;   /* slot occupied (publishing or spent) */
  uint8_t  show;     /* published (visible age) this tick */
  uint8_t  rgbIdx;   /* next fade index to publish (unk8C) */
  uint8_t  age;      /* last published age 0..9 */
  uint8_t  j;        /* frozen bake frame (from spin at capture) */
  uint8_t  flip;     /* frozen hflip (crash: always 1) */
  int32_t  fx_q16;   /* frozen centre, Q16 world px */
  int32_t  fy_q16;
} RichAxeCTrail;

typedef struct RichAxeCEnt {
  uint8_t  active;
  uint8_t  dead;        /* set by handler cull; slot freed after hit test */
  uint8_t  step;        /* 1..3 */
  uint8_t  params;      /* fan index 0..7 */
  uint8_t  keepAlive;   /* 1 until own unkA2==0 */
  uint8_t  hitboxState; /* 2 */
  uint8_t  hitFlags;    /* sticky; 1 = ordinary hit (reflect==2 unreachable) */
  uint8_t  invuln;
  uint8_t  latchedOwn;  /* unkA2==0 already fired for this axis */
  int16_t  halfW, halfH;
  uint16_t spin;        /* unk7C visual spin, &0xFFF */
  uint16_t travelAngle; /* crash travel angle, &0xFFF (kept separate) */
  uint16_t castSeq;     /* cast this axis belongs to (draw ordering) */
  int32_t  axeVel;      /* velocity numerator (vel/16 px/tick) */
  int16_t  unkA2;       /* step timer */
  int32_t  x_q16, y_q16, vx_q16, vy_q16;
  int32_t  boxCx, boxCy; /* handler-tail centre, px (floor) */
  uint32_t factoryTick;
  uint8_t  pose, poseTimer;
  RichAxeCTrail trail[RICH_AXEC_TRAIL_SLOTS];
} RichAxeCEnt;

typedef struct RichAxeCPend {
  uint8_t  active;
  uint8_t  spawnIndex;  /* next params to spawn (0..8) */
  int16_t  delay;       /* BP41 delay ticks remaining (0 = retrying) */
  uint16_t castSeq;
  int32_t  x_q16, y_q16; /* origin-2 follow snapshot */
} RichAxeCPend;

typedef struct RichAxeCMap {
  uint8_t  j;     /* bake frame 0..31 */
  uint8_t  flip;  /* hflip bit */
  uint8_t  grp;   /* group index within frame */
  uint16_t home;  /* 2x2 cell slot (0x6000 page relative) */
} RichAxeCMap;

static RichAxeCEnt s_ent[RICH_AXEC_MAX_AXES];
static RichAxeCPend s_pend[RICH_AXEC_MAX_PEND];
static uint32_t s_tick;
static int32_t s_viewX, s_viewY;
static uint16_t s_castCounter;

/* Per-frame stream state (reset by every RichAxeC_Draw). */
static RichAxeCMap s_map[RICH_AXEC_STREAM_CELLS];
static int s_mapN;
static int s_entries, s_dropped;
static uint8_t s_parity;
static uint8_t s_palDone[8];
static uint16_t s_palYoung[16], s_palOld[16];
static int s_streamValid;

/* ---- VRAM cell pool (Agunea universe, HUD span excluded) -------------- */

/* Slot-range bounds for homes in the 0x6000 page. */
#define AXEC_SLOT_LO ((RICH_SUB_HOME_FIRST - 0x6000u) / 0x10u)  /* 0x52 */
#define AXEC_SLOT_HI 0x1FFu

/* Cell index -> home slot, in the Agunea layout allocation order
 * (rich_agunea_draw.c ag_build_layout/ag_next_home):
 *   indices 0..38 : bank-0 cells, rows 6,8,10,12,14 x even cols 0..14,
 *                   SKIPPING home 0xE0 (row 14 col 0, the shot-line
 *                   singles cell) -- 39 cells (0x60..0xEE minus 0xE0);
 *   indices 39..99: bank-1 cells 0..60 (homes 0x100..0x1E8);
 *   index 100     : the line cell 0xE0 itself.
 * Total 101 cells.  Bank-1 cells 61..63 (homes 0x1EA/0x1EC/0x1EE,
 * slots 0x1EA..0x1FF) are the HUD item-icon span and are NEVER
 * produced here (verify correction 1).  When the integrator adds
 * the RichAgDraw_CellHomes() export (verify correction 9), this
 * generator must be replaced by that accessor, keeping this order.
 * The stream cap (40) means indices >= 40 are unreachable in
 * practice; they are generated anyway so the pool is complete. */
static uint16_t axe_pool_home(int idx)
{
  int seen, c, b, row, col;
  if (idx >= 27 && idx <= 30 && RICH_SPARK_DISC_ACTIVE())
    return 0xFFFFu; /* eject sparkle disc reserve (bank-0 cells 27-30) */
  if (idx < 0) return 0xFFFFu;
  if (idx == 100) return 0xE0u;
  if (idx > 100) return 0xFFFFu;
  seen = 0;
  for (c = 0; c < 40; c++) {
    uint16_t home;
    row = 6 + (c / 8) * 2;
    col = (c % 8) * 2;
    home = (uint16_t)(row * 16 + col);
    if (home == 0xE0u) continue; /* line singles live here */
    if (seen == idx) return home;
    seen++;
  }
  b = idx - seen; /* bank-1 cell 0..60 */
  row = (b / 8) * 2;
  col = (b % 8) * 2;
  return (uint16_t)(0x100u + (uint16_t)(row * 16 + col));
}

static int axe_map_find(uint8_t j, uint8_t flip, uint8_t grp)
{
  int i;
  for (i = 0; i < s_mapN; i++) {
    if (s_map[i].j == j && s_map[i].flip == flip && s_map[i].grp == grp)
      return i;
  }
  return -1;
}

/* ---- bake selection --------------------------------------------------- */

/* Crash axes always have axeFacingLeft == 0: mirrored bake, hflip=1
 * (research 5.2).  spin is the visual spin (unk7C), never travel. */
static void axe_jflip(uint16_t spin, uint8_t *j, uint8_t *flipH)
{
  uint16_t neg = (uint16_t)((0x1000u - (spin & 0xFFFu)) & 0xFFFu);
  *j = (uint8_t)(neg >> 7);
  *flipH = 1u;
}

/* ---- trails (step 3 only, P1b capture order) -------------------------- */

static void axe_trail_update(RichAxeCEnt *e)
{
  int i;
  if (e->poseTimer == 0) {
    RichAxeCTrail *t = &e->trail[e->pose];
    uint8_t j, fl;
    axe_jflip(e->spin, &j, &fl);
    t->active = 1u;
    t->show = 0u;
    t->rgbIdx = 0u;
    t->age = 0u;
    t->j = j;
    t->flip = fl;
    t->fx_q16 = e->x_q16; /* this tick's head (post-move) centre */
    t->fy_q16 = e->y_q16;
    e->pose = (uint8_t)((e->pose + 1u) & 3u);
    e->poseTimer = 2u;
  } else {
    e->poseTimer = (uint8_t)(e->poseTimer - 1u);
  }
  /* Publish frozen ghosts: age = rgbIdx++ this tick; visible while
   * age < 10 (exactly 10 ticks including the capture tick). */
  for (i = 0; i < RICH_AXEC_TRAIL_SLOTS; i++) {
    RichAxeCTrail *t = &e->trail[i];
    int idx;
    if (!t->active) continue;
    idx = (int)t->rgbIdx;
    t->rgbIdx = (uint8_t)(idx + 1);
    if (idx < 10) {
      t->age = (uint8_t)idx;
      t->show = 1u;
    } else {
      t->active = 0u;
      t->show = 0u;
    }
  }
}

/* ---- crash step machine (one update) ---------------------------------- */

static void axe_c_update(RichAxeCEnt *e, RichFsm *fsm)
{
  int32_t vel, vx, vy;
  uint16_t travelBefore;
  int32_t sx, sy;

  if (!e->active || e->dead) return;

  /* Velocity from the PRE-increment travel angle, saved vel first. */
  vel = e->axeVel;
  travelBefore = e->travelAngle;
  vx = vel * rich_ag_rcos((int32_t)travelBefore);
  vy = -vel * rich_ag_rsin((int32_t)travelBefore);

  switch (e->step) {
    case 2:
      e->travelAngle = (uint16_t)((travelBefore + RICH_AXEC_TRAVEL_S12) & 0xFFFu);
      break;
    case 3:
      e->travelAngle = (uint16_t)((travelBefore + RICH_AXEC_TRAVEL_S3) & 0xFFFu);
      break;
    case 1:
    default:
      if (e->step != 1u) e->step = 1u;
      e->travelAngle = (uint16_t)((travelBefore + RICH_AXEC_TRAVEL_S12) & 0xFFFu);
      break;
  }
  e->spin = (uint16_t)((e->spin + RICH_AXEC_SPIN_STEP) & 0xFFFu);
  e->vx_q16 = vx;
  e->vy_q16 = vy;
  e->x_q16 += vx;
  e->y_q16 += vy;

  /* Step timers / velocity evolution, after the move (session19 order:
   * the transition tick still moves with the outgoing step's
   * increments and saved velocity). */
  if (e->step == 1u) {
    e->axeVel++;
    if (e->axeVel > (int32_t)RICH_AXEC_VEL_EXIT) {
      e->unkA2 = (int16_t)RICH_AXEC_STEP2_TICKS;
      e->step = 2u;
    }
  } else if (e->step == 2u) {
    if (--e->unkA2 == 0) {
      e->unkA2 = (int16_t)RICH_AXEC_STEP3_TICKS;
      e->step = 3u;
    }
  } else { /* step 3 */
    if (--e->unkA2 == 0 && !e->latchedOwn) {
      e->latchedOwn = 1u;
      e->keepAlive = 0u;
      if (e->params == 0u) {
        RichSfxPlay(RICH_AXEC_SFX_BANG);   /* 0x635 first */
        RichSfxPlay(RICH_AXEC_SFX_APPEAR); /* 0x62F second */
        if (fsm) rich_fsm_crash_latch(fsm);
      }
    }
    e->axeVel += 2; /* uncapped */
  }

  /* Handler tail: box centre (crash always updates it, before cull). */
  e->boxCx = e->x_q16 >> 16;
  e->boxCy = e->y_q16 >> 16;

  /* Trails: step-3 only.  The step2->3 transition tick has step==3
   * here, so its capture fires this tick (session19 u41; verify
   * correction 6a -- port follows session19, not native u42). */
  if (e->step == 3u) axe_trail_update(e);

  /* Offscreen cull, only once keepAlive cleared at latch: strict
   * screen box [-32,288]x[-16,256] (screen-Y > 256 included). */
  if (!e->keepAlive) {
    sx = e->boxCx - s_viewX;
    sy = e->boxCy - s_viewY;
    if (sx < -32 || sx > 288 || sy < -16 || sy > 256) e->dead = 1u;
  }
}

/* ---- factory (BP41) ---------------------------------------------------- */

static void axe_spawn(RichAxeCEnt *e, const RichAxeCPend *p)
{
  uint16_t travel;
  memset(e, 0, sizeof(*e));
  travel = (uint16_t)((p->spawnIndex & 0xFFu) << 9);
  e->active = 1u;
  e->step = 1u;
  e->params = p->spawnIndex;
  e->keepAlive = 1u;
  e->hitboxState = 2u;
  e->halfW = (int16_t)RICH_AXEC_HALF;
  e->halfH = (int16_t)RICH_AXEC_HALF;
  e->travelAngle = (uint16_t)(travel & 0xFFFu);
  e->spin = (uint16_t)((travel + 0xC00u) & 0xFFFu);
  e->axeVel = RICH_AXEC_VEL0;
  e->x_q16 = p->x_q16;
  e->y_q16 = p->y_q16 - (12 << 16); /* spawn y-12, all 8 coincident */
  e->boxCx = e->x_q16 >> 16;
  e->boxCy = e->y_q16 >> 16;
  e->factoryTick = s_tick;
  e->castSeq = p->castSeq;
  /* No spawn SFX for crash axes (yell already played at T). */
}

static void axe_process_pends(const RichFsmOut *out)
{
  int pi, si;
  for (pi = 0; pi < RICH_AXEC_MAX_PEND; pi++) {
    RichAxeCPend *p = &s_pend[pi];
    if (!p->active) continue;
    /* Origin 2 (FOLLOW_PLAYER): position tracks the player until
     * spawn; never cancelled (contrast normal BP19 origin 3). */
    p->x_q16 = out->x_q16;
    p->y_q16 = out->y_q16;
    if (p->delay > 0) p->delay = (int16_t)(p->delay - 1);
    if (p->delay == 0) {
      while (p->spawnIndex < RICH_AXEC_AXES_PER_CAST) {
        int slot = -1;
        for (si = 0; si < RICH_AXEC_MAX_AXES; si++) {
          if (!s_ent[si].active) { slot = si; break; }
        }
        if (slot < 0) break; /* pool short: retry next tick, spawnIndex kept */
        axe_spawn(&s_ent[slot], p);
        p->spawnIndex = (uint8_t)(p->spawnIndex + 1u);
      }
      if (p->spawnIndex >= RICH_AXEC_AXES_PER_CAST) p->active = 0u;
    }
  }
}

/* ---- public: reset / tick ---------------------------------------------- */

void RichAxeC_Reset(void)
{
  memset(s_ent, 0, sizeof(s_ent));
  memset(s_pend, 0, sizeof(s_pend));
  memset(s_map, 0, sizeof(s_map));
  memset(s_palDone, 0, sizeof(s_palDone));
  s_tick = 0;
  s_viewX = 0;
  s_viewY = 0;
  s_castCounter = 0;
  s_mapN = 0;
  s_entries = 0;
  s_dropped = 0;
  s_parity = 0;
  s_streamValid = 0;
}

void RichAxeC_OnAttempt(void)
{
  /* Deliberate no-op: crash activation consumes no RNG/grunt draw
   * (session19 tryCrash has no SGrunt; native handler has no rand()).
   * Kept so the dispatcher can call it symmetrically with other
   * families without this module touching the shared RNG stream. */
}

void RichAxeC_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick)
{
  int i, spawnCrash;
  if (!fsm || !out) return;
  s_tick = tick ? tick : fsm->tick;
  rich_step_camera(&s_viewX, &s_viewY);

  spawnCrash = ((unsigned)out->spawn_crash == RICH_AXEC_CRASH_ID);
  if (spawnCrash) {
    int pi;
    RichSfxPlay(RICH_AXEC_SFX_YELL); /* tryCrash yell, activation tick T */
    for (pi = 0; pi < RICH_AXEC_MAX_PEND; pi++) {
      if (!s_pend[pi].active) {
        RichAxeCPend *p = &s_pend[pi];
        memset(p, 0, sizeof(*p));
        p->active = 1u;
        p->spawnIndex = 0u;
        p->delay = (int16_t)RICH_AXEC_DELAY;
        s_castCounter = (uint16_t)(s_castCounter + 1u);
        if (s_castCounter == 0u) s_castCounter = 1u; /* never reuse seq 0 */
        p->castSeq = s_castCounter;
        p->x_q16 = out->x_q16;
        p->y_q16 = out->y_q16;
        break;
      }
    }
    /* Pending is processed in the factory phase below, this same
     * tick (append-then-process, like session19): delay 32
     * decrements at T..T+31, children exist at end of T+31. */
  }

  /* 1. Projectile phase (axes existing at tick start), reverse slot
   *    order (session19 updateProjectiles order).  invuln-- precedes
   *    the handler per axis; hit test follows the handler move.
   *    Containers: stubbed (no live container pass wired yet) --
   *    session19 breaks containers before the invuln gate; with the
   *    stub there is nothing to run before the gate.  No tile
   *    collision of any kind (no RichSub_HitBlock). */
  for (i = RICH_AXEC_MAX_AXES - 1; i >= 0; i--) {
    RichAxeCEnt *e = &s_ent[i];
    if (!e->active) continue;
    if (e->invuln > 0u) e->invuln = (uint8_t)(e->invuln - 1u);
    axe_c_update(e, fsm);
    if (!e->dead && e->hitboxState != 0u && e->halfW > 0 && e->halfH > 0) {
      if (e->invuln == 0u) {
        /* 24x24 AABB (half 12x12) at the box centre.  The bridge
         * kills every overlapping SMW sprite (one-shot) and returns
         * the count; reflect is always 0 live (verify 3.3). */
        if (RichSub_DamageRectKind((int16_t)e->boxCx, (int16_t)e->boxCy,
                               (int16_t)RICH_AXEC_HALF,
                               (int16_t)RICH_AXEC_HALF,
                               RICH_SUB_DMG_CRASH) > 0) {
          e->invuln = (uint8_t)RICH_AXEC_NFI;
          e->hitFlags = 1u;
        }
      }
    }
    if (e->dead) e->active = 0u; /* crash despawn: no FSM bookkeeping */
  }

  /* 2. Factory phase (after projectiles -- session19 stepPlayer order). */
  axe_process_pends(out);
}

int RichAxeC_Count(void)
{
  int i, n = 0;
  for (i = 0; i < RICH_AXEC_MAX_AXES; i++)
    if (s_ent[i].active) n++;
  return n;
}

/* ---- draw -------------------------------------------------------------- */

typedef struct RichAxeCVis {
  int sx, sy;   /* group top-left, screen px */
  uint8_t grp;  /* group index within the frame */
} RichAxeCVis;

/* Visible (non-blank, on-screen) groups of a bake frame at pivot
 * screen (ax,ay).  Cull is silent and per-group: sx in [-16,255],
 * sy in [0,224) -- sy<0 groups vanish whole (verify correction 4). */
static int axe_build_vis(int ax, int ay, int j, int flipH, RichAxeCVis *out)
{
  const RichSubFrame *fr;
  int g, n = 0;
  if (j < 0 || j >= 32) return 0;
  fr = &axe_frames[j];
  if (!fr->groups) return 0;
  for (g = 0; g < (int)fr->groupCount && n < 4; g++) {
    const RichSubGroup *grp = &fr->groups[g];
    int gx, gy, sx, sy, k, allBlank;
    if (grp->flags & RICH_SUB_F_BLANK) continue;
    if (grp->w != 16u || grp->h != 16u) continue;
    allBlank = 1;
    for (k = 0; k < 4; k++)
      if (grp->tile[k] != RICH_SUB_BLANK_TILE) allBlank = 0;
    if (allBlank) continue;
    gx = (int)grp->x;
    gy = (int)grp->y;
    if (flipH) gx = -gx - (int)grp->w; /* mirror column about pivot */
    sx = ax + gx;
    sy = ay + gy;
    if (sx < -16 || sx > 255 || sy < 0 || sy >= 224) continue;
    out[n].sx = sx;
    out[n].sy = sy;
    out[n].grp = (uint8_t)g;
    n++;
  }
  return n;
}

static void axe_pal_lazy(uint8_t pal)
{
  if (pal >= 8u || s_palDone[pal]) return;
  if (pal == RICH_AXEC_PAL_HEAD) {
    RichPal_Register(pal, axe_pal[s_parity], 10u);
  } else if (pal == RICH_AXEC_PAL_GHOST_YOUNG) {
    RichPal_Register(pal, s_palYoung, 11u);
  } else if (pal == RICH_AXEC_PAL_GHOST_OLD) {
    RichPal_Register(pal, s_palOld, 12u);
  } else {
    return;
  }
  s_palDone[pal] = 1u;
}

/* Emit one whole bake image (head or ghost) atomically: if the
 * stream-cell cap or the high OAM pool ascending (74..127) cannot
 * cover every visible group, nothing is emitted and the groups
 * count as dropped.  Entries evaluate behind the body window
 * 64..73; heads claim before ghosts and stay ahead of them.
 * Returns entries emitted (0 when culled entirely / dropped). */
static int axe_emit_frame(int ax, int ay, int j, int flipH, uint8_t pal)
{
  RichAxeCVis vis[4];
  uint16_t homes[4];
  uint8_t idx[4];
  int n, i, need;

  n = axe_build_vis(ax, ay, j, flipH, vis);
  if (n == 0) return 0;

  need = 0;
  for (i = 0; i < n; i++)
    if (axe_map_find((uint8_t)j, (uint8_t)flipH, vis[i].grp) < 0) need++;
  if (s_mapN + need > RICH_AXEC_STREAM_CELLS) {
    s_dropped += n;
    return 0;
  }
  if (RichOam_AllocHighAsc(idx, n) < n) {
    s_dropped += n;
    return 0;
  }

  axe_pal_lazy(pal); /* only after the atomic gates pass */

  for (i = 0; i < n; i++) {
    int mi = axe_map_find((uint8_t)j, (uint8_t)flipH, vis[i].grp);
    if (mi < 0) {
      mi = s_mapN++;
      s_map[mi].j = (uint8_t)j;
      s_map[mi].flip = (uint8_t)flipH;
      s_map[mi].grp = vis[i].grp;
      s_map[mi].home = axe_pool_home(mi);
    }
    homes[i] = s_map[mi].home;
  }
  for (i = 0; i < n; i++) {
    if (homes[i] == 0xFFFFu) continue; /* sparkle disc reserve (pool guard) */
    RichOam_WriteEx(idx[i], vis[i].sx, vis[i].sy, homes[i], pal,
                    (uint8_t)RICH_AXEC_PRIO,
                    flipH ? (uint8_t)RICH_OAM_FLIP_H : 0u, 1u);
    s_entries++;
  }
  return n;
}

/* Build the two ghost palette rows from this frame's flicker row:
 * per channel c*rgb_c/128 clamped to 31, index 0 stays 0.  Chosen
 * quantisation (young (71,71,87), old (39,39,111)) -- a render-track
 * approximation of the native 10-step fade table (verify correction
 * 10; NOT derived step means). */
static void axe_build_ghost_pals(void)
{
  int i;
  for (i = 0; i < 16; i++) {
    uint16_t w, yr, yg, yb, orr, og, ob;
    if (i == 0) {
      s_palYoung[i] = 0u;
      s_palOld[i] = 0u;
      continue;
    }
    w = axe_pal[s_parity][i];
    yr = (uint16_t)(((w & 31u) * 71u) / 128u);
    yg = (uint16_t)((((w >> 5) & 31u) * 71u) / 128u);
    yb = (uint16_t)((((w >> 10) & 31u) * 87u) / 128u);
    orr = (uint16_t)(((w & 31u) * 39u) / 128u);
    og = (uint16_t)((((w >> 5) & 31u) * 39u) / 128u);
    ob = (uint16_t)((((w >> 10) & 31u) * 111u) / 128u);
    if (yr > 31u) yr = 31u;
    if (yg > 31u) yg = 31u;
    if (yb > 31u) yb = 31u;
    if (orr > 31u) orr = 31u;
    if (og > 31u) og = 31u;
    if (ob > 31u) ob = 31u;
    s_palYoung[i] = (uint16_t)(yr | (yg << 5) | (yb << 10));
    s_palOld[i] = (uint16_t)(orr | (og << 5) | (ob << 10));
  }
}

/* Distinct live cast sequences, ascending (draw order: oldest cast
 * first, params 0..7 within a cast -- deterministic drop order). */
static int axe_collect_seqs(uint16_t *seqs, int maxSeqs)
{
  int i, k, n = 0;
  for (i = 0; i < RICH_AXEC_MAX_AXES; i++) {
    int found = 0;
    if (!s_ent[i].active) continue;
    for (k = 0; k < n; k++)
      if (seqs[k] == s_ent[i].castSeq) found = 1;
    if (!found && n < maxSeqs) seqs[n++] = s_ent[i].castSeq;
  }
  for (i = 0; i < n; i++) {
    for (k = i + 1; k < n; k++) {
      if (seqs[k] < seqs[i]) {
        uint16_t tmp = seqs[i];
        seqs[i] = seqs[k];
        seqs[k] = tmp;
      }
    }
  }
  return n;
}

static int axe_find_axis(uint16_t seq, int params)
{
  int i;
  for (i = 0; i < RICH_AXEC_MAX_AXES; i++) {
    if (s_ent[i].active && s_ent[i].castSeq == seq &&
        (int)s_ent[i].params == params)
      return i;
  }
  return -1;
}

void RichAxeC_Draw(void)
{
  uint16_t seqs[RICH_AXEC_MAX_AXES];
  int nseq, si, p, anyActive;

  s_mapN = 0;
  s_entries = 0;
  s_dropped = 0;
  s_streamValid = 0;
  memset(s_palDone, 0, sizeof(s_palDone));

  anyActive = 0;
  {
    int i;
    for (i = 0; i < RICH_AXEC_MAX_AXES; i++)
      if (s_ent[i].active) anyActive = 1;
  }
  if (!anyActive) return;

  /* Agunea arbitration (verify corrections 1+2): while Agunea drew
   * entries this frame the borrowed homes and palette ids 4/5/6 are
   * Agunea's -- emit nothing, register nothing, count heads dropped.
   * (RichAgDraw_LastEntries is this frame's count only if the caller
   * ran RichAgDraw_Frame first; see the integration contract.) */
  if (RichAgDraw_LastEntries() > 0) {
    int i;
    for (i = 0; i < RICH_AXEC_MAX_AXES; i++) {
      RichAxeCEnt *e = &s_ent[i];
      RichAxeCVis vis[4];
      uint8_t j, fl;
      int ax, ay;
      if (!e->active || e->dead) continue;
      if (s_tick == e->factoryTick || s_tick == e->factoryTick + 1u) continue;
      axe_jflip(e->spin, &j, &fl);
      ax = (int)(e->x_q16 >> 16) - (int)s_viewX;
      ay = (int)(e->y_q16 >> 16) - (int)s_viewY;
      s_dropped += axe_build_vis(ax, ay, (int)j, (int)fl, vis);
    }
    return;
  }

  s_parity = (uint8_t)((s_tick >> 1) & 1u);
  axe_build_ghost_pals();
  nseq = axe_collect_seqs(seqs, RICH_AXEC_MAX_AXES);

  /* 1. Heads, cast order then params 0..7. */
  for (si = 0; si < nseq; si++) {
    for (p = 0; p < (int)RICH_AXEC_AXES_PER_CAST; p++) {
      int ai = axe_find_axis(seqs[si], p);
      RichAxeCEnt *e;
      uint8_t j, fl;
      int ax, ay;
      if (ai < 0) continue;
      e = &s_ent[ai];
      if (e->dead) continue;
      /* Draw gate: hidden on factoryTick and factoryTick+1. */
      if (s_tick == e->factoryTick || s_tick == e->factoryTick + 1u) continue;
      axe_jflip(e->spin, &j, &fl);
      ax = (int)(e->x_q16 >> 16) - (int)s_viewX;
      ay = (int)(e->y_q16 >> 16) - (int)s_viewY;
      (void)axe_emit_frame(ax, ay, (int)j, (int)fl, (uint8_t)RICH_AXEC_PAL_HEAD);
    }
  }

  /* 2. Ghosts, same axis order, youngest (age ascending) first. */
  for (si = 0; si < nseq; si++) {
    for (p = 0; p < (int)RICH_AXEC_AXES_PER_CAST; p++) {
      int ai = axe_find_axis(seqs[si], p);
      RichAxeCEnt *e;
      int ageT, ti;
      if (ai < 0) continue;
      e = &s_ent[ai];
      for (ageT = 0; ageT < 10; ageT++) {
        for (ti = 0; ti < RICH_AXEC_TRAIL_SLOTS; ti++) {
          RichAxeCTrail *t = &e->trail[ti];
          int ax, ay;
          uint8_t pal;
          if (!t->active || !t->show || (int)t->age != ageT) continue;
          ax = (int)(t->fx_q16 >> 16) - (int)s_viewX;
          ay = (int)(t->fy_q16 >> 16) - (int)s_viewY;
          pal = (uint8_t)(t->age < 5u ? RICH_AXEC_PAL_GHOST_YOUNG
                                      : RICH_AXEC_PAL_GHOST_OLD);
          (void)axe_emit_frame(ax, ay, (int)t->j, (int)t->flip, pal);
        }
      }
    }
  }

  s_streamValid = (s_mapN > 0);
}

void RichAxeC_Upload(void)
{
  static const uint16_t kOff[4] = { 0u, 1u, 16u, 17u }; /* TL,TR,BL,BR */
  int i, k;

  if (!s_streamValid) return; /* gated frame: never write a stale map */
  /* Re-check the arbitration at upload time (same frame's Agunea
   * count): if Agunea drew entries, its homes are not ours.  The
   * integrator must additionally gate the Agunea upload off on
   * zero-entry frames so it cannot clobber this stream (header
   * contract item 4). */
  if (RichAgDraw_LastEntries() > 0) {
    s_streamValid = 0;
    return;
  }
  for (i = 0; i < s_mapN; i++) {
    const RichSubFrame *fr = &axe_frames[s_map[i].j & 31u];
    const RichSubGroup *grp;
    if (!fr->groups || (int)s_map[i].grp >= (int)fr->groupCount) continue;
    grp = &fr->groups[s_map[i].grp];
    for (k = 0; k < 4; k++) {
      uint16_t ti = grp->tile[k];
      uint16_t slot = (uint16_t)(s_map[i].home + kOff[k]);
      const uint8_t *src = RICH_SUB_ZERO_TILE;
      if (slot < (uint16_t)AXEC_SLOT_LO || slot > (uint16_t)AXEC_SLOT_HI)
        continue; /* defensive: pool construction already guarantees */
      if (ti != RICH_SUB_BLANK_TILE && ti < 326u) src = axe_tiles[ti];
      SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(slot << 4)), src, 32);
    }
  }
  s_streamValid = 0;
}

#endif /* RICHTER_PORT */
