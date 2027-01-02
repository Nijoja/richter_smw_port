/* rich_cross_normal.c - normal Cross (PL_W 4) game + render, self-contained.
 *
 * Session19 updateCross/crossStep/crossStep5 + factory chain BP2/BP3/BP4/
 * BP5 transcribed into Q16 (research_w6_cross_gc.md SS2, as corrected by
 * verify_w6_cross_gc.md).  See rich_cross_normal.h for the full spec,
 * integration contract, VRAM/palette/OAM ledgers and correction list.
 * Whole file guarded by RICHTER_PORT like the other family modules.
 *
 * Tick order inside RichCrossN_Tick (verify correction #2):
 *   1. snapshot (camera, hurt centre+halves), per-tick block dedup reset
 *   2. update pass over ALL live cross entities in reverse birth order
 *      (session19 reverse-array loop): roots (invuln--, step machine,
 *      cadence factory queueing, ring write, containers-then-sprites hit
 *      test), trails (ring replay before their parent root), sparks,
 *      embers.  Deaths balance the FSM chain count immediately.
 *   3. spawn acceptance: one grunt RNG draw (success only), enqueue BP2.
 *   4. factory pass, reverse creation order: origin-3 follow / stun
 *      cancel for BP2, delay decrement (player factories incl. creation
 *      tick, entity factories skip it), spawn one child per due factory.
 *      Newborns never update on their spawn tick (pass 2 already ran).
 */
#ifdef RICHTER_PORT
#include "rich_cross_normal.h"

#include <string.h>

#include "rich_subweapon_art.h"
#include "rich_oam_alloc.h"
#include "rich_palette.h"
#include "rich_subweapon.h"     /* RICH_SUB_HOME_*, RichSub_DamageRect/HitBlock */
#include "rich_vram_pager.h"
#include "rich_bible_normal.h"
#include "rich_agunea_math_tables.h" /* RICH_AG_RCOS/RSIN (rotation bakes) */
#include "rich_agunea_draw.h"   /* RichAgDraw_LastEntries (arbitration) */
#include "richter_sfx.h"

/* Defined in richter_step.c / common_rtl.c; local declarations keep this
 * TU free of the SMW mirror headers (rich_axe_normal.c pattern). */
void rich_step_camera(int32_t *x, int32_t *y);
void SmwCopyToVram(uint16_t vram_addr, const uint8_t *src, int n);

/* ---- render constants --------------------------------------------------- */

#define CX_PAL_BRIGHT  4u    /* cross_pal[0] (0x1B0), prio 10 */
#define CX_PAL_DIM     5u    /* cross_pal[1] (0x1B1), prio 11 */
#define CX_PAL_PRIO_B  10u
#define CX_PAL_PRIO_D  11u
#define CX_OBJ_PRIO    3u
#define CX_MAX_DRAW    64    /* low OAM pool 0..63 */
#define CX_POOL_CELLS  101   /* Agunea 100 window cells + line cell 0xE0 */

/* Stream entry kinds. */
#define CX_ST_ROOT_ROT  0u   /* key0 = orientation 0..15, key1 = quadrant */
#define CX_ST_TRAIL_ROT 1u   /* key0 = orientation 0..7,  key1 = quadrant */
#define CX_ST_SPARK_Q   2u   /* key0 = frame 13..15 */
#define CX_ST_SPARK_S   3u   /* key0 = frame 16..18 */

/* Factory kinds. */
#define CX_FACT_ROOT    0u   /* BP2 */
#define CX_FACT_TRAIL   1u   /* BP5 */
#define CX_FACT_SPARK   2u   /* BP3 */
#define CX_FACT_EMBER   3u   /* BP4 */

/* Update-list entity kinds. */
#define CX_UP_ROOT      0u
#define CX_UP_TRAIL     1u
#define CX_UP_SPARK     2u
#define CX_UP_EMBER     3u

/* ---- state --------------------------------------------------------------- */

typedef struct RichCrossNRoot {
  uint8_t  active, dead, step, hitboxState;
  uint8_t  invuln, hitFlags, histIdx;
  int8_t   dir;              /* captured throw facing (-1/+1) */
  int16_t  halfW, halfH;     /* 8, 8 */
  int16_t  crossTimer;       /* step-7 countdown */
  uint16_t angle;            /* & 0xFFF */
  uint32_t crossCount;       /* cadence counter */
  uint32_t serial;           /* birth sequence (trail parent identity) */
  uint32_t factoryTick;      /* spawn tick (no update that tick) */
  int32_t  x_q16, y_q16, vx_q16;
  int32_t  boxCx_q16, boxCy_q16;
  int32_t  histX[64];        /* zero-initialised ring, never seeded */
  int32_t  histY[64];
} RichCrossNRoot;

typedef struct RichCrossNTrail {
  uint8_t  active, step;
  uint8_t  param;            /* BP5 spawnIndex 0..3 */
  uint8_t  ownIdx;           /* own ring index, starts 0 */
  uint16_t angle;            /* starts 0xC00, -= 0x80 per update */
  int16_t  timer;            /* step-2 expiry (params+1)*4 */
  uint32_t parentSerial;
  uint32_t factoryTick;
  uint32_t seq;
  int32_t  x_q16, y_q16;
} RichCrossNTrail;

typedef struct RichCrossNDecor {   /* spark (E04) or ember (E05) */
  uint8_t  active;
  int16_t  timer;            /* spark 12, ember 31 */
  uint32_t factoryTick;      /* spawn tick (spark age anchor) */
  uint32_t seq;
  int32_t  x_q16, y_q16, vy_q16;
} RichCrossNDecor;

typedef struct RichCrossNFact {
  uint8_t  active, kind, entityCreated;
  uint8_t  delay, cycle, remaining, spawnIndex;
  uint32_t createdTick, seq, parentSerial;
  int8_t   facing;           /* frozen at factory creation */
  int32_t  x_q16, y_q16;     /* root: follow snapshot; others: frozen */
} RichCrossNFact;

typedef struct RichCrossNUpd {
  uint8_t  kind, idx;
  uint32_t seq;
} RichCrossNUpd;

static RichCrossNRoot  s_root[RICH_CROSS_N_MAX_ROOTS];
static RichCrossNTrail s_trail[RICH_CROSS_N_MAX_TRAILS];
static RichCrossNDecor s_spark[RICH_CROSS_N_MAX_SPARKS];
static RichCrossNDecor s_ember[RICH_CROSS_N_MAX_EMBERS];
static RichCrossNFact  s_fact[RICH_CROSS_N_MAX_FACT];
static uint32_t s_lastTick;
static int32_t  s_viewX, s_viewY;
static int32_t  s_hurtCx_q16, s_hurtCy_q16;
static int32_t  s_hurtHalfW, s_hurtHalfH;   /* px, live snapshot per tick */
static uint32_t s_rng;
static uint32_t s_entSeq, s_factSeq;
static uint8_t  s_ready;

/* Container-pass tile dedup for this tick (RichSub_HitBlock sampled grid).
 * Keys are tile-aligned world coords (wx&~15, wy&~15) packed lo|hi<<16. */
static uint32_t s_blkKey[64];
static int      s_blkN;

/* Per-frame stream map: (kind, key0, key1) -> borrowed home cell. */
static uint8_t  s_streamKind[RICH_CROSS_N_STREAM_CELLS];
static uint8_t  s_streamKey0[RICH_CROSS_N_STREAM_CELLS];
static uint8_t  s_streamKey1[RICH_CROSS_N_STREAM_CELLS];
static uint16_t s_streamHome[RICH_CROSS_N_STREAM_CELLS];
static int      s_streamCount;
static uint8_t  s_streamValid;

static int      s_entries, s_dropped;
static uint8_t  s_palBrightDone, s_palDimDone;

/* Decoded 24x24 sources (palette indices) + rotated-quadrant blank maps. */
static uint8_t  s_rootSrc[24][24];
static uint8_t  s_trailSrc[24][24];
static uint8_t  s_blankRoot[16][4];
static uint8_t  s_blankTrail[8][4];
static uint8_t  s_rotReady;

/* ---- small helpers ------------------------------------------------------- */

static void cx_ensure_init(void)
{
  if (!s_ready) {
    s_ready = 1u;
    s_rng = 1u;
  }
}

/* BIOS LCG copy (engine.js:1305-1308 formula); cross-local stream, see the
 * RNG note in rich_cross_normal.h.  Draw order: grunt at accepted throw,
 * spark jitter x-then-y, ember vy - all at factory materialisation. */
static uint16_t cx_rng_next(void)
{
  s_rng = (uint32_t)(s_rng * 0x41C64E6Du + 0x3039u);
  return (uint16_t)((s_rng >> 16) & 0x7FFFu);
}

static void cx_grunt(void)
{
  uint16_t b = (uint16_t)(cx_rng_next() % 6u);   /* one draw, success only */
  if (b == 0u) RichSfxPlay((uint16_t)RICH_CROSS_N_SFX_VO_A);
  else if (b == 1u) RichSfxPlay((uint16_t)RICH_CROSS_N_SFX_VO_B);
  else if (b == 2u) RichSfxPlay((uint16_t)RICH_CROSS_N_SFX_VO_C);
  /* buckets 3..5 silent (session19 SGrunt) */
}

static int32_t cx_abs32(int32_t v)
{
  return (v < 0) ? -v : v;
}

/* Live hurtbox snapshot: centre via the FSM helper, halves from the same
 * rich_hurt[] row that helper uses (no halves accessor exists yet). */
static void cx_snapshot_hurt(RichFsm *fsm)
{
  uint8_t row;
  const RichHurtRow *r;
  rich_fsm_hurt_center_q16(fsm, &s_hurtCx_q16, &s_hurtCy_q16);
  row = rich_anim_hurt(&fsm->anim);
  if (row >= RICH_ANIM_HURT_COUNT) row = 0u;
  r = &rich_hurt[row];
  s_hurtHalfW = (int32_t)r->w;
  s_hurtHalfH = (int32_t)r->h;
}

/* Root orientation quantisation (verify #8): root 16 steps of 0x100
 * (22.5 deg spacing, nearest-step error <= 11.25 deg), trail 8 steps of
 * 0x200 (error <= 22.5 deg).  Physical bake angle = index * step. */
static int cx_root_orient(uint16_t angle)
{
  return (int)(((uint32_t)angle + 0x80u) >> 8) & 15;
}

static int cx_trail_orient(uint16_t angle)
{
  return (int)(((uint32_t)angle + 0x100u) >> 9) & 7;
}

/* ---- factories ------------------------------------------------------------- */

static int cx_fact_alloc(void)
{
  int i;
  for (i = 0; i < RICH_CROSS_N_MAX_FACT; i++)
    if (!s_fact[i].active) return i;
  return -1;
}

static int cx_queue_factory(uint8_t kind, uint8_t entityCreated, uint32_t tick,
                            uint8_t delay, uint8_t cycle, uint8_t amount,
                            uint32_t parentSerial, int32_t facing,
                            int32_t x_q16, int32_t y_q16)
{
  int i = cx_fact_alloc();
  RichCrossNFact *f;
  if (i < 0) return -1;
  f = &s_fact[i];
  memset(f, 0, sizeof(*f));
  f->active = 1u;
  f->kind = kind;
  f->entityCreated = entityCreated;
  f->delay = delay;
  f->cycle = cycle;
  f->remaining = amount;
  f->createdTick = tick;
  f->seq = ++s_factSeq;
  f->parentSerial = parentSerial;
  f->facing = (int8_t)((facing < 0) ? -1 : 1);
  f->x_q16 = x_q16;
  f->y_q16 = y_q16;
  return i;
}

static RichCrossNRoot *cx_find_root(uint32_t serial)
{
  int i;
  for (i = 0; i < RICH_CROSS_N_MAX_ROOTS; i++)
    if (s_root[i].active && s_root[i].serial == serial) return &s_root[i];
  return 0;
}

/* ---- container pass --------------------------------------------------------- */

/* Sampled RichSub_HitBlock over the root's 16x16 box (3x3 grid, tile-
 * deduped this tick).  Runs BEFORE the invuln gate, exactly like the
 * oracle containers-first pass; integration may replace this with the
 * proposed RichSub_BreakBlocksInRect helper (verify #16). */
static void cx_hit_containers(int32_t bx, int32_t by)
{
  int ix, iy;
  for (iy = -8; iy <= 8; iy += 8) {
    for (ix = -8; ix <= 8; ix += 8) {
      int32_t wx = bx + ix;
      int32_t wy = by + iy;
      uint32_t key = (uint32_t)(uint16_t)(wx & ~15) |
                     ((uint32_t)(uint16_t)(wy & ~15) << 16);
      int i, dup = 0;
      for (i = 0; i < s_blkN; i++)
        if (s_blkKey[i] == key) { dup = 1; break; }
      if (dup) continue;
      if (s_blkN < 64) s_blkKey[s_blkN++] = key;
      (void)RichSub_HitBlock((int16_t)wx, (int16_t)wy);
    }
  }
}

/* ---- root hit test ------------------------------------------------------------ */

/* Order mirrors engine projectileHit: containers first (unconditional on
 * invuln), then invuln gate, then the persistent dummy (FSM fields),
 * then live SMW sprites via the shared corrected AABB bridge.  Reflect
 * is permanently 0 live (RichFsm exposes no hitEffect/flags; the cross
 * attacker hitEffect 0x81 never reflects natively either). */
static void cx_hit_test(RichCrossNRoot *e, RichFsm *fsm)
{
  int32_t bx, by, x0, y0, x1, y1;
  bx = e->boxCx_q16 >> 16;
  by = e->boxCy_q16 >> 16;
  x0 = bx - (int32_t)e->halfW;
  y0 = by - (int32_t)e->halfH;
  x1 = bx + (int32_t)e->halfW;
  y1 = by + (int32_t)e->halfH;

  cx_hit_containers(bx, by);
  if (e->invuln > 0u) return;

  if (fsm && fsm->enemy_enabled && !fsm->enemy_dead &&
      fsm->enemy_hitbox_state) {
    int32_t e_cx = fsm->enemy_cx >> 16;
    int32_t e_bottom = fsm->enemy_bottom >> 16;
    int32_t ex0 = e_cx - (int32_t)fsm->enemy_half_w;
    int32_t ey0 = e_bottom - 2 * (int32_t)fsm->enemy_half_h;
    int32_t ex1 = e_cx + (int32_t)fsm->enemy_half_w;
    int32_t ey1 = e_bottom;
    if (x0 < ex1 && x1 > ex0 && y0 < ey1 && y1 > ey0) {
      e->invuln = (uint8_t)RICH_CROSS_N_NFI;
      if (fsm->enemy_hp > 0u) fsm->enemy_hp = (uint8_t)(fsm->enemy_hp - 1u);
      fsm->enemy_flash = 12u;
      if (fsm->enemy_hp == 0u) fsm->enemy_dead = 1u;
      e->hitFlags = 1u;
      return;
    }
  }

  if (RichSub_DamageRect((int16_t)bx, (int16_t)by, e->halfW, e->halfH) > 0) {
    e->invuln = (uint8_t)RICH_CROSS_N_NFI;
    e->hitFlags = 1u;
  }
}

/* ---- root step machine ---------------------------------------------------------- */

/* crossStep5: catch/far-edge tests BEFORE moving; on either, step 7 with
 * timer 0x20 and NO move/spin this tick (the ring write in the tail still
 * runs - verify #12 session behaviour). */
static void cx_cross_step5(RichCrossNRoot *e)
{
  int64_t dx = (int64_t)e->x_q16 - (int64_t)s_hurtCx_q16;
  int64_t dy = (int64_t)e->y_q16 - (int64_t)s_hurtCy_q16;
  int64_t limX = (int64_t)(s_hurtHalfW + 8) << 16;
  int64_t limY = (int64_t)(s_hurtHalfH + 8) << 16;
  int64_t screenX = (int64_t)e->x_q16 - ((int64_t)s_viewX << 16);

  if ((dx < 0 ? -dx : dx) < limX && (dy < 0 ? -dy : dy) < limY) {
    e->step = 7u;
    e->crossTimer = (int16_t)RICH_CROSS_N_STEP7_TICKS;
    return;
  }
  if ((e->dir > 0 && screenX < -((int64_t)0x20 << 16)) ||
      (e->dir < 0 && screenX > ((int64_t)0x120 << 16))) {
    e->step = 7u;
    e->crossTimer = (int16_t)RICH_CROSS_N_STEP7_TICKS;
    return;
  }
  e->angle = (uint16_t)(((int32_t)e->angle - (int32_t)RICH_CROSS_N_SPIN1) & 0xFFF);
  e->x_q16 += e->vx_q16;
}

/* crossStep body.  The step-1 anim gate lives in the caller: when it
 * passes, step is already 2 here, so the |vx|<0.75 test below sends it
 * to 3; when it has not passed yet, step is still 1 and the same test
 * parks it at 2 for one more tick (motion identical either way). */
static void cx_cross_step(RichCrossNRoot *e)
{
  int32_t ax = (int32_t)e->dir * RICH_CROSS_N_AX_Q16;
  if (e->step == 1u || e->step == 2u) {
    e->angle = (uint16_t)(((int32_t)e->angle - (int32_t)RICH_CROSS_N_SPIN1) & 0xFFF);
    e->x_q16 += e->vx_q16;
    e->vx_q16 -= ax;
    if (cx_abs32(e->vx_q16) < RICH_CROSS_N_THRESH_LO_Q16)
      e->step = (e->step == 1u) ? 2u : 3u;
  } else if (e->step == 3u) {
    e->angle = (uint16_t)(((int32_t)e->angle - (int32_t)RICH_CROSS_N_SPIN3) & 0xFFF);
    e->x_q16 += e->vx_q16;
    e->vx_q16 -= ax;
    if (cx_abs32(e->vx_q16) > RICH_CROSS_N_THRESH_LO_Q16) e->step = 4u;
  } else if (e->step == 4u) {
    e->vx_q16 -= ax;
    if (cx_abs32(e->vx_q16) > RICH_CROSS_N_THRESH_HI_Q16) e->step = 5u;
    cx_cross_step5(e);   /* fall through same tick, velocity now frozen */
  } else if (e->step == 5u) {
    cx_cross_step5(e);
  } else if (e->step == 7u) {
    e->crossTimer = (int16_t)(e->crossTimer - 1);
    if (e->crossTimer <= 0) {
      e->dead = 1u;
      return;             /* no move; caller skips ring write + hit test */
    }
    e->hitboxState = 0u;
    e->x_q16 += e->vx_q16; /* angle frozen */
  }
}

/* Returns 1 when the root dies this tick (step-7 expiry). */
static int cx_update_root(RichCrossNRoot *e, const RichFsmOut *out, uint32_t tick)
{
  uint32_t c;
  e->crossCount++;
  if (e->step == 1u) {
    if (out && out->anim_step == 1u) e->step = 2u;  /* PLAYER.pose==1 gate */
    cx_cross_step(e);
  } else if (e->step == 2u || e->step == 3u || e->step == 4u ||
             e->step == 5u || e->step == 7u) {
    cx_cross_step(e);
  } else {
    return 1;   /* unreachable in session19 (no step 6); defensive kill */
  }
  if (e->dead) return 1;  /* dead tick: no cadence, no ring write */

  /* Cadence children, steps 2..5 only, after the step body. */
  if (e->step > 1u && e->step < 6u) {
    c = e->crossCount & 0xFu;
    if (c == 1u || c == 6u || c == 11u)
      (void)cx_queue_factory(CX_FACT_SPARK, 1u, tick, 0u, 2u, 3u,
                             e->serial, (int32_t)e->dir, e->x_q16, e->y_q16);
    if (c == 4u || c == 8u || c == 12u)
      (void)cx_queue_factory(CX_FACT_EMBER, 1u, tick, 0u, 0u, 1u,
                             e->serial, (int32_t)e->dir, e->x_q16, e->y_q16);
  }

  e->boxCx_q16 = e->x_q16;
  e->boxCy_q16 = e->y_q16;
  /* Ring write every live frame (incl. catch tick and step-7 drift). */
  e->histX[e->histIdx] = e->x_q16;
  e->histY[e->histIdx] = e->y_q16;
  e->histIdx = (uint8_t)((e->histIdx + 1u) & 0x3Fu);
  return 0;
}

/* ---- trail / spark / ember updates ---------------------------------------------- */

static void cx_update_trail(RichCrossNTrail *t)
{
  RichCrossNRoot *par = cx_find_root(t->parentSerial);
  if (!par) {
    t->active = 0u;   /* defensive: parent gone (valid flow: trails die
                         inside the parent's 32-tick step-7 window) */
    return;
  }
  t->x_q16 = par->histX[t->ownIdx];
  t->y_q16 = par->histY[t->ownIdx];
  t->ownIdx = (uint8_t)((t->ownIdx + 1u) & 0x3Fu);
  t->angle = (uint16_t)(((int32_t)t->angle - (int32_t)RICH_CROSS_N_SPIN1) & 0xFFF);
  if (par->step == 7u && t->step == 1u) {
    t->step = 2u;
    t->timer = (int16_t)(((int32_t)t->param + 1) * 4);
  }
  if (t->step == 2u) {
    t->timer = (int16_t)(t->timer - 1);   /* decrements on transition tick */
    if (t->timer <= 0) t->active = 0u;
  }
}

static void cx_update_decor(RichCrossNDecor *d)
{
  d->y_q16 += d->vy_q16;   /* x frozen (vx = 0 for both kinds) */
  d->timer = (int16_t)(d->timer - 1);
  if (d->timer <= 0) d->active = 0u;
}

/* ---- factory children -------------------------------------------------------------- */

static void cx_spawn_root(RichFsm *fsm, const RichCrossNFact *f, uint32_t tick)
{
  RichCrossNRoot *e = 0;
  int i;
  for (i = 0; i < RICH_CROSS_N_MAX_ROOTS; i++)
    if (!s_root[i].active) { e = &s_root[i]; break; }
  if (!e) {
    /* Defensive pool-full cancel: balance the FSM chain increment. */
    rich_fsm_projectile_end(fsm, (uint8_t)RICH_CROSS_N_PLW);
    return;
  }
  memset(e, 0, sizeof(*e));   /* history ring zeroed here, never seeded */
  e->active = 1u;
  e->step = 1u;
  e->hitboxState = 2u;
  e->halfW = (int16_t)RICH_CROSS_N_HALF;
  e->halfH = (int16_t)RICH_CROSS_N_HALF;
  e->dir = (int8_t)((f->facing < 0) ? -1 : 1);
  e->angle = (uint16_t)RICH_CROSS_N_ANGLE0;
  e->vx_q16 = (int32_t)e->dir * RICH_CROSS_N_VX0_Q16;
  e->x_q16 = f->x_q16;
  e->y_q16 = f->y_q16 - ((int32_t)RICH_CROSS_N_HALF << 16);
  e->boxCx_q16 = e->x_q16;
  e->boxCy_q16 = e->y_q16;
  e->serial = ++s_entSeq;
  e->factoryTick = tick;
  RichSfxPlay((uint16_t)RICH_CROSS_N_SFX_SPAWN);
  /* BP5 trail factory (entity-created: skips this tick's pass). */
  (void)cx_queue_factory(CX_FACT_TRAIL, 1u, tick, 4u, 4u, 4u,
                         e->serial, (int32_t)e->dir, e->x_q16, e->y_q16);
}

static void cx_spawn_trail(const RichCrossNFact *f, uint32_t tick)
{
  RichCrossNTrail *t = 0;
  int i;
  if (!cx_find_root(f->parentSerial)) return;  /* factory counted, no child */
  for (i = 0; i < RICH_CROSS_N_MAX_TRAILS; i++)
    if (!s_trail[i].active) { t = &s_trail[i]; break; }
  if (!t) return;
  memset(t, 0, sizeof(*t));
  t->active = 1u;
  t->step = 1u;
  t->param = f->spawnIndex;      /* 0..3 */
  t->ownIdx = 0u;                /* child index starts 0 - never seeded */
  t->angle = (uint16_t)RICH_CROSS_N_ANGLE0;
  t->timer = 200;                /* lifeByEid[6] placeholder (unused step 1) */
  t->parentSerial = f->parentSerial;
  t->factoryTick = tick;
  t->seq = ++s_entSeq;
  t->x_q16 = f->x_q16;
  t->y_q16 = f->y_q16;
}

static void cx_spawn_spark(const RichCrossNFact *f, uint32_t tick)
{
  RichCrossNDecor *d = 0;
  uint16_t drawX = cx_rng_next();   /* draws consumed even on pool drop */
  uint16_t drawY = cx_rng_next();
  int i;
  for (i = 0; i < RICH_CROSS_N_MAX_SPARKS; i++)
    if (!s_spark[i].active) { d = &s_spark[i]; break; }
  if (!d) return;
  memset(d, 0, sizeof(*d));
  d->active = 1u;
  d->timer = 12;
  d->factoryTick = tick;
  d->seq = ++s_entSeq;
  d->x_q16 = f->x_q16 + (int32_t)(((int32_t)(drawX & 0xFu)) - 8) * 65536;
  d->y_q16 = f->y_q16 + (int32_t)(((int32_t)(drawY & 0xFu)) - 4) * 65536;
  d->vy_q16 = RICH_CROSS_N_SPARK_VY_Q16;
}

static void cx_spawn_ember(const RichCrossNFact *f, uint32_t tick)
{
  RichCrossNDecor *d = 0;
  uint16_t draw = cx_rng_next();    /* the single session19 ember draw */
  int i;
  for (i = 0; i < RICH_CROSS_N_MAX_EMBERS; i++)
    if (!s_ember[i].active) { d = &s_ember[i]; break; }
  if (!d) return;
  memset(d, 0, sizeof(*d));
  d->active = 1u;
  d->timer = 31;
  d->factoryTick = tick;
  d->seq = ++s_entSeq;
  d->x_q16 = f->x_q16;
  d->y_q16 = f->y_q16;
  /* vy = (draw & 0xFFF)/65536 + 0.5 px -> Q16 0x8000 + (draw & 0xFFF). */
  d->vy_q16 = RICH_CROSS_N_SPARK_VY_Q16 + (int32_t)(draw & 0xFFFu);
}

/* ---- public tick --------------------------------------------------------------------- */

void RichCrossN_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick)
{
  RichCrossNUpd upd[RICH_CROSS_N_MAX_ROOTS + RICH_CROSS_N_MAX_TRAILS +
                     RICH_CROSS_N_MAX_SPARKS + RICH_CROSS_N_MAX_EMBERS];
  int nUpd = 0, nFact = 0, i, j;
  int factOrder[RICH_CROSS_N_MAX_FACT];

  if (!fsm || !out) return;
  cx_ensure_init();
  s_lastTick = tick;
  rich_step_camera(&s_viewX, &s_viewY);
  cx_snapshot_hurt(fsm);
  s_blkN = 0;

  /* 1. Update pass, reverse birth order (session19 reverse array). */
  for (i = 0; i < RICH_CROSS_N_MAX_ROOTS; i++)
    if (s_root[i].active && s_root[i].factoryTick != tick) {
      upd[nUpd].kind = CX_UP_ROOT; upd[nUpd].idx = (uint8_t)i;
      upd[nUpd].seq = s_root[i].serial; nUpd++;
    }
  for (i = 0; i < RICH_CROSS_N_MAX_TRAILS; i++)
    if (s_trail[i].active && s_trail[i].factoryTick != tick) {
      upd[nUpd].kind = CX_UP_TRAIL; upd[nUpd].idx = (uint8_t)i;
      upd[nUpd].seq = s_trail[i].seq; nUpd++;
    }
  for (i = 0; i < RICH_CROSS_N_MAX_SPARKS; i++)
    if (s_spark[i].active && s_spark[i].factoryTick != tick) {
      upd[nUpd].kind = CX_UP_SPARK; upd[nUpd].idx = (uint8_t)i;
      upd[nUpd].seq = s_spark[i].seq; nUpd++;
    }
  for (i = 0; i < RICH_CROSS_N_MAX_EMBERS; i++)
    if (s_ember[i].active && s_ember[i].factoryTick != tick) {
      upd[nUpd].kind = CX_UP_EMBER; upd[nUpd].idx = (uint8_t)i;
      upd[nUpd].seq = s_ember[i].seq; nUpd++;
    }
  for (i = 1; i < nUpd; i++) {
    RichCrossNUpd v = upd[i];
    j = i - 1;
    while (j >= 0 && upd[j].seq < v.seq) {
      upd[j + 1] = upd[j];
      j--;
    }
    upd[j + 1] = v;
  }
  for (i = 0; i < nUpd; i++) {
    if (upd[i].kind == CX_UP_ROOT) {
      RichCrossNRoot *e = &s_root[upd[i].idx];
      if (!e->active) continue;
      if (e->invuln > 0u) e->invuln = (uint8_t)(e->invuln - 1u);
      if (cx_update_root(e, out, tick)) {
        e->active = 0u;
        rich_fsm_projectile_end(fsm, (uint8_t)RICH_CROSS_N_PLW);
        continue;
      }
      if (e->hitboxState != 0u && e->halfW > 0 && e->halfH > 0)
        cx_hit_test(e, fsm);
    } else if (upd[i].kind == CX_UP_TRAIL) {
      RichCrossNTrail *t = &s_trail[upd[i].idx];
      if (t->active) cx_update_trail(t);
    } else if (upd[i].kind == CX_UP_SPARK) {
      RichCrossNDecor *d = &s_spark[upd[i].idx];
      if (d->active) cx_update_decor(d);
    } else {
      RichCrossNDecor *d = &s_ember[upd[i].idx];
      if (d->active) cx_update_decor(d);
    }
  }

  /* 2. Spawn acceptance (successful throw only): grunt draw, enqueue BP2. */
  if (out->spawn_subweapon == (uint8_t)RICH_CROSS_N_PLW) {
    int nLivePend = 0, placed;
    for (i = 0; i < RICH_CROSS_N_MAX_ROOTS; i++)
      if (s_root[i].active) nLivePend++;
    for (i = 0; i < RICH_CROSS_N_MAX_FACT; i++)
      if (s_fact[i].active && s_fact[i].kind == CX_FACT_ROOT) nLivePend++;
    if (nLivePend >= (int)RICH_CROSS_N_CHAIN) {
      /* Defensive only (FSM chain gate fires first): balance the count
       * the FSM already charged, consume no RNG, enqueue nothing. */
      rich_fsm_projectile_end(fsm, (uint8_t)RICH_CROSS_N_PLW);
    } else {
      cx_grunt();
      placed = cx_queue_factory(CX_FACT_ROOT, 0u, tick,
                                (uint8_t)RICH_CROSS_N_DELAY, 0u, 1u, 0u,
                                (int32_t)out->facing,
                                out->x_q16, out->y_q16);
      if (placed < 0)
        rich_fsm_projectile_end(fsm, (uint8_t)RICH_CROSS_N_PLW);
    }
  }

  /* 3. Factory pass (reverse creation order, snapshot at pass start so
   * factories created by spawns in this pass wait until next tick). */
  for (i = 0; i < RICH_CROSS_N_MAX_FACT; i++)
    if (s_fact[i].active) factOrder[nFact++] = i;
  for (i = 1; i < nFact; i++) {
    int v = factOrder[i];
    j = i - 1;
    while (j >= 0 && s_fact[factOrder[j]].seq < s_fact[v].seq) {
      factOrder[j + 1] = factOrder[j];
      j--;
    }
    factOrder[j + 1] = v;
  }
  for (i = 0; i < nFact; i++) {
    RichCrossNFact *f = &s_fact[factOrder[i]];
    if (!f->active) continue;
    if (f->entityCreated && f->createdTick == tick) continue; /* skip tick */
    if (f->kind == CX_FACT_ROOT) {
      if (out->state == (uint8_t)RICH_FSM_STUN) {
        f->active = 0u;   /* BP2 origin-3 cancel: balance the chain slot */
        rich_fsm_projectile_end(fsm, (uint8_t)RICH_CROSS_N_PLW);
        continue;
      }
      f->x_q16 = out->x_q16;   /* origin-3 follow, this tick's position */
      f->y_q16 = out->y_q16;
    }
    if (f->delay > 0u) {
      f->delay = (uint8_t)(f->delay - 1u);
      if (f->delay > 0u) continue;
    }
    if (f->kind == CX_FACT_ROOT) cx_spawn_root(fsm, f, tick);
    else if (f->kind == CX_FACT_TRAIL) cx_spawn_trail(f, tick);
    else if (f->kind == CX_FACT_SPARK) cx_spawn_spark(f, tick);
    else cx_spawn_ember(f, tick);
    f->spawnIndex = (uint8_t)(f->spawnIndex + 1u);
    f->remaining = (uint8_t)(f->remaining - 1u);
    if (f->remaining == 0u) f->active = 0u;
    else f->delay = f->cycle;
  }
}

/* ---- rotation bakes --------------------------------------------------------------------- */

static int cx_floor_div8192(int32_t n)
{
  if (n >= 0) return (int)(n / 8192);
  return (int)(-(((-n) + 8191) / 8192));
}

/* Decode a 24x24 cross frame's groups into palette indices [0..23]x[0..23]
 * with the pivot at (12,12): group offsets are pivot-relative px. */
static void cx_decode_frame(int frameIdx, uint8_t dst[24][24])
{
  const RichSubFrame *fr;
  int g, q;
  memset(dst, 0, 24 * 24);
  if (frameIdx < 0 || frameIdx >= 25) return;
  fr = &cross_frames[frameIdx];
  if (!fr->groups) return;
  for (g = 0; g < (int)fr->groupCount; g++) {
    const RichSubGroup *grp = &fr->groups[g];
    int nq, ox0, oy0;
    if (grp->flags & RICH_SUB_F_BLANK) continue;
    if (grp->w == 16u && grp->h == 16u) { nq = 4; }
    else if (grp->w == 8u && grp->h == 8u) { nq = 1; }
    else continue;
    for (q = 0; q < nq; q++) {
      uint16_t ti = grp->tile[q];
      const uint8_t *tile;
      int ox, oy, r, c, plane;
      if (ti == RICH_SUB_BLANK_TILE || ti >= 44u) continue;
      tile = cross_tiles[ti];
      ox = (int)grp->x + ((nq == 4) ? ((q & 1) * 8) : 0);
      oy = (int)grp->y + ((nq == 4) ? ((q >> 1) * 8) : 0);
      ox0 = ox + 12;
      oy0 = oy + 12;
      for (r = 0; r < 8; r++) {
        for (c = 0; c < 8; c++) {
          int gx = ox0 + c;
          int gy = oy0 + r;
          int idx = 0;
          if (gx < 0 || gx > 23 || gy < 0 || gy > 23) continue;
          for (plane = 0; plane < 4; plane++)
            idx |= (int)(((tile[(plane >> 1) * 16 + r * 2 + (plane & 1)] >>
                           (7 - c)) & 1u) << plane);
          dst[gy][gx] = (uint8_t)idx;
        }
      }
    }
  }
}

/* One 8x8 tile of the angle-rotated copy of a 24x24 source, rendered
 * into a 32x32 frame about its centre (the oracle canvas rotation,
 * quantised), tile origin (pixX,pixY) in that frame.  Inverse mapping
 * with doubled pixel-centre coordinates: dest offset Dx,Dy (px, y-down)
 * -> source offset (Dx*cos + Dy*sin, -Dx*sin + Dy*cos)/4096; source
 * pixel s covers offsets [-12+s, -11+s).  Positive angle rotates
 * visually clockwise (canvas rotate semantics), so the session19
 * decrements spin counter-clockwise. */
static void cx_rot_tile_at(const uint8_t src[24][24], int angle,
                           int pixX, int pixY, uint8_t out[32])
{
  int32_t cosA = (int32_t)RICH_AG_RCOS[angle & 0xFFF];
  int32_t sinA = (int32_t)RICH_AG_RSIN[angle & 0xFFF];
  int r, c, plane;
  memset(out, 0, 32);
  for (r = 0; r < 8; r++) {
    for (c = 0; c < 8; c++) {
      int32_t x2 = 2 * (pixX + c) - 31;
      int32_t y2 = 2 * (pixY + r) - 31;
      int sx = cx_floor_div8192(cosA * x2 + sinA * y2 + 12 * 8192);
      int sy = cx_floor_div8192(-sinA * x2 + cosA * y2 + 12 * 8192);
      int idx;
      if (sx < 0 || sx > 23 || sy < 0 || sy > 23) continue;
      idx = (int)src[sy][sx];
      if (!idx) continue;
      for (plane = 0; plane < 4; plane++)
        out[(plane >> 1) * 16 + r * 2 + (plane & 1)] |=
          (uint8_t)(((idx >> plane) & 1) << (7 - c));
    }
  }
}

/* Whole 16x16 quadrant as 4 concatenated 8x8 tiles (128 bytes); used
 * only for blank detection, per-tile upload uses cx_rot_tile_at. */
static void cx_rot_quadrant(const uint8_t src[24][24], int angle, int quad,
                            uint8_t out[128])
{
  /* quad is a 16x16 entry of the 32x32 frame: its origin is *16, matching
   * the draw offsets in cx_draw_root/cx_draw_trail. (Agunea's *8 is an
   * 8x8 tile inside one 16x16 sprite — not this.) */
  int ox = (quad & 1) * 16;
  int oy = (quad >> 1) * 16;
  int k;
  for (k = 0; k < 4; k++)
    cx_rot_tile_at(src, angle, ox + (k & 1) * 8, oy + (k >> 1) * 8,
                   out + k * 32);
}

static void cx_ensure_rot_tables(void)
{
  int o, q, k, any;
  uint8_t tmp[128];
  if (s_rotReady) return;
  cx_decode_frame(0, s_rootSrc);    /* cross_root_bright (dim shares tiles) */
  cx_decode_frame(9, s_trailSrc);   /* cross_trail_trail */
  for (o = 0; o < 16; o++) {
    for (q = 0; q < 4; q++) {
      any = 0;
      cx_rot_quadrant(s_rootSrc, o << 8, q, tmp);
      for (k = 0; k < 128; k++) if (tmp[k]) { any = 1; break; }
      s_blankRoot[o][q] = (uint8_t)(any ? 0 : 1);
    }
  }
  for (o = 0; o < 8; o++) {
    for (q = 0; q < 4; q++) {
      any = 0;
      cx_rot_quadrant(s_trailSrc, o << 9, q, tmp);
      for (k = 0; k < 128; k++) if (tmp[k]) { any = 1; break; }
      s_blankTrail[o][q] = (uint8_t)(any ? 0 : 1);
    }
  }
  s_rotReady = 1u;
}

/* ---- VRAM streaming pool -----------------------------------------------------
 * Borrowed homes, reconstructed set-identical to Agunea's layout universe
 * minus the HUD span (rich_agunea_draw.c ag_next_home enumeration, same
 * reconstruction as rich_axe_normal.c): bank-0 cells (rows 6..14 even
 * cols, skipping the row14/col0 line cell 0xE0) = indices 0..38, bank-1
 * cells (rows 0..14 even cols) 0..60 = indices 39..99 (HUD cells 61..63
 * at homes 0x1EA/0x1EC/0x1EE are never issued), index 100 = line cell
 * 0xE0.  The stream cap (40) binds long before the line cell.  Every
 * home is >= RICH_SUB_HOME_FIRST slot (0x52) with +17 members in-page.
 * Usable ONLY on frames where RichAgDraw_LastEntries()==0 (see header). */
static uint16_t cx_pool_home(int idx)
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

static int cx_stream_find(uint8_t kind, int key0, int key1)
{
  int i;
  for (i = 0; i < s_streamCount; i++)
    if (s_streamKind[i] == kind && s_streamKey0[i] == (uint8_t)key0 &&
        s_streamKey1[i] == (uint8_t)key1)
      return i;
  return -1;
}

static int cx_stream_alloc(uint8_t kind, int key0, int key1)
{
  int i = cx_stream_find(kind, key0, key1);
  uint16_t home;
  if (i >= 0) return i;
  if (s_streamCount >= RICH_CROSS_N_STREAM_CELLS) return -1;
  home = cx_pool_home(s_streamCount);
  if (home == 0xFFFFu) return -1;
  if (home < (uint16_t)((RICH_SUB_HOME_FIRST - 0x6000u) / 0x10u) ||
      home > (uint16_t)((RICH_SUB_HOME_LIMIT - 0x6000u) / 0x10u) - 17u)
    return -1;
  i = s_streamCount++;
  s_streamKind[i] = kind;
  s_streamKey0[i] = (uint8_t)key0;
  s_streamKey1[i] = (uint8_t)key1;
  s_streamHome[i] = home;
  return i;
}

/* ---- draw helpers ------------------------------------------------------------ */

static int cx_culled16(int sx, int sy)
{
  return sx < -16 || sx > 255 || sy < 0 || sy >= 224;   /* Ag emitu16 rule */
}

static int cx_culled8(int sx, int sy)
{
  return sx < -8 || sx > 255 || sy < 0 || sy > 0xEF;    /* Ag emit8 rule */
}

/* Register-on-first-successful-emit palette claim (logical 4 bright /
 * 5 dim).  Called only after an OAM slot was won, only while live. */
static void cx_register_pal(uint8_t pal)
{
  if (pal == CX_PAL_DIM) {
    if (!s_palDimDone) {
      RichPal_Register((uint8_t)CX_PAL_DIM, cross_pal[1], (uint8_t)CX_PAL_PRIO_D);
      s_palDimDone = 1u;
    }
  } else {
    if (!s_palBrightDone) {
      RichPal_Register((uint8_t)CX_PAL_BRIGHT, cross_pal[0], (uint8_t)CX_PAL_PRIO_B);
      s_palBrightDone = 1u;
    }
  }
}

static int cx_emit(int sx, int sy, uint16_t home, uint8_t pal, uint8_t is16)
{
  uint8_t slot;
  if (is16 ? cx_culled16(sx, sy) : cx_culled8(sx, sy)) return 0; /* silent */
  if (s_entries >= CX_MAX_DRAW) {
    s_dropped++;
    return 0;
  }
  if (RichOam_AllocLow(&slot, 1) < 1) {
    /* 0xC0 rooms: low pool is 7 entries shared with bg/HUD (see
     * GameMode14_InLevel_0086C7); spill to highs ascending (Grand-Cross
     * pattern) instead of dropping the quadrant.  No-op elsewhere. */
    if (!RichSub_BossC0Active() || RichOam_AllocHighAsc(&slot, 1) < 1) {
      s_dropped++;
      return 0;
    }
  }
  cx_register_pal(pal);
  RichOam_WriteEx(slot, sx, sy, home, pal, (uint8_t)CX_OBJ_PRIO, 0u, is16);
  s_entries++;
  return 1;
}

/* Roots first, atomic over stream cells: if the cap cannot cover a full
 * visible root, drop that whole root (counted), never a partial one. */
static void cx_draw_root(RichCrossNRoot *e)
{
  int orient = cx_root_orient(e->angle);
  int csx = (int)(e->x_q16 >> 16) - (int)s_viewX;
  int csy = (int)(e->y_q16 >> 16) - (int)s_viewY;
  int gx[4], gy[4], gq[4];
  int nvis = 0, needed = 0, k, q;
  uint8_t pal = ((s_lastTick >> 1) & 1u) ? (uint8_t)CX_PAL_BRIGHT
                                         : (uint8_t)CX_PAL_DIM;
  for (q = 0; q < 4; q++) {
    int sx, sy;
    if (s_blankRoot[orient][q]) continue;
    sx = csx - 16 + (q & 1) * 16;
    sy = csy - 16 + (q >> 1) * 16;
    if (cx_culled16(sx, sy)) continue;
    gx[nvis] = sx; gy[nvis] = sy; gq[nvis] = q;
    nvis++;
  }
  if (nvis == 0) return;
  for (k = 0; k < nvis; k++)
    if (cx_stream_find(CX_ST_ROOT_ROT, orient, gq[k]) < 0) needed++;
  if (s_streamCount + needed > RICH_CROSS_N_STREAM_CELLS ||
      s_entries + nvis > CX_MAX_DRAW) {
    s_dropped += nvis;
    return;
  }
  for (k = 0; k < nvis; k++) {
    int idx = cx_stream_alloc(CX_ST_ROOT_ROT, orient, gq[k]);
    if (idx < 0) {   /* unreachable after the atomic check */
      s_dropped++;
      continue;
    }
    cx_emit(gx[k], gy[k], s_streamHome[idx], pal, 1u);
  }
}

/* One trail: budget-fill per quadrant (partial trails allowed).
 * Trails emit on the DIM row (logical 5, cross_pal[1]): native/session
 * trails are 50%-alpha silhouettes (NAT BLEND_TRANSP; proj_cross_trail
 * alpha 127); SNES tiles have no alpha, so the dim row approximates the
 * blend (idx13 lum ≈50% of pal0) and keeps trails ghost-dim behind the
 * head on both root flicker phases. Root bright (pal 4), sparks unchanged. */
static void cx_draw_trail(const RichCrossNTrail *t)
{
  int orient = cx_trail_orient(t->angle);
  int csx = (int)(t->x_q16 >> 16) - (int)s_viewX;
  int csy = (int)(t->y_q16 >> 16) - (int)s_viewY;
  int q;
  for (q = 0; q < 4; q++) {
    int sx, sy, idx;
    if (s_blankTrail[orient][q]) continue;
    sx = csx - 16 + (q & 1) * 16;
    sy = csy - 16 + (q >> 1) * 16;
    if (cx_culled16(sx, sy)) continue;
    idx = cx_stream_find(CX_ST_TRAIL_ROT, orient, q);
    if (idx < 0) idx = cx_stream_alloc(CX_ST_TRAIL_ROT, orient, q);
    if (idx < 0) {
      s_dropped++;   /* stream cap: trail budget-fill ends here */
      continue;
    }
    cx_emit(sx, sy, s_streamHome[idx], (uint8_t)CX_PAL_DIM, 1u);
  }
}

/* One spark by factory age: b0=(age/2)%6, quad frames 13-15 (b0<3) or
 * single frames 16-18 (b0>=3), bright row.  The oracle's 12px draw is
 * rendered as the full 16-group / 8-single (documented approximation);
 * the shared stream cell's TL slot is the 8x8 home for singles. */
static void cx_draw_spark(const RichCrossNDecor *d)
{
  uint32_t age = s_lastTick - d->factoryTick;
  int b0 = (int)((age >> 1) % 6u);
  int csx = (int)(d->x_q16 >> 16) - (int)s_viewX;
  int csy = (int)(d->y_q16 >> 16) - (int)s_viewY;
  int idx;
  if (b0 < 3) {
    int sx = csx - 8, sy = csy - 8;
    if (cx_culled16(sx, sy)) return;
    idx = cx_stream_find(CX_ST_SPARK_Q, 13 + b0, 0);
    if (idx < 0) idx = cx_stream_alloc(CX_ST_SPARK_Q, 13 + b0, 0);
    if (idx < 0) { s_dropped++; return; }
    cx_emit(sx, sy, s_streamHome[idx], (uint8_t)CX_PAL_BRIGHT, 1u);
  } else {
    int sx = csx - 4, sy = csy - 4;
    if (cx_culled8(sx, sy)) return;
    idx = cx_stream_find(CX_ST_SPARK_S, 16 + (b0 - 3), 0);
    if (idx < 0) idx = cx_stream_alloc(CX_ST_SPARK_S, 16 + (b0 - 3), 0);
    if (idx < 0) { s_dropped++; return; }
    cx_emit(sx, sy, s_streamHome[idx], (uint8_t)CX_PAL_BRIGHT, 0u);
  }
}

/* Count would-be visible entries on an Agunea-blocked frame so the drop
 * is visible in diagnostics; emits nothing, registers nothing. */
static void cx_count_blocked(void)
{
  int i, q;
  for (i = 0; i < RICH_CROSS_N_MAX_ROOTS; i++) {
    RichCrossNRoot *e = &s_root[i];
    int orient = 0, csx, csy;
    if (!e->active) continue;
    orient = cx_root_orient(e->angle);
    csx = (int)(e->x_q16 >> 16) - (int)s_viewX;
    csy = (int)(e->y_q16 >> 16) - (int)s_viewY;
    for (q = 0; q < 4; q++) {
      if (s_blankRoot[orient][q]) continue;
      if (!cx_culled16(csx - 16 + (q & 1) * 16, csy - 16 + (q >> 1) * 16))
        s_dropped++;
    }
  }
  for (i = 0; i < RICH_CROSS_N_MAX_TRAILS; i++) {
    RichCrossNTrail *t = &s_trail[i];
    int orient = 0, csx, csy;
    if (!t->active) continue;
    orient = cx_trail_orient(t->angle);
    csx = (int)(t->x_q16 >> 16) - (int)s_viewX;
    csy = (int)(t->y_q16 >> 16) - (int)s_viewY;
    for (q = 0; q < 4; q++) {
      if (s_blankTrail[orient][q]) continue;
      if (!cx_culled16(csx - 16 + (q & 1) * 16, csy - 16 + (q >> 1) * 16))
        s_dropped++;
    }
  }
  for (i = 0; i < RICH_CROSS_N_MAX_SPARKS; i++) {
    RichCrossNDecor *d = &s_spark[i];
    uint32_t age;
    int b0, csx, csy;
    if (!d->active) continue;
    age = s_lastTick - d->factoryTick;
    b0 = (int)((age >> 1) % 6u);
    csx = (int)(d->x_q16 >> 16) - (int)s_viewX;
    csy = (int)(d->y_q16 >> 16) - (int)s_viewY;
    if (b0 < 3) {
      if (!cx_culled16(csx - 8, csy - 8)) s_dropped++;
    } else {
      if (!cx_culled8(csx - 4, csy - 4)) s_dropped++;
    }
  }
}

/* ---- public draw / upload / misc ------------------------------------------- */

void RichCrossN_Draw(void)
{
  int order[RICH_CROSS_N_MAX_TRAILS];
  int n = 0, i, j;
  int sorder[RICH_CROSS_N_MAX_SPARKS];
  int sn = 0;

  cx_ensure_init();
  s_entries = 0;
  s_dropped = 0;
  s_streamCount = 0;
  s_streamValid = 0u;
  s_palBrightDone = 0u;
  s_palDimDone = 0u;
  rich_step_camera(&s_viewX, &s_viewY);
  cx_ensure_rot_tables();

  /* Agunea arbitration: while Agunea emitted any entry this frame there
   * are no free window cells and palette ids 4/5 belong to Agunea - the
   * cross is invisible and registers nothing.  This reads the Agunea
   * frame that must run immediately before this call. */
  if (RichAgDraw_LastEntries() > 0) {
    cx_count_blocked();
    return;
  }

  /* 1. Roots (slot order, atomic). */
  for (i = 0; i < RICH_CROSS_N_MAX_ROOTS; i++)
    if (s_root[i].active) cx_draw_root(&s_root[i]);

  /* 2. Trails newest-first (global birth order). */
  for (i = 0; i < RICH_CROSS_N_MAX_TRAILS; i++)
    if (s_trail[i].active) order[n++] = i;
  for (i = 1; i < n; i++) {
    int v = order[i];
    j = i - 1;
    while (j >= 0 && s_trail[order[j]].seq < s_trail[v].seq) {
      order[j + 1] = order[j];
      j--;
    }
    order[j + 1] = v;
  }
  for (i = 0; i < n; i++) cx_draw_trail(&s_trail[order[i]]);

  /* 3. Sparks (newest first); embers draw zero pixels by design. */
  for (i = 0; i < RICH_CROSS_N_MAX_SPARKS; i++)
    if (s_spark[i].active) sorder[sn++] = i;
  for (i = 1; i < sn; i++) {
    int v = sorder[i];
    j = i - 1;
    while (j >= 0 && s_spark[sorder[j]].seq < s_spark[v].seq) {
      sorder[j + 1] = sorder[j];
      j--;
    }
    sorder[j + 1] = v;
  }
  for (i = 0; i < sn; i++) cx_draw_spark(&s_spark[sorder[i]]);

  s_streamValid = (s_streamCount > 0) ? 1u : 0u;
}

void RichCrossN_Upload(void)
{
  static const uint16_t kOff[4] = { 0u, 1u, 16u, 17u }; /* TL,TR,BL,BR */
  int i, k;
  if (!s_streamValid) return;
  cx_ensure_rot_tables();
  for (i = 0; i < s_streamCount; i++) {
    uint16_t home = s_streamHome[i];
    uint8_t kind = s_streamKind[i];
    if (home == 0xFFFFu) continue;
    if (home < (uint16_t)((RICH_SUB_HOME_FIRST - 0x6000u) / 0x10u) ||
        home > (uint16_t)((RICH_SUB_HOME_LIMIT - 0x6000u) / 0x10u))
      continue;
    if (kind == CX_ST_SPARK_S) {
      /* Single 8x8: only the cell's TL slot is the entry home. */
      const RichSubFrame *fr = &cross_frames[s_streamKey0[i]];
      uint16_t ti = RICH_SUB_BLANK_TILE;
      const uint8_t *src = RICH_SUB_ZERO_TILE;
      if (fr->groups && fr->groupCount > 0) ti = fr->groups[0].tile[0];
      if (ti != RICH_SUB_BLANK_TILE && ti < 44u) src = cross_tiles[ti];
      SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(home << 4)), src, 32);
      continue;
    }
    if (home > (uint16_t)((RICH_SUB_HOME_LIMIT - 0x6000u) / 0x10u) - 17u)
      continue;
    if (kind == CX_ST_SPARK_Q) {
      const RichSubFrame *fr = &cross_frames[s_streamKey0[i]];
      const RichSubGroup *grp = 0;
      if (fr->groups && fr->groupCount > 0) grp = &fr->groups[0];
      for (k = 0; k < 4; k++) {
        uint16_t ti = grp ? grp->tile[k] : (uint16_t)RICH_SUB_BLANK_TILE;
        const uint8_t *src = RICH_SUB_ZERO_TILE;
        uint16_t slot = (uint16_t)(home + kOff[k]);
        if (ti != RICH_SUB_BLANK_TILE && ti < 44u) src = cross_tiles[ti];
        SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(slot << 4)), src, 32);
      }
    } else {
      const uint8_t (*srcImg)[24] =
        (kind == CX_ST_ROOT_ROT) ? s_rootSrc : s_trailSrc;
      int angle = (kind == CX_ST_ROOT_ROT)
                    ? ((int)s_streamKey0[i] << 8)
                    : ((int)s_streamKey0[i] << 9);
      /* Upload the four 8x8 tiles of this one 16x16 quadrant. */
      {
        int quad = (int)s_streamKey1[i];
        int ox = (quad & 1) * 16;   /* 16x16 quadrant origin in the 32 frame */
        int oy = (quad >> 1) * 16;
        for (k = 0; k < 4; k++) {
          uint8_t tileBytes[32];
          uint16_t slot = (uint16_t)(home + kOff[k]);
          cx_rot_tile_at(srcImg, angle,
                         ox + (k & 1) * 8, oy + (k >> 1) * 8, tileBytes);
          SmwCopyToVram((uint16_t)(0x6000u + (uint16_t)(slot << 4)),
                        tileBytes, 32);
        }
      }
    }
  }
  s_streamValid = 0u; /* consumed; a stale second call is a no-op */
}

int RichCrossN_Count(void)
{
  int i, n = 0;
  for (i = 0; i < RICH_CROSS_N_MAX_ROOTS; i++)
    if (s_root[i].active) n++;
  return n;
}

void RichCrossN_OnAttempt(void)
{
  /* Pre-guard PLW4 attempt marker only.  No RNG draw here (session19
   * cross grunt is success-only, unlike Agunea's pre-guard draw) and no
   * SFX: RichCrossN_Tick draws/plays at the spawn_subweapon==4 point. */
  cx_ensure_init();
}

int RichCrossN_LastEntries(void) { return s_entries; }
int RichCrossN_LastDropped(void) { return s_dropped; }

void RichCrossN_Reset(void)
{
  memset(s_root, 0, sizeof(s_root));
  memset(s_trail, 0, sizeof(s_trail));
  memset(s_spark, 0, sizeof(s_spark));
  memset(s_ember, 0, sizeof(s_ember));
  memset(s_fact, 0, sizeof(s_fact));
  s_lastTick = 0u;
  s_viewX = 0;
  s_viewY = 0;
  s_hurtCx_q16 = 0;
  s_hurtCy_q16 = 0;
  s_hurtHalfW = 0;
  s_hurtHalfH = 0;
  s_rng = 1u;
  s_entSeq = 0u;
  s_factSeq = 0u;
  s_ready = 1u;
  s_blkN = 0;
  s_streamCount = 0;
  s_streamValid = 0u;
  s_entries = 0;
  s_dropped = 0;
  s_palBrightDone = 0u;
  s_palDimDone = 0u;
  s_rotReady = 0u;
}

#endif /* RICHTER_PORT */
