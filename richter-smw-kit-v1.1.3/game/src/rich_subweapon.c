/* rich_subweapon.c - W1 projectile core (pools, factories, crash lifecycle). */
#include "rich_subweapon.h"

#ifdef RICHTER_PORT

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rich_palette.h"
#include "rich_oam_alloc.h"
#include "rich_agunea_game.h"
#include "rich_agunea_draw.h"
#include "rich_dagger_normal.h"
#include "rich_dagger_crash.h"
#include "rich_axe_normal.h"
#include "rich_axe_crash.h"
#include "rich_rebound_normal.h"
#include "rich_rebound_crash.h"
#include "rich_vibhuti_normal.h"
#include "rich_vibhuti_crash.h"
#include "rich_cross_normal.h"
#include "rich_cross_crash.h"
#include "rich_stopwatch_normal.h"
#include "rich_stopwatch_crash.h"
#include "rich_bible_normal.h"
#include "rich_bible_crash.h"
#include "rich_holy_normal.h"
#include "rich_holy_crash.h"
#include "rich_blink.h"
#include "rich_flame_fx.h"

void RichSfxPlay(uint16_t id);
void rich_step_camera(int32_t *x, int32_t *y);

#define RICH_Q16 65536

/* Engine factory delays, ticks after the throw event.  PL_W 0 unused. */
static const uint8_t kSpawnDelay[10] = { 0, 8, 7, 8, 8, 0, 0, 0, 0, 0 };

/* Crash-id -> lock duration and whether the FSM needs the unk4E latch.
 * Ids that self-exit (Thousand Edge 21, Hydro Storm 16, flame whip) stay 0. */
static const uint16_t kCrashTicks[32] = {
  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
  245,            /* 12 Grand Cross */
  0, 0, 0, 0, 0, 0, 0,
  49,             /* 20 Spiral Axe */
  0,              /* 21 Thousand Edge (FSM timer) */
  0, 0,
  160,            /* 24 Vibhuti */
  102,            /* 25 Rebound */
  192,            /* 26 Bible */
  583,            /* 27 Stopwatch */
  120,            /* 28 Agunea */
  0, 0, 0
};
static const uint8_t kCrashLatch[32] = {
  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
  1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0
};

typedef struct RichSubPend {
  uint8_t active;
  uint8_t plw;
  uint8_t facing;
  uint16_t timer;
} RichSubPend;

typedef struct RichSubEnt {
  uint8_t active;
  uint8_t kind;      /* PL_W 1..9, or RICH_SUB_KIND_TEST */
  uint8_t facing;
  uint16_t timer;
  uint16_t life;
  int32_t x, y;      /* Q16 world px */
  int32_t vx, vy;
} RichSubEnt;

static RichSubEnt s_ent[RICH_SUB_MAX];
static RichSubPend s_pend[16];
static uint8_t s_crash_on, s_crash_id;
static uint16_t s_crash_timer;
static uint32_t s_tick;
static uint8_t s_env_done, s_bolt_on, s_log_on;
static FILE *s_log;

/* W4 Agunea state (owned here, logic in rich_agunea_game.c, render in
 * rich_agunea_draw.c). */
static RichAgState s_ag;
static uint8_t s_ag_ready;
static uint8_t s_ag_trace_on, s_ag_trace_tried;
static FILE *s_ag_trace;

static void sub_log(const char *fmt, ...) {
  va_list ap;
  if (!s_log) return;
  va_start(ap, fmt);
  vfprintf(s_log, fmt, ap);
  va_end(ap);
  fflush(s_log);
}

static void sub_env_init(void) {
  if (s_env_done) return;
  s_env_done = 1;
  s_bolt_on = getenv("RICHTER_TEST_BOLT") != 0;
  s_log_on = getenv("RICHTER_SUB_LOG") != 0;
  if (s_log_on) {
    s_log = fopen("sub_log.txt", "w");
    sub_log("# W1 projectile core log\n");
  }
}

/* ---- W4 Agunea host hooks ---------------------------------------------- */

static void sub_ag_sfx(void *user, uint16_t id) {
  (void)user;
  RichSfxPlay(id);
}

/* Engine breakContainersInBox: block/container pass runs even while the
 * projectile is invulnerable.  W4 leaves the reaction to RichSub_HitBlock
 * (future W14 projectile-block pass); return 0 so blocks are not contact
 * targets. */
static int sub_ag_hit_containers(void *user, int32_t x0, int32_t y0,
                                 int32_t x1, int32_t y1, uint8_t hitboxState,
                                 RichAgTarget *first) {
  (void)user; (void)x0; (void)y0; (void)x1; (void)y1;
  (void)hitboxState; (void)first;
  return 0;
}

/* Live-SMW-sprite defender pass: behaves like engine's dummy hit for the
 * sprite's slot.  The first struck slot becomes a persistent kind-3 target
 * (entityId = slot+1) re-resolved each tick.  SMW sprites normally die on
 * the contact hit itself (one-hit damage), so the contact snapshot stores
 * hp=0 at the last centre; the shot's stickTick==0 first tick skips the
 * step-3 validity test, and sub_ag_resolve_target() then re-validates the
 * latched snapshot (hp=1) from the next tick, keeping the contact point as
 * the anchor while the core's hold-latch state machine runs. */
static int sub_ag_hit_sprites(void *user, int32_t x0, int32_t y0,
                              int32_t x1, int32_t y1, uint8_t hitboxState,
                              RichAgTarget *out) {
  int32_t cx, cy, tx = 0, ty = 0;
  int32_t lx = 0, ly = 0;
  int16_t hw, hh;
  int n, slot = -1, alive = 0;
  (void)user; (void)hitboxState;
  if (x1 < x0) { int32_t t = x0; x0 = x1; x1 = t; }
  if (y1 < y0) { int32_t t = y0; y0 = y1; y1 = t; }
  cx = (x0 + x1) >> 1;
  cy = (y0 + y1) >> 1;
  hw = (int16_t)((x1 - x0) >> 1);
  hh = (int16_t)((y1 - y0) >> 1);
  if (hw <= 0 || hh <= 0) return 0;
  n = RichSub_DamageRectTargetEx((int16_t)cx, (int16_t)cy, hw, hh,
                                 &slot, &tx, &ty, RICH_SUB_DMG_AGUNEA);
  if (n <= 0 || slot < 0) return 0;
  if (out) {
    memset(out, 0, sizeof(*out));
    out->kind = RICH_AG_TARGET_SMW;
    out->entityId = slot + 1;
    out->hitboxState = 2;
    if (RichSub_GetSpriteCenter(slot, &lx, &ly, &alive) && alive) {
      out->x = lx;
      out->y = ly;
      out->hp = 1;
    } else {
      /* Killed by the impact: keep its last centre with hp=0 in this
       * contact snapshot.  stickTick==0 skips the validity test this tick;
       * sub_ag_resolve_target() makes the latched snapshot valid (hp=1)
       * next tick without overwriting its position. */
      out->x = tx;
      out->y = ty;
      out->hp = 0;
    }
  }
  return 1;
}

/* Re-validate a latched SMW-sprite target for the core's step-3 validity
 * test.  SMW sprites die on the contact hit (one-hit damage), unlike a
 * surviving SotN enemy, but the shot's step-3 latch validity must keep
 * running against the last latched position while the player holds
 * Up+attack -- exactly like SotN against a surviving enemy.  So a dead
 * slot still resolves to hp=1/hitboxState=2 anchored at the passed-in
 * snapshot position (the contact point), never overwritten with the dead
 * slot's current position.  Release/hearts-out paths are handled entirely
 * by the unchanged core: step 4 on !aguneaHeld, a pulse every 12 ticks at
 * 5 hearts, a free pulse then step 4 when hearts < 5, and step 2 + death
 * when line[0] < 5. */
static int sub_ag_resolve_target(void *user, RichAgTarget *t) {
  int slot, alive = 0;
  int32_t x = 0, y = 0;
  (void)user;
  if (!t || t->kind != RICH_AG_TARGET_SMW) return 0;
  slot = (int)t->entityId - 1;
  if (slot < 0 || slot >= 12) return 0;
  if (!RichSub_GetSpriteCenter(slot, &x, &y, &alive)) return 0;
  if (alive) {
    t->x = x;
    t->y = y;
  }
  /* !alive: keep the latched snapshot position in t->x/t->y as-is. */
  t->hp = 1;
  t->hitboxState = 2;
  t->entityId = slot + 1;
  return 1;
}

void RichSub_OnSubweaponAttempt(uint8_t plw) {
  if (!s_ag_ready) {
    rich_ag_init(&s_ag);
    s_ag_ready = 1;
  }
  rich_ag_on_subweapon_attempt(&s_ag, plw);
  /* Boxes4 modules: all documented no-ops (no attempt-time RNG/SFX;
   * each module draws/plays only on its successful spawn event). */
  RichDaggerN_OnAttempt();
  RichDaggerC_OnAttempt();
  RichAxeN_OnAttempt();
  RichAxeC_OnAttempt();
  RichReboundN_OnAttempt();
  RichReboundC_OnAttempt();
  RichVibhutiN_OnAttempt();
  RichVibhutiC_OnAttempt();
  RichCrossN_OnAttempt();
  RichCrossC_OnAttempt();
  RichStopwatchN_OnAttempt();
  RichStopwatchC_OnAttempt();
  RichBibleN_OnAttempt();
  RichBibleC_OnAttempt();
  RichHolyN_OnAttempt();
  RichHolyC_OnAttempt();
}

/* ---- W4 live trace (RICHTER_AG_TRACE=<path>) --------------------------- */

static void ag_trace_open(void) {
  const char *path;
  if (s_ag_trace_tried) return;
  s_ag_trace_tried = 1;
  path = getenv("RICHTER_AG_TRACE");
  if (!path || !*path) return;
  s_ag_trace = fopen(path, "w");
  if (!s_ag_trace) return;
  s_ag_trace_on = 1;
  setvbuf(s_ag_trace, NULL, _IONBF, 0);
  fprintf(s_ag_trace,
      "tick,sub_tick,player_px,player_py,player_hurt_cy_q16,facing,held,"
      "hearts,view_x,view_y,rng,grunt,spawn_shot,spawn_crash,"
      "ev_shot_despawned,ev_crash_latch,ev_crash_despawned,"
      "shot_active,shot_step,shot_x,shot_y,shot_ox,shot_oy,shot_dir,shot_vx,"
      "shot_ready,shot_stick,shot_free,shot_invuln,shot_entityId,"
      "shot_halfW,shot_boxcx,shot_boxcy,shot_line0,shot_line1,shot_line2,"
      "shot_lineDrawMode,shot_lineHidden,shot_contact,shot_parent_kind,"
      "shot_parent_eid,shot_parent_hp,shot_parent_hb,shot_parent_x,"
      "shot_parent_y,"
      "circle_active,circle_step,circle_t,circle_x,circle_y,circle_px,"
      "circle_py,circle_ready,circle_invuln,circle_flashHalf,"
      "circle_flashFade,circle_halfW,circle_boxcx,circle_boxcy,"
      "circle_contact,lightning_count,circle_quads,lightning_summary\n");
}

static void ag_trace_quads(FILE *f, const RichAgQuad *qs, int n) {
  int i, k;
  for (i = 0; i < n; i++) {
    const RichAgQuad *q = &qs[i];
    if (i) fputc('|', f);
    fprintf(f, "%d,%d,%d,%d,%d,%d,%d,%d", (int)q->xy[0], (int)q->xy[1],
            (int)q->xy[2], (int)q->xy[3], (int)q->xy[4], (int)q->xy[5],
            (int)q->xy[6], (int)q->xy[7]);
    fprintf(f, ":%u,%u,%u,%u:%u,%u,%u,%u:%u:%u,%u,%u:%u:%u:%u",
            (unsigned)q->u[0], (unsigned)q->u[1], (unsigned)q->u[2],
            (unsigned)q->u[3], (unsigned)q->v[0], (unsigned)q->v[1],
            (unsigned)q->v[2], (unsigned)q->v[3], (unsigned)q->clut,
            (unsigned)q->rgb[0], (unsigned)q->rgb[1], (unsigned)q->rgb[2],
            (unsigned)q->priority, (unsigned)q->drawMode,
            (unsigned)q->hidden);
    (void)k;
  }
}

static void ag_trace_row(const RichAgState *st, const RichFsm *fsm,
                         const RichAgTickCtx *ctx, uint8_t spawn_shot,
                         uint8_t spawn_crash) {
  const RichAgShot *sh;
  const RichAgCircle *ci;
  int i;
  if (!s_ag_trace_on || !s_ag_trace) return;
  ag_trace_open();
  if (!s_ag_trace) return;
  sh = &st->shots[0]; /* chainLimit 1: slot 0 is the only normal shot */
  ci = &st->circles[0];
  fprintf(s_ag_trace,
      "%ld,%lu,%ld,%ld,%ld,%d,%u,%u,%ld,%ld,%lu,%u,%u,%u,%u,%u,%u,"
      "%u,%u,%ld,%ld,%ld,%ld,%d,%ld,%lu,%ld,%u,%u,%ld,%d,%ld,%ld,%u,%u,%u,%u,%u,%u,%u,%ld,%ld,%u,%ld,%ld,"
      "%u,%u,%u,%ld,%ld,%ld,%ld,%lu,%u,%ld,%ld,%d,%ld,%ld,%u,%u,",
      (long)st->tick, (unsigned long)s_tick,
      (long)(ctx->playerX_q16 >> 16), (long)(ctx->playerY_q16 >> 16),
      (long)ctx->playerHurtCy_q16, (int)ctx->facing,
      (unsigned)(fsm ? fsm->agunea_held : 0),
      (unsigned)(fsm ? fsm->hearts : 0),
      (long)st->viewX, (long)st->viewY, (unsigned long)st->rng,
      (unsigned)st->lastGrunt, (unsigned)spawn_shot,
      (unsigned)spawn_crash, (unsigned)st->ev_shot_despawned,
      (unsigned)st->ev_crash_latch, (unsigned)st->ev_crash_despawned,
      (unsigned)sh->active, (unsigned)sh->agStep,
      (long)sh->x, (long)sh->y, (long)sh->ox, (long)sh->oy,
      (int)sh->dir, (long)sh->vx, (unsigned long)sh->readyTick,
      (long)sh->stickTick, (unsigned)sh->freeHitUsed,
      (unsigned)sh->invuln, (long)sh->entityId,
      (int)sh->halfW, (long)sh->box_cx, (long)sh->box_cy,
      (unsigned)sh->line[0], (unsigned)sh->line[1],
      (unsigned)sh->line[2], (unsigned)sh->lineDrawMode,
      (unsigned)sh->lineHidden, (unsigned)sh->contact,
      (unsigned)sh->parent.kind, (long)sh->parent.entityId,
      (long)sh->parent.hp, (unsigned)sh->parent.hitboxState,
      (long)sh->parent.x, (long)sh->parent.y,
      (unsigned)ci->active, (unsigned)ci->crashStep,
      (unsigned)ci->crashT, (long)ci->x, (long)ci->y,
      (long)ci->playerX, (long)ci->playerY,
      (unsigned long)ci->readyTick, (unsigned)ci->invuln,
      (long)ci->flashHalf, (long)ci->flashFade,
      (int)ci->halfW, (long)ci->box_cx, (long)ci->box_cy,
      (unsigned)ci->contact, (unsigned)st->lightningCount);
  if (ci->active) ag_trace_quads(s_ag_trace, ci->quads, 4);
  fputc(',', s_ag_trace);
  for (i = 0; i < (int)st->lightningCount; i++) {
    const RichAgLightning *l = &st->lightnings[i];
    if (i) fputc(';', s_ag_trace);
    fprintf(s_ag_trace, "%u,%u,%u,%u,%u,%d,%d,%u,%u,%u,%u,%ld,%ld,%u",
            (unsigned)l->kind, (unsigned)l->pending,
            (unsigned)l->step, (unsigned)l->count, (unsigned)l->index,
            (int)l->angle, (int)l->turn, (unsigned)l->repeat,
            (unsigned)l->octant, (unsigned)l->seed, (unsigned)l->nquads,
            (long)l->playerX, (long)l->playerY, (unsigned)l->dead);
  }
  fputc('\n', s_ag_trace);
}

void RichSub_Reset(void) {
  sub_env_init();
  memset(s_ent, 0, sizeof(s_ent));
  memset(s_pend, 0, sizeof(s_pend));
  s_crash_on = 0;
  s_crash_id = 0;
  s_crash_timer = 0;
  rich_ag_init(&s_ag);
  s_ag_ready = 1;
  RichAgDraw_Reset();
  RichDaggerN_Reset();
  RichDaggerC_Reset();
  RichAxeN_Reset();
  RichAxeC_Reset();
  RichReboundN_Reset();
  RichReboundC_Reset();
  RichVibhutiN_Reset();
  RichVibhutiC_Reset();
  RichCrossN_Reset();
  RichCrossC_Reset();
  RichStopwatchN_Reset();
  RichStopwatchC_Reset();
  RichBibleN_Reset();
  RichBibleC_Reset();
  RichHolyN_Reset();
  RichHolyC_Reset();
  RichBlink_Reset();
  ag_trace_open();
  if (s_log) {
    sub_log("# reset\n");
    fflush(s_log);
  }
}

static RichSubEnt *ent_alloc(void) {
  int i;
  for (i = 0; i < RICH_SUB_MAX; i++)
    if (!s_ent[i].active) return &s_ent[i];
  return 0;
}

static RichSubPend *pend_alloc(void) {
  int i;
  for (i = 0; i < 16; i++)
    if (!s_pend[i].active) return &s_pend[i];
  return 0;
}

static void ent_despawn(RichSubEnt *e, RichFsm *fsm) {
  if (e->kind >= 1 && e->kind <= 9)
    rich_fsm_projectile_end(fsm, e->kind);
  sub_log("# despawn kind=%u x=%ld y=%ld life=%u\n",
          (unsigned)e->kind, (long)(e->x >> 16), (long)(e->y >> 16),
          (unsigned)e->life);
  e->active = 0;
}

static void ent_spawn_bolt(uint8_t kind, int8_t facing, int32_t x, int32_t y) {
  RichSubEnt *e = ent_alloc();
  if (!e) {
    sub_log("# pool full kind=%u\n", (unsigned)kind);
    return;
  }
  memset(e, 0, sizeof(*e));
  e->active = 1;
  e->kind = kind;
  e->facing = (uint8_t)facing;
  e->x = x;
  e->y = y;
  e->vx = (int32_t)facing * 4 * RICH_Q16;
  e->vy = 0;
  e->life = 60;
  sub_log("# spawn kind=%u x=%ld y=%ld vx=%ld\n",
          (unsigned)kind, (long)(x >> 16), (long)(y >> 16),
          (long)(e->vx >> 16));
}

void RichSub_Tick(RichFsm *fsm, const RichFsmOut *out) {
  int i;
  uint8_t spawn_shot = 0, spawn_crash = 0;
  RichAgTickCtx actx;
  int32_t hcx = 0, hcy = 0;
  s_tick++;
  sub_env_init();
  RichPal_BeginFrame();
  if (!fsm || !out) return;
  if (!s_ag_ready) {
    rich_ag_init(&s_ag);
    s_ag_ready = 1;
  }

  /* 1. one-tick spawn events. */
  if (out->spawn_subweapon) {
    uint8_t plw = out->spawn_subweapon;
    if (plw == 9) {
      uint8_t g = s_ag.lastGrunt;
      spawn_shot = 1;
      if (g == 0) RichSfxPlay(RICH_AG_SFX_VO_ATTACK_A);
      else if (g == 1) RichSfxPlay(RICH_AG_SFX_VO_ATTACK_B);
      else if (g == 2) RichSfxPlay(RICH_AG_SFX_VO_ATTACK_C);
      sub_log("# agunea shot spawn tick=%lu grunt=%u\n",
              (unsigned long)fsm->tick, (unsigned)g);
    } else if (plw >= 1 && plw <= 8) {
      /* Boxes4/boxes8 normal modules handle PLWs 1..8 from the same
       * out->spawn_subweapon event in their *_Tick calls below; no legacy
       * pending/bolt for these PLWs (Agunea PLW 9 branch above untouched). */
    } else {
      RichSubPend *p = pend_alloc();
      if (p) {
        p->active = 1;
        p->plw = plw;
        p->facing = out->facing;
        p->timer = (plw < 10) ? kSpawnDelay[plw] : 0;
        sub_log("# pending plw=%u delay=%u\n", (unsigned)plw,
                (unsigned)p->timer);
      } else {
        sub_log("# pending pool full plw=%u\n", (unsigned)plw);
      }
    }
  }
  if (out->spawn_crash) {
    RichBlink_OnCrashEvent(out->spawn_crash);
    uint8_t id = out->spawn_crash;
    if (id == 28) {
      spawn_crash = 1;
      RichSfxPlay(RICH_AG_SFX_VO_YELL);
      sub_log("# agunea crash spawn tick=%lu\n",
              (unsigned long)fsm->tick);
    } else if (id == 15) {
      /* Flame Whip (no subweapon crash): activation yell only; the FSM
       * exits the crash state on the clip-33 anim end and sets poison_timer. */
      RichSfxPlay(RICH_AG_SFX_VO_YELL);
      sub_log("# flame whip crash spawn tick=%lu\n", (unsigned long)fsm->tick);
    } else if (id != 12 && id != 16 && id != 20 && id != 21 && id != 24 &&
               id != 25 && id != 26 && id != 27 &&
               id < 32 && kCrashTicks[id]) {
      /* Ids {12,16,20,21,24,25,26,27}: boxes4/boxes8 crash modules handle
       * + latch themselves (Agunea id 28 branch above untouched). */
      s_crash_on = 1;
      s_crash_id = id;
      s_crash_timer = kCrashTicks[id];
      sub_log("# crash start id=%u ticks=%u\n", (unsigned)id,
              (unsigned)s_crash_timer);
    }
  }
  RichBlink_Tick();

  /* 2. W1 crash controller (non-Agunea) -> FSM lock release. */
  if (s_crash_on) {
    if (s_crash_timer > 0) s_crash_timer--;
    if (s_crash_timer == 0) {
      if (s_crash_id < 32 && kCrashLatch[s_crash_id])
        rich_fsm_crash_latch(fsm);
      sub_log("# crash latch id=%u\n", (unsigned)s_crash_id);
      s_crash_on = 0;
    }
  }

  /* 3. factory delays (W1 families; Agunea is immediate and handled below). */
  for (i = 0; i < 16; i++) {
    RichSubPend *p = &s_pend[i];
    if (!p->active) continue;
    if (p->plw == 9) {
      p->active = 0;
      continue;
    }
    if (p->timer > 0) {
      p->timer--;
      continue;
    }
    p->active = 0;
    ent_spawn_bolt(p->plw, (int8_t)p->facing, out->x_q16, out->y_q16);
  }

  /* 3b. W4 Agunea: one engine stepPlayer's worth of Agunea updates. */
  memset(&actx, 0, sizeof(actx));
  actx.fsm = fsm;
  actx.tick = (uint32_t)fsm->tick;
  actx.playerX_q16 = out->x_q16;
  actx.playerY_q16 = out->y_q16;
  rich_fsm_hurt_center_q16(fsm, &hcx, &hcy);
  actx.playerHurtCy_q16 = hcy;
  actx.facing = out->facing;
  actx.aguneaHeld = fsm->agunea_held;
  rich_step_camera(&actx.viewX, &actx.viewY);
  actx.host.user = 0;
  actx.host.sfx = sub_ag_sfx;
  actx.host.hit_containers = sub_ag_hit_containers;
  actx.host.hit_sprites = sub_ag_hit_sprites;
  actx.host.resolve_target = sub_ag_resolve_target;
  rich_ag_tick(&s_ag, &actx, spawn_shot, spawn_crash);
  if (s_ag.ev_shot_despawned) rich_fsm_projectile_end(fsm, 9);
  if (s_ag.ev_crash_latch) rich_fsm_crash_latch(fsm);
  if (s_ag.ev_crash_despawned)
    sub_log("# agunea circle despawn tick=%lu\n", (unsigned long)fsm->tick);
  ag_trace_row(&s_ag, fsm, &actx, spawn_shot, spawn_crash);

  /* 3c. Boxes4 behavior modules (normal + crash for Dagger/Axe/Rebound/
   * Vibhuti).  They read the same one-tick out->spawn_subweapon /
   * out->spawn_crash fields consumed above (legacy paths skipped for
   * PLWs {1,2,7,8} / crash ids {20,21,24,25}). */
  RichDaggerN_Tick(fsm, out, (uint32_t)fsm->tick);
  RichDaggerC_Tick(fsm, out, (uint32_t)fsm->tick);
  RichAxeN_Tick(fsm, out, (uint32_t)fsm->tick);
  RichAxeC_Tick(fsm, out, (uint32_t)fsm->tick);
  RichReboundN_Tick(fsm, out, (uint32_t)fsm->tick);
  RichReboundC_Tick(fsm, out, (uint32_t)fsm->tick);
  RichVibhutiN_Tick(fsm, out, (uint32_t)fsm->tick);
  RichVibhutiC_Tick(fsm, out, (uint32_t)fsm->tick);

  /* 3d. Boxes8 behavior modules (Cross/Grand Cross, Stopwatch normal +
   * crash, Bible normal + crash, Holy Water + Hydro Storm).  Same
   * one-tick spawn events as above (legacy paths skipped for PLWs
   * 1..8 / crash ids {12,16,20,21,24,25,26,27}). */
  RichCrossN_Tick(fsm, out, (uint32_t)fsm->tick);
  RichCrossC_Tick(fsm, out, (uint32_t)fsm->tick);
  RichStopwatchN_Tick(fsm, out, (uint32_t)fsm->tick);
  RichStopwatchC_Tick(fsm, out, (uint32_t)fsm->tick);
  RichBibleN_Tick(fsm, out, (uint32_t)fsm->tick);
  RichBibleC_Tick(fsm, out, (uint32_t)fsm->tick);
  RichHolyN_Tick(fsm, out, (uint32_t)fsm->tick);
  RichHolyC_Tick(fsm, out, (uint32_t)fsm->tick);

  /* 4. debug bolt. */
  if (s_bolt_on && (s_tick % 90u) == 30u) {
    int32_t bx = out->x_q16 + (int32_t)out->facing * 20 * RICH_Q16;
    ent_spawn_bolt(RICH_SUB_KIND_TEST, out->facing, bx,
                   out->y_q16 - 8 * RICH_Q16);
  }

  /* 5. update + collision + despawn. */
  for (i = 0; i < RICH_SUB_MAX; i++) {
    RichSubEnt *e = &s_ent[i];
    int hit = 0;
    int16_t cx, cy;
    if (!e->active) continue;
    e->x += e->vx;
    e->y += e->vy;
    cx = (int16_t)(e->x >> 16);
    cy = (int16_t)(e->y >> 16);
    if ((e->timer & 1u) == 0u)
      hit = RichSub_HitBlock(cx, cy);
    if (!hit) hit = RichSub_DamageRect(cx, cy, 8, 4) > 0;
    if (hit && s_log) sub_log("# hit kind=%u x=%d y=%d\n",
                              (unsigned)e->kind, (int)cx, (int)cy);
    if (e->life > 0) e->life--;
    if (hit || e->life == 0) {
      ent_despawn(e, fsm);
      continue;
    }
    e->timer++;
  }
}

void RichSub_Draw(void) {
  static uint8_t s_done, s_on;
  static const uint16_t kRed[16] = {
    0x001F,0x001F,0x001F,0x001F,0x001F,0x001F,0x001F,0x001F,
    0x001F,0x001F,0x001F,0x001F,0x001F,0x001F,0x001F,0x001F
  };
  static const uint16_t kBlue[16] = {
    0x7C00,0x7C00,0x7C00,0x7C00,0x7C00,0x7C00,0x7C00,0x7C00,
    0x7C00,0x7C00,0x7C00,0x7C00,0x7C00,0x7C00,0x7C00,0x7C00
  };
  uint8_t idx[2];
  int n;

  RichAgDraw_SetSuppressed(0); /* reset arbitration flag every frame */
  if (!s_done) {
    s_done = 1;
    s_on = getenv("RICHTER_W2_PROBE") != 0;
  }
  if (!s_on) {
    int rebActive = (RichReboundN_Count() > 0 || RichReboundC_Count() > 0);
    int newActive = (RichCrossN_Count() + RichCrossC_Count() +
                     RichStopwatchN_Count() + RichStopwatchC_Count() +
                     RichBibleN_Count() + RichBibleC_Count() +
                     RichHolyN_Count() + RichHolyC_Count() > 0);
    if (rebActive || newActive) {
      /* Rebound / boxes8 families own the shared VRAM homes: suppress
       * Agunea entirely (no entries, no palette registration;
       * LastEntries reads 0), then draw the Rebound family and the
       * boxes8 families.  Boxes4 axe/vibhuti borrowing-draws stay out
       * of this branch (their AgEntries==0 self-gate would pass here
       * and collide with the suppressing family's homes), exactly as
       * in the previous Rebound-only branch. */
      RichAgDraw_SetSuppressed(1);
      RichAgDraw_Frame(&s_ag);
      RichReboundN_Draw();
      RichReboundC_Draw();
      /* Normal Cross draw is suppressed while Grand Cross is live
       * (shared 4/5 palette ids; Grand Cross wins, logic continues). */
      if (RichCrossC_Count() == 0) RichCrossN_Draw();
      RichCrossC_Draw();
      RichStopwatchN_Draw();
      RichStopwatchC_Draw();
      RichBibleN_Draw();
      RichBibleC_Draw();
      RichHolyN_Draw();
      RichHolyC_Draw();
    } else {
      /* W4 Agunea draw: OAM entries + per-frame palette registration. */
      RichAgDraw_Frame(&s_ag);
      /* Boxes4: dagger homes are disjoint (0x52-0x55); axe/vibhuti
       * self-gate on RichAgDraw_LastEntries()==0; rebound no-ops at 0.
       * Boxes8 draws follow the existing ones (all self-gate on
       * AgEntries==0 / live count; CrossN suppressed during GC). */
      RichDaggerN_Draw();
      RichDaggerC_Draw();
      RichAxeN_Draw();
      RichAxeC_Draw();
      RichVibhutiN_Draw();
      RichVibhutiC_Draw();
      RichReboundN_Draw();
      RichReboundC_Draw();
      if (RichCrossC_Count() == 0) RichCrossN_Draw();
      RichCrossC_Draw();
      RichStopwatchN_Draw();
      RichStopwatchC_Draw();
      RichBibleN_Draw();
      RichBibleC_Draw();
      RichHolyN_Draw();
      RichHolyC_Draw();
    }
    return;
  }

  /* Synthetic weapon palette check: two visible low entries on logical ids
   * 4/5 with distinct colours.  The pager must assign two free rows and
   * leave base rows alone. */
  n = RichOam_AllocLow(idx, 2);
  if (n > 0) {
    RichPal_Register(4, kRed, 10);
    RichOam_Write(idx[0], 100, 100, 0x20, 4, 3, 0);
  }
  if (n > 1) {
    RichPal_Register(5, kBlue, 11);
    RichOam_Write(idx[1], 116, 100, 0x20, 5, 3, 0);
  }
}

void RichSub_Upload(void) {
  /* W4: upload the Agunea tile layout from homes >= RICH_SUB_HOME_FIRST
   * before RichVramPager_Frame().  Boxes4/boxes8 arbitration mirrors Draw:
   * Rebound or any boxes8 family active -> Agunea upload skipped;
   * otherwise Agunea uploads only when it emitted entries this frame
   * (axe/vibhuti/boxes8 families borrow the Agunea homes only on
   * zero-entry frames, so no clobber). */
  int rebActive = (RichReboundN_Count() > 0 || RichReboundC_Count() > 0);
  int newActive = (RichCrossN_Count() + RichCrossC_Count() +
                   RichStopwatchN_Count() + RichStopwatchC_Count() +
                   RichBibleN_Count() + RichBibleC_Count() +
                   RichHolyN_Count() + RichHolyC_Count() > 0);
  RichFlame_Upload(); /* C4: first upload call, so flames lose any guard-escape race */
  if (!rebActive && !newActive && RichAgDraw_LastEntries() > 0)
    RichAgDraw_Upload();
  RichDaggerN_Upload();
  RichDaggerC_Upload();
  RichAxeN_Upload();
  RichAxeC_Upload();
  RichReboundN_Upload();
  RichReboundC_Upload();
  RichVibhutiN_Upload();
  RichVibhutiC_Upload();
  RichCrossN_Upload();
  RichCrossC_Upload();
  RichStopwatchN_Upload();
  RichStopwatchC_Upload();
  RichBibleN_Upload();
  RichBibleC_Upload();
  RichHolyN_Upload();
  RichHolyC_Upload();
}

int RichSub_LiveCount(void) {
  int i, n = 0;
  for (i = 0; i < RICH_SUB_MAX; i++)
    if (s_ent[i].active) n++;
  n += rich_ag_live_count(&s_ag);
  n += RichDaggerN_Count();
  n += RichDaggerC_Count();
  n += RichAxeN_Count();
  n += RichAxeC_Count();
  n += RichReboundN_Count();
  n += RichReboundC_Count();
  n += RichVibhutiN_Count();
  n += RichVibhutiC_Count();
  n += RichCrossN_Count();
  n += RichCrossC_Count();
  n += RichStopwatchN_Count();
  n += RichStopwatchC_Count();
  n += RichBibleN_Count();
  n += RichBibleC_Count();
  n += RichHolyN_Count();
  n += RichHolyC_Count();
  return n;
}

int RichSub_FreezeActive(void) {
  return (RichStopwatchN_FreezeActive() || RichStopwatchC_FreezeActive()) ? 1 : 0;
}

int RichSub_FlameHomeBlocked(void)
{
  /* C3: complete guard - all eight crash counters plus live Agunea plus
   * dagger-normal (the ember now shares dagger-normal's T2 home 0x54).
   * rich_ag_live_count reflects this tick's RichSub_Tick (draw/upload are
   * later), unlike RichAgDraw_LastEntries which lags one frame. */
  return (RichDaggerN_Count() + RichDaggerC_Count() + RichAxeC_Count() + RichReboundC_Count() +
          RichVibhutiC_Count() + RichCrossC_Count() + RichStopwatchC_Count() +
          RichBibleC_Count() + RichHolyC_Count() > 0) ||
         (rich_ag_live_count(&s_ag) > 0);
}

#endif /* RICHTER_PORT */
