/* rich_agunea_game.c - W4 Agunea gameplay core.
 * Frozen interface: rich_agunea_game.h.  Tick-exact to hud-demo/runtime/
 * engine.js (see header for line references): normal shot (BP51), crash
 * circle (BP67), hit bolts (BP52) and crash bolts (BP68), driven by one
 * rich_ag_tick() per engine stepPlayer Agunea portion.
 *
 * Order inside rich_ag_tick (engine updateProjectiles -> spawns ->
 * updateAgunea -> updateLightnings):
 *   1. snapshot + clear one-tick events
 *   2. invuln-- for pre-existing shots/circles
 *   3. apply this tick's spawns (no invuln-- for them this tick)
 *   4. shots, then circles: contact gate + projectileHit, then update
 *   5. lightnings in reverse creation order, factoryTick skip, splice dead
 * Math/RNG helpers below are final (table-exact).
 */
#ifdef RICHTER_PORT
#include "rich_agunea_game.h"
#include "rich_agunea_math_tables.h"

#include <string.h>

int32_t rich_ag_rcos(int32_t a) {
  a &= 0xFFF;
  return (int32_t)RICH_AG_RCOS[a];
}

int32_t rich_ag_rsin(int32_t a) {
  a &= 0xFFF;
  return (int32_t)RICH_AG_RSIN[a];
}

int32_t rich_ag_ratan2(int32_t y, int32_t x) {
  int32_t a = y < 0 ? -y : y;
  int32_t b = x < 0 ? -x : x;
  int32_t n;
  if (a == 0 && b == 0) return 0;
  if (a < b) {
    n = (int32_t)RICH_AG_ATAN[(a << 10) / b];
  } else {
    n = 0x400 - (int32_t)RICH_AG_ATAN[(b << 10) / a];
  }
  if (x < 0) n = 0x800 - n;
  return y < 0 ? -n : n;
}

void rich_ag_init(RichAgState *st) {
  uint8_t *p = (uint8_t *)st;
  unsigned long i;
  for (i = 0; i < sizeof(*st); i++) p[i] = 0;
  st->rng = 1u;
  st->lastGrunt = 0xFFu;
}

uint16_t rich_ag_rng_next(RichAgState *st) {
  st->rng = (uint32_t)(st->rng * 0x41C64E6Du + 0x3039u);
  return (uint16_t)((st->rng >> 16) & 0x7FFFu);
}

void rich_ag_on_subweapon_attempt(RichAgState *st, uint8_t plw) {
  if (!st) return;
  if (plw == 9u) {
    st->lastGrunt = (uint8_t)(rich_ag_rng_next(st) % 6u);
  } else {
    st->lastGrunt = 0xFFu;
  }
}

/* ------------------------------------------------------------------ */
/* Private helpers                                                      */
/* ------------------------------------------------------------------ */

static int32_t ag_abs32(int32_t v) {
  return v < 0 ? -v : v;
}

/* Engine quad `hidden` setter: keeps drawMode bit 0x08 in sync. */
static void ag_set_quad_hidden(RichAgQuad *q, int hidden) {
  if (hidden) {
    q->drawMode = (uint16_t)(q->drawMode | 0x08u);
    q->hidden = 1u;
  } else {
    q->drawMode = (uint16_t)(q->drawMode & (uint16_t)~0x08u);
    q->hidden = 0u;
  }
}

/* engine.js aguneaStrip (1417-1422) + aguneaQuad (1411-1416). */
static void ag_make_strip(RichAgState *st, int32_t variants, int32_t width,
                          int32_t brightness, uint16_t drawMode,
                          RichAgQuad *q) {
  int32_t u;
  int32_t top;
  int32_t bottom;
  memset(q, 0, sizeof(*q));
  u = 0x90 + (int32_t)(rich_ag_rng_next(st) % (uint32_t)variants) * 0x10;
  top = (rich_ag_rng_next(st) % 2u) ? 0xD0 : 0xE0;
  bottom = 0xD0 + 0xE0 - top;
  q->u[0] = (uint16_t)u;
  q->u[1] = (uint16_t)(u + width);
  q->u[2] = (uint16_t)u;
  q->u[3] = (uint16_t)(u + width);
  q->v[0] = (uint16_t)top;
  q->v[1] = (uint16_t)top;
  q->v[2] = (uint16_t)bottom;
  q->v[3] = (uint16_t)bottom;
  q->clut = RICH_AG_CLUT_BLUE;
  q->rgb[0] = (uint8_t)brightness;
  q->rgb[1] = (uint8_t)brightness;
  q->rgb[2] = (uint8_t)brightness;
  q->priority = 0u;
  q->drawMode = drawMode;
  q->hidden = (uint8_t)((drawMode & 0x08u) != 0);
}

/* engine.js getAguneaAngle (1424-1436).  arr[4] is mutated in place;
 * lenOut is updated at every recursion level, depth 0 included. */
static int32_t ag_get_angle(RichAgState *st, int32_t *arr, int32_t ang,
                            int32_t depth, int32_t *lenOut) {
  ang = (int32_t)(int16_t)(ang + (int32_t)(rich_ag_rng_next(st) % 256u) - 0x80);
  *lenOut = (int32_t)(rich_ag_rng_next(st) % 48u) + 0x10;
  arr[0] = arr[1];
  arr[2] = arr[3];
  if (depth) {
    arr[1] = (int32_t)(int16_t)(arr[1] +
               ((rich_ag_rcos(ang) * *lenOut) >> 12));
    arr[3] = (int32_t)(int16_t)(arr[3] +
               ((rich_ag_rsin(ang) * *lenOut) >> 12));
    if (depth & 1) {
      return ag_get_angle(st, arr, ang - 0x140, depth >> 1, lenOut);
    }
    rich_ag_rng_next(st);
    rich_ag_rng_next(st);
    return ag_get_angle(st, arr, ang + 0x140, (depth - 1) >> 1, lenOut);
  }
  return ang;
}

static RichAgLightning *ag_append_lightning(RichAgState *st) {
  RichAgLightning *b;
  if (st->lightningCount >= RICH_AG_MAX_LIGHTNINGS) return NULL;
  b = &st->lightnings[st->lightningCount];
  st->lightningCount = (uint8_t)(st->lightningCount + 1u);
  memset(b, 0, sizeof(*b));
  return b;
}

static RichAgShot *ag_find_parent_shot(RichAgState *st, uint8_t hasParent,
                                       uint8_t slot, uint16_t serial) {
  if (!hasParent) return NULL;
  if (slot >= RICH_AG_MAX_SHOTS) return NULL;
  if (st->shots[slot].serial != serial) return NULL;
  return &st->shots[slot];
}

/* Resolve the shot's bound target.  kind==1 (training dummy) reads live
 * FSM fields (and writes them back so the trace/renderer see the live
 * snapshot); kind==2 uses the stored snapshot as-is. */
static void ag_resolve_shot_target(const RichAgTickCtx *ctx, RichAgShot *pr,
                                   RichAgTarget *out) {
  *out = pr->parent;
  if (out->kind == 1u && ctx->fsm) {
    RichFsm *fsm = ctx->fsm;
    out->x = fsm->enemy_cx >> 16;
    /* Engine dummy origin y = bottom - halfH (e.g. 460 - 20 = 440); the
     * hit AABB is bottom-2*halfH..bottom but attach uses target.y. */
    out->y = (fsm->enemy_bottom >> 16) - (int32_t)fsm->enemy_half_h;
    out->hp = (int32_t)fsm->enemy_hp;
    out->hitboxState = fsm->enemy_hitbox_state;
    out->entityId = 1;
    pr->parent = *out;
  } else if (out->kind == RICH_AG_TARGET_SMW && ctx->host.resolve_target) {
    RichAgTarget live = *out;
    if (ctx->host.resolve_target(ctx->host.user, &live)) {
      *out = live;
      pr->parent = *out;
    } else {
      /* Target gone: keep the last position/entityId snapshot and mark
       * hp=0.  Engine case 3 skips the validity test while stickTick==0,
       * so a target killed by the initial contact still anchors/flashes for
       * that tick and releases on the next one. */
      out->hp = 0;
      pr->parent = *out;
    }
  }
}

/* engine.js projectileHit (3905-3962), adapted to the C host hooks.
 * Containers are asked first regardless of invuln (they break), then the
 * dummy test is skipped while invuln > 0, then live sprites, and only
 * then does a container pseudo-target become the contact result.
 * Returns 1 and fills *out (if non-NULL) when a target was acquired. */
static int ag_projectile_hit(const RichAgTickCtx *ctx, int32_t box_cx,
                             int32_t box_cy, int16_t halfW, int16_t halfH,
                             int is_circle, uint8_t *invuln,
                             uint8_t *hitEnemy, uint8_t *hitFlags,
                             RichAgTarget *out) {
  int32_t x0 = box_cx - (int32_t)halfW;
  int32_t y0 = box_cy - (int32_t)halfH;
  int32_t x1 = box_cx + (int32_t)halfW;
  int32_t y1 = box_cy + (int32_t)halfH;
  RichAgTarget containerTarget;
  int containerCount = 0;
  int hasContainer = 0;
  /* Weapons 9 and 28 both carry hitboxState 2 (subweapons.json d[8]). */
  const uint8_t hitboxState = 2u;

  memset(&containerTarget, 0, sizeof(containerTarget));
  if (ctx->host.hit_containers) {
    containerCount = ctx->host.hit_containers(ctx->host.user, x0, y0, x1, y1,
                                              hitboxState, &containerTarget);
  }
  if (containerCount > 0) {
    hasContainer = 1;
    if (containerTarget.kind == 0u) containerTarget.kind = 2u;
  }

  if (*invuln > 0) return 0;

  if (ctx->fsm && ctx->fsm->enemy_enabled && !ctx->fsm->enemy_dead &&
      ctx->fsm->enemy_hitbox_state) {
    RichFsm *fsm = ctx->fsm;
    int32_t e_cx = fsm->enemy_cx >> 16;
    int32_t e_bottom = fsm->enemy_bottom >> 16;
    int32_t ex0 = e_cx - (int32_t)fsm->enemy_half_w;
    int32_t ey0 = e_bottom - 2 * (int32_t)fsm->enemy_half_h;
    int32_t ex1 = e_cx + (int32_t)fsm->enemy_half_w;
    int32_t ey1 = e_bottom;
    if (x0 < ex1 && x1 > ex0 && y0 < ey1 && y1 > ey0) {
      *invuln = (uint8_t)(is_circle ? RICH_AG_NFI_CIRCLE : RICH_AG_NFI_SHOT);
      if (fsm->enemy_hp > 0u) fsm->enemy_hp = (uint8_t)(fsm->enemy_hp - 1u);
      fsm->enemy_flash = 12u;
      if (fsm->enemy_hp == 0u) fsm->enemy_dead = 1u;
      *hitEnemy = 1u;
      *hitFlags = 1u;
      if (out) {
        memset(out, 0, sizeof(*out));
        out->kind = 1u;
        out->entityId = 1;
        out->x = e_cx;
        out->y = e_bottom - (int32_t)fsm->enemy_half_h;
        out->hp = (int32_t)fsm->enemy_hp;
        out->hitboxState = fsm->enemy_hitbox_state;
      }
      return 1;
    }
  }

  {
    RichAgTarget spriteTarget;
    memset(&spriteTarget, 0, sizeof(spriteTarget));
    if (ctx->host.hit_sprites &&
        ctx->host.hit_sprites(ctx->host.user, x0, y0, x1, y1, hitboxState,
                              &spriteTarget) == 1) {
      /* Live-sprite defender behaves like the dummy for invulnerability
       * cadence (nfi 10 shot / 32 crash). */
      *invuln = (uint8_t)(is_circle ? RICH_AG_NFI_CIRCLE : RICH_AG_NFI_SHOT);
      *hitEnemy = 1u;
      *hitFlags = 1u;
      if (out) *out = spriteTarget;
      return 1;
    }
  }

  if (hasContainer && containerTarget.kind == 2u) {
    if (out) *out = containerTarget;
    return 1;
  }
  return 0;
}

/* engine.js updateAguneaShot (1559-1622). */
static void ag_update_shot(RichAgState *st, const RichAgTickCtx *ctx,
                           RichAgShot *pr, int shotIndex,
                           const RichAgTarget *contactTarget) {
  RichAgTarget t;
  int32_t i;

  switch (pr->agStep) {
    case 0:
      if (ctx->tick < pr->readyTick) return; /* no tail */
      pr->x = ctx->playerX_q16 >> 16;
      pr->y = (ctx->playerHurtCy_q16 >> 16) - 8;
      pr->ox = pr->x;
      pr->oy = pr->y;
      pr->dir = (int8_t)(ctx->facing < 0 ? -1 : 1);
      pr->vx = (int32_t)pr->dir * 6;
      pr->halfW = 4;
      pr->halfH = 4;
      pr->line[0] = 0x60;
      pr->line[1] = 0;
      pr->line[2] = 0x80;
      pr->lineDrawMode = 0x331;
      pr->zPriority = 0x94;
      pr->linePriority = 0x96;
      pr->entityId = RICH_AG_ENTITY_SHOT;
      pr->agStep = 1;
      if (ctx->host.sfx) {
        ctx->host.sfx(ctx->host.user, RICH_AG_SFX_WEAPON_SWISH_C);
      }
      break; /* falls to tail */
    case 1:
      pr->x += pr->vx;
      if (pr->x - ctx->viewX < -0x40 || pr->x - ctx->viewX > 0x140 ||
          pr->y - ctx->viewY < -0x20 || pr->y - ctx->viewY > 0x120) {
        pr->agStep = 2;
      }
      if (pr->contact) {
        pr->parent = *contactTarget;
        pr->agStep = 3;
      }
      break;
    case 3:
      {
        int32_t jx;
        int32_t jy;
        int32_t hearts = ctx->fsm ? (int32_t)ctx->fsm->hearts : 0;
        if (!ctx->aguneaHeld) pr->agStep = 4; /* continues this tick */
        ag_resolve_shot_target(ctx, pr, &t);
        if (!t.entityId ||
            (pr->stickTick &&
             (t.hp > 0x7000 || !t.hp || !t.hitboxState))) {
          pr->agStep = 2;
          return; /* early: skips line fade / box tail */
        }
        pr->x = t.x;
        pr->y = t.y;
        if (pr->stickTick % 12 == 0) {
          RichAgLightning *b;
          jx = pr->x + (int32_t)(rich_ag_rng_next(st) & 0xFu) - 8;
          jy = pr->y + (int32_t)(rich_ag_rng_next(st) & 0xFu) - 8;
          if (hearts >= 5 || !pr->freeHitUsed) {
            if (hearts >= 5) {
              if (ctx->fsm) {
                ctx->fsm->hearts = (uint8_t)(hearts - 5);
              }
            } else {
              pr->freeHitUsed = (uint8_t)(pr->freeHitUsed + 1u);
            }
            b = ag_append_lightning(st);
            if (b) {
              b->kind = 0u;
              b->pending = 1u;
              b->factoryTick = ctx->tick;
              b->px = jx;
              b->py = jy;
              b->parentSlot = (uint8_t)shotIndex;
              b->parentSerial = pr->serial;
              b->hasParent = 1u;
              b->octant = 0u;
              b->nquads = 0u;
            }
            if (ctx->host.sfx) {
              ctx->host.sfx(ctx->host.user, RICH_AG_SFX_THUNDER_B);
            }
          } else {
            pr->agStep = 4;
          }
        }
        pr->stickTick = (int32_t)(int16_t)(pr->stickTick + 1);
      }
      break;
    case 4:
      ag_resolve_shot_target(ctx, pr, &t);
      pr->x = t.x;
      pr->y = t.y;
      pr->stickTick = (int32_t)(int16_t)(pr->stickTick + 1);
      if (pr->stickTick < 16) break;
      /* else fall through into case 2 (step number unchanged) */
    case 2:
      if (pr->line[0] < 5) {
        pr->dead = 1u;
        return; /* early: no tail */
      }
      break;
    default:
      break;
  }

  /* Tail (2F8E8.c:574-590). */
  for (i = 0; i < 3; i++) {
    if (pr->line[i] >= 4) pr->line[i] = (uint8_t)(pr->line[i] - 4);
  }
  pr->lineHidden = (uint8_t)(pr->line[2] < 5);
  if (pr->lineHidden) pr->lineDrawMode = (uint16_t)(pr->lineDrawMode | 0x08u);
  pr->box_cx = pr->x + (int32_t)pr->dir * 4;
  pr->box_cy = pr->y;
}

/* engine.js updateAguneaCircle (1624-1695). */
static void ag_update_circle(RichAgState *st, const RichAgTickCtx *ctx,
                             RichAgCircle *pr) {
  if (pr->crashStep == 0) {
    int32_t quarter;
    int32_t qx;
    int32_t qy;
    int32_t x0;
    int32_t y0;
    int32_t a;
    int32_t w;
    int32_t i;
    RichAgQuad q;

    if (ctx->tick < pr->readyTick) return; /* no tail */
    pr->x = st->playerPx;
    pr->y = st->playerPy - 0x20;
    pr->playerX = st->playerPx;
    pr->playerY = st->playerPy;
    quarter = (pr->y - ctx->viewY) / 4; /* C trunc, like Math.trunc */
    qx = pr->x;
    qy = ctx->viewY;
    for (i = 0; i < 4; i++) {
      x0 = qx;
      y0 = qy;
      if (i < 3) {
        a = (int32_t)(rich_ag_rng_next(st) % 0x100u) + 0x380;
        qx += (rich_ag_rcos(a) * quarter) >> 12;
        qy += (rich_ag_rsin(a) * quarter) >> 12;
      } else {
        qx = pr->x;
        qy = pr->y;
      }
      ag_make_strip(st, 6, 0x10, 0, 0x208, &q);
      w = (i < 3) ? 8 : 4;
      q.xy[0] = (int16_t)(x0 - 8);
      q.xy[1] = (int16_t)y0;
      q.xy[2] = (int16_t)(qx - w);
      q.xy[3] = (int16_t)qy;
      q.xy[4] = (int16_t)(x0 + 8);
      q.xy[5] = (int16_t)y0;
      q.xy[6] = (int16_t)(qx + w);
      q.xy[7] = (int16_t)qy;
      q.priority = 0xC2;
      pr->quads[i] = q;
    }
    pr->crashStep = (uint8_t)(pr->crashStep + 1u);
  } else {
    int32_t dx = st->playerPx - pr->playerX;
    int32_t dy = st->playerPy - pr->playerY;
    int32_t i;
    int32_t j;

    pr->x += dx;
    pr->y += dy;
    pr->playerX += dx;
    pr->playerY += dy;
    for (i = 0; i < 4; i++) {
      for (j = 0; j < 8; j += 2) {
        pr->quads[i].xy[j] = (int16_t)(pr->quads[i].xy[j] + dx);
        pr->quads[i].xy[j + 1] = (int16_t)(pr->quads[i].xy[j + 1] + dy);
      }
    }

    switch (pr->crashStep) {
      case 1:
        ag_set_quad_hidden(&pr->quads[pr->crashT], 0);
        pr->crashT = (uint8_t)(pr->crashT + 1u);
        if (pr->crashT >= 4) {
          pr->crashT = 0u;
          pr->crashStep = (uint8_t)(pr->crashStep + 1u);
        }
        break;
      case 2:
        {
          int32_t k;
          int32_t jj;
          uint8_t tmpv;
          if (!pr->crashT) {
            RichAgQuad *q0 = &pr->quads[0];
            q0->u[0] = 0u;
            q0->u[1] = 0x3Fu;
            q0->u[2] = 0u;
            q0->u[3] = 0x3Fu;
            q0->v[0] = 0xC0u;
            q0->v[1] = 0xC0u;
            q0->v[2] = 0xFFu;
            q0->v[3] = 0xFFu;
            q0->clut = RICH_AG_CLUT_FLASH;
            q0->drawMode = 0x235;
            q0->hidden = 0u;
            pr->flashInit = 1u;
            pr->flashHalf = 2;
            pr->flashFade = 0x64;
          } else {
            pr->flashHalf += 2;
            ag_set_quad_hidden(&pr->quads[pr->crashT], 1);
          }
          pr->crashT = (uint8_t)(pr->crashT + 1u);
          if (pr->crashT > 3) {
            for (k = 0; k < 8; k++) {
              pr->thunderShuffled[k] = (uint8_t)k;
            }
            for (k = 7; k > 0; k--) {
              jj = (int32_t)(rich_ag_rng_next(st) % 8u);
              tmpv = pr->thunderShuffled[k];
              pr->thunderShuffled[k] = pr->thunderShuffled[jj];
              pr->thunderShuffled[jj] = tmpv;
            }
            pr->thunderShuffledValid = 1u;
            pr->crashT = 0u;
            pr->crashStep = (uint8_t)(pr->crashStep + 1u);
            if (ctx->host.sfx) {
              ctx->host.sfx(ctx->host.user, RICH_AG_SFX_THUNDER_B);
            }
          }
        }
        break;
      case 3:
        {
          RichAgLightning *b = ag_append_lightning(st);
          if (b) {
            b->kind = 1u;
            b->pending = 1u;
            b->factoryTick = ctx->tick;
            b->px = pr->x;
            b->py = pr->y;
            b->octant = pr->thunderShuffled[pr->crashT];
            b->nquads = 0u;
          }
          pr->crashT = (uint8_t)(pr->crashT + 1u);
          if (pr->crashT > 7) {
            pr->halfW = RICH_AG_CIRCLE_BOX;
            pr->halfH = RICH_AG_CIRCLE_BOX;
            pr->crashT = 0u;
            pr->crashStep = (uint8_t)(pr->crashStep + 1u);
          }
        }
        break;
      case 4:
        pr->crashT = (uint8_t)(pr->crashT + 1u);
        if (pr->crashT > 8) {
          pr->crashStep = (uint8_t)(pr->crashStep + 1u);
        }
        break;
      case 5:
        pr->flashHalf += 2;
        pr->flashFade -= 10;
        if (pr->flashFade <= 0) {
          pr->halfW = 0;
          pr->halfH = 0;
          pr->crashStep = (uint8_t)(pr->crashStep + 1u);
        }
        break;
      case 6:
        st->ev_crash_latch = 1u;
        st->ev_crash_despawned = 1u;
        pr->dead = 1u;
        pr->active = 0u;
        return; /* early: no flash block / box tail */
      default:
        break;
    }
  }

  if (pr->flashHalf) {
    RichAgQuad *q0 = &pr->quads[0];
    int32_t h = pr->flashHalf;
    int32_t rg = (pr->flashFade * 0x7F) / 100; /* C trunc */
    int32_t bb = (pr->flashFade * 0xFF) / 100;
    q0->xy[0] = (int16_t)(pr->x - h);
    q0->xy[1] = (int16_t)(pr->y - h);
    q0->xy[2] = (int16_t)(pr->x + h);
    q0->xy[3] = (int16_t)(pr->y - h);
    q0->xy[4] = (int16_t)(pr->x - h);
    q0->xy[5] = (int16_t)(pr->y + h);
    q0->xy[6] = (int16_t)(pr->x + h);
    q0->xy[7] = (int16_t)(pr->y + h);
    q0->rgb[0] = (uint8_t)rg;
    q0->rgb[1] = (uint8_t)rg;
    q0->rgb[2] = (uint8_t)bb;
  }
  pr->box_cx = pr->x;
  pr->box_cy = pr->y;
}

/* engine.js makeCrashBolt (1439-1456).  RNG order: all 15 strips, then
 * base, then seed, then per-quad geometry with a reseed to seed before
 * each quad (leaving the RNG at the last quad's end state). */
static void ag_make_crash_bolt(RichAgState *st, RichAgLightning *b) {
  int32_t cx = b->px;
  int32_t cy = b->py;
  int32_t oct = b->octant;
  int32_t base;
  uint16_t seed;
  int32_t i;

  for (i = 0; i < 15; i++) {
    ag_make_strip(st, 5, 0x20, 0x80, 0x20C, &b->quads[i]);
  }
  base = oct * 0x200 + (int32_t)(rich_ag_rng_next(st) % 0x200u) - 0x100;
  seed = rich_ag_rng_next(st);

  for (i = 0; i < 15; i++) {
    int32_t arr[4];
    int32_t len = 0;
    int32_t a;
    int32_t x;
    int32_t y;
    int32_t c;
    int32_t sn;
    int32_t w0;
    int32_t w1;
    RichAgQuad *q = &b->quads[i];
    st->rng = (uint32_t)seed;
    arr[0] = 0;
    arr[1] = cx;
    arr[2] = 0;
    arr[3] = cy;
    a = ag_get_angle(st, arr, base, i, &len);
    x = arr[0];
    y = arr[2];
    c = rich_ag_rcos(a);
    sn = rich_ag_rsin(a);
    w0 = (i == 0) ? 2 : 8;
    w1 = (i < 7) ? 8 : 2;
    q->xy[0] = (int16_t)(x + ((sn * w0) >> 12));
    q->xy[1] = (int16_t)(y + ((-c * w0) >> 12));
    q->xy[2] = (int16_t)(x + ((c * len + sn * w1) >> 12));
    q->xy[3] = (int16_t)(y + ((sn * len - c * w1) >> 12));
    q->xy[4] = (int16_t)(x + ((-sn * w0) >> 12));
    q->xy[5] = (int16_t)(y + ((c * w0) >> 12));
    q->xy[6] = (int16_t)(x + ((c * len - sn * w1) >> 12));
    q->xy[7] = (int16_t)(y + ((sn * len + c * w1) >> 12));
    q->priority = 0xC1;
  }

  b->step = 1u;
  b->count = 0u;
  b->nquads = 15u;
  b->crashOctant = (uint8_t)oct;
  b->seed = seed;
}

/* engine.js makeHitBolt (1482-1494).  One RNG draw (initial angle),
 * taken after all 40 quads are built. */
static void ag_make_hit_bolt(RichAgState *st, const RichAgTickCtx *ctx,
                             RichAgLightning *b) {
  RichAgShot *shot = ag_find_parent_shot(st, b->hasParent, b->parentSlot,
                                         b->parentSerial);
  uint16_t pri = shot ? shot->zPriority : 0x94u;
  int32_t x = ctx->playerX_q16 >> 16;
  int32_t y = (ctx->playerHurtCy_q16 >> 16) - 8;
  int32_t sx = ctx->viewX;
  int32_t sy = ctx->viewY;
  int32_t i;

  b->nquads = 40u;
  for (i = 0; i < 40; i++) {
    RichAgQuad *q = &b->quads[i];
    int32_t u = (i % 6) * 0x10 + 0x90;
    memset(q, 0, sizeof(*q));
    q->u[0] = (uint16_t)u;
    q->u[1] = (uint16_t)u;
    q->u[2] = (uint16_t)(u + 0x10);
    q->u[3] = (uint16_t)(u + 0x10);
    q->v[0] = 0xD0u;
    q->v[1] = 0xC0u;
    q->v[2] = 0xD0u;
    q->v[3] = 0xC0u;
    q->clut = RICH_AG_CLUT_BLUE;
    q->rgb[0] = 0x80u;
    q->rgb[1] = 0x80u;
    q->rgb[2] = 0x80u;
    q->drawMode = 0x08;
    q->hidden = 1u;
    q->priority = pri;
    q->xy[0] = (int16_t)x;
    q->xy[1] = (int16_t)y;
    q->xy[2] = (int16_t)sx;
    q->xy[3] = (int16_t)sy;
    q->xy[4] = (int16_t)x;
    q->xy[5] = (int16_t)(sy + (x - sx));
    q->xy[6] = (int16_t)sx;
    q->xy[7] = (int16_t)sy;
  }
  b->quads[0].xy[0] = (int16_t)x;
  b->quads[0].xy[1] = (int16_t)y;
  b->quads[0].xy[2] = (int16_t)x;
  b->quads[0].xy[3] = (int16_t)(sy - 0x10);
  b->quads[0].xy[4] = (int16_t)x;
  b->quads[0].xy[5] = (int16_t)y;
  b->quads[0].xy[6] = (int16_t)x;
  b->quads[0].xy[7] = (int16_t)(y - 0x10);

  b->step = 1u;
  b->substep = 0u;
  b->index = 0u;
  b->repeat = 0u;
  b->turn = 0;
  b->angle = (int16_t)(((int32_t)(rich_ag_rng_next(st) & 0x3FFu) - 0x200) &
                       0xFFF);
  b->count = 0u;
}

/* engine.js updateCrashBolt (1458-1479). */
static void ag_update_crash_bolt(RichAgLightning *b) {
  int32_t n = b->nquads;
  int32_t i;
  if (n > RICH_AG_MAX_QUADS) n = RICH_AG_MAX_QUADS;

  if (b->step == 1) {
    for (i = 0; i < n; i++) ag_set_quad_hidden(&b->quads[i], 0);
    b->step = (uint8_t)(b->step + 1u); /* to 2; switch runs same call */
  }

  switch (b->step) {
    case 2:
      b->count = (uint8_t)(b->count + 1u);
      if (b->count > 4) {
        int32_t k;
        for (i = 0; i < n; i++) {
          for (k = 0; k < 4; k++) {
            b->quads[i].v[k] = (uint16_t)(b->quads[i].v[k] - 0x10);
          }
          b->quads[i].clut = RICH_AG_CLUT_WHITE;
          b->quads[i].rgb[0] = 0xFFu;
          b->quads[i].rgb[1] = 0xFFu;
          b->quads[i].rgb[2] = 0xFFu;
        }
        b->count = 0u;
        b->step = (uint8_t)(b->step + 1u);
      }
      break;
    case 3:
    case 4:
    case 5:
      for (i = 0; i < n; i++) {
        b->quads[i].clut = (uint8_t)(b->step == 4 ? RICH_AG_CLUT_WHITE
                                                  : RICH_AG_CLUT_BLUE);
      }
      b->step = (uint8_t)(b->step + 1u);
      break;
    case 6:
      {
        int32_t v = 0x60 - (int32_t)b->count * 4;
        for (i = 0; i < n; i++) {
          b->quads[i].rgb[0] = (uint8_t)v;
          b->quads[i].rgb[1] = (uint8_t)v;
          b->quads[i].rgb[2] = (uint8_t)v;
        }
        b->count = (uint8_t)(b->count + 1u);
        if (b->count > 15) b->dead = 1u;
      }
      break;
    default:
      break;
  }
}

/* engine.js updateHitBolt (1495-1540). */
static void ag_update_hit_bolt(RichAgState *st, RichAgLightning *b) {
  RichAgShot *shot = ag_find_parent_shot(st, b->hasParent, b->parentSlot,
                                         b->parentSerial);
  int32_t parentEntityId = shot ? shot->entityId : 0;
  int32_t parentX = shot ? shot->x : 0;
  int32_t parentY = shot ? shot->y : 0;
  int32_t i;

  if (parentEntityId != RICH_AG_ENTITY_SHOT &&
      (b->step == 1 || b->step == 2)) {
    b->step = 3u;
  }

  switch (b->step) {
    case 1:
      {
        int32_t sub;
        for (sub = 0; sub < 2; sub++) {
          int32_t prev[8];
          int32_t dx;
          int32_t dy;
          int32_t near;
          int32_t a;
          int32_t nx;
          int32_t ny;
          int32_t k;
          RichAgQuad *q;
          if (b->index >= RICH_AG_MAX_QUADS) break; /* unreachable in flow */
          for (k = 0; k < 8; k++) prev[k] = (int32_t)b->quads[b->index].xy[k];
          dx = (int32_t)(int16_t)(parentX - prev[4]);
          dy = (int32_t)(int16_t)(parentY - prev[5]);
          if (ag_abs32(dx) < 8 && ag_abs32(dy) < 8) {
            b->step = (uint8_t)(b->step + 1u);
            break;
          }
          near = (ag_abs32(dx) < 0x40 && ag_abs32(dy) < 0x40);
          if (!b->repeat) {
            int32_t delta;
            b->repeat = (uint8_t)(near ? 2 : 4);
            delta = rich_ag_ratan2(-dy, dx) - (int32_t)b->angle;
            if (delta > 0x800) delta = 0x1000 - delta;
            if (delta < -0x800) delta = 0x1000 + delta;
            b->turn = (int16_t)(delta / (near ? 2 : 4)); /* C trunc */
          }
          {
            int32_t rnd = near ? 0
                               : (0x180 -
                                  ((int32_t)(rich_ag_rng_next(st) & 3u) << 8));
            a = ((int32_t)b->angle + (int32_t)b->turn + rnd) & 0xFFF;
          }
          if ((int32_t)b->index + 1 == 40) {
            b->step = (uint8_t)(b->step + 1u);
            return; /* angle/repeat/quad untouched, as in engine */
          }
          nx = prev[4] + ((rich_ag_rcos(a) * 0xC) >> 12);
          ny = prev[5] - ((rich_ag_rsin(a) * 0xC) >> 12);
          b->index = (uint8_t)(b->index + 1u);
          q = &b->quads[b->index];
          q->xy[0] = (int16_t)prev[4];
          q->xy[1] = (int16_t)prev[5];
          q->xy[2] = (int16_t)prev[6];
          q->xy[3] = (int16_t)prev[7];
          q->xy[4] = (int16_t)nx;
          q->xy[5] = (int16_t)ny;
          q->xy[6] = (int16_t)(nx + ((0x10 * rich_ag_rcos(a - 0x400)) >> 12));
          q->xy[7] = (int16_t)(ny - ((0x10 * rich_ag_rsin(a - 0x400)) >> 12));
          q->drawMode = 0x06;
          q->hidden = 0u;
          b->angle = (int16_t)a;
          b->repeat = (uint8_t)(b->repeat - 1u);
        }
      }
      break;
    case 2:
      if (!b->substep) {
        for (i = 0; i < 40; i++) b->quads[i].clut = RICH_AG_CLUT_WHITE;
        b->substep = 1u;
        return;
      }
      for (i = 0; i < 40; i++) {
        b->quads[i].clut = RICH_AG_CLUT_BLUE;
        b->quads[i].rgb[0] = 0x60u;
        b->quads[i].rgb[1] = 0x60u;
        b->quads[i].rgb[2] = 0x60u;
      }
      b->substep = 0u;
      b->step = (uint8_t)(b->step + 1u);
      break;
    case 3:
      {
        int active = 0;
        for (i = 0; i < 40; i++) {
          RichAgQuad *q = &b->quads[i];
          int32_t nn = (int32_t)q->rgb[0] - 4;
          int32_t v;
          if (nn >= 16) active = 1;
          v = nn > 16 ? nn : 16;
          q->rgb[0] = (uint8_t)v;
          q->rgb[1] = (uint8_t)v;
          q->rgb[2] = (uint8_t)v;
        }
        if (!active) b->dead = 1u;
      }
      break;
    default:
      break;
  }
}

/* engine.js updateLightnings (1541-1557): reverse creation order,
 * factoryTick == tick entries skipped, pending materialized (not
 * updated) this tick, dead entries spliced out shifting left. */
static void ag_update_lightnings(RichAgState *st, const RichAgTickCtx *ctx) {
  int32_t i;
  int32_t j;
  for (i = (int32_t)st->lightningCount - 1; i >= 0; i--) {
    RichAgLightning *b = &st->lightnings[i];
    if (b->factoryTick == ctx->tick) continue;
    if (b->pending) {
      if (b->kind == 0u) { /* hit bolt */
        RichAgShot *shot = ag_find_parent_shot(st, b->hasParent,
                                               b->parentSlot,
                                               b->parentSerial);
        int32_t eid = shot ? shot->entityId : 0;
        if (eid != RICH_AG_ENTITY_SHOT) {
          b->dead = 1u;
        } else {
          ag_make_hit_bolt(st, ctx, b);
          b->pending = 0u;
          b->playerX = st->playerPx;
          b->playerY = st->playerPy;
        }
      } else { /* crash bolt */
        ag_make_crash_bolt(st, b);
        b->pending = 0u;
        b->playerX = st->playerPx;
        b->playerY = st->playerPy;
      }
    } else if (b->kind == 0u) {
      ag_update_hit_bolt(st, b);
    } else {
      ag_update_crash_bolt(b);
    }
    if (b->dead) {
      for (j = i; j + 1 < (int32_t)st->lightningCount; j++) {
        st->lightnings[j] = st->lightnings[j + 1];
      }
      st->lightningCount = (uint8_t)(st->lightningCount - 1u);
      memset(&st->lightnings[st->lightningCount], 0,
             sizeof(st->lightnings[0]));
    }
  }
}

/* ------------------------------------------------------------------ */
/* Main tick                                                            */
/* ------------------------------------------------------------------ */

void rich_ag_tick(RichAgState *st, const RichAgTickCtx *ctx,
                  uint8_t spawn_shot, uint8_t spawn_crash) {
  int32_t i;

  if (!st || !ctx) return;
  st->ev_shot_despawned = 0;
  st->ev_crash_latch = 0;
  st->ev_crash_despawned = 0;
  st->tick = (int32_t)ctx->tick;
  st->viewX = ctx->viewX;
  st->viewY = ctx->viewY;
  st->playerPx = ctx->playerX_q16 >> 16;
  st->playerPy = ctx->playerY_q16 >> 16;

  /* 2. updateProjectiles invuln pass over EXISTING projectiles. */
  for (i = 0; i < RICH_AG_MAX_SHOTS; i++) {
    if (st->shots[i].active && st->shots[i].invuln > 0) {
      st->shots[i].invuln = (uint8_t)(st->shots[i].invuln - 1u);
    }
  }
  for (i = 0; i < RICH_AG_MAX_CIRCLES; i++) {
    if (st->circles[i].active && st->circles[i].invuln > 0) {
      st->circles[i].invuln = (uint8_t)(st->circles[i].invuln - 1u);
    }
  }

  /* 3. Spawns for this tick (no invuln-- for them this tick). */
  if (spawn_shot) {
    for (i = 0; i < RICH_AG_MAX_SHOTS; i++) {
      RichAgShot *pr = &st->shots[i];
      if (pr->active) continue;
      memset(pr, 0, sizeof(*pr));
      pr->active = 1u;
      pr->dead = 0u;
      pr->agStep = 0u;
      pr->entityId = 0;
      /* engine mkProjectile: x=p.x, y=p.y, box={cx:x,cy:y} at throw time */
      pr->x = st->playerPx;
      pr->y = st->playerPy;
      pr->box_cx = st->playerPx;
      pr->box_cy = st->playerPy;
      pr->readyTick = ctx->tick + 3u; /* BP51 delay 4 -> max(0,4-1) */
      pr->stickTick = 0;
      pr->freeHitUsed = 0u;
      pr->halfW = 0;
      pr->halfH = 0;
      pr->invuln = 0u;
      pr->dir = 0;
      st->nextSerial = (uint16_t)(st->nextSerial + 1u);
      pr->serial = st->nextSerial;
      break;
    }
  }
  if (spawn_crash) {
    for (i = 0; i < RICH_AG_MAX_CIRCLES; i++) {
      RichAgCircle *pr = &st->circles[i];
      if (pr->active) continue;
      memset(pr, 0, sizeof(*pr));
      pr->active = 1u;
      pr->dead = 0u;
      pr->crashStep = 0u;
      pr->crashT = 0u;
      pr->flashHalf = 0;
      pr->flashFade = 0;
      pr->readyTick = ctx->tick + 19u; /* BP67 delay 20 -> 20-1 */
      pr->halfW = 0;
      pr->halfH = 0;
      pr->invuln = 0u;
      pr->x = st->playerPx;
      pr->y = st->playerPy - 0x20;
      /* engine mkProjectile: box={cx:x,cy:y} at crash spawn time */
      pr->box_cx = st->playerPx;
      pr->box_cy = st->playerPy - 0x20;
      break;
    }
  }

  /* 4. updateAgunea: shots first, then circles. */
  for (i = 0; i < RICH_AG_MAX_SHOTS; i++) {
    RichAgShot *pr = &st->shots[i];
    int32_t x;
    int32_t y;
    int contact = 0;
    RichAgTarget contactTarget;
    if (!pr->active) continue;
    pr->hitEnemy = 0u; /* engine updateAgunea resets before contact */
    x = pr->box_cx - ctx->viewX;
    y = pr->box_cy - ctx->viewY;
    memset(&contactTarget, 0, sizeof(contactTarget));
    if (pr->readyTick != ctx->tick && pr->halfW != 0 && x >= -32 && x <= 288 &&
        y >= -32 && y <= 256) {
      if (ag_projectile_hit(ctx, pr->box_cx, pr->box_cy, pr->halfW, pr->halfH,
                            0, &pr->invuln, &pr->hitEnemy, &pr->hitFlags,
                            &contactTarget)) {
        contact = 1;
      }
    }
    pr->contact = (uint8_t)contact;
    ag_update_shot(st, ctx, pr, (int)i, &contactTarget);
    if (pr->dead) {
      pr->entityId = 0;
      pr->active = 0u;
      st->ev_shot_despawned = 1u;
    }
  }
  for (i = 0; i < RICH_AG_MAX_CIRCLES; i++) {
    RichAgCircle *pr = &st->circles[i];
    int32_t x;
    int32_t y;
    int contact = 0;
    RichAgTarget contactTarget;
    if (!pr->active) continue;
    pr->hitEnemy = 0u;
    x = pr->box_cx - ctx->viewX;
    y = pr->box_cy - ctx->viewY;
    memset(&contactTarget, 0, sizeof(contactTarget));
    if (pr->readyTick != ctx->tick && pr->halfW != 0 && x >= -32 && x <= 288 &&
        y >= -32 && y <= 256) {
      if (ag_projectile_hit(ctx, pr->box_cx, pr->box_cy, pr->halfW, pr->halfH,
                            1, &pr->invuln, &pr->hitEnemy, &pr->hitFlags,
                            &contactTarget)) {
        contact = 1;
      }
    }
    pr->contact = (uint8_t)contact;
    ag_update_circle(st, ctx, pr);
    if (pr->dead) {
      pr->active = 0u;
      st->ev_crash_despawned = 1u;
    }
  }

  /* 5. updateLightnings. */
  ag_update_lightnings(st, ctx);
}

int rich_ag_live_count(const RichAgState *st) {
  int i, n = 0;
  if (!st) return 0;
  for (i = 0; i < RICH_AG_MAX_SHOTS; i++) if (st->shots[i].active) n++;
  for (i = 0; i < RICH_AG_MAX_CIRCLES; i++) if (st->circles[i].active) n++;
  n += (int)st->lightningCount;
  return n;
}
#endif /* RICHTER_PORT */
