/* rich_cross_normal.h - normal Cross (PL_W 4, BP2 -> ENT_CROSS 3), SMW port.
 *
 * Self-contained game + render module (single TU rich_cross_normal.c).
 * Later integration wires the fixed interface below into rich_subweapon.c;
 * this wave changes no shared file.  Spec: reports/research_w6_cross_gc.md
 * SS1/SS2.1-SS2.7 as corrected by reports/verify_w6_cross_gc.md C1-C33
 * (normal-relevant corrections applied; Grand Cross crash 12 is a separate
 * module and is NOT implemented here).
 *
 * Behaviour (session19 engine.js updateCross/crossStep/crossStep5 in Q16):
 *   - BP2 delay 8 / origin 3 (follow player, cancel on stun).  With T =
 *     tick of out->spawn_subweapon==4 (verify #11): BP2 decrements on T,
 *     the root spawns at end of T+7 at that tick's player position
 *     (facing frozen at T), first moves T+8.  Facing for vx/catch/edge is
 *     the captured throw facing, never live facing.
 *   - Spawn: angle 0xC00, vx = dir*3.5625, vy = 0, y -= 8, box 16x16
 *     (half 8), hitboxState 2, step 1, crossCount 0, SFX 0x69F at spawn.
 *   - Steps (verify #9 distances): step 1/2 share one body (step1 promotes
 *     to 2 iff out->anim_step==1, then the body still runs that tick;
 *     angle-=0x80, x+=vx, vx-=dir/16; |vx|<0.75 -> step 2 if still step 1
 *     else step 3; 46 moves, +99.1875px).  Step 3 double spin -0x100, same
 *     move/decay, |vx|>0.75 -> step 4 (24 moves).  Step 4 decays first,
 *     |vx|>2.5 -> step 5 and falls through same tick (28 ticks; step-5
 *     entry at +50.3125px, vx frozen at -dir*2.5625).  Step 5 tests first
 *     (catch: live hurtbox |dx|<halfW+8 && |dy|<halfH+8; far edge vs
 *     captured dir: dir>0 && screenX<-0x20, or dir<0 && screenX>0x120) ->
 *     step 7, timer 0x20; else angle-=0x80, x+=vx, velocity frozen.
 *     Step 7 (session19 has no step 6 phase): --timer<=0 dies before any
 *     history write; else hitboxState=0, x+=vx, angle frozen.  No wall /
 *     solid collision anywhere: the cross passes through geometry.
 *   - History ring: 64 Q16 world pairs, zero-initialised at spawn, never
 *     seeded, written every live update (incl. the catch/offscreen tick,
 *     verify #12 session behaviour, and step-7 drift), skipped on the
 *     death tick.  BP5 trails (delay 4, cycle 4, params 0..3) each start
 *     at angle 0xC00 with own ring index 0 and replay the ring; on parent
 *     step 7 they switch to step 2 with timer (param+1)*4 and decrement
 *     on that same tick (session winner, SS3.3).
 *   - Cadence (steps 2..5 after the body, crossCount&0xF): 1/6/11 queue
 *     BP3 sparks (3, cycle 2, children at queue+1/+3/+5; jitter draws
 *     x then y, vy=+0.5, life 12, draw b0=(age/2)%6, 12px b0<3 / 8px b0>=3
 *     - dwOverride/dhOverride honoured, SNES renders the full 16-group);
 *     4/8/12 queue BP4 embers (1 draw, vy=0.5+(draw&0xFFF)/65536, life
 *     31, ZERO pixels - session19 placeholder, SS3.3; no draw entries).
 *   - Damage (root only): 16x16 box at (x,y), hitboxState 2 until step 7
 *     body clears it, per-attacker invuln 32 (nfi; verify #1 session
 *     wins - beam 24 is Grand Cross), containers before the invuln gate.
 *     Attack 40 is table data, moot live (one-hit SMW sprites).
 *     rich_fsm_projectile_end(fsm,4) fires exactly once per throw on
 *     EVERY exit path: step-7 expiry, BP2 stun-cancel (verify #3 - no
 *     root ever spawns yet the FSM counted the throw), and defensive
 *     pool-full/saturation cancels.  Normal cross never sets pl_t3
 *     (verify #29; that is Grand Cross only).
 *   - Tick order (verify #2): updates+hits (reverse birth order, invuln--
 *     first, hit test right after each root) -> spawn acceptance (grunt
 *     RNG draw + BP2 enqueue; ONE draw, success only, SS2.7) -> factory
 *     pass (reverse creation order; entity-created factories skip their
 *     creation tick, player-created BP2 decrements on T).  Newborns
 *     never update on their spawn tick.
 *
 * Render plan (best-effort under the verify #5 VRAM ledger):
 *   - Art: cross_frames[25]/cross_tiles[44]/cross_pal[2] (0x1B0 bright /
 *     0x1B1 dim).  Oracle rotates the bright bake by pr.angle (poses 2-8
 *     are the native shine cycle, unused by the oracle draw, SS3.3 -
 *     residual), so root/trail are rotated at upload time: decode the
 *     24x24 bright (frame 0) / trail (frame 9) groups, nearest-neighbour
 *     rotate into a 32x32 frame (4x 16x16 quadrants), quantised root 16
 *     steps (22.5 deg spacing, max error 11.25 deg - verify #8) / trail
 *     8 steps (max error 22.5 deg).  Blank quadrants need no home/entry.
 *   - VRAM: per-frame STREAMED homes borrowed from Agunea's 100-cell
 *     window + line cell (Axe precedent), slot >= RICH_SUB_HOME_FIRST
 *     (0x52), bank-1 HUD cells 61-63 (slots 0x1EA..0x1FF) never issued,
 *     stream cap 40 distinct cells/frame (verify #5/#6 of the ledger
 *     corrections: the full rotated set cannot be resident - stream and
 *     limit instead, drop deterministically).  Arbitration: this module
 *     emits/uploads ONLY on frames where RichAgDraw_LastEntries()==0
 *     (no suppression needed, unlike Rebound); integration MUST keep
 *     gating the Agunea upload to AgEntries>0 (the staging host already
 *     does) or Agunea uploads would clobber the borrowed cells.
 *   - OAM: low pool 0..63 via RichOam_AllocLow/RichOam_WriteEx.  4-root
 *     worst case is ~104 wanted entries (verify #7): drop order is
 *     roots (atomic per root over stream cells) > trails newest-first >
 *     sparks; offscreen groups are culled silently (Agunea rule).
 *   - Palette: RichPal_Register only while live/emitting, logical 4 =
 *     cross_pal[0] bright prio 10 (root bright phase ((tick>>1)&1)==1;
 *     sparks), logical 5 = cross_pal[1] dim prio 11 (root dim phase
 *     incl. step 7; all trails - approximates native 50% alpha; see .c).
 *     Ids 4/5 avoid ghost ids 3/6/7
 *     (never claimed, so no ghost recolour); the HUD icon scans used
 *     SotN ids and takes the first unused preferred id at prio 13, so
 *     cross on 4/5 only demotes the HUD choice, never collides.
 *   - Containers: no RichSub_BreakBlocksInRect exists in staging yet
 *     (verify #16 proposes it for integration); until then the root
 *     samples RichSub_HitBlock on a 3x3 grid over its 16x16 box before
 *     the invuln gate, tile-deduped per tick.  Integration may swap this
 *     for the shared helper without changing semantics.
 *   - Hurt halves: no rich_fsm_hurt_box_q16 accessor exists in staging
 *     (research SS4.7 proposes adding one); the catch test derives
 *     halfW/halfH from the same rich_hurt[] row rich_fsm_hurt_center_q16
 *     uses, centre from that helper.  Swap for the accessor when added.
 *
 * RNG: self-contained BIOS-LCG copy (state = state*0x41C64E6D + 0x3039,
 * seed 1 at Reset; return (state>>16)&0x7FFF), own per-family stream
 * (Agunea precedent).  Draw order: grunt %6 at accepted throw, then in
 * factory-pass order per spark x/y (2 draws) and ember (1 draw); pool-
 * full spark/ember drops still consume their draws (stream sync).
 * Mixed-weapon sequences may diverge from the shared session19 stream.
 *
 * SFX ids played: 0x69F spawn (NOT yet loaded - integration must add it
 * to richter_sfx.c, bumping RICH_SFX_IDS 17->18, and ship
 * sfx/sfx_0x69F.wav from out/session19/assets/sfx_samples; until then
 * RichSfxPlay(0x69F) is a silent no-op) and throw grunts 0x6F9/0x6FA/
 * 0x6FB buckets 0-2 (already loaded).  0x701 belongs to Grand Cross
 * activation (crash module), not normal Cross.
 *
 * Integration contract (later step; this file changes nothing shared):
 *   1. RichSub_Reset:  + RichCrossN_Reset();
 *   2. RichSub_Tick:   + RichCrossN_Tick(fsm, out, (uint32_t)fsm->tick)
 *      every tick (unconditional - equip can change mid-flight, verify
 *      #17); EXCLUDE plw==4 from the legacy RichSubPend/generic-bolt
 *      path (its delay-8 bolt spawns+moves at T+8, wrong origin).
 *   3. RichSub_Draw:   RichAgDraw_Frame(...) FIRST, then
 *      RichCrossN_Draw();
 *   4. RichSub_Upload: keep the AgEntries>0 Agunea gate, then
 *      RichCrossN_Upload();
 *   5. RichSub_OnSubweaponAttempt: may forward plw==4 to
 *      RichCrossN_OnAttempt() (no-op marker; grunt is success-only).
 *   6. RichSub_LiveCount: + RichCrossN_Count();
 */
#ifndef RICH_CROSS_NORMAL_H
#define RICH_CROSS_NORMAL_H

#include <stdint.h>
#include "richter_fsm.h"

#define RICH_CROSS_N_PLW            4u
#define RICH_CROSS_N_BP             2u    /* BP2 root, BP3 spark, BP4 ember, BP5 trail */
#define RICH_CROSS_N_CHAIN          4u    /* chainLimit (FSM projectile_live[4]) */
#define RICH_CROSS_N_NFI            32u   /* per-attacker invulnerability frames */
#define RICH_CROSS_N_ATTACK         40    /* subweapons row 4 (table data only) */
#define RICH_CROSS_N_HALF           8     /* root box half extent (16x16) */
#define RICH_CROSS_N_DELAY          8u    /* BP2 timerDelay */
#define RICH_CROSS_N_MAX_ROOTS      8     /* physical pool (chain 4 + headroom) */
#define RICH_CROSS_N_MAX_TRAILS     32
#define RICH_CROSS_N_MAX_SPARKS     48
#define RICH_CROSS_N_MAX_EMBERS     32
#define RICH_CROSS_N_MAX_FACT       32
#define RICH_CROSS_N_STREAM_CELLS   40    /* per-frame distinct VRAM homes cap */

/* Q16 motion constants - all dyadic exact. */
#define RICH_CROSS_N_VX0_Q16        233472  /* 3.5625 px/tick = 57/16 */
#define RICH_CROSS_N_AX_Q16         4096    /* 1/16 px/tick^2 (times captured dir) */
#define RICH_CROSS_N_THRESH_LO_Q16  49152   /* 0.75 */
#define RICH_CROSS_N_THRESH_HI_Q16  163840  /* 2.5 */
#define RICH_CROSS_N_SPARK_VY_Q16   32768   /* 0.5 px/tick */
#define RICH_CROSS_N_ANGLE0         0xC00u
#define RICH_CROSS_N_SPIN1          0x80u   /* steps 1/2/4/5, trails */
#define RICH_CROSS_N_SPIN3          0x100u  /* step 3 double spin */
#define RICH_CROSS_N_STEP7_TICKS    0x20

/* SFX ids (SFXREF).  0x69F needs integration loading (see header). */
#define RICH_CROSS_N_SFX_SPAWN      0x69Fu
#define RICH_CROSS_N_SFX_VO_A       0x6F9u
#define RICH_CROSS_N_SFX_VO_B       0x6FAu
#define RICH_CROSS_N_SFX_VO_C       0x6FBu

#ifdef RICHTER_PORT

/* Clear all state (roots incl. zeroed rings, trails, sparks, embers,
 * factories, RNG seed 1, stream map, rotation cache).  Call from
 * RichSub_Reset.  Never calls rich_fsm_projectile_end (FSM reset
 * separately). */
void RichCrossN_Reset(void);

/* Advance one gameplay tick.  Call every tick after rich_fsm_step with
 * that tick's fsm/out and tick = fsm->tick.  Detects the throw via the
 * one-tick out->spawn_subweapon==4 event. */
void RichCrossN_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick);

/* Emit this frame's cross OAM entries (low pool) and lazily register
 * palette ids 4/5.  MUST be called after RichAgDraw_Frame: emits and
 * registers nothing while RichAgDraw_LastEntries() > 0. */
void RichCrossN_Draw(void);

/* Upload this frame's streamed cross tiles to borrowed homes.
 * No-op unless RichCrossN_Draw ran this frame and allocated cells.
 * Call from RichSub_Upload (mode-20 only at the smw_rtl.c call site). */
void RichCrossN_Upload(void);

/* Live (spawned, non-pending) root count.  Pendings excluded. */
int RichCrossN_Count(void);

/* Pre-guard attempt marker (PLW4).  Intentionally draws NO RNG and
 * plays nothing: the cross grunt draw is post-guard, success only
 * (session19 SS2.7), taken in RichCrossN_Tick at the spawn event. */
void RichCrossN_OnAttempt(void);

/* Diagnostics from the last RichCrossN_Draw (0 before the first). */
int RichCrossN_LastEntries(void);
int RichCrossN_LastDropped(void);

#endif /* RICHTER_PORT */
#endif /* RICH_CROSS_NORMAL_H */
