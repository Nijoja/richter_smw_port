/* step1_exact.h - Brandish step-1 float stepper (T09, Wave 1).
 *
 * Standalone C99 TU. Depends only on <stdint.h> (the .c additionally uses
 * <math.h>: hypot/floor/cos/sin). No allocation, no globals owned by the
 * caller, no port/SMW symbols. The orchestrator integrates by either using
 * the Step1Whip view below directly or copying the eight chain segments
 * into/out of the full 15-segment whip created by T04.
 *
 * Source of truth: hud-demo/runtime/engine.js (byte-identical to the
 * session19 engine). Every constant/statement below cites engine.js:L.
 * Wave-1 scope (T09): step1 ticks only, step1 = (p.unk46 === 2 ||
 * w.step === 1), engine.js:2326. OUT of scope: arm (T10), hits (T07),
 * flame (T16), step-2 physics (T05/T06). Midpoints i=8..14 belong to T06,
 * but T06 defers step1 untouched, so a completeness helper is included.
 *
 * ---------------------------------------------------------------------------
 * EXACTNESS CONTRACT (these are the acceptance invariants)
 * ---------------------------------------------------------------------------
 *  A. Sequential ifs, NOT else-if (engine.js:2410-2412). When s.vy < 0 the
 *     first branch (full displacement) AND the third branch (13/16) both fire;
 *     the third wins over the 15/16 branch. In C: x += disp + (disp*13.0)/16.0
 *     = disp*29/16. A collapse to else-if is a FAIL.
 *  B. Operation order is (sp * 15.0) / 16.0 and (sp * 13.0) / 16.0, i.e. the
 *     multiply happens before the divide (engine.js:2411-2412, left-assoc).
 *     sp*(15.0/16.0) is a DIFFERENT rounding and is forbidden.
 *  C. Gravity is added AFTER the three scaling ifs and only if s.vy < 8
 *     (engine.js:2413). It is not folded into the scalings.
 *  D. unk84 > 0 counts down; on the tick it reaches 0 EVERY segment has
 *     (vy < 0 ? vy = 0 : vy unchanged) and vx = 0 (engine.js:2348-2355).
 *     The else branch (vx *= 0.75) is only for unk84 == 0 (engine.js:2357).
 *     Do NOT collapse "(unk84>0)" into "(unk84>0){}" without the zeroing.
 *  E. Impulse occurs iff w.unk88 != s0 (engine.js:2359). It sets
 *     unk84 = 6, unk88 = s0 (engine.js:2384-2385) and, on an aim change,
 *     reloads the rattle timer unkA6 = 0x20 when it is 0 (engine.js:2362-2365).
 *     Note the head decrement unkA6-- happens earlier in the same tick
 *     (engine.js:2269; see Step1_Head below).
 *  E2. Neutral (s0 == 0) impulse is the ratan2 0x80 pull toward STAND[0]
 *      applied to ALL EIGHT segments unconditionally (engine.js:2366-2376),
 *      never a velocity-table read. Non-neutral reads WHIP_AIM_VEL[s0] with
 *      vy = entry[0], vx = entry[1] (engine.js:2378-2382).
 *  F. fx/fy = Math.round(x*65536) with JS half-up semantics floor(v+0.5)
 *     (engine.js:2402, 2424-2425), NOT C round() (half-away-from-zero)
 *     for negative values. Same for pfx/pfy from px/py.
 *  G. The native radius clamp (engine.js:2419-2423) uses
 *     radiusPx = (unk8C || 0x600)/256.0, hypot(dx,dy) and d > 0.001, then
 *     x = parent.x + (dx/d)*radiusPx. The separate 8px max-clamp
 *     (engine.js:2440-2462) runs AFTER fx/fy are stored and is preserved
 *     with its dead i>7 min-length else-branch. It is never deleted.
 *
 * Link the .c with -lm (hypot/floor/cos/sin).
 */

#ifndef STEP1_EXACT_H
#define STEP1_EXACT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Constants (all from engine.js) ------------------------------------- */
#define STEP1_NSEG              8      /* engine.js:2350 / 2371 / 2379 loop bound */
#define STEP1_SEG_LEN           8.0    /* WHIP_SEG_LEN engine.js:507 */
#define STEP1_GRAVITY           (0xA00 / 65536.0) /* engine.js:508 = 0.0390625 exact */
#define STEP1_Q16               65536.0 /* engine.js:2402/2424 */
#define STEP1_MIN_D             0.001   /* engine.js:2420/2444 */
#define STEP1_DRAG              0.75    /* engine.js:2357 */
#define STEP1_RADIUS_DEFAULT_Q8 0x600   /* engine.js:2368/2419/2595 */
#define STEP1_PULL_SPEED        0x80    /* engine.js:2368/2374-2375 */
#define STEP1_RATTLE_RELOAD     0x20    /* engine.js:2364 */
#define STEP1_IMPULSE_TICKS     6       /* engine.js:2384 */
#define STEP1_RATTLE_SFX        0x602   /* SFXREF.WHIP_RATTLE_A engine.js:207 */
#define STEP1_STAND_X_L0        (-15)   /* WHIP_AIM_STAND_L[0][0] engine.js:2574 */
#define STEP1_STAND_X_R0        15      /* WHIP_AIM_STAND_R_X[0] engine.js:2578 */
#define STEP1_STAND_Y0          (-4)    /* WHIP_AIM_STAND_L[0][1] engine.js:2574 */
#define STEP1_RATAN_ENTRIES     1025    /* RV_RATAN_TBL engine.js:8046-8053 */

/* ---- State views --------------------------------------------------------- */

/* One chain segment. Double x/y/vx/vy/px/py mirror engine.js:2406-2415;
 * Q16 fx/fy/pfx/pfy mirror engine.js:2402/2424-2425. `hit` is present for
 * layout parity only and is NEVER written by this TU (T07 owns it). */
typedef struct {
  double   x, y;
  double   vx, vy;
  double   px, py;
  int32_t  fx, fy;
  int32_t  pfx, pfy;
  uint8_t  hit;
} Step1Seg;

/* Self-contained view of the brandish rope state T09 mutates. unk84/unk88/
 * unkA6/unk8C are the native fields named in engine.js:2329-2385. `step`
 * participates in step1 detection (engine.js:2326). `sfxRattle` is a pure
 * counter stub for S(world, SFXREF.WHIP_RATTLE_A) at engine.js:2363. */
typedef struct {
  Step1Seg seg[STEP1_NSEG];
  int32_t  unk84;          /* impulse/rattle countdown */
  int32_t  unkA6;          /* rattle rate-limit timer (loaded with 0x20) */
  int32_t  unk8C;          /* native Q8 radius; 0 => 0x600 default */
  int32_t  unk88;          /* previous aim index (impulse gate) */
  int32_t  aim;            /* D_80175080, set = s0 every step1 tick (L2330) */
  int32_t  life;           /* engine.js:2495-2498 */
  int32_t  tick;           /* engine.js:2267 */
  uint8_t  active;         /* engine.js:2492/2498 */
  uint8_t  step;           /* 1 = brandish rope (engine.js:2326) */
  uint32_t sfxRattle;      /* stub: number of rattle SFX fires */
} Step1Whip;

/* Player fields step1 reads. Only x/y/facing/unk46 are used; the stance
 * tables are applied by T08 and arrive here as aimX/aimY. */
typedef struct {
  double  x, y;
  int32_t facing;          /* < 0 selects the left aim table */
  int32_t unk46;           /* 0 => kill, 2 => hold, else => age life */
} Step1Player;

/* ---- API ---------------------------------------------------------------- */

/* Zero-init a whip view. Leaves unk8C = 0 so Step1_RadiusPx returns the
 * 0x600/256 default (engine.js:2419); set unk8C explicitly for brandish
 * entry (T11 sets 0x600). */
void Step1_Init(Step1Whip *w);

/* step1 predicate, engine.js:2326. */
int  Step1_IsStep1(const Step1Whip *w, const Step1Player *p);

/* UpdateWhip head, engine.js:2267-2269: tick++, then if (unkA6 > 0) unkA6--.
 * The step1 path OWNS this head: T06's u2_update returns U2_STEP1 without
 * touching ANY state (including tick/unkA6), so the brandish tick must run
 * Step1_Head itself. Use Step1_TickStandalone (head + body) as the normal
 * entry point; Step1_Head + Step1_Tick is equivalent when you need to split. */
void Step1_Head(Step1Whip *w);

/* (unk8C || 0x600) / 256.0, engine.js:2419. */
double Step1_RadiusPx(const Step1Whip *w);

/* Math.round emulation: floor(v + 0.5), JS half-up for positive/negative. */
double Step1_MathRound(double v);
/* Math.round(x * 65536) -> Q16 int32, engine.js:2402/2424-2425. */
int32_t Step1_RoundQ16(double x);

/* GTE-style helpers used by the neutral rattle (engine.js:8039-8040 and
 * 8060-8074). Step1_Rcos/Rsin equal T02's Gte_Rcos/Gte_Rsin integers.
 * Step1_Ratan2 takes DOUBLE inputs (step1 world-space ratio) whereas T02's
 * Gte_Ratan2 takes int32 FIX inputs — do not substitute the latter here.
 * Kept with Step1_ prefixes so both TUs link symbol-disjoint. */
int32_t Step1_Rcos(int32_t a);   /* a &= 0xFFF; round(cos(a*2pi/4096)*4096) */
int32_t Step1_Rsin(int32_t a);
int32_t Step1_Ratan2(double y, double x); /* live RV_RATAN_TBL variant */

/* Neutral pull target = player + STAND[0] offset (engine.js:2369-2370). */
void Step1_NeutralTarget(const Step1Player *p, double *nx, double *ny);

/* Velocity-update block, engine.js:2326-2387 (excluding aim/stance target
 * derivation, which T08 supplies as aimX/aimY/s0). Sets w->aim = s0. */
void Step1_VelocityUpdate(Step1Whip *w, const Step1Player *p, int s0);

/* Float stepper for ONE chain segment i in 1..7, engine.js:2404-2425.
 * `parent` MUST already be stepped this tick (loop is sequential).
 * fx/fy/pfx/pfy are written here BEFORE the 8px max-clamp. */
void Step1_StepSeg(Step1Seg *s, const Step1Seg *parent, double radiusPx);

/* Native radius clamp (engine.js:2440-2462) applied after Step1_StepSeg.
 * i is the loop index; facing is used only by the preserved dead i>7 branch.
 * Does NOT recompute fx/fy (engine.js stores them before this block). */
void Step1_ChainClamp(Step1Seg *s, const Step1Seg *prev, int i, int facing);

/* Midpoint overlay for chain index i in 8..14, engine.js:2426-2437.
 * a = seg[i-8], b = seg[i-7]: x=(a.x+b.x)/2, y=(a.y+b.y)/2 (float draw px),
 * fx=(a.fx+b.fx)>>1, fy=(a.fy+b.fy)>>1 (arithmetic shift, Q16),
 * pfx=fx, pfy=fy, vx=vy=0. Provided for completeness because T06's u2_update
 * defers a step1 tick WITHOUT writing midpoints; call once per step1 tick for
 * i=8..14 with a full 15-segment whip view. Do NOT also run T06's midpoint
 * code on a step1 tick (double application). Step-2 ticks stay T06's. */
void Step1_Midpoint(Step1Seg *dst, const Step1Seg *a, const Step1Seg *b);

/* Step1 tick BODY only (no tick++/unkA6--): velocity update, i=0 snap,
 * i=1..7 float stepper + max-clamp, life clamp. Call this directly only if
 * Step1_Head was already run for this tick. */
void Step1_Tick(Step1Whip *w, const Step1Player *p, int s0,
                double aimX, double aimY);

/* NORMAL entry point: Step1_Head(w) then Step1_Tick(...). Use this for both
 * standalone T09 tests and integrated step1 ticks (T06 defers untouched). */
void Step1_TickStandalone(Step1Whip *w, const Step1Player *p, int s0,
                          double aimX, double aimY);

#ifdef __cplusplus
}
#endif

#endif /* STEP1_EXACT_H */
