/* SPDX-License-Identifier: AGPL-3.0-or-later */
/* update2_exact.h - T06: the updateWhip step-2 SHELL (loop dispatch,
 * midpoint overlays, tick/unkA6 head, life/kill tail, step-1 deferral).
 *
 * Owner files (T06, Wave 1): this header, update2_exact.c, UPDATE2_TESTS.md.
 * No build/launch/keybd/screenshot by this agent; orchestrator is sole
 * builder/tester. Nothing outside these three files is touched.
 *
 * SOURCE OF TRUTH (byte-identity per exact_tasks/INDEX.md):
 *   hud-demo/runtime/engine.js  (tasking cites out/session19/runtime/engine.js;
 *   that path does not exist in this tree - S0 of EXACT_PORT_SPEC.md).
 *
 * Lines transcribed here (all engine.js unless noted):
 *   L2260-2269  updateWhip entry + tick++/unkA6-- head
 *   L2262       if (!w.active) return
 *   L2326       step1 = (p.unk46 === 2 || w.step === 1)   [deferral gate]
 *   L2389-2391  whipPose / whipPoseTimer (caller-derived)
 *   L2392-2398  loop: !step1 && i<=7 -> whipSegStep2(s,i,w,aimFx,aimFy,
 *               pose,poseTimer,facing,world)
 *   L2426-2437  else (i>7): midpoint overlays, (a.fx+b.fx)>>1 Q16
 *   L2488-2500  life/kill: unk46==0 kill AFTER stepping, ==2 clamp>=1,
 *               else life-- / dead<=0
 *
 * SCOPE IN  : one step-2 tick of the shell above (segs 0..7 dispatched to a
 *             caller-supplied T05 seg-step function; segs 8..14 midpoints;
 *             head/tail bookkeeping; STEP1 deferral).
 * SCOPE OUT : step-1 physics/aim/velocity (L2326-2387, L2399-2425,
 *             L2440-2462), hits (L2463-2486 -> T07), flame palette/spawns
 *             (L2275-2321 -> flame agent), handAnchor/spawn (T04), RNG/trig
 *             streams (T01/T02). This TU never calls those and never reads
 *             their state except through the step-2 fields defined below.
 *
 * DESIGN NOTE - step-2/brandish boundary (EXACT_PORT_SPEC.md S1.4,
 * whip_exact_physics "brandish-agent contract"): when unk46==2 or w.step==1
 * the whole tick belongs to the brandish agent. u2_update returns U2_STEP1
 * WITHOUT touching ANY state (not even tick++/unkA6--). Under step-1 the
 * engine's life rule is the clamp (L2494-2495), which never decrements, so
 * deferral cannot age the rope out; positions are owned by the brandish
 * float physics. A partial-tick split here would risk double-applying
 * tick++, so it is deliberately NOT implemented.
 *
 * STEP-2 CALLBACK SEAM: T05 owns whipSegStep2 (L2200-2254). This TU calls
 * it through a function pointer so there is NO symbol-name/type coupling to
 * T05's harness. The orchestrator supplies T05's function (or a thin adapter
 * if T05 uses its own struct types) when it drives the fixture. See
 * UPDATE2_TESTS.md for the exact wiring contract.
 */
#ifndef UPDATE2_EXACT_H
#define UPDATE2_EXACT_H

#include <stdint.h>

/* Engine L506 WHIP_SEGMENTS (whip.json:92) = 15; engine L2394/L2467 chain
 * points are indices 0..7, midpoint overlays are 8..14 (L2427-2437). */
#define U2_SEGMENTS    15
#define U2_CHAIN_POINTS 8   /* i<=7 are real points (L2394, L2467) */

/* u2_update return codes (mirror RWX_DEAD/ALIVE/STEP1 of the reference TU). */
#define U2_DEAD   0  /* w->active == 0 after this tick (engine L2491-2499) */
#define U2_ALIVE  1  /* w->active == 1 after this tick */
#define U2_STEP1  2  /* deferral (engine L2326): NO state was touched */

/* One whip point. Field order/layout mirrors richter_whip_exact.h
 * RwWhipSeg (engine L869-877) restricted to step-2-live fields, so an
 * adapter between this TU and T05/T04 is normally a plain cast. px/py are
 * carried for struct parity but NO step-2 line reads them (L2210 reads
 * pfx/pfy only); x/y are integer px (floor of fx/fy >>16, L2206/L2253). */
typedef struct {
  int32_t  fx, fy;     /* Q16 position               (L871) */
  int32_t  pfx, pfy;   /* Q16 previous-tick start     (L872) */
  int32_t  vx, vy;     /* Q16 velocity                (L870) */
  int32_t  px, py;     /* integer px, spawn parity    (L870; unread in step 2) */
  int32_t  x, y;       /* integer px = fx/fy >> 16    (L2206, L2253) */
  uint16_t unk8C;      /* routing radius              (L876: 0x500) */
  uint8_t  hit;        /* victim latch, OUT (T07)     (L870: 0) */
} u2_seg;

/* Rope state. Mirrors richter_whip_exact.h RwWhip field-for-field; the
 * flame/brandish arrays, palette/opacity/blend (L873-875, L884-885) are OUT
 * and deliberately absent. unk88/unk8C/unk84/aim are step-1 state carried
 * unread so the layout stays complete. */
typedef struct {
  u2_seg   segs[U2_SEGMENTS];
  int32_t  life;    /* animTotalTicks+8 at spawn (L881); 28+8=36 for whip */
  int32_t  tick;    /* w.tick (L881, L2267) */
  int32_t  unkA6;   /* w.unkA6 (L882, L2269: decrement while >0) */
  int32_t  unk88;   /* step-1 aim state (L882), unread */
  int32_t  unk8C;   /* step-1 rope radius (L882), unread */
  int32_t  unk84;   /* step-1 (L882), unread */
  int32_t  aim;     /* step-1 (L882), unread */
  int32_t  step;    /* 2 at spawn (L882); ==1 forces step-1 (L2326) */
  uint8_t  active;  /* (L881) */
  uint8_t  flame;   /* frozen at spawn from poisonTimer>0 (L867), OUT */
} u2_whip;

/* Caller-supplied player snapshot, reduced to what the step-2 shell reads.
 * xq16/yq16/facing/animStep/animTime/crouchTable/flame feed T04's
 * handAnchor (L2026-2034); handFx/handFy = round(hand.x/y * 65536) (L871,
 * L2397) are precomputed by the orchestrator and are the aim for seg 0.
 * poseTimer = (ANIMS[key].steps[pose][2] - animTime) else 0 (L2389-2391).
 * unk46: 0 -> kill, 2 -> clamp/hold (deferral), else -> life-- (L2491-2499). */
typedef struct {
  int32_t  xq16, yq16;
  int32_t  facing;
  int32_t  animStep;   /* pose 0..6 (L2389) */
  int32_t  animTime;   /* (L2390) */
  int32_t  poseTimer;  /* (L2389-2391), caller-derived */
  int32_t  handFx, handFy;  /* Q16 aim = round(hand*65536) (L871/L2397) */
  int32_t  unk46;
  uint8_t  crouchTable;    /* L2027 hand-table predicate, caller-evaluated */
  uint8_t  flame;          /* (poisonTimer||0)>0 frozen at spawn (L867) */
} u2_player_snap;

/* World-owned PSX LCG context (engine world.aguneaRng, L1288/L1301-1310).
 * There is no per-rope RNG: every draw goes through the caller's shared
 * stream to preserve global call order (whip_exact_physics/RNG.md). */
typedef struct {
  uint32_t state;
} u2_rng;

/* T05 seg-step seam (engine whipSegStep2, L2200-2254). Called for i=0..7.
 * Must read w->segs[i-1] as the anchor (i>0) and fully update w->segs[i]
 * (fx/fy/pfx/pfy/vx/vy/x/y/unk8C) exactly as the engine; for i==0 it must
 * snap seg 0 to (aimFx,aimFy) and zero v (L2202-2208). `rng` is the shared
 * stream context (cast from u2_rng*); `pose`/`poseTimer`/`facing` are passed
 * through verbatim. Return value is ignored. */
typedef void (*u2_seg_step_fn)(u2_whip *w, int32_t i,
                               int32_t aimFx, int32_t aimFy,
                               int32_t pose, int32_t poseTimer,
                               int32_t facing, void *rng);

/* The single step-2 tick entry point (engine updateWhip L2260-2500, minus
 * the OUT blocks listed at the top of this file).
 *
 * Returns:
 *   U2_STEP1 - unk46==2 || w->step==1; NO field of *w was modified.
 *   U2_DEAD  - the rope was destroyed on this tick (active cleared).
 *              Caller must also clear world.whip (engine L2492/L2498).
 *   U2_ALIVE - rope survives the tick.
 *
 * Preconditions owned by the caller: w->active != 0 (else pass nothing);
 * segs 0..14 initialised by T04; handFx/handFy/poseTimer/unk46 set per tick.
 * `seg_step` must be non-NULL for a non-deferred tick.
 */
int u2_update(u2_whip *w, const u2_player_snap *snap,
              u2_seg_step_fn seg_step, void *rng);

#endif /* UPDATE2_EXACT_H */
