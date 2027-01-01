/* step1_exact.c - Brandish step-1 float stepper (T09). See step1_exact.h
 * for the exactness contract and engine.js line citations.
 *
 * Source: hud-demo/runtime/engine.js, ranges L207, L507-511, L2260-2269,
 * L2323-2387, L2399-2425, L2438-2462, L2488-2500, L2574-2578, L2591-2596,
 * L8039-8074. No engine.js code was executed to author this file; all values
 * are transcribed and cited in the header.
 */

#include "step1_exact.h"

#include <math.h>

/* Math.PI (double) — the exact operand of engine.js:8039-8040/1311-1312. */
#define STEP1_PI 3.14159265358979323846

/* WHIP_AIM_VEL, engine.js:2591-2594 (D_80155AE4). All nine rows are exact
 * binary fractions (halves/eighths), so the double literals are bit-exact.
 * Native assignment is vy = entry[0], vx = entry[1] (engine.js:2380-2381). */
static const double kStep1AimVel[9][2] = {
  { 0.0,    0.0  }, /* [0] neutral (unused by the impulse branch) */
  { -2.5,   0.0  }, /* [1] */
  { -0.125, 2.0  }, /* [2] */
  { -0.125, -2.0 }, /* [3] */
  { 0.5,    0.0  }, /* [4] */
  { -2.0,   1.5  }, /* [5] */
  { -2.0,   -1.5 }, /* [6] */
  { 0.5,    1.5  }, /* [7] */
  { 0.5,    -1.5 }  /* [8] */
};

/* RV_RATAN_DIFF_HEX, engine.js:8044-8045: 128 bytes / 256 hex chars, low
 * bit first. RV_RATAN_TBL[0]=0 and T[i+1]=T[i]+bit(i) (engine.js:8046-8053)
 * produce the 1025-entry live ratan table used by engine.js:8060-8074.
 * T02 proves this table is diff-0 identical to AGUNEA_ATAN (engine.js:1315-
 * 1317), so the neutral pull here matches the decomp too. */
static const char kStep1RatanDiffHex[] =
  "6b5bdbdad6b6b6b6b5adad6d6d6d6b6b6b6b6b6b6b6d6dadadb5b6d65a6b6badb55a6badd55aabb55aad56abd56ad56ad5aa55ad6a55ab6a55d5aaaa56555555d5aaaaaa2a55555555a5aa2a5595aa5255aa54a54a954aa54aa5522a95522aa5944a2925a5949252524a4a4a4a52929294242549529224499224499224499244";

static double    s_step1_ratan[STEP1_RATAN_ENTRIES];
static int       s_step1_ratan_ready = 0;

static int step1_hex_nibble(char c)
{
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return (c - 'a') + 10;
  if (c >= 'A' && c <= 'F') return (c - 'A') + 10;
  return 0;
}

static void step1_build_ratan(void)
{
  int i;
  if (s_step1_ratan_ready) return;
  s_step1_ratan[0] = 0.0;
  for (i = 0; i < 1024; ++i) {
    int byte = step1_hex_nibble(kStep1RatanDiffHex[(i >> 3) * 2]) * 16
             + step1_hex_nibble(kStep1RatanDiffHex[(i >> 3) * 2 + 1]);
    s_step1_ratan[i + 1] = s_step1_ratan[i] + ((byte >> (i & 7)) & 1);
  }
  s_step1_ratan_ready = 1;
}

void Step1_Init(Step1Whip *w)
{
  int i;
  if (!w) return;
  for (i = 0; i < STEP1_NSEG; ++i) {
    Step1Seg *s = &w->seg[i];
    s->x = s->y = 0.0;
    s->vx = s->vy = 0.0;
    s->px = s->py = 0.0;
    s->fx = s->fy = 0;
    s->pfx = s->pfy = 0;
    s->hit = 0;
  }
  w->unk84 = 0;
  w->unkA6 = 0;
  w->unk8C = 0;       /* (0 || 0x600)/256 == 6 px default, engine.js:2419 */
  w->unk88 = 0;
  w->aim = 0;
  w->life = 0;
  w->tick = 0;
  w->active = 0;
  w->step = 0;
  w->sfxRattle = 0;
}

int Step1_IsStep1(const Step1Whip *w, const Step1Player *p)
{
  if (!w || !p) return 0;
  return (p->unk46 == 2 || w->step == 1);
}

void Step1_Head(Step1Whip *w)
{
  if (!w) return;
  w->tick++;                               /* engine.js:2267 */
  if (w->unkA6 > 0) w->unkA6--;            /* engine.js:2269 */
}

double Step1_RadiusPx(const Step1Whip *w)
{
  int q8 = (w && w->unk8C) ? w->unk8C : STEP1_RADIUS_DEFAULT_Q8;
  return (double)q8 / 256.0;               /* engine.js:2419 */
}

double Step1_MathRound(double v)
{
  /* JS Math.round (engine.js:8039/2402) is floor(v+0.5), including the
   * negative-half ties that C round() would send the other way. */
  return floor(v + 0.5);
}

int32_t Step1_RoundQ16(double x)
{
  return (int32_t)Step1_MathRound(x * STEP1_Q16);
}

int32_t Step1_Rcos(int32_t a)
{
  double v;
  a &= 0xFFF;                              /* engine.js:8039 */
  v = cos(((double)a * STEP1_PI * 2.0) / 4096.0) * 4096.0;
  return (int32_t)Step1_MathRound(v);
}

int32_t Step1_Rsin(int32_t a)
{
  double v;
  a &= 0xFFF;                              /* engine.js:8040 */
  v = sin(((double)a * STEP1_PI * 2.0) / 4096.0) * 4096.0;
  return (int32_t)Step1_MathRound(v);
}

int32_t Step1_Ratan2(double y, double x)
{
  /* Live ratan2F, engine.js:8060-8074 (RV_RATAN_TBL variant).
   * Inputs here are world-space doubles (ny-sj.y, nx-sj.x); only their
   * ratio/sign matter, which is why the live variant uses double division
   * rather than the dead L1318 variant's int32 `(a << 10)`. */
  int flag0, flag1;
  double dx, dy, ret;
  int32_t lookup;

  step1_build_ratan();
  flag0 = (x < 0.0);                       /* engine.js:8061 */
  flag1 = (y < 0.0);
  dx = flag1 ? -y : y;                     /* engine.js:8062 |y| */
  dy = flag0 ? -x : x;                     /*            |x| */
  if (dx == 0.0 && dy == 0.0) return 0;   /* engine.js:8063 */
  if (dx < dy) {
    lookup = (int32_t)(dx * 1024.0 / dy); /* Math.trunc; both >= 0 */
    ret = s_step1_ratan[lookup];           /* engine.js:8066-8067 */
  } else {
    lookup = (int32_t)(dy * 1024.0 / dx);
    ret = 0x400 - s_step1_ratan[lookup];   /* engine.js:8069-8070 */
  }
  if (flag0) ret = 0x800 - ret;            /* engine.js:8072 */
  if (flag1) ret = -ret;                   /* engine.js:8073 */
  return (int32_t)ret;
}

void Step1_NeutralTarget(const Step1Player *p, double *nx, double *ny)
{
  /* engine.js:2369-2370: stand-table aim point for s0 == 0. */
  if (!p) return;
  if (nx) *nx = p->x + (double)(p->facing < 0 ? STEP1_STAND_X_L0
                                             : STEP1_STAND_X_R0);
  if (ny) *ny = p->y + (double)STEP1_STAND_Y0;
}

void Step1_VelocityUpdate(Step1Whip *w, const Step1Player *p, int s0)
{
  int j;

  if (!w || !p) return;
  w->aim = s0;                             /* engine.js:2330 D_80175080 */

  /* engine.js:2348-2358: countdown-with-zero-on-expiry vs 3/4 drag. */
  if (w->unk84 > 0) {
    if (--w->unk84 == 0) {
      for (j = 0; j < STEP1_NSEG; ++j) {
        Step1Seg *s = &w->seg[j];
        if (s->vy < 0.0) s->vy = 0.0;       /* engine.js:2352 */
        s->vx = 0.0;                        /* engine.js:2353 */
      }
    }
  } else {
    for (j = 0; j < STEP1_NSEG; ++j)
      w->seg[j].vx *= STEP1_DRAG;           /* engine.js:2357 */
  }

  /* engine.js:2359-2386: impulse iff unk88 != s0. */
  if (w->unk88 != s0) {
    if (w->unkA6 == 0) {                    /* engine.js:2362 */
      w->sfxRattle++;                       /* stub for S(...,0x602) L2363 */
      w->unkA6 = STEP1_RATTLE_RELOAD;       /* engine.js:2364 */
    }
    if (s0 == 0) {
      /* Neutral: ratan2 0x80 pull toward STAND[0], ALL EIGHT segments,
       * engine.js:2366-2376. */
      double nx, ny;
      Step1_NeutralTarget(p, &nx, &ny);
      for (j = 0; j < STEP1_NSEG; ++j) {
        Step1Seg *s = &w->seg[j];
        double angle = (double)Step1_Ratan2(-(ny - s->y), nx - s->x);
        /* (0x80 * rcos) / 16 / 65536, left-associative, engine.js:2374-2375 */
        s->vx = ((double)STEP1_PULL_SPEED * (double)Step1_Rcos((int32_t)angle))
                / 16.0 / 65536.0;
        s->vy = -((double)STEP1_PULL_SPEED * (double)Step1_Rsin((int32_t)angle))
                / 16.0 / 65536.0;
      }
    } else if (s0 >= 1 && s0 <= 8) {
      /* engine.js:2377-2382: vy=entry[0], vx=entry[1]. s0 outside 0..8 has
       * no native row; the guard is a documented safety net, not a rule. */
      const double *imp = kStep1AimVel[s0];
      for (j = 0; j < STEP1_NSEG; ++j) {
        w->seg[j].vy = imp[0];
        w->seg[j].vx = imp[1];
      }
    }
    w->unk84 = STEP1_IMPULSE_TICKS;         /* engine.js:2384 */
    w->unk88 = s0;                          /* engine.js:2385 */
  }
}

void Step1_StepSeg(Step1Seg *s, const Step1Seg *parent, double radiusPx)
{
  double startX, startY, dispX, dispY, sp44, sp40;
  double dx, dy, d;

  if (!s || !parent) return;

  /* engine.js:2406-2409. px/py take the START position; disp is from the
   * previous tick's stored px/py, computed before the write. */
  startX = s->x;
  startY = s->y;
  dispX = s->x - s->px;
  dispY = s->y - s->py;
  s->px = startX;
  s->py = startY;
  sp44 = dispX;
  sp40 = dispY;

  /* THREE SEQUENTIAL ifs, not else-if — engine.js:2410-2412. With vy<0 the
   * first and third both fire; the 13/16 branch wins over 15/16. */
  if (s->vy < 0.5) {
    s->x += sp44;
    s->y += sp40;
  }
  if (s->vy >= 0.5 && s->vy < 1.25) {
    s->x += (sp44 * 15.0) / 16.0;
    s->y += (sp40 * 15.0) / 16.0;
  }
  if (s->vy >= 1.25 || s->vy < 0.0) {
    s->x += (sp44 * 13.0) / 16.0;
    s->y += (sp40 * 13.0) / 16.0;
  }

  /* Gravity AFTER scaling, engine.js:2413. */
  if (s->vy < 8.0) s->vy += STEP1_GRAVITY;

  /* engine.js:2414-2415. */
  s->x += s->vx;
  s->y += s->vy;

  /* Native radius clamp, engine.js:2416-2423. parent was stepped earlier in
   * the loop, so it is the NEW parent position. */
  dx = s->x - parent->x;
  dy = s->y - parent->y;
  d = hypot(dx, dy);
  if (d > radiusPx && d > STEP1_MIN_D) {
    s->x = parent->x + (dx / d) * radiusPx;
    s->y = parent->y + (dy / d) * radiusPx;
  }

  /* Q16 store BEFORE the 8px max-clamp — engine.js:2424-2425. */
  s->fx  = Step1_RoundQ16(s->x);
  s->fy  = Step1_RoundQ16(s->y);
  s->pfx = Step1_RoundQ16(s->px);
  s->pfy = Step1_RoundQ16(s->py);
}

void Step1_ChainClamp(Step1Seg *s, const Step1Seg *prev, int i, int facing)
{
  double dx, dy, d;

  if (!s || !prev) return;
  /* engine.js:2440-2462. Step1 in this TU only calls this for i=1..7, so the
   * min-length else-branch is preserved as dead code verbatim. */
  dx = s->x - prev->x;
  dy = s->y - prev->y;
  d = hypot(dx, dy);
  if (d > STEP1_SEG_LEN && d > STEP1_MIN_D) {
    s->x = prev->x + (dx / d) * STEP1_SEG_LEN;
    s->y = prev->y + (dy / d) * STEP1_SEG_LEN;
  } else if (i > 7 && d < STEP1_SEG_LEN) {
    /* DEAD here, kept for fidelity: engine.js:2447-2461. */
    double ux, uy;
    if (d > 0.5) {
      ux = dx / d;
      uy = dy / d;
    } else {
      double mvx = prev->x - prev->px;
      double mvy = prev->y - prev->py;
      double md = hypot(mvx, mvy);
      if (md > 0.5) {
        ux = mvx / md;
        uy = mvy / md;
      } else {
        ux = (double)facing;
        uy = 0.0;
      }
    }
    s->x = prev->x + ux * STEP1_SEG_LEN;
    s->y = prev->y + uy * STEP1_SEG_LEN;
  }
  /* NOTE: engine.js does not refresh fx/fy here; the stored Q16 values are
   * from the radius clamp in Step1_StepSeg. Do not recompute. */
}

void Step1_Midpoint(Step1Seg *dst, const Step1Seg *a, const Step1Seg *b)
{
  if (!dst || !a || !b) return;
  /* engine.js:2428-2436: a = segs[i-8], b = segs[i-7]. */
  dst->x  = (a->x  + b->x)  / 2.0;
  dst->y  = (a->y  + b->y)  / 2.0;
  dst->fx = (a->fx + b->fx) >> 1;          /* arithmetic shift on Q16 ints */
  dst->fy = (a->fy + b->fy) >> 1;
  dst->pfx = dst->fx;
  dst->pfy = dst->fy;
  dst->vx = 0.0;
  dst->vy = 0.0;
}

void Step1_Tick(Step1Whip *w, const Step1Player *p, int s0,
                double aimX, double aimY)
{
  int i;
  double radiusPx;

  if (!w || !p) return;

  /* Velocity update / impulse block, engine.js:2326-2387. */
  Step1_VelocityUpdate(w, p, s0);

  /* Segment 0 snaps to the aim target, engine.js:2399-2403. px/py are
   * deliberately NOT written here (matches engine.js:2402-2403). */
  {
    Step1Seg *s = &w->seg[0];
    s->x = aimX;
    s->y = aimY;
    s->vx = 0.0;
    s->vy = 0.0;
    s->fx  = Step1_RoundQ16(s->x);
    s->fy  = Step1_RoundQ16(s->y);
    s->pfx = s->fx;
    s->pfy = s->fy;
  }

  /* Chain segments 1..7, engine.js:2404-2425 + 2438-2462. Native radius
   * clamp is applied before the 8px max-clamp, and parents are sequential. */
  radiusPx = Step1_RadiusPx(w);
  for (i = 1; i < STEP1_NSEG; ++i) {
    Step1_StepSeg(&w->seg[i], &w->seg[i - 1], radiusPx);
    Step1_ChainClamp(&w->seg[i], &w->seg[i - 1], i, p->facing);
  }

  /* Life clamp, engine.js:2488-2500. No retract tail. */
  if (p->unk46 == 0) {                     /* engine.js:2491-2493 */
    w->active = 0;
    return;
  }
  if (p->unk46 == 2) {
    if (w->life < 1) w->life = 1;          /* engine.js:2495 hold */
  } else {
    w->life--;                             /* engine.js:2497 */
    if (w->life <= 0) {
      w->active = 0;                       /* engine.js:2498 */
    }
  }
}

void Step1_TickStandalone(Step1Whip *w, const Step1Player *p, int s0,
                          double aimX, double aimY)
{
  Step1_Head(w);
  Step1_Tick(w, p, s0, aimX, aimY);
}
