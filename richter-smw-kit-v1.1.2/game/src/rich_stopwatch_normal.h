/* rich_stopwatch_normal.h - normal Stopwatch (PLW 6, BP63 -> ENT 55 body,
 * BP64 -> ENT 56 circle) for the SMW Richter-in-SotN subweapon port.
 *
 * Self-contained game + render module (single TU rich_stopwatch_normal.c).
 * Spec: port/gen/exact_tasks/subweapon_import/reports/
 * research_w7_stopwatch.md (fixed 813-line version) as corrected by
 * verify_w7_stopwatch.md (PASS-WITH-CORRECTIONS C1-C14 + N1-N5).  Session19
 * engine.js is the executable spec; native decomp is tiebreaker only.
 * Crash Stopwatch (PLW 6 crash id 27, BP65/BP66 E57/E58) is a SEPARATE
 * module owned by the parallel crash worker; this file implements the
 * NORMAL throw only (one watch, chainLimit 1, no controller/timers/iris).
 *
 * Behaviour summary (session19 latencies replicated exactly, verify C2):
 *   - T = tick carrying out->spawn_subweapon==6.  Watch born T (spawn-tick
 *     post-tail runs: anchor lerp init + growth + visuals; no switch/update
 *     on the birth tick - verify N2 guard).  Circle factory (entity-created
 *     at T) born T+1, first circle update T+2, dead on update tick T+32
 *     (31 drawn frames, sizes 32..752 step 24, centre frozen at spawn pos).
 *   - Body steps (updates from T+1): step1 18 (sw84 += 0x18000/tick) ->
 *     step2 11 (sw84 -= 0x10000/tick; exit tick sets swT=5, SFX tick, ->3)
 *     -> step3 486 (sw7E 81-tick cadence, swT 5->-1, SFX tick per decrement)
 *     -> step4 1 (hop from live sw84, swT=0, ->5) -> step5 4 (SFX tink, ->6)
 *     -> step6 11 (ember factory on last tick, ->7) -> step7 1 (freeze
 *     clear, projectile_end, dead).  Total updates emerge from the
 *     thresholds (never a hardcoded lifetime; see research SS2.2).  Dead
 *     at T+532 (the 532nd update tick).
 *   - Anchor (steps <5): tx = playerX + (facing<0 ? +8 : -8) px,
 *     ty = playerY - 16 px; Q16 fix lerps trunc((target-fix)/12) X and
 *     /4 Y per tick; facing hysteresis adopts the player facing only when
 *     within 1px of the anchor or crossed (verbatim engine.js:4796-4807).
 *   - Growth (steps <3, incl. spawn post): sw82 += 4 (cap 100), sw80 +=
 *     0x80 (cap 0x1000); half extents trunc(sw82*8/100) x trunc(sw82*12/100)
 *     (0x0 at spawn -> drawn as nothing, native DRAW_HIDE / research D4).
 *   - Step-3/4 RNG accumulator (post, steps 3<=s<5): iff sw84<=0x100000,
 *     exactly 2 draws in fixed order (unk88 velocity first, unk80 tilt
 *     sign-flip second); then sw84+=sw88, sw88-=0x4000 every such tick.
 *     The BP4 ember child created on the last step-6 tick consumes exactly
 *     1 further draw, deferred to the next tick's factory phase (start of
 *     this module's next Tick; no other draws interleave for a lone normal
 *     watch).  Ember entity itself is not modelled/drawn (no source prims).
 *   - Digits: visible only in step 3 with swT<5 (first 81 step-3 ticks
 *     hidden at swT=5, then 4,3,2,1,0 x 81 ticks = 405 visible ticks).
 *     Units box from sw7E pop/shrink formulas at (posX-+4, posY-14);
 *     sheetX remap 0->80, 1..9->8*d.  Bake gate drops boxW<4 slivers
 *     (research SS5.3).  Tens branch (sw92) is unreachable (swT starts 5
 *     and only decrements); the flag is maintained for record parity.
 *   - Strip (steps >=5): fw=max(1,8-swT), fh=min(0x80,(swT<<5)+12),
 *     2fw x 2fh solid stamps at the entity centre; body not drawn.
 *     Flash phase = step6 (step5&&swT>=4 never survives to draw, C5).
 *   - Circle (E56): 16 fixed-angle sectors (i*0x100, no rotation), inner
 *     radius size-32; port draws solid stamps along the mid-radius arc.
 *   - Damage: none ever (hitbox [0,0], state 0, no Damage/HitBlock refs).
 *   - FREEZE: the normal watch freezes enemy stage entities exactly like
 *     crash (session19 sets freezeTimer=999999 at every watch birth with
 *     crashIndex<2 - normal idx 0 included - and clears it at step 7;
 *     native D_800973FC gate in st_update skips enemy pfnUpdate).
 *     Window in port ticks: active from birth tick T (PM same frame) until
 *     the step-7 update tick T+532 (cleared before that frame's PM).
 *     RichStopwatchN_FreezeActive() exposes it; see integration contract.
 *
 * RNG: self-contained BIOS-LCG copy (state = state*0x41C64E6D + 0x3039,
 * output (state>>16)&0x7FFF, seed 1 at Reset), same recurrence as oracle
 * world.aguneaRng (engine.js:1301-1310).  It is a PRIVATE stream (the
 * shared Agunea stream is static inside rich_subweapon.c and unreachable
 * here - axe/vibhuti/dagger precedent).  Per research SS4.3 this module
 * draws ONLY the step-3/4 pairs and the deferred ember draw; the generic
 * trySubweapon SGrunt draw (1 shared-stream draw + possible 0x6F9/A/B
 * voice on success) is NOT consumed here, so against a fresh oracle
 * session the private stream runs one draw ahead at step-3 entry -
 * documented divergence; stream identity was already UNRESOLVED in
 * research SS2.2 (discipline/order/count are exact, values are bob/tilt).
 *
 * Integration contract (later step; this wave edits nothing shared):
 *   1. RichSub_Reset:        + RichStopwatchN_Reset();  (also clears freeze;
 *      paired FSM re-init zeroes projectile_live[6]/freeze_timer).
 *   2. RichSub_Tick:         + RichStopwatchN_Tick(fsm, out, fsm->tick) after
 *      the FSM step (after the Agunea tick is fine); EXCLUDE plw==6 from
 *      the legacy RichSubPend/ent_spawn_bolt path (like {1,2,7,8}) - this
 *      module births the watch itself on the spawn event.  Crash id 27
 *      zeroing (kCrashTicks[27]=kCrashLatch[27]=0) belongs to the crash
 *      module's integration, not this one.
 *   3. RichSub_Draw:         RichAgDraw_Frame(...) FIRST, then
 *      RichStopwatchN_Draw(), in the NON-Rebound branch only (Rebound owns
 *      the shared VRAM homes and suppresses Agunea; stopwatch must not
 *      emit there).  Draw self-gates on RichAgDraw_LastEntries()==0.
 *   4. RichSub_Upload:       + RichStopwatchN_Upload();  the existing gate
 *      (Agunea upload only when RichAgDraw_LastEntries()>0) is MANDATORY:
 *      Agunea's unconditional-style upload would clobber the borrowed
 *      homes.  Stopwatch upload is self-gated by its per-frame stream flag
 *      and must run inside the mode-20 RichSub_Upload scope only.
 *   5. RichSub_OnSubweaponAttempt: may forward plw==6 to
 *      RichStopwatchN_OnAttempt() (no-draw marker; safe to omit).
 *   6. RichSub_LiveCount:    + RichStopwatchN_Count();
 *   7. Freeze injection (shared-file edit, integration's job): wrap ONLY
 *      the in-level ProcessNormalSprites() call at smw_00.c:2457 in, under
 *      #ifdef RICHTER_PORT (verify N3):
 *          uint8_t saved = flag_sprites_locked;
 *          if (RichSub_FreezeActiveAny()) flag_sprites_locked = saved | 1;
 *          ProcessNormalSprites();
 *          if (RichSub_FreezeActiveAny() &&
 *              flag_sprites_locked == (saved | 1))
 *            flag_sprites_locked = saved;   // restore iff untouched
 *      RichSub_FreezeActiveAny() = RichStopwatchN_FreezeActive() ||
 *      <crash module freeze-active> (OR semantics).  The other 3 PM sites
 *      (smw_00.c:1579,1636 prepare-time; smw_02.c:2961 LoadSublevel) stay
 *      uninjected.  This module also stamps fsm->freeze_timer=255 on every
 *      Tick while its freeze is active and 0 on its clear tick (crash-VS-
 *      normal overlap is FSM-gated impossible, but integration should OR
 *      both modules' states when re-syncing freeze_timer if it centralises
 *      the sync).  Spike still owed (research SS4.5): exact-value
 *      flag_sprites_locked reader audit inside the PM tree.
 *
 * SFX played here via RichSfxPlay: 0x6AD alert (birth), 0x6A1 tick
 * (step2->3 + each step-3 decrement = 7 per watch), 0x6A4 tink (step5->6).
 * 0x6FC yell belongs to crash activation (crash module/integration).
 * Integration must ADD ids 0x6A1 and 0x6AD to richter_sfx.c's id table
 * (17 -> 19) and ship sfx/sfx_0x6A1.wav + sfx/sfx_0x6AD.wav (loader path
 * sfx/sfx_0x%X.wav).  0x6A4 and 0x6FC are already loaded in staging.
 *
 * Render/VRAM/palette plan (details in the .c): per-frame streaming pool
 * borrowed from the Agunea footprint (bank-0 cells first, then bank-1
 * cells 0..60, then line cell 0xE0; bank-1 cells 61-63 / HUD span
 * 0x1EA-0x1FF NEVER issued), cap 34 cells/frame (single normal watch needs
 * <= 4 body + <=5 digit + 1 solid).  Body: lazy rotate+scale bake into
 * 32x32 (32 angle buckets of 11.25 deg, pre-mirror when facing right).
 * Digits: lazy bake per (digit,boxW,boxH) from the stopwatch_f1_g[8]
 * group-assembled 104x16 sheet, sampling the 6x9 glyph.  Ring/strip:
 * one solid 16x16 tile (all index 1) reused as 16x16 stamps (ring) and
 * 8x8 stamps (strip).  Palette logical ids 4 (stopwatch_pal[0], prio 13,
 * body), 5 (stopwatch_pal[1], prio 14, digits), 6 (custom solid row,
 * prio 15, ring/strip phase) are registered ONLY while emitting and ONLY
 * when RichAgDraw_LastEntries()==0 (Agunea owns 4/5/6 otherwise - axe
 * precedent).  Known limitation: dagger/axe/vibhuti also claim 4/5/6;
 * if two such families are visible the same frame, last registration
 * wins and the earlier family renders with wrong colours that frame.
 * OAM: low pool 0..63, front-to-back allocation (digits, body, strip
 * alone, ring last) so the SNES lower-index-front rule keeps digits over
 * the body and budget exhaustion drops ring stamps first, counted.
 */
#ifndef RICH_STOPWATCH_NORMAL_H
#define RICH_STOPWATCH_NORMAL_H

#include <stdint.h>
#include "richter_fsm.h"

#define RICH_STOPWATCH_N_PLW          6u
#define RICH_STOPWATCH_N_BP_BODY      63u
#define RICH_STOPWATCH_N_ENT_BODY     55u
#define RICH_STOPWATCH_N_BP_CIRCLE    64u
#define RICH_STOPWATCH_N_ENT_CIRCLE   56u
#define RICH_STOPWATCH_N_BP_EMBER     4u    /* despawn ember factory (RNG only) */
#define RICH_STOPWATCH_N_CHAIN        1u    /* PL_W 6 chainLimit */
#define RICH_STOPWATCH_N_HEART_COST   10u   /* documentary (FSM charges) */

/* Per-frame VRAM streaming cap (distinct 16x16 homes borrowed from the
 * Agunea footprint; HUD bank-1 cells 61-63 are never issued). */
#define RICH_STOPWATCH_N_STREAM_CELLS 34
#define RICH_STOPWATCH_N_MAX_DRAW     64    /* low OAM pool 0..63 */

/* SFX ids (SFXREF).  Played by this module: */
#define RICH_STOPWATCH_N_SFX_TICK     0x6A1u  /* step2->3 + step-3 decrements */
#define RICH_STOPWATCH_N_SFX_TINK     0x6A4u  /* step5->6 (already loaded) */
#define RICH_STOPWATCH_N_SFX_ALERT    0x6ADu  /* watch birth */
#define RICH_STOPWATCH_N_SFX_YELL     0x6FCu  /* crash activation only (already loaded) */

#ifdef RICHTER_PORT

/* Clear all state (watch, circle, pendings, freeze, RNG seed 1, bake
 * caches, stream map).  Call from RichSub_Reset (level load / pipe /
 * death reload path). */
void RichStopwatchN_Reset(void);

/* Advance one gameplay tick.  Call every tick after rich_fsm_step with
 * that tick's fsm/out and tick = fsm->tick.  Detects the successful throw
 * via the one-tick out->spawn_subweapon==6 event; spawn position/facing
 * snapshot comes from out->x_q16/out->y_q16/out->facing.  Calls
 * rich_fsm_projectile_end(fsm,6) exactly once per accepted throw (at the
 * step-7 despawn, or immediately if a duplicate spawn event arrives while
 * a watch is already live - unreachable under chainLimit 1) and stamps
 * fsm->freeze_timer (255 while frozen, 0 on the clear tick). */
void RichStopwatchN_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick);

/* Emit this frame's stopwatch OAM entries (low pool) and lazily register
 * palette ids 4/5/6.  MUST be called after RichAgDraw_Frame: emits nothing
 * and registers nothing while RichAgDraw_LastEntries() > 0 (drops counted
 * in RichStopwatchN_LastDropped). */
void RichStopwatchN_Draw(void);

/* Upload this frame's streamed tiles to their borrowed homes.  No-op
 * unless RichStopwatchN_Draw ran this frame and allocated cells.
 * Call from RichSub_Upload (mode-20 only at the smw_rtl.c call site). */
void RichStopwatchN_Upload(void);

/* Live watch count (0/1; the pending circle birth is excluded, matching
 * session19 countProjectiles for PL_W 6). */
int RichStopwatchN_Count(void);

/* Freeze window state: 1 from the birth tick T while the watch is live,
 * 0 from the step-7 clear tick onward (and after Reset).  Integration
 * ORs this with the crash module's freeze for the smw_00.c:2457 wrapper. */
int RichStopwatchN_FreezeActive(void);

/* Pre-guard attempt marker (PLW6).  Intentionally draws NO RNG and plays
 * nothing (the stopwatch alert is success-only at birth, unlike Agunea's
 * pre-guard draw).  Safe to call or omit. */
void RichStopwatchN_OnAttempt(void);

/* Diagnostics from the last RichStopwatchN_Draw (0 before the first). */
int RichStopwatchN_LastEntries(void);
int RichStopwatchN_LastDropped(void);

#endif /* RICHTER_PORT */
#endif /* RICH_STOPWATCH_NORMAL_H */
