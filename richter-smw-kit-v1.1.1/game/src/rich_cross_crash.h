/* rich_cross_crash.h - Grand Cross (crash id 12, PLW 4 crash) behaviour.
 *
 * Self-contained crash module for the Richter-in-SMW subweapon port.
 * Implements BP13 -> E13 (root/column), BP14 -> E12 (beams x6) and
 * BP34 -> E32 (particles) exactly as verified in
 * reports/research_w6_cross_gc.md + reports/verify_w6_cross_gc.md
 * (mandatory corrections applied; see the .c header for the full
 * transcription notes).  The NORMAL cross (PLW 4) is a different
 * module and is NOT implemented here.
 *
 * Native lattice (session19 engine.js, verified line-by-line):
 *   - Activation tick T (FSM one-tick out->spawn_crash == 12): voice
 *     0x701, player-created BP13 (delay 0) spawns the root the same
 *     tick and its step 0 runs on the spawn frame (SFX 0x6DF then
 *     0x636).  Column: posY.hi forced 120, posX.hi = playerScreenX
 *     every tick (column tracks the player horizontally).
 *   - Root step 1: 38 ticks (unk7E += 3 -> 114, unk82 += 6 -> 228);
 *     on the tick (unk7E & 0xFF) >= 0x70 it queues BP14 (6 beams,
 *     cycle 24t) then BP34 (particles) and enters step 2.
 *   - Root step 2: 43-44 ticks (odd-tick increments unk7C += 1,
 *     unk80 += 2; unk80 >= 0x2C at 45 ends it, unk84 = 0x80).
 *   - Root step 3: 128 ticks (--unk84); at 0, SFX 0x62F, step 4.
 *   - Root step 4: 31-41 ticks stationary (inc =
 *     trunc(3*(|posX-128|+128)/112) in 3..6, unk7C += inc); when the
 *     clamped right-left > 0xF8 the root dies (return before the
 *     tail: no crash-lock refresh that tick) and this module calls
 *     rich_fsm_crash_latch(fsm) exactly once.  Total life
 *     1+38+(43|44)+128+(31..41) = 241-252 ticks (verify correction
 *     10; centre ~245).  RichCrossC_Tick runs after rich_fsm_step,
 *     so the latch set on the death tick is picked up by the FSM
 *     latch_at_tick_start snapshot the NEXT tick and the crash lock
 *     releases then.  Integration MUST zero kCrashTicks[12] (=245)
 *     and kCrashLatch[12] so the only latch is this module's.
 *   - Beams: entity-created BP14 misses the queue tick's factory
 *     pass, so beams spawn at queue+1+24k (k=0..5), step 0 on the
 *     spawn tick (posY.hi = 352, velY = -6, SFX 0x661, no motion),
 *     first update the next tick; die when posY.hi < -64 (~68
 *     updates, <=3 concurrent).  Factory spawn position is frozen
 *     at QUEUE time in world coords (verify correction 25).
 *   - Particles: BP34 spawns the single E32 entity the tick after
 *     the queue tick; step 0 sets timer 192 and returns; per tick
 *     --timer==0 dies, activations (timer>8 && !(timer&3)) draw RNG
 *     in the order temp -> g0 -> g1; slot life ~12 ticks, so ~3
 *     slots are concurrently active (verify correction 32).
 *   - Tick order inside Tick (verify correction 2, session19
 *     order): updates+hits of pre-existing entities -> spawn
 *     acceptance (voice + BP13 queue) -> factory pass.  GC step 0s
 *     still run on their spawn frame inside the factory pass.
 *     Tick parity for step 2 / particle b0 uses the tick argument
 *     (integration passes fsm->tick, the session world.tick).
 *   - Damage (per-attacker invuln, session19): root box halfW =
 *     hitboxWidth (unk7C, or (right-left)>>1 in step 4), halfH =
 *     (int16)unk7E, centre (posX.hi+hitboxOffX, 120), nFI 32; no
 *     damage in steps 0-1 (width 0).  Beam box 24x160 (half
 *     12x80) centred on the projected origin, nFI **32** (verify
 *     correction 1: session maps E12 to weaponId 12 whose nFI is
 *     32; the 24 in row 13 is never read).  Containers are sampled
 *     before the invuln gate via RichSub_HitBlock; sprites via
 *     RichSub_DamageRect (live SMW one-shot contact bridge).
 *   - Crash lock: the root tail sets fsm->pl_t3 = 2 every non-death
 *     tick (including the spawn tick); the death tick is excluded.
 *     Beams/particles never set it.
 *   - Pools: root 1 (never dropped: a duplicate spawn_crash while
 *     the root is active is ignored defensively -- verify
 *     correction 17 -- and the live root still guarantees the
 *     latch), beams 6, particles 1 entity x 32 slots.  A beam or
 *     particle spawn that finds its pool full is dropped and
 *     counted internally; neither can deadlock the FSM.
 *   - RNG: self-contained copy of the session19 BIOS LCG (seed 1),
 *     owned by this module and drawn ONLY by particle activations
 *     (3 draws each: temp = rand&0x3F, g0 = rand%237+9,
 *     g1 = 0xF0-(rand&0x20)).  Session19 shares one stream across
 *     families; per-module streams are the documented port
 *     divergence.  Beam trig uses RICH_AG_RCOS/RSIN from
 *     rich_agunea_math_tables.h via local wrappers (identical
 *     rounded-cos tables; no rich_ag_rcos link dependency).
 *
 * SFX played by this module via RichSfxPlay (integration must NOT
 * double-play any of these):
 *   0x701  activation voice, on the spawn_crash==12 tick
 *   0x6DF  root step 0 (spawn tick), first
 *   0x636  root step 0 (spawn tick), second  [already in loader]
 *   0x62F  root step 3 -> 4                    [already in loader]
 *   0x661  beam step 0, once per beam spawn (x6)
 * Integration must ADD 0x701, 0x6DF and 0x661 to the richter_sfx.c
 * loader table (bump RICH_SFX_IDS accordingly) and stage
 * sfx/sfx_0x701.wav, sfx/sfx_0x6DF.wav, sfx/sfx_0x661.wav beside
 * the exe (verify correction 30).
 *
 * Render (RichCrossC_Draw / RichCrossC_Upload), W3 bake art
 * (grand_cross_frames[2], grand_cross_tiles[104], grand_cross_pal[4];
 * particle sparks reuse cross_frames[13..18] / cross_tiles, the
 * byte-identical spark payloads per research_w6 sec.5.3):
 *   - Streamed VRAM layout (Stage 2): per frame Draw records up to
 *     64 distinct 16x16 payloads (baked beam cells from
 *     rich_gc_beam_art, gradient column segments generated during
 *     Draw, particle spark cells) deduped by kind+key, homes from
 *     the Agunea cell enumeration by stream index (all homes >=
 *     RICH_SUB_HOME_FIRST slot 0x52, every member slot < 0x1EA --
 *     the HUD span 0x1EA..0x1FF is NEVER allocated).  Upload writes
 *     only the recorded stream homes, only while Count()>0 and only
 *     on frames Draw actually emitted (per-frame re-upload is
 *     required: the pager stomps source homes every frame).
 *   - OAM (free-low probe budget at Draw entry; low pool 0..63 via
 *     RichOam_AllocLow/WriteEx first, high-ascending spill where the
 *     phase allows it): normal steps draw front beam (low only) ->
 *     column core centre-out cap 42 (low only) -> remaining beams
 *     (low then high) -> particles cap 8 (low/high) -> column
 *     extensions centre-out (low then high cap 24).  Wash
 *     (primW>120): front beam -> wash centre-out (low cap 40 then
 *     high cap 24, total 64) -> remaining beams -> particles.
 *     Beams are sorted by projected originZ ascending, front first.
 *     Pool exhaustion drops by this order only; base entries are
 *     never touched.  Offscreen groups are culled silently.
 *   - Beams are pre-rendered 96-frame baked cells (32 theta steps x
 *     3 ty bands, rich_gc_beam_art): each cell is stamped at the
 *     projected origin + frame anchor + col/row*16 with its baked
 *     per-cell palette band.  Residuals: theta/ty quantisation
 *     (<=~5px worst corner), opaque stamps (no additive blending
 *     on SNES OAM), 1AD merge on quad 0.  GTE/quads/hitbox are
 *     unchanged and still computed per tick.
 *   - Column is gradient segment tiles resampled from the decoded
 *     48x1 ramp (grand_cross_frames[1]) per column segment; wash
 *     mode (primW>120) forces level 15 solid.  The step-4 wash and
 *     the post-death 35-tick fade hold run full-screen through
 *     RichCrossC_ScreenFxApply (CGRAM lerp-to-white, rebound
 *     pattern) -- a uniform approximation of the native additive
 *     wash/source-over.
 *   - Palette (logical ids, lazy registration on first emitted
 *     entry of that id per frame): 4 = beam band A pal[0] (0x1AE,
 *     incl. the locked 1AD merge), prio 10; 5 = beam band B pal[1]
 *     (0x1AF), prio 11; 6 = particle pal[2] (0x1B0), prio 12;
 *     3 = column ramp pal[3], prio 13 (own logical id per verify
 *     correction 4).  Residual: ghost afterimages on ids 3/6 that
 *     share the frame will sample the column/particle rows
 *     (one-source-per-id rule; documented like the Rebound id-3
 *     precedent).
 *   - Agunea arbitration (both rules supported): Draw is CALLed
 *     after RichAgDraw_Frame and self-gates on
 *     RichAgDraw_LastEntries()==0 (silent -- no entries, no
 *     palette, no upload -- while Agunea drew this frame).  For
 *     Grand Cross priority integration MAY instead use the
 *     Rebound-style suppression: when RichCrossC_Count()>0 call
 *     RichAgDraw_SetSuppressed(1) before RichAgDraw_Frame; then
 *     LastEntries reads 0 and this module draws/uploads instead.
 *     Gating only the upload is NOT sufficient.
 *   - Normal+GC co-active edge (verify correction 19): this
 *     module's palette ids 4/5/6 are the weapon slots; if a normal
 *     cross is also live the integration should suppress the
 *     normal-family DRAW while RichCrossC_Count()>0 (its logic and
 *     hits continue), or the normal root renders in the beam
 *     palette for those frames.
 *
 * Integration contract (later wiring step, all mandatory):
 *   1. RichSub_Tick: call RichCrossC_Tick(fsm, out, fsm->tick) every
 *      gameplay tick after rich_fsm_step, UNCONDITIONALLY (even if
 *      the equipped PLW changed: live beams/particles must finish;
 *      the root tracks the player each tick regardless).  Detection
 *      is internal (out->spawn_crash == 12); the module plays
 *      0x701 itself -- do not also play it in the dispatcher.
 *   2. Zero kCrashTicks[12] / exclude id 12 from kCrashLatch and
 *      from the legacy pending/bolt path: the module latch at the
 *      root-death tick (241-252) is the only latch.
 *   3. RichSub_Draw: RichAgDraw_Frame(...) first (suppressed when
 *      GC should win, see above), then RichCrossC_Draw().
 *   4. RichSub_Upload (mode-20 site only, before the pager):
 *      upload Agunea only if RichAgDraw_LastEntries() > 0 (existing
 *      pattern), then RichCrossC_Upload().  Upload is internally
 *      gated on Count()>0 and on this frame's Draw having emitted.
 *   5. RichSub_Reset: RichCrossC_Reset().  LiveCount: +=
 *      RichCrossC_Count().
 *   6. SFX loader: add 0x701, 0x6DF, 0x661 (+ WAVs); 0x636 and
 *      0x62F are already loaded.  No other ids are used.
 *   7. Named residuals (verify corrections 4/6/#19): the GC
 *      activation blink pack 2 is a separate module (unchanged
 *      here); theta/ty quantisation shimmer and opaque (non-
 *      additive) beam/column stamps remain (see Render above).
 *      The 35-tick fade hold and step-4 wash are implemented in
 *      RichCrossC_ScreenFxApply (tamper class per rebound).
 */
#ifndef RICH_CROSS_CRASH_H
#define RICH_CROSS_CRASH_H

#include <stdint.h>
#include "richter_fsm.h"

#define RICH_CROSSC_CRASH_ID      12u   /* PL_W_17 Grand Cross */
#define RICH_CROSSC_PLW           4u    /* PL_W_CROSS (equipped parent) */
#define RICH_CROSSC_BP_ROOT       13u   /* BP_CRASH_CROSS -> E13 */
#define RICH_CROSSC_BP_BEAMS      14u   /* BP_CRASH_CROSSES_ONLY -> E12 */
#define RICH_CROSSC_BP_PARTICLES  34u   /* BP_CRASH_CROSS_PARTICLES -> E32 */
#define RICH_CROSSC_ENT_ROOT      13u
#define RICH_CROSSC_ENT_BEAM      12u
#define RICH_CROSSC_ENT_PARTICLES 32u

/* Damage rows (session19 effective; SMW damage itself is binary). */
#define RICH_CROSSC_NFI_ROOT      32u   /* defOf(12).nfi */
#define RICH_CROSSC_NFI_BEAM      32u   /* NOT 24 -- verify correction 1 */
#define RICH_CROSSC_BEAM_HALF_W   12    /* 24x160 box */
#define RICH_CROSSC_BEAM_HALF_H   80

/* Pools: beams 6 spawned over 120 ticks at ~68t life (<=3 live);
 * particles are one entity with 32 prim slots (~3 concurrently
 * active). */
#define RICH_CROSSC_MAX_BEAMS     6
#define RICH_CROSSC_PART_SLOTS    32

/* SFX ids (RichSfxPlay).  0x636/0x62F already loaded; 0x701/0x6DF/
 * 0x661 must be added by integration (see header). */
#define RICH_CROSSC_SFX_VOICE     0x701u /* activation, spawn_crash tick */
#define RICH_CROSSC_SFX_ROOT      0x6DFu /* root step 0, first */
#define RICH_CROSSC_SFX_BANG      0x636u /* root step 0, second */
#define RICH_CROSSC_SFX_APPEAR    0x62Fu /* root step 3 -> 4 */
#define RICH_CROSSC_SFX_BEAM      0x661u /* beam step 0, x6 */

/* Palette logical ids / priorities (see header arbitration note). */
#define RICH_CROSSC_PAL_BEAM_A    4u    /* grand_cross_pal[0], prio 10 */
#define RICH_CROSSC_PAL_BEAM_B    5u    /* grand_cross_pal[1], prio 11 */
#define RICH_CROSSC_PAL_PARTICLE  6u    /* grand_cross_pal[2], prio 12 */
#define RICH_CROSSC_PAL_COLUMN    3u    /* grand_cross_pal[3], prio 13 */
#define RICH_CROSSC_PRIO          3u    /* SNES OBJ priority bits */

/* OAM caps per frame (low pool 0..63 first, then high-ascending
 * spill; deterministic drop order, centre/front first). */
#define RICH_CROSSC_COL_CORE_CAP    42  /* visible core cells (3x14) */
#define RICH_CROSSC_BEAM_CAP        42  /* safety: 3 concurrent x 14 places */
#define RICH_CROSSC_WASH_LOW_CAP    40
#define RICH_CROSSC_WASH_HIGH_CAP   24
#define RICH_CROSSC_WASH_CAP        64  /* total wash cells */
#define RICH_CROSSC_HIGH_SPILL_CAP  24  /* column extensions high spill */
#define RICH_CROSSC_PART_CAP        8

#ifdef RICHTER_PORT

/* Clear all Grand Cross state (level load / reset): pools,
 * factories, RNG seed 1, fade latch, draw/layout caches. */
void RichCrossC_Reset(void);

/* Advance one gameplay tick.  Call every tick after rich_fsm_step
 * with tick = fsm->tick.  Detects activation via the one-tick
 * out->spawn_crash == 12, plays 0x701, runs root step 0 the same
 * tick, and calls rich_fsm_crash_latch(fsm) at the root-death tick
 * (241-252 ticks after activation; FSM lock releases next tick). */
void RichCrossC_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick);

/* Emit this frame's Grand Cross OAM entries (low pool first, then
 * high-ascending spill per phase) and lazily register palette
 * ids 3/4/5/6.  Call once per mode-20
 * frame AFTER RichAgDraw_Frame (the arbitration reads this frame's
 * RichAgDraw_LastEntries()).  Silent while Agunea entries > 0. */
void RichCrossC_Draw(void);

/* Front-beam phase: reset per-frame draw state, sort beams, emit ONLY
 * the front beam (low pool). Called from RichAfterimageEmit after
 * RichWhipEmit and before rich_blink_claim/rich_wash_claim so the front
 * beam holds lower OAM indices than the body copies (first-index-wins
 * PPU: front beam over copies over column core). Idempotent per frame;
 * RichCrossC_Draw (rest phase) falls back to running it if not called. */
void RichCrossC_DrawFront(void);

/* Upload this frame's streamed VRAM homes (mode-20 gate lives at
 * the smw_rtl.c call site).  No-op unless Count() > 0, this
 * frame's Draw emitted entries, and the stream is non-empty. */
void RichCrossC_Upload(void);

/* Phase C CGRAM wash + fade hold: lerp-to-white by the wash centre
 * (step-4 primW>120) or the 35-tick post-death fade centre.  Call
 * once per SmwDrawPpuFrame immediately after
 * RichReboundC_ScreenFxApply() (diff-adopts so the two washes
 * compose), inside #ifdef RICHTER_PORT, unconditionally. */
void RichCrossC_ScreenFxApply(void);

/* Live entities: root (0/1) + beams (0..6) + particles entity
 * (0/1).  Pending factories are not counted. */
int RichCrossC_Count(void);

/* Root active in step 2 or 3 (washed body copies in richter_draw.c). */
int RichCrossC_BodyCopyActive(void); /* root active in step 2 or 3 */

/* Attempt hook, kept for dispatcher symmetry.  Deliberate no-op:
 * tryCrash has no pre-guard RNG draw (the cross throw grunt draw
 * belongs to the normal-cross module on an accepted spawn), and
 * the crash voice 0x701 is played in Tick on the successful
 * spawn_crash event only. */
void RichCrossC_OnAttempt(void);

#endif /* RICHTER_PORT */
#endif /* RICH_CROSS_CRASH_H */
