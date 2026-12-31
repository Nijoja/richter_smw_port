/* rich_vibhuti_normal.h - Vibhuti normal (PLW 8 / BP49 -> E43) for the
 * Richter-in-SMW subweapon port. Worker deliverable: normal behaviour only
 * (12 shards, carrier damage box, 128-tick life). Crash E46/E47 (sparks +
 * clouds) is a separate module; nothing here owns PLW 8 crash.
 *
 * Sources (see reports/research_w11_vibhuti.md + verify_w11_vibhuti.md):
 *  - Native E43: DEC ric/2F8E8.c:300-439; session19 engine.js:8351-8449.
 *  - BP49 delay 8 + FOLLOW_PLAYER factory, created-tick decrement =>
 *    step 0 at throw+7; first step-1 tick throw+8; timer 0x80 decremented
 *    to 0 (dead, no shard loop/hit test) at throw+135; 127 movement ticks.
 *  - 12 shards, 24 interleaved BIOS-LCG draws at step 0 (angle,temp per
 *    shard), velocity formula transcribed verbatim (verify C1: ignore the
 *    research narrative bound; vx_pre ~[+1.02,+1.79] px/t before the
 *    captured-facing flip, vy0 ~[-0.53,-0.10] px/t).
 *  - Facing split: spawn offset +-13 (and probe temp sign uses CAPTURED
 *    facing, see below) - offset uses LIVE facing at the step-0 tick,
 *    vx flip + step-1 SIDE probe sign use facing CAPTURED at throw
 *    (factory facingLeft frozen at creation).
 *  - Gravity 12/128 (6144 Q16) per tick, vy cap 4 px/t (262144 Q16),
 *    applied AFTER posY += vy, probe only while vy > 0 (ceiling
 *    pass-through quirk preserved).
 *  - SIDE probe: vx := 0, position NOT reverted (shard stays embedded).
 *    SOLID probe on stick: posY += (unk18 - (i%3+1)) << 16, w=h=3.
 *  - Carrier box teleports each step-1 tick to shard (timer & 7):
 *    centre = carrier hi (lo preserved from spawn), half extents +-4
 *    (0 when that shard is hidden at carrier-assignment time),
 *    hitboxOffY = flying ? 0 : -6. Hit test runs AFTER the update,
 *    never on the step-0 tick, never on the timer-death tick, never
 *    when culled that tick. Per-normal invuln nFI = 10, decremented at
 *    the top of the normal's turn (before its step-1 update).
 *  - Hit-hide (native D1, verify-settled): a hit sets this module's own
 *    hitFlags consumed on the NEXT tick's step 1 (hide shard
 *    (timer+1)&7 using the post-decrement timer), then cleared.
 *    Session19's wrapper/ent split makes this unreachable there; native
 *    2F8E8.c:425-427 is the prescribed semantics (documented delta).
 *  - Erosion: when post-decrement timer-1 == i, shard i hides. Shards
 *    11..0 hide on the last 12 movement ticks (verify C12: throw+123
 *    .. throw+134; the death tick throw+135 runs no loop).
 *  - Offscreen cull (no KEEP flag): carrier screen hi outside
 *    x>288 || x<-32 || y>256 || y<-16 (strict) after step-1 update and
 *    at spawn/step 0 (verify C8). Uses the carrier shard that tick.
 *
 * RNG: self-contained BIOS LCG copy in this module (seed 1 at Reset),
 * same recurrence as rich_agunea_game.c (state*0x41C64E6D+0x3039,
 * output (state>>16)&0x7FFF). The shared oracle stream is not reachable
 * from a fixed-interface Tick(fsm,out,tick) module, so this draws from
 * its own stream: 1 grunt draw on a successful throw event, then 24
 * draws at step 0, no draws in any step-1 body. Dual-stream divergence
 * on held-weapon switch mid-flight is the accepted Agunea-class edge
 * (research SS6); single-weapon sequences match the oracle order.
 *
 * Integration contract (fixed interface, called by the host step):
 *   RichVibhutiN_Reset()    level load / pipe / death funnel (RichSub_Reset)
 *   RichVibhutiN_Tick(fsm,out,tick) every gameplay tick after the FSM;
 *                           throw detected via out->spawn_subweapon == 8
 *                           (one tick). Legacy RichSubPend/bolt must
 *                           exclude PLW 8 (integration bypasses it).
 *   RichVibhutiN_OnAttempt()called for PLW 8 attempts if wired at all;
 *                           intentionally draws NOTHING (research SS4.1:
 *                           grunt draw only on the successful throw event
 *                           inside Tick; rejected throws draw nothing).
 *   RichVibhutiN_Draw()     after RichAgDraw_Frame in RichSub_Draw
 *                           (palette precondition, verify C13).
 *   RichVibhutiN_Upload()   after RichAgDraw_Upload in RichSub_Upload,
 *                           mode-20 only (smw_rtl.c gate), and only
 *                           while RichVibhutiN_Count() > 0.
 *   Each normal end (timer, cull, spawn cull, alloc-fail) fires exactly
 *   one rich_fsm_projectile_end(fsm, 8) so the FSM chainLimit (3)
 *   counter that was incremented at throw never wedges.
 *
 * SFX used here (all already in richter_sfx.c's id table, no new WAVs
 * needed for normal): swish 0x60C at step 0; throw grunt voices
 * 0x6F9/0x6FA/0x6FB for grunt buckets 0/1/2 only (bucket = draw % 6).
 * Crash ids 0x6FC (yell) and 0x672 (noise sweep, needs a new id-table
 * entry + sfx_0x672.wav at integration) belong to the crash module.
 */
#ifndef RICH_VIBHUTI_NORMAL_H
#define RICH_VIBHUTI_NORMAL_H

#include <stdint.h>
#include "richter_fsm.h"

#ifdef RICHTER_PORT

/* PLW / blueprint / entity / subweapon-def constants (research SS1). */
#define RICH_VIBN_PLW            8u
#define RICH_VIBN_BP             49
#define RICH_VIBN_ENTITY         43
#define RICH_VIBN_ATTACK         20
#define RICH_VIBN_ELEMENT        0x1000u
#define RICH_VIBN_STUN           4u
#define RICH_VIBN_NFI            10u
#define RICH_VIBN_CHAIN_LIMIT    3u

/* Pool: chainLimit 3 + 1 headroom (research SS4.1 MAX_NORMALS 4). Pool
 * slots cover BOTH pending (pre-step-0) and active normals, mirroring
 * the FSM projectile_live[8] count incremented at throw time. */
#define RICH_VIBN_MAX            4
#define RICH_VIBN_SHARDS         12

/* BP49 timerDelay 8; factory decrements on the creation tick, so step 0
 * runs at throw+7. Stored/derived as readyTick = throwTick + 7. */
#define RICH_VIBN_STEP0_DELAY    7u
#define RICH_VIBN_TIMER          128   /* ext.timer = 0x80 at step 0 */

/* Fixed-point shard physics (RV_FIX_* engine.js:7919-7922). */
#define RICH_VIBN_FIX_HALF       32768      /* FIX(0.5) */
#define RICH_VIBN_GRAVITY        6144       /* FIX(12/128) per tick */
#define RICH_VIBN_VY_CAP         262144     /* FIX(4) px/tick cap */

/* SFX ids played through RichSfxPlay (richter_sfx.h). */
#define RICH_VIBN_SFX_SWISH      0x60Cu
#define RICH_VIBN_SFX_GRUNT_A    0x6F9u
#define RICH_VIBN_SFX_GRUNT_B    0x6FAu
#define RICH_VIBN_SFX_GRUNT_C    0x6FBu

/* Clear all normals/pending, reseed the local RNG stream to 1, drop
 * draw/upload diagnostics. Safe before the first Tick. */
void RichVibhutiN_Reset(void);

/* Advance one gameplay tick. `tick` is the FSM/world tick for this
 * frame (fsm->tick). Detects a successful PLW 8 throw via
 * out->spawn_subweapon == 8 (one-tick event), consumes the grunt draw,
 * and schedules step 0 at tick+7 following the live player position
 * (out->x_q16/y_q16 on the step-0 tick). Existing normals update in
 * reverse birth order before the throw event; step-0 entities spawned
 * this tick get no movement and no hit test this tick. */
void RichVibhutiN_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick);

/* Emit shard OAM entries (low pool) for this rendered frame. Must run
 * after RichAgDraw_Frame so logical palette id 4 is registered (verify
 * C13); see the .c palette note. Pending normals draw nothing. */
void RichVibhutiN_Draw(void);

/* Upload the two hand-built solid shard tiles to their VRAM homes.
 * No-op while RichVibhutiN_Count() == 0. Caller (RichSub_Upload) must
 * already gate to mode 20 and run Agunea upload first. */
void RichVibhutiN_Upload(void);

/* Live normals: pending (pre-step-0) + active step-1 slots. This is
 * the upload gate and the integration live-count contributor. */
int RichVibhutiN_Count(void);

/* Attempt hook for PLW 8. Intentionally a no-op: the grunt RNG draw is
 * consumed only on a successful throw event inside RichVibhutiN_Tick
 * (research SS4.1 phase 4), never on attempts, so rejected throws draw
 * nothing and reserve no stream position. Kept in the fixed interface
 * so the host attempt dispatcher can call it unconditionally for PLW 8. */
void RichVibhutiN_OnAttempt(void);

/* Diagnostics for the integration draw probe (mirror RichAgDraw_Last*).
 * Entries/dropped are reset at the start of every RichVibhutiN_Draw. */
int RichVibhutiN_LastEntries(void);
int RichVibhutiN_LastDropped(void);

#endif /* RICHTER_PORT */
#endif /* RICH_VIBHUTI_NORMAL_H */
