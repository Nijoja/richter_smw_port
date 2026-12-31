/* SPDX-License-Identifier: AGPL-3.0-or-later */
/* spawn_exact.c -- T04 exact TU: createWhip (L861-886) + handAnchor
 * (L2026-2034) transliterated statement-for-statement from
 * hud-demo/runtime/engine.js.  Integer/double only, no libm, no I/O, no
 * allocation, no RNG draws.  See spawn_exact.h for the scope contract. */
#include "spawn_exact.h"
#include <string.h>

/* HAND_STAND / HAND_CROUCH, verbatim 7x2 from hud-demo/data/whip.json
 * (handStand / handCrouch), loaded by engine L501-502.  Tables are
 * left-facing (engine L2031-2032). */
const int32_t SPAWN_HAND_STAND[SPAWN_HAND_TABLE_LEN][2] = {
  {   7,  -2 }, /* handStand[0] */
  {  16,  -2 }, /* handStand[1] */
  {   5, -18 }, /* handStand[2] */
  { -14, -18 }, /* handStand[3] */
  { -23,  -6 }, /* handStand[4] */
  { -24,  -6 }, /* handStand[5] */
  { -25,  -6 }  /* handStand[6] */
};

const int32_t SPAWN_HAND_CROUCH[SPAWN_HAND_TABLE_LEN][2] = {
  {   7,  11 }, /* handCrouch[0] */
  {  16,  11 }, /* handCrouch[1] */
  {   5,  -5 }, /* handCrouch[2] */
  { -14,  -5 }, /* handCrouch[3] */
  { -23,  11 }, /* handCrouch[4] */
  { -24,  11 }, /* handCrouch[5] */
  { -25,  11 }  /* handCrouch[6] */
};

/* anims.json whip_stand/whip_crouch/whip_air steps: 2,2,2,2,2,2,16 = 28. */
const int32_t SPAWN_WHIP_STEP_DURATIONS[SPAWN_HAND_TABLE_LEN] = {
  2, 2, 2, 2, 2, 2, 16
};

/* JS Math.round(v) == floor(v + 0.5).  No libm: truncate toward zero, then
 * decrement for a negative non-integer (which is the floor).  Verified:
 * round(2.7)=3, round(-1.5)=-1, round(-1.8)=-2, round(-0.5)=0. */
static int32_t spawn_js_round(double v)
{
  double t = v + 0.5;
  int32_t n = (int32_t)t;              /* truncation toward zero */
  if (t < 0.0 && (double)n != t) n--;  /* floor for negative non-integers */
  return n;
}

int32_t spawnRoundQ16(double v)
{
  return spawn_js_round(v * 65536.0);
}

int32_t spawnAnimTotalTicks(const int32_t *durations, int n)
{
  /* engine L493-495: steps.reduce((a,s)=>a+s[2],0). */
  int32_t sum = 0;
  int i;
  for (i = 0; i < n; i++) sum += durations[i];
  return sum;
}

int spawnIsCrouch(const char *state, const char *animKey)
{
  /* engine L2027 predicate; C strings mirror JS string equality. */
  return (state  && strcmp(state,  "crouch")     == 0) ||
         (animKey && strcmp(animKey, "whip_crouch") == 0) ||
         (animKey && strcmp(animKey, "crouch_hold") == 0) ||
         (animKey && strcmp(animKey, "crouch_in")   == 0);
}

void spawnHandAnchor(const SpawnPlayer *p, double *hx, double *hy)
{
  /* handAnchor, engine L2026-2034. */
  const int32_t (*table)[2] = spawnIsCrouch(p->state, p->animKey)
                              ? SPAWN_HAND_CROUCH : SPAWN_HAND_STAND; /* L2027-2028 */
  int idx = p->animStep;
  if (idx < 0) idx = 0;                                  /* C safety; see .h */
  if (idx > SPAWN_HAND_TABLE_LEN - 1) idx = SPAWN_HAND_TABLE_LEN - 1; /* L2029 */
  if (hx) *hx = p->x - (double)p->facing * (double)table[idx][0];    /* L2033 */
  if (hy) *hy = p->y + (double)table[idx][1];                       /* L2033 */
}

void spawnCreateWhip(SpawnWhip *w, const SpawnPlayer *p,
                     int32_t animTotalTicks)
{
  /* createWhip, engine L861-886. */
  double hx, hy;
  int32_t hxQ16, hyQ16;
  int i;

  spawnHandAnchor(p, &hx, &hy);                          /* L863 */
  hxQ16 = spawnRoundQ16(hx);                             /* L871 Math.round */
  hyQ16 = spawnRoundQ16(hy);                             /* L872 Math.round */

  /* L864-867: flame is read from PL_T_POISON at FACTORY time and frozen
   * for the rope's whole life.  Stored once; no later read of poisonTimer. */
  w->flame = (p->poisonTimer > 0) ? 1u : 0u;

  for (i = 0; i < SPAWN_SEGMENTS; i++) {
    /* L869-877: all 15 segments identical at the hand anchor. */
    SpawnSeg *s = &w->segs[i];
    s->x    = hx;
    s->y    = hy;
    s->vx   = 0.0;
    s->vy   = 0.0;
    s->px   = hx;
    s->py   = hy;
    s->hit  = 0;
    s->seg  = (int8_t)i;
    s->fx   = hxQ16;                                     /* L871 */
    s->fy   = hyQ16;                                     /* L871 */
    s->pfx  = hxQ16;                                     /* L872 */
    s->pfy  = hyQ16;                                     /* L872 */
    s->palette = w->flame ? SPAWN_PAL_FIRE : SPAWN_PAL_NORMAL; /* L873 */
    /* L874-875 neutral values.  Flame opacity for i != 7 is
     * whipFireOpacity(i, world.g_GameTimer) (L546-549) and blend is 0x30;
     * both are T16's ownership (flame palette write is SCOPE OUT here). */
    s->opacity = SPAWN_OPACITY_NEUTRAL;
    s->blend   = SPAWN_BLEND_NEUTRAL;
    s->unk8C   = (uint16_t)SPAWN_UNK8C_INIT;              /* L876: 0x500 */
  }

  /* L881-885 rope-level state.  life is DERIVED: animTotalTicks + 8. */
  w->life   = animTotalTicks + SPAWN_LIFE_EXTRA;         /* L881 */
  w->active = 1;                                         /* L881 */
  w->tick   = 0;                                         /* L881 */
  w->step   = SPAWN_STEP_ATTACK;                         /* L882: 2 */
  w->unk88  = 0;                                         /* L882 */
  w->unk8C  = SPAWN_UNK8C_INIT;                           /* L882: 0x500 */
  w->unk84  = 0;                                         /* L882 */
  w->aim    = 0;                                         /* L882 */
  w->unkA6  = 0;                                         /* L882 */
  for (i = 0; i < SPAWN_SEGMENTS; i++) {
    w->flameSpawned[i]  = 0;                             /* L884 fill(false) */
    w->brandishArmed[i] = 0;                             /* L885 fill(0) */
  }
}
