/* rich_bible_normal.h - normal Bible (PLW 5, BP61 -> E53, trail BP62 -> E54)
 * for the Richter-in-SMW subweapon port.  Worker deliverable (second batch):
 * NORMAL book + page trail only.  Crash 26 (crash book E51 / beam E52, wid17)
 * is a separate module; nothing here reads out->spawn_crash.
 *
 * Spec sources: reports/research_w8_bible.md SS1-SS3/SS5-SS6 as corrected by
 * reports/verify_w8_bible.md (M1-M6, C1-C12 applied where normal-relevant).
 * Session19 engine.js is the goldens source; native 319C4.c agrees on every
 * constant below (research SS3) and is cited as tiebreaker.  Constants are
 * do-not-retune (research SS6): orbit radius 0->48 in 48 updates, spin
 * +/-0x80 (32 ticks/rev), tilt vel +/-0x20 bouncing at +/-0x200 (full tilt
 * period 64 ticks, verify C5), eject at update 300, trail 1 page/frame with
 * 7 drawn frames and constant-alpha ages 0x60->0x30, Z sign p3<0 -> front
 * (do NOT invert), s4=0 native-PSP-workaround orbit term preserved (D2),
 * beam stretch -16/f belongs to the crash module, not the normal eject
 * (eject gravity is vy -= 2 px/tick after the move).
 *
 * Behaviour summary (update counting: U1 = first handler update, the tick
 * after spawn; spawn frame itself is tick 0 and the book quad is hidden):
 *   - BP61 delay 0: book spawns on the throw tick T (factory phase), first
 *     update at T+1.  Spawn position follows verify M3: the lagged player
 *     centre (factory creation pos = player pos before T's physics =
 *     previous Tick's out pos); only facing is the current tick's.  The
 *     book keeps its spawn facing forever (spin sign, tilt sign, eject
 *     direction all read the frozen facing).
 *   - Steps (session19 numbering, D1): step1 sets unk86=1 and falls through
 *     into step2 the same update; step2 increments tick-count unk7C and
 *     radius unk7E (1..48, step=3 at 48); step3 increments unk7C only and
 *     at unk7C>=300 ejects (keepAlive off, vx = facing<0 ? -12 : +12 px/t,
 *     vy = -12 px/t, scrape SFX 0x6B2 once, unk86=2, step=4) and moves
 *     ballistically that same tick (vy -= 2 after the move).  Eject-tick
 *     trail order per verify M4: step-3 eject, motion branch move, THEN
 *     trail factory at the POST-move position, then swish, then the
 *     step-4-only offscreen death test, then box sync.
 *   - Orbit math transcribed literally (research SS2.3): two-stage
 *     rsinF/rcosF fixed point with >>12 arithmetic shifts, s4=0, facing-
 *     signed dy, spin/tilt updated AFTER the position is computed.
 *     Measured envelope max|dx| 46.75, max|dy| 40 - do not retune.
 *   - No wall/floor/slope collision anywhere: the book passes through
 *     solids and dies only via step-4 offscreenKill, screen-space strict
 *     bounds sx>288 || sx<-32 || sy>256 || sy<-16 (world px minus view).
 *     Orbiting books (keepAlive) never die offscreen.
 *   - Trail pages (BP62, E54, wid154): exactly one factory per book update
 *     while unk86!=0, at the book's current (post-move) pixel position,
 *     entity-created so it materialises NEXT tick at the frozen pos
 *     (never homing), timer 7, trailAlpha 0x60, no hitbox (box [0,0],
 *     hitboxState 0).  Each update alpha -= 8 and timer--; the page dies
 *     on the 7th update BEFORE that frame's draw, so drawn ages are
 *     0x60,0x58,0x50,0x48,0x40,0x38,0x30 = 7 drawn frames per page, 7 live
 *     pages per book in steady state.  Pages use the constant-alpha
 *     pre-darkened bakes (bible_frames 3..9), never a runtime alpha fade.
 *     A book's death tick still creates its trail pending (verify C4):
 *     the pending lives in the independent page pool and materialises the
 *     tick after the book despawns.
 *   - Page pool (verify M1, mandatory): ONE unified pending+active pool of
 *     18 slots (= 2 books x 9 peak).  Under the tick order below (books
 *     create pendings before pages update/die, materialisation last) the
 *     pool peaks at 9/book at the book-update instant (7 active drawn
 *     pages + yesterday's not-yet-materialised pending + today's new
 *     pending); a 16-slot pool would drop a trail spawn every other tick
 *     and break the cadence.  Drop-on-full (unreachable at chainLimit 2)
 *     skips that one trail spawn and is counted in the draw diagnostics.
 *   - Tick order / 1-tick centre lag (research SS2.1, verify M3/C8): the
 *     port core receives the post-FSM snapshot, so orbit centre, spawn
 *     position and the offscreen test use the LAGGED player/view snapshot
 *     (previous Tick's out pos, stored unconditionally at the end of every
 *     Tick); current-tick pos is used only for the freshly stored lag
 *     register and (already in out) the spawn facing.  This reproduces
 *     session19's projectiles-before-player-physics order.  Reverse spawn
 *     order for books; invuln-- at the top of each pre-existing book's
 *     turn (session loop top), never for this tick's spawn.  Pages update
 *     AFTER books (session order is unobservable for pages - they emit no
 *     SFX and write only frozen quads - except that the oldest page must
 *     die before materialisation frees/reuses slots, which this order
 *     gives).  Factories materialise after page deaths; the throw event
 *     is processed last (grunt draw after projectile-phase swishes).
 *   - Damage: book box half extents (6,6) px (12x12 AABB) centred on the
 *     book pixel pos, hitboxState 2, nfi 24 per-projectile invuln
 *     (session19 placeholder: 1 HP dummy decrement + flash 12 on hit;
 *     native attack 5 / holy / stun 4 are NOT applied here, live SMW
 *     sprites die in one DamageRect hit anyway).  Hits never despawn the
 *     book (singleHit false).  Containers-first pass is stubbed 0 live
 *     (deferred to the shared W14 container pass, Agunea precedent); the
 *     book never samples RichSub_HitBlock (it passes through solids).
 *     Reflect/respawn decision (verify M5, recorded): reflect DEFERRED -
 *     RichFsm exposes no hitEffect/flags fields, so dummy reflect == 0
 *     and live reflect == 0 always; the 0x611 clang mechanism is not
 *     played and 0x611 is not required by this module.  Dummy respawn
 *     (120) is oracle-fed outside the core: this module only decrements
 *     hp, sets flash 12 and enemy_dead at hp 0.  No target latch exists
 *     for Bible (orbit centre = lagged player, eject = ballistic);
 *     contact-killed live sprites simply die and the book continues.
 *   - RNG: exactly ONE draw on a successful normal throw (inside this
 *     module at the spawn_subweapon==5 event, buckets 0/1/2 voice
 *     0x6F9/0x6FA/0x6FB, 3..5 silent; rejected throws draw nothing).
 *     Crash/orbit/trail/eject draw zero.  The shared Agunea stream
 *     (s_ag, static in rich_subweapon.c) is unreachable from this fixed-
 *     interface module, so this file carries a self-contained BIOS-LCG
 *     copy (state*0x41C64E6D+0x3039, seed 1 at Reset; Axe/Vibhuti/Dagger
 *     precedent).  Mixed-weapon grunt sequences may therefore diverge
 *     from the shared session19 stream; single-weapon Bible sequences
 *     consume draws in oracle order.  OnAttempt draws NOTHING.
 *   - Freeze: this module must NOT gate on fsm->freeze_timer (verify
 *     minor: session19 does not gate Bible on freezeTimer; if the host
 *     stops calling Tick while frozen, books simply persist frozen).
 *
 * Render (normal subset of research SS5 / verify M2/C9/C11):
 *   - Art: bible_frames[0] book (16x24: 16x16 group + two 8x8 singles) and
 *     bible_frames[3..9] page ages (16x16 each), bible_tiles[38],
 *     bible_pal rows 0 (0x17F book), 2 (synth fade A: ages 0x60/0x58),
 *     3 (synth fade B: ages 0x50..0x30).  Frame 2/10/11 (base page, crash
 *     page, beam PRIM) are crash-module art and are never drawn here;
 *     proj_crash_bible_beam.png is never used by anyone.
 *   - Palette logical ids (research SS5.2 table, registered ONLY while
 *     drawn this frame - whole rows, never base rows): book id 7 prio 11
 *     (bible_pal[0]), fadeA id 6 prio 12 (bible_pal[2]), fadeB id 5
 *     prio 13 (bible_pal[3]).  Accepted residuals (verify C9): ids 5/6/7
 *     are shared with Agunea flash (5/6) and ghost fades (6/7); ghosts
 *     sharing a drawn id are recoloured for the book's lifetime, and in
 *     a busy room the pager hides lowest-priority rows first (fadeB,
 *     then fadeA) - base (vanilla) rows are never stolen or recoloured.
 *   - VRAM homes (fixed, overlap plan research SS5.3): 16x16 cells in
 *     Agunea's bank-1 rotated-hit region, cells 7..14 (normal homes
 *     0x10E/0x120-0x12C; strip-room bank-0 homes 0xCE/0xE2-0xEE, see .c),
 *     plus book-bottom singles at slots 0x52/0x53 in both room classes.
 *     All slots are inside [0x52,0x1FF] and the HUD span 0x1EA..0x1FF
 *     is NEVER touched.
 *     Upload is mode-20 only via the single RichSub_Upload call site and
 *     runs only on frames where this module actually drew (draw-valid
 *     flag consumed by Upload).
 *   - Simultaneous families (verify M6, recorded): RichSub_Draw calls
 *     RichAgDraw_Frame first; while RichAgDraw_LastEntries() > 0 this
 *     module emits NOTHING, registers NOTHING and does not upload that
 *     frame (Axe arbitration precedent).  So a mid-flight weapon switch
 *     with co-live Agunea causes Bible invisibility for those frames
 *     rather than palette last-wins/VRAM garble of the other family
 *     (documented S17-class edge; the alternative Rebound-style host
 *     suppression of Agunea is an integration choice - RichSub_Upload
 *     takes no FSM pointer, so that variant needs a cached held-plw
 *     static in rich_subweapon.c updated in RichSub_Tick).  The same
 *     borrowed-home caveat applies versus the Axe module, whose stream
 *     pool is the same Agunea cell universe: exactly one family may own
 *     the homes per frame, so integration must give one family priority
 *     (draw order above is that priority for Bible vs Agunea) and accept
 *     invisibility/garble for the other on a mid-flight switch frame.
 *   - OAM: split pools by the frozen front flag (sprite-vs-sprite order
 *     is OAM index; OBJ priority bits rank sprites vs BG only): front
 *     entries claim lows 0..63 (evaluate before the body window 64..73),
 *     behind entries claim highs ascending 74..127 (evaluate after the
 *     body). Both pools use OBJ prio 3 (prio 2 would sink behind entries
 *     behind BG1/BG2 prio-1 tiles), except layer-priority 1/2 rooms where
 *     both pools drop to prio 1 (pipe occlusion, body/blink precedent).
 *     Deterministic drop order = draw order: books first (oldest first),
 *     then pages newest-first, each by its own frozen front flag (native
 *     D7 for pages). Peak 2 books x 3 entries + 14 pages = 20 entries.
 *     Agunea-rule whole-group cull (sy<0 groups vanish whole, verify C11
 *     inherited limitation); overflow past the allocatable pool is counted
 *     dropped, with no low-pool fallback for behind entries.
 *
 * Integration contract (later step wires this into rich_subweapon.c; this
 * file changes nothing shared):
 *   1. RichSub_Reset:      + RichBibleN_Reset();
 *   2. RichSub_Tick:       + RichBibleN_Tick(fsm, out, fsm->tick); EXCLUDE
 *      plw==5 from the legacy RichSubPend/debug-bolt path (FSM already
 *      counted the throw against chainLimit 2 and charged 5 hearts).
 *      Crash id 26 stays with the future crash module (bypass the generic
 *      kCrashTicks[26] timer for it there; this module ignores it).
 *   3. RichSub_Draw:       RichAgDraw_Frame(...) FIRST, then
 *      RichBibleN_Draw(); (module self-gates on LastEntries()==0).
 *   4. RichSub_Upload:     + RichBibleN_Upload() (mode-20 site only; its
 *      own draw-valid flag makes it a no-op on suppressed/no-live frames.
 *      The existing Agunea upload gate - Agunea uploads only when it
 *      emitted entries - already prevents same-frame home clobber.)
 *   5. RichSub_OnSubweaponAttempt: may forward plw==5 to
 *      RichBibleN_OnAttempt() (documented no-draw marker; safe either way).
 *   6. RichSub_LiveCount:  + RichBibleN_Count();
 *   Each book end (step-4 offscreen death) and each alloc-fail spawn fires
 *   exactly one rich_fsm_projectile_end(fsm, 5).  Tail pages outliving the
 *   book do NOT touch projectile_live.
 *
 * SFX ids played via RichSfxPlay: throw grunts 0x6F9/0x6FA/0x6FB (ALREADY
 * loaded), orbit+eject swish 0x8C3 every tick%10==0 per book while unk86!=0
 * (NOT loaded - integration must add 0x8C3), eject scrape 0x6B2 once at
 * update 300 (NOT loaded - integration must add 0x6B2).  Adding both takes
 * RICH_SFX_IDS 17 -> 19 in richter_sfx.c and requires sfx/sfx_0x8C3.wav and
 * sfx/sfx_0x6B2.wav (uppercase hex) beside the exe.  RichSfxPlay has no
 * volume parameter; Bible swish/scrape are full-volume fixed plays in
 * session19 anyway, so nothing is lost.  Deferred/optional: 0x611 reflect
 * clang (never played, see M5 above).  Crash ids 0x6FC/0x625/0x62F/0x635
 * belong to the crash module.
 */
#ifndef RICH_BIBLE_NORMAL_H
#define RICH_BIBLE_NORMAL_H

#include <stdint.h>
#include "richter_fsm.h"

#define RICH_BIBLE_N_PLW          5u
#define RICH_BIBLE_N_BP_BOOK      61u
#define RICH_BIBLE_N_BP_TRAIL     62u
#define RICH_BIBLE_N_ENT_BOOK     53u
#define RICH_BIBLE_N_ENT_TRAIL    54u
#define RICH_BIBLE_N_CHAIN        2u
#define RICH_BIBLE_N_NFI          24u
#define RICH_BIBLE_N_COST         5u    /* hearts per throw (FSM charges) */
#define RICH_BIBLE_N_HALF         6     /* 12x12 box: half extents (6,6) */
#define RICH_BIBLE_N_RADIUS_MAX   0x30  /* 48 px, reached at update 48 */
#define RICH_BIBLE_N_EJECT_TICK   0x12Cu /* 300: unk7C eject threshold */
#define RICH_BIBLE_N_SPIN_STEP    0x80  /* 32 ticks/rev */
#define RICH_BIBLE_N_TILT_VEL     0x20
#define RICH_BIBLE_N_TILT_MAX     0x200
#define RICH_BIBLE_N_TRAIL_LIFE   7u    /* drawn frames per page */
#define RICH_BIBLE_N_TRAIL_ALPHA0 0x60
#define RICH_BIBLE_N_TRAIL_ALPHA_STEP 8
#define RICH_BIBLE_N_MAX_BOOKS    2     /* chainLimit */
#define RICH_BIBLE_N_MAX_PAGES    18    /* M1: unified pending+active, 9/book peak */

/* SFX ids (SFXREF).  0x6F9..0x6FB already in richter_sfx.c; 0x6B2/0x8C3
 * must be added by integration (see header). */
#define RICH_BIBLE_N_SFX_SCRAPE   0x6B2u
#define RICH_BIBLE_N_SFX_SWISH    0x8C3u
#define RICH_BIBLE_N_SFX_VO_A     0x6F9u
#define RICH_BIBLE_N_SFX_VO_B     0x6FAu
#define RICH_BIBLE_N_SFX_VO_C     0x6FBu
#define RICH_BIBLE_N_SFX_CLANG    0x611u  /* reflect mechanism only; never live (M5) */

#ifdef RICHTER_PORT

/* Clear all state (books, unified page pool, lag registers, RNG seed 1,
 * draw/upload diagnostics).  Call from RichSub_Reset. */
void RichBibleN_Reset(void);

/* Advance one gameplay tick.  Call every tick after rich_fsm_step with
 * that tick's fsm/out and tick = fsm->tick (== session19 world.tick, the
 * swish phase).  Detects the successful throw via the one-tick event
 * out->spawn_subweapon == 5 (exactly one grunt RNG draw there). */
void RichBibleN_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick);

/* Emit this frame's book+page OAM entries (front lows / behind highs ascending) and lazily register
 * palette ids 7/6/5.  MUST be called after RichAgDraw_Frame: emits
 * nothing and registers nothing while RichAgDraw_LastEntries() > 0. */
void RichBibleN_Draw(void);

/* Upload this family's fixed VRAM homes (book cell + 2 singles + 7 page
 * cells).  No-op unless RichBibleN_Draw emitted entries this frame.
 * Mode-20 gating is the caller's (single RichSub_Upload site). */
void RichBibleN_Upload(void);

/* Live count for RichSub_LiveCount / upload gating: active books +
 * active pages + pending trail pages (a tail pending keeps the family
 * live the tick after its book dies, verify C4).  This is NOT the
 * session19 countProjectiles(5) chain gate - that counter is the FSM's
 * projectile_live[5], balanced via rich_fsm_projectile_end on book end. */
int RichBibleN_Count(void);

/* Pre-guard attempt marker (PLW5).  Intentionally draws NO RNG and plays
 * nothing: the Bible grunt draw is success-only in session19, taken in
 * RichBibleN_Tick at the spawn_subweapon==5 event.  Safe to call or omit. */
void RichBibleN_OnAttempt(void);

/* Diagnostics from the last RichBibleN_Draw (0 before the first).
 * LastDropped counts entries that could not be emitted (Agunea-blocked
 * frames count the whole would-be draw; pool exhaustion counts per group;
 * trail spawns dropped on a full page pool are included in LastDropped
 * only via the internal counter reset per Draw - see the .c). */
int RichBibleN_LastEntries(void);
int RichBibleN_LastDropped(void);

#endif /* RICHTER_PORT */
#endif /* RICH_BIBLE_NORMAL_H */
