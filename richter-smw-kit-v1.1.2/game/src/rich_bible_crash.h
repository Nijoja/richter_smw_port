/* rich_bible_crash.h - Bible crash (crash id 26, PLW 5 crash) behaviour.
 *
 * Self-contained crash module for the Richter-in-SMW subweapon port.
 * Implements BP59 -> E51 (crash book/pages) + BP60 -> E52 (beam) exactly
 * as verified in reports/research_w8_bible.md +
 * reports/verify_w8_bible.md (mandatory corrections M1-M6 and
 * clarifications C1-C12 applied where they touch the crash path):
 *
 *   - Activation tick T (one-tick out->spawn_crash == 26): the crash
 *     book spawns at the CURRENT (post-FSM-step) player position
 *     (verify M3: crash spawn is live player pos, not the lagged
 *     factory pos the normal book uses; tryCrash zeroes velocity so
 *     the two coincide on the spawn tick in session19).  Book hidden
 *     on the spawn frame.  Yell 0x6FC played here on tick T.
 *   - Crash book updates U1..U192 (U1 = first Tick after spawn):
 *       step 1->2 fallthrough, U1-U8 step 2 ballistics:
 *         vx = facing<0 ? +12 : -12 px/tick (thrown BEHIND Richter),
 *         vy = -4, then per update vx -= bcUnk88 (facing<0 ? +1.5 :
 *         -1.5), vy -= 0.5.  Park after 8 moves at -/+54 px, -46 px
 *         (facing right: -54,-46).  Book never moves after U8.
 *       U9-U14 step 3 (timer only); at U14 step -> 4: pages unhide,
 *         book CLUT switches 0x17F -> 0x19F (frame 1, palette scaled
 *         by bcUnk84/128 in the renderer; session19 native additive
 *         fade approximated, see .c).
 *       U15-U30 step 4: bcUnk84 -= 4 (64 -> 0); book visible
 *         U1-U29 only (hidden step<2 or step>=5, so hidden at U30).
 *       U31 step 5->6 fallthrough; U31-U42 step 6 radius +4/tick
 *         reaching 48 at U42 -> step 7.
 *       U43-U72 step 7 (spin only); at U72 bcUnk82 reaches 0x1E:
 *         BP60 beam factory queued (entity-created, materialises
 *         next tick), bcUnk82 = 0 -> step 8.
 *       U73-U168 step 8; at U168 bcUnk82 reaches 0x60: LATCH -
 *         rich_fsm_crash_latch(fsm) called here (session19
 *         p.unk4E = 1).  Tick runs after rich_fsm_step, so the FSM
 *         picks the latch up at the next tick start.  Integration
 *         MUST zero kCrashTicks[26]/kCrashLatch[26] (legacy timer
 *         would latch at the wrong tick) and exclude id 26 from the
 *         legacy pending/bolt and generic crash-controller paths;
 *         this module never touches the legacy timer.
 *       U169-U192 step 9 radius -2/tick; at U192 radius <= 0 the
 *         book dies with an EARLY RETURN: no volume SFX and no page
 *         recompute that tick (verify C3 - the beam reads the stale
 *         U191 pages that tick; shared pages are never cleared with
 *         the book slot).
 *   - Volume SFX (verify C2): after the step machine (death tick
 *     excluded), when bcUnk7C is a quarter value
 *     {0x100,0x500,0x900,0xD00} AND step < 9: play 0x625 at the
 *     current bcVolume (0x60, -4 per quarter hit, clamped >= 0;
 *     decay is NESTED inside the quarter+step<9 gate, so it happens
 *     only on quarter-hit ticks, and vol-0 calls continue after
 *     exhaustion - never skipped).  RichSfxPlay has no volume
 *     parameter in staging, so the live call ignores the volume
 *     (documented divergence; integration may add a vol-aware play
 *     - goldens pin the values 96,92,...,0).
 *   - Crash pages: 6 persistent pages recomputed EVERY book update
 *     except the death tick (radius 0 in steps 1-3 stacks all six at
 *     the book centre, half 8 - native pop preserved, do not fix).
 *     Angles {0x400,0x6AB,0x955,0xC00,0xEAB,0x1155} + bcUnk7C spin,
 *     tilt bcUnk7E = facing<0 ? -0x200 : +0x200, perspective divide
 *     by (rcos(tilt)*sp40>>12)+0x200 with C truncating division.
 *     Pages drawn 16x16 (native 2*half ~= 14-17 px, +/-1 px accepted)
 *     from step 4 while the book lives; hidden before step 4.
 *     One shared pages[6] owned by this module: the book writes it
 *     before the beam reads it every tick (BB-2 order).
 *   - Beam (BP60 -> E52, weapon id 17): factory queued at book U72
 *     at the parked book pos with the book's facing; materialises
 *     at the next tick's factory phase (entity-factory latency),
 *     spawn frame hidden with degenerate quads (session19 BB-3
 *     preserved - native may paint one frame earlier, D3).  First
 *     update the tick after materialisation.  bbUnk7C = facing<0 ?
 *     -16 : +16, bbUnk7E init -2/+2, age bbUnk80 counts in EVERY
 *     step:
 *       step 1 updates 1-60: at age 60 hitboxState -> 2, play 0x62F
 *         then 0x635 (that order), -> step 2;
 *       step 2: age++, bbUnk7E += bbUnk7C (+/-16/tick stretch -
 *         do not retune), exit when the SCREEN-space test
 *         (pages[1].x - viewX) + bbUnk7E < -0x50 || > 0x150
 *         (never world x; no step-2 age cap is added - verify C6,
 *         the 120-update life holds because the exit fires first);
 *       step 3: age++; at age >= 120 (the 120th update) the beam
 *         dies with an EARLY RETURN - no painter/hitbox write that
 *         tick (verify C3).
 *     Painter (every update except the death tick, incl. step 1):
 *     6 G4 quads, quad i connects page i -> page (i+2)%6, far edge
 *     offset by bbUnk7E in x.  Colours per verify C1: near
 *     (20,15,10)@i, far (15,10,20)@j (NOT a 20<->10 swap), each
 *     |rsin(age*mult + idx*256)*96 >> 12| with the >>12 arithmetic
 *     shift BEFORE abs, transcribed exactly.
 *     Hitbox (recomputed after the painter; active only from age
 *     60): half = trunc(bbUnk7E/2); halfW = |half|; cx = beam.x +
 *     half; cy = beam.y; halfH = max(0, max|pages[j].y| - beam.y)
 *     with ABSOLUTE world Y transcribed literally (verify C7 - do
 *     not "fix" to a page-beam delta).  Beam origin (parked pos)
 *     is stored independently and outlives the crash-book slot.
 *   - Damage: crash book and pages have no hitbox (state 0, box
 *     [0,0]) and never damage - all crash damage is the beam.
 *     Beam hit test after its update when hitboxState != 0,
 *     halfW/halfH > 0 and invuln == 0: FSM training dummy first
 *     (session19 1-HP placeholder + flash 12, invuln = nfi 32;
 *     native attack 80/element/stun NOT applied), else the live
 *     SMW pass RichSub_DamageRect(cx, cy, halfW, halfH) (strict
 *     AABB vs the SMW clipping rect); a hit sets invuln = 32,
 *     decremented at the start of the beam's next-tick processing
 *     (pre-existing beam only).  Reflect (0x611) is DEFERRED
 *     (verify M5 option a: unreachable for stock fixtures, live
 *     bridge never reflects); dummy respawn is oracle-fed (this
 *     module only sets enemy_dead at hp 0, M5 option b).  The
 *     session19 container pass (containers first, invuln-
 *     independent) is stubbed like Agunea/Axe - no live container
 *     call is wired yet (W14 candidate; do not sample
 *     RichSub_HitBlock for Bible).
 *   - RNG: ZERO draws in the whole crash path (session19 + native
 *     agree).  This module keeps no RNG state at all.
 *   - Re-crash (verify C12): singleton pool of 1 by design.  A new
 *     spawn_crash==26 while a cast is live REPLACES book+beam+
 *     pending and resets pages/volume.  Session19 would spawn a
 *     second E51 sharing biblePagesPos; the divergence is confined
 *     to the double-crash window and is the documented port
 *     semantics (pool-2 exact parity needs a lead decision).
 *     The replacement book latches again at its own U168.
 *   - No wall/floor collision, no slope probe anywhere in the
 *     crash path (book passes through solids; beam is a fixed
 *     AABB).  No E31 blink factories (outside this module, as for
 *     every family).
 *
 * Render (RichBibleC_Draw / RichBibleC_Upload), W3 bible art
 * (bible_frames[12], bible_tiles[38][32], bible_pal[5][16]):
 *   - Book: frame 0 (bible_pal[0] 0x17F) steps 2-3, frame 1
 *     (bible_pal[1] 0x19F, per-channel scaled by bcUnk84/128 with
 *     rounding) step 4 only; groups 16x16@(-8,-12) + 8x8 singles
 *     @( -8,4),(0,4), no flips.  The scaled-palette tail is very
 *     dark U26-U29 (near-black rectangle vs native additive-to-
 *     background fade - verify C10 residual, accepted for user
 *     judgement; no extra hide threshold is invented here).
 *   - Pages: frame 10 (bible_pal[4] 0x1AE) 16x16 at each page centre.
 *   - Beam: G4 fan -> OAM rasteriser (verify M2 correction): solid
 *     16x16 entries (15 colour cells, palette indices 1..15 in all
 *     4 slots) on a 16 px screen grid whose centre lies inside a
 *     quad (parallelogram test), colour = near->far gradient at
 *     that centre quantised to a synth 15-entry hue ramp; when
 *     |bbUnk7E| < 16 (step-1 thin marks) tiles are instead centred
 *     along the page_i -> page_j chord offset by bbUnk7E/2, spaced
 *     <= 16 px Chebyshev.  Shape-exact at 16 px granularity,
 *     colour-baked (additive 0x435 and per-vertex gradient are
 *     approximated); thin marks become 16 px blobs (M2, user-
 *     judged).  The 8x8 proj_crash_bible_beam.png is NEVER stamped.
 *   - Palette logical ids (research 5.2 crash subset), registered
 *     LAZILY via RichPal_Register only on frames where that row
 *     actually emits (prio decides row contests; base rows are
 *     never stolen, losers hide whole): 7 = book 0x17F (prio 11),
 *     3 = fading 0x19F scaled copy (prio 10), 4 = pages 0x1AE
 *     (prio 10), 2 = beam ramp (prio 13).  Ids 2/3/4/7 are shared
 *     with rope/ghost/Agunea defaults (verify C9): on Bible-live
 *     frames those elements take the Bible rows (accepted
 *     residual; normal+crash coexistence may hide rows when the
 *     free-row budget is exhausted - the pager hides lowest-
 *     priority ids first, this module emits nothing extra then).
 *   - VRAM (verify M2 recount for the crash-only slice): static
 *     lazy layout of 17 quad cells (book top, crash page, 15 beam
 *     solids) allocated in Agunea bank-1 cell order (the rotated-
 *     hit region, homes 0x100..) + 2 singles for the book bottom
 *     tiles in the lowest free slots >= 0x52.  70 slots total.
 *     Every member slot is >= slot 0x52 (VRAM >= 0x6520) and
 *     < 0x1EA: the HUD span 0x1EA-0x1FF is NEVER touched, and the
 *     Agunea line-single slots 0xE0/0xE1 stay reserved.  Upload
 *     regenerates the solid beam tiles at runtime each upload
 *     while active (rebound-module precedent) and runs only while
 *     Count() > 0.
 *   - Upload/Draw gating (verify M6): homes overlap Agunea's, so
 *     this module is SILENT while RichAgDraw_LastEntries() > 0
 *     this frame (no entries, no palette registrations, no upload
 *     writes) - simultaneous-family garble is suppressed by
 *     yielding, at the cost of Bible frames vanishing on Ag-live
 *     frames (documented edge, only reachable via mid-flight
 *     weapon switch).  Integration must ALSO gate the Agunea
 *     upload off on zero-entry frames (staging dispatcher already
 *     does: Ag upload only when LastEntries > 0) so it cannot
 *     clobber the borrowed homes, and call Draw before Upload in
 *     the same frame.
 *   - OAM: low pool 0..63 only (RichOam_AllocLow).  Deterministic
 *     emit/drop order: book (atomic, 3 entries) -> pages (index
 *     order) -> beam tiles last, round-robin across the 6 quads
 *     (candidate ordinal 0 for all quads, then ordinal 1, ...),
 *     stop-counting-dropped when the pool is exhausted.  Effective
 *     budget is 64 minus HUD/whip pre-claims (verify C11): beam
 *     tiles drop first among crash elements.  Per-group cull:
 *     16x16 sx in [-16,255], sy in [0,224); 8x8 sx in [-8,255],
 *     sy in [0,0xEF] (partial-top entries culled whole - inherited
 *     ag_emit limitation).
 *
 * Integration contract (later wiring step, all mandatory):
 *   1. RichSub_Tick: call RichBibleC_Tick(fsm, out, fsm->tick)
 *      every gameplay tick after rich_fsm_step.  Detection is
 *      internal (out->spawn_crash == 26); this module plays the
 *      0x6FC yell itself - do NOT also play it in the dispatcher.
 *   2. Zero kCrashTicks[26] / kCrashLatch[26] (or gate id 26 out
 *      of the legacy crash controller AND the generic pending/
 *      bolt path, and out of the normal-throw pending path for
 *      PLW 5 which belongs to the normal Bible module).  The
 *      module latch at book U168 is the only latch.
 *   3. RichSub_Draw: RichAgDraw_Frame(...) FIRST, then the normal
 *      Bible module (when wired), then RichBibleC_Draw() last so
 *      crash palette rows win shared-id contests.
 *   4. RichSub_Upload (mode-20 site only, before the pager):
 *      gated Agunea upload, then RichBibleC_Upload().
 *   5. RichSub_Reset: RichBibleC_Reset().  LiveCount +=
 *      RichBibleC_Count().  RichSub_OnSubweaponAttempt may call
 *      RichBibleC_OnAttempt() (documented no-op).
 *   6. SFX loader: RichSfxPlay must know 0x625 (NOT yet in the
 *      staging loader - add id + sfx/sfx_0x625.wav; a vol-aware
 *      variant is recommended so decaying/zero volumes are
 *      honoured, see the volume note above).  0x62F/0x635 are in
 *      the staging loader list (verify their WAVs ship) and 0x6FC
 *      is already loaded.  No other ids are used (no 0x700/0x701
 *      voice exists in the crash path - the yell is 0x6FC; 0x611
 *      reflect clang is deferred per M5).
 *
 * Canonical references: research_w8_bible.md sections 2.2(step
 * positions)/2.4/2.5/2.6/3 (D1-D11)/5.1-5.5, verify_w8_bible.md
 * M2/M3/M5/M6 + C1/C2/C3/C6/C7/C8/C10/C11/C12.  Session19 numbering
 * is followed for steps (native 319C4.c is 0-based, D1); s4=0 and
 * other do-not-fix quirks are preserved in the page projection.
 */
#ifndef RICH_BIBLE_CRASH_H
#define RICH_BIBLE_CRASH_H

#include <stdint.h>
#include "richter_fsm.h"

#ifdef RICHTER_PORT

/* Identity (research section 1).  Cite crash 26 by BP59/E51 (the
 * native enum symbol at index 26 is misnamed PL_W_CRASH_AGUNEA). */
#define RICH_BIBLEC_PLW            5u   /* PL_W_BIBLE (normal parent) */
#define RICH_BIBLEC_CRASH_ID       26u  /* crash id of PLW 5 */
#define RICH_BIBLEC_BEAM_WID       17u  /* PL_W_BIBLE_BEAM (synthetic) */
#define RICH_BIBLEC_BP_BOOK        59u  /* BP59 -> E51 crash book */
#define RICH_BIBLEC_ENT_BOOK       51u
#define RICH_BIBLEC_BP_BEAM        60u  /* BP60 -> E52 beam */
#define RICH_BIBLEC_ENT_BEAM       52u
#define RICH_BIBLEC_BEAM_NFI       32u  /* beam row nfi */
#define RICH_BIBLEC_ATTACK_NATIVE  80   /* beam/book row attack (unused
                                           live: session19 placeholder
                                           1 HP is preserved) */

/* SFX ids (RichSfxPlay).  0x6FC/0x62F/0x635 must be/w are in the
 * loader; 0x625 must be added by integration (see contract item 6). */
#define RICH_BIBLEC_SFX_YELL       0x6FCu /* activation tick T */
#define RICH_BIBLEC_SFX_VOLUME     0x625u /* quarter-turns, vol decays */
#define RICH_BIBLEC_SFX_BEAM_APPEAR 0x62Fu /* beam age 60, first */
#define RICH_BIBLEC_SFX_BEAM_BANG  0x635u /* beam age 60, second */

/* Palette logical ids + priorities (research 5.2 crash subset). */
#define RICH_BIBLEC_PAL_BOOK       7u   /* bible_pal[0] 0x17F, prio 11 */
#define RICH_BIBLEC_PAL_BOOK_FADE  3u   /* scaled bible_pal[1] 0x19F, prio 10 */
#define RICH_BIBLEC_PAL_PAGE       4u   /* bible_pal[4] 0x1AE, prio 10 */
#define RICH_BIBLEC_PAL_BEAM       2u   /* synth hue ramp, prio 13 */
#define RICH_BIBLEC_PRIO           3u   /* SNES OBJ priority bits */

/* Clear all crash state (level load / reset).  Also drops the VRAM
 * layout cache and per-frame draw state. */
void RichBibleC_Reset(void);

/* Advance one gameplay tick.  Call every tick after rich_fsm_step
 * with the same (fsm, out) pair plus tick = fsm->tick.  Detects
 * activation via the one-tick out->spawn_crash == 26, plays 0x6FC
 * on that tick, updates book-before-beam, and calls
 * rich_fsm_crash_latch(fsm) at book update 168. */
void RichBibleC_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick);

/* Emit this frame's crash OAM entries (low pool only) and lazily
 * register palette ids 2/3/4/7.  Call once per mode-20 frame AFTER
 * RichAgDraw_Frame (arbitration reads RichAgDraw_LastEntries()).
 * Silent (no entries, no palette) while Agunea entries > 0. */
void RichBibleC_Draw(void);

/* Upload this frame's VRAM cells (textured tiles + runtime solid
 * beam tiles).  Call from RichSub_Upload (mode-20 gate lives at the
 * smw_rtl.c call site), after the gated Agunea upload and before
 * RichVramPager_Frame.  No-op while inactive or Agunea-live. */
void RichBibleC_Upload(void);

/* Live crash entities: book (0/1) + beam (0/1) + beam pending (0/1).
 * Pages are sub-parts of the book and are not counted separately. */
int RichBibleC_Count(void);

/* Attempt hook, kept for dispatcher symmetry.  Deliberate no-op:
 * the Bible crash consumes no RNG/grunt draw on any attempt path
 * (session19 tryCrash has no SGrunt; activation is detected in
 * RichBibleC_Tick). */
void RichBibleC_OnAttempt(void);

#endif /* RICHTER_PORT */
#endif /* RICH_BIBLE_CRASH_H */
