/* rich_holy_crash.h - Hydro Storm (crash id 16, PLW 3 crash) behaviour.
 *
 * Self-contained crash-only module: BP12 -> E011 (RicEntityCrashHydroStorm,
 * native pl_subweapon_holywater.c:111-217 == session19 engine.js:9677-9759).
 * The normal Holy Water vial/flame/glass/ember family (PLW 3) is a
 * different wave and is NOT implemented here; this module handles only
 * the crash rain, its factory, damage, blue-tint timeline state and
 * rendering.
 *
 * Spec sources (static research, no runtime test by this agent):
 *   reports/research_w9_holy_hydro.md (W9, sections 1, 2.2, 2.6-2.9,
 *   3.3-3.5, 4.2-4.6, 5.2-5.5, 6, 8) and
 *   reports/verify_w9_holy_hydro.md (C1-C14 applied; crash-relevant:
 *   C3 VRAM/HUD homes, C5 OAM worst case, C6 tick order; section 5
 *   constraints 1-10).  Native C E11 is the tiebreaker where session19
 *   and the research prose differ.
 *
 * Factory (BP12, research 1/2.2): [entityId 11, amount 48, nPerCycle 1,
 * timerCycle 6, kind 1, origin 2 (follow player), timerDelay 48,
 * incParamsKind 1 (global spawn index), isNonCritical 0 (CRITICAL)].
 * The factory is created on the activation tick T (the Tick call whose
 * one-tick out->spawn_crash == 16) and is decremented on that same tick
 * (player-created rule), so E011 params k spawns at T+47+6k
 * (k = 0..47; first T+47, last T+329).  Each spawn copies the player's
 * current screen position (origin 2) into the entity record; the rain
 * prims themselves are screen-space and never use it (research 2.6).
 * Pool-full on a spawn is the native critical retry (research 4.2,
 * pl_blueprints.c:682-688): delay := timerCycle (6), same spawnIndex
 * retried next cycle, no RNG draw consumed.  With the pool sized 8
 * (measured concurrency 4-6) the retry is unreachable in practice; it
 * exists so a spawn can never be silently dropped.
 *
 * E011 step 0 (spawn tick): primcount = params<40 ? 32 :
 * 33-(params-32)*2  ->  params 40..47 give 17,15,13,11,9,7,5,3 lines.
 * Flags POS_CAMERA_LOCKED|KEEP_ALIVE_OFFCAMERA|HAS_PRIMS|UNK_20000,
 * facingLeft=0, row-16 params (attack 80, element 0x1020, nfi 32,
 * stun 24, hitboxState 0x82).  One velocity for every line/entity:
 * ROT(258.75)=2944, rcos=-799, rsin=-4017 ->
 *   velX = -(rcos * -16) * 12 = -153408 FIX = -2.3408 px/tick
 *   velY = -(rsin *  16) * 12 = +771264 FIX = +11.7686 px/tick
 * |v| = 12.0 px/tick, 11.25 degrees left of vertical (research 2.6).
 * Per line, 4 RNG draws in this exact order: x0 = rand&0x1FF
 * (0..511 screen hi), x1=x0; y0 = -(rand&0xF), y1=y0; px/py seeded
 * hi=x1/y1 lo=0; delay = (rand&0xF)+12; priority flag = rand&1
 * (native player zPriority +/-2; stored, unused by the SNES draw --
 * see .c).  Colours are the fixed native endpoints top
 * (0x1F,0x1F,0x30) -> bottom (0x3F,0x50,0x7F), drawMode 0x31.
 * Then: params==1 -> blue-tint latch (below); subTimer = 0x160
 * (increments only, never kills -- stored for fidelity); SFX 0x708
 * iff params<32 && !(params&3) (params 0,4,...,28: 8 plays).
 *
 * E011 step 1 (every tick after spawn): per line, in index order,
 * px.hi=x1, py.hi=y1 (lo preserved), px+=velX, py+=velY, x1=px.hi,
 * y1=py.hi.  Phase A (timer==0): the line stays a point at (x0,y0)
 * until y1 > delay, then freezes xLength=x0-x1, yLength=y0-y1,
 * timer++.  Phase B (timer>0): top follows bottom
 * (x0=x1+xLength, y0=y1+yLength); if any line's y0 >= 0xD8 (216) the
 * whole entity's step becomes 2 (remaining lines this tick still
 * update).  subTimer++ per tick.  Step 2: destroy; the native
 * post-switch line still writes the crash lock (below).  The US build
 * has NO params==0x28 -> unk4E branch (HD/PSP only, research 2.6);
 * it is deliberately not implemented.
 *
 * Crash lock (plT3): native E011 writes g_Player.timers[PL_T_3] = 16
 * at the end of every live call incl. step 0 (success), step 1 and
 * the step-2 destroy tick (pl_subweapon_holywater.c:216; the
 * prim-alloc-fail early return at :125-128 is the only no-write
 * path).  This module mirrors those call sites exactly:
 * fsm->pl_t3 = 16 on spawn-step0 success, on each step-1 update and
 * on the step-2 destroy tick.  The factory-slot-full retry creates
 * no entity and writes nothing (documented port adaptation of the
 * alloc-fail path, research 4.2).  pl_t3 blocks a second Holy crash
 * (richter_fsm.c tryCrash guard) for 16 ticks after the last hydro
 * entity dies (research S16).
 *
 * Latch at params==1 (task spec; read this before "fixing" it):
 * this module calls rich_fsm_crash_latch(fsm) on the params==1 spawn
 * tick (T+53 in a single-cast run), together with the native
 * blue-tint latch that fires at the same tick.  RESEARCH DIVERGENCE,
 * documented deliberately: in native/session19 the params==1 latch
 * is the FADE (SetFadeMode FADE_BLUE_TINT, pl_subweapon_holywater.c:
 * 167-169), and the US hydro crash has no unk4E write at all --
 * research 2.9/4.3/7.2 say "never rich_fsm_crash_latch for 16"
 * because the FSM hydrostorm state exits on anim-end/airborne
 * (richter_fsm.c:875-892), never on the latch snapshot.  The call
 * required by the task is therefore behaviourally inert in the
 * current FSM (unk4e=1 is ignored by the hydrostorm branch and is
 * cleared by the next tryCrash), and it is kept as a single
 * clearly-marked line in the .c so integration can delete it if it
 * prefers the research position.  It must be called exactly once
 * per cast (guarded by params==1), never at params==0x28.
 *
 * Blue tint (FADE_BLUE_TINT): core state only, exact native
 * timeline (dra/624DC.c case 3; research 3.4, verify section 3):
 * latched at the params==1 spawn tick (age 0); level = age for
 * ages 0..31 (ramp 0..31), 31 for ages 32..193 (162-tick hold incl.
 * both transition duplicates), 224-age for ages 194..224 (decay
 * 30..0), 0 from age 225.  A second cast's params==1 re-latches
 * (restarts age 0), mirroring SetFadeMode.  Live bridge v1 is a
 * NO-OP: the level is tracked internally and never recolours base
 * sprites/BG or weapon palettes (locked constraint; research 5.5,
 * verify section 5 item 10).  Making the tint visible is a separate
 * scoped user decision, not a worker decision.
 *
 * Damage (hitboxState 0x82, research 2.7): 0x80 = no position test;
 * the native gate is defender-anchor based: anchor screen hi
 * strictly inside x in (-32,288), y in (-32,256), class match,
 * per-entity invuln = nfi 32 (decremented before each update; set
 * on hit).  This module has no shared-file edits available, so the
 * gate is approximated with one RichSub_DamageRect per live entity
 * per tick (post-update, invuln-gated, dead entities skipped):
 * centre = screen (128,112) + view (the exact gate-rect centre),
 * half-extents (160,144) (the exact gate-rect halves; the visible
 * 256x240 screen box is subsumed).  RichSub_DamageRect tests strict
 * AABB overlap against each victim's SMW clipping rect, so the
 * effective gate is widened by victim size at the edges -- the
 * documented v1 trade of research 4.6.  The exact anchor test needs
 * a RichterStep screen-wide bridge (shared edit, out of scope here).
 * Containers/blocks: stubbed (no RichSub_HitBlock calls -- a
 * screen-wide block sweep would break every on-screen block;
 * research 4.6 v1 deviation, W14 block-sampling policy later).
 * Hit cadence with per-entity nfi 32 and a fresh entity every 6
 * ticks is one hit per entity, staggered (research S12).
 *
 * RNG: self-contained copy of the session19 BIOS LCG (seed 1,
 * state = state*0x41C64E6D + 0x3039, out = (state>>16)&0x7FFF),
 * owned by this module and drawn ONLY by E011 step 0, 4 draws per
 * line in native order (x, y, delay, priority).  A full cast draws
 * sum(primcounts)*4 = (40*32 + 80)*4 = 5440 values.  Session19
 * shares one stream across families; per-module streams are the
 * documented port divergence (research 2.8/6.6).  The crash attempt
 * itself draws nothing (RichHolyC_OnAttempt is a no-op).
 *
 * Tick order inside RichHolyC_Tick (verify C6 restated for this
 * module; session19 order: projectile pass -> player crash attempt
 * -> factory pass):
 *   1. invuln-- for pre-existing entities (born before this tick);
 *   2. updates of existing entities in REVERSE spawn-serial order,
 *      each followed immediately by its post-update hit test
 *      (step-2 destroy ticks write pl_t3 and skip the hit test);
 *   3. crash attempt: one-tick out->spawn_crash==16 -> allocate a
 *      BP12 pending, play voice 0x700 (only on successful alloc);
 *   4. factory pass: origin-2 follow snapshot, delay decrement,
 *      spawn+step0 same tick / critical retry on pool-full.
 * Entities born in phase 4 never move or hit-test until next tick.
 * Hydro entities are KEEP_ALIVE_OFFCAMERA and POS_CAMERA_LOCKED:
 * line coords are screen-space hi for life, never camera-shifted
 * and never culled (research 2.9; draw must NOT subtract view --
 * the Agunea habit is wrong here, verify C1).  The view is used
 * only for the player spawn snapshot and the damage centre.
 * Pause/mode!=20 freeze implicitly: Tick is not called while gated.
 *
 * Render (RichHolyC_Draw / RichHolyC_Upload):
 *   - Each visible line (phase B, timer>0; phase-A points draw
 *     nothing, as native zero-length LINE_G2) is rasterised
 *     Agunea/Rebound-style: 16x16 thin-line tiles centred along the
 *     segment at <=16 px Chebyshev spacing, direction quantised to
 *     the 9 undirected 11.25-degree bases + VFLIP for negative
 *     slopes (hydro is base 7 + VFLIP in practice).  Per-tile
 *     colour = native endpoint gradient interpolated at the tile
 *     centre, quantised to the synthesised ramp below (within-tile
 *     gradient is dropped, Rebound precedent).
 *   - Palette: logical id 5, priority 11, claimed lazily on the
 *     first emitted entry of a frame and only while live.  The row
 *     is a synthesised blue ramp derived from the native LINE_G2
 *     endpoints (see .c; channels converted to 5-bit and doubled
 *     for opaque-SNES visibility -- nearest holy_water_pal[1]
 *     mapping was rejected because it quantises the upper rain to
 *     the near-black index 2).  Id 0 (body) is never touched.
 *   - VRAM: per-frame dynamic pool of at most
 *     RICH_HOLYC_MAX_REQ 16x16 homes taken first-use from aligned
 *     2x2 cells (home, home+1, home+16, home+17) in the Agunea
 *     allocation order: bank-0 cells (rows 6..14 step 2, even cols,
 *     skipping the 0xE0 line-single cell), then bank-1 cells whose
 *     members all stay below the HUD span.  Every home is >= 0x60
 *     (cell-aligned; 0x52 is only the byte-address floor, verify
 *     C3) and no member slot ever falls in 0x1EA..0x1FF (the HUD
 *     prize-icon span, uploaded after RichSub_Upload every frame).
 *     Upload regenerates tile bytes and re-DMAs every recorded
 *     variant each mode-20 upload while live (Rebound style);
 *     nothing is cached in VRAM across frames.
 *   - OAM budget: strict cap RICH_HOLYC_MAX_ENTRIES (default 64 =
 *     the whole low pool 0..63; RichOam_AllocLow failure is the
 *     backstop and HUD/whip claims already taken are honoured).
 *     Emission is round-robin by tile ordinal across ALL visible
 *     segments (oldest entity first, line index order within an
 *     entity), so under exhaustion every wave keeps its earliest
 *     tiles and later waves fade deterministically (verify C5:
 *     worst-case tiles >> 64, the drop order is mandatory, not
 *     contingency).  Offscreen tiles are culled silently before
 *     allocation and never counted as dropped.
 *   - Agunea arbitration: homes above overlap Agunea's layout and
 *     palette id 5 is Agunea's white row, so integration must
 *     execute exactly one of: (a) call RichHolyC_Draw AFTER
 *     RichAgDraw_Frame -- this module then emits/registers nothing
 *     while RichAgDraw_LastEntries() > 0, and Upload re-checks the
 *     same gate; Agunea upload must be skipped on holy-emitting
 *     frames; or (b) preferred, Rebound-style: when
 *     RichHolyC_Count() > 0, RichAgDraw_SetSuppressed(1) + Frame
 *     (entries read 0, no palette claims) and skip the Agunea
 *     upload, drawing/uploading Holy instead.  Both are safe with
 *     this module; (a) is enforced internally, (b) is the cleaner
 *     frame.  Upload is internally gated on Count() > 0 and on
 *     this frame's Draw having recorded requests; the mode-20
 *     gate stays at the single smw_rtl.c RichSub_Upload site.
 *
 * Integration contract (later wiring step, all mandatory):
 *   1. RichSub_Tick: call RichHolyC_Tick(fsm, out, fsm->tick) every
 *      gameplay tick after rich_fsm_step.  Detection is internal
 *      (out->spawn_crash == 16); the module plays voice 0x700
 *      itself -- do NOT also play it in the dispatcher.
 *   2. Zero/keep-zero kCrashTicks[16] and kCrashLatch[16] (both are
 *      currently 0) and exclude id 16 from the legacy crash
 *      controller, so the only latch source is this module's
 *      params==1 call (inert today, see above) and no legacy timer
 *      releases the lock.  This module never reads legacy timers.
 *   3. RichSub_Draw: RichAgDraw_Frame first (or suppressed when
 *      holy-live), then RichHolyC_Draw() -- see arbitration above.
 *   4. RichSub_Upload (mode-20 site only, before the pager):
 *      gated Agunea upload, then RichHolyC_Upload().
 *   5. RichSub_Reset: RichHolyC_Reset().  LiveCount: +=
 *      RichHolyC_Count().
 *   6. SFX loader: RichSfxPlay must know 0x700 and 0x708 (add ids
 *      to richter_sfx.c s_ids + ship sfx/sfx_0x700.wav and
 *      sfx/sfx_0x708.wav in both sfx dirs; research/verify section
 *      5 item 9).  No other ids are used by this module (0x68A is
 *      normal-vial only, a different wave).
 *
 * Canonical references: research_w9_holy_hydro.md sections
 * 2.2/2.6/2.7/2.8/3.4/4.2/5.2-5.5, verify_w9_holy_hydro.md
 * C1/C3/C5/C6 + section 5 constraints, native
 * pl_subweapon_holywater.c:111-217.
 */
#ifndef RICH_HOLY_CRASH_H
#define RICH_HOLY_CRASH_H

#ifdef RICHTER_PORT

#include <stdint.h>
#include "richter_fsm.h"

/* Identity (research section 1). */
#define RICH_HOLYC_PLW             3u   /* PL_W_HOLYWATER (crash parent) */
#define RICH_HOLYC_CRASH_ID        16u  /* PL_W_HYDROSTORM */
#define RICH_HOLYC_BP_CRASH        12u  /* BP_HYDROSTORM -> E11 */
#define RICH_HOLYC_ENT_CRASH       11u  /* ENT_HYDRO */

/* BP12 factory row (research section 1). */
#define RICH_HOLYC_CAST_SPAWNS     48u  /* BP12 amount */
#define RICH_HOLYC_FACTORY_CYCLE   6u   /* BP12 timerCycle */
#define RICH_HOLYC_FACTORY_DELAY   48u  /* BP12 timerDelay */
#define RICH_HOLYC_FIRST_SPAWN     47u  /* rel. activation tick T */
#define RICH_HOLYC_LAST_SPAWN      329u /* 47 + 47*6 */

/* E11 constants (native pl_subweapon_holywater.c:111-217). */
#define RICH_HOLYC_MAX_LINES       32   /* primcount, params < 40 */
#define RICH_HOLYC_VEL_X_FIX       (-153408) /* -2.3408 px/tick */
#define RICH_HOLYC_VEL_Y_FIX       771264    /* +11.7686 px/tick */
#define RICH_HOLYC_KILL_Y0         0xD8 /* 216: any y0 >= -> step 2 */
#define RICH_HOLYC_SUBTIMER_INIT   0x160 /* non-kill counter seed */
#define RICH_HOLYC_NFI             32u  /* row-16 nfi, per entity */
#define RICH_HOLYC_DELAY_MIN       12   /* (rand&0xF)+12 */

/* Damage gate rect (research 2.7): screen (-32,288) x (-32,256). */
#define RICH_HOLYC_GATE_CX         128  /* screen gate centre x */
#define RICH_HOLYC_GATE_CY         112  /* screen gate centre y */
#define RICH_HOLYC_GATE_HW         160  /* gate half width  */
#define RICH_HOLYC_GATE_HH         144  /* gate half height */

/* Blue-tint timeline ages (research 3.4). */
#define RICH_HOLYC_TINT_RAMP_END   31u  /* ages 0..31: level = age */
#define RICH_HOLYC_TINT_HOLD_END   193u /* ages 32..193: level 31 */
#define RICH_HOLYC_TINT_DECAY_END  224u /* ages 194..224: 30..0 */

/* SFX ids (RichSfxPlay).  Integration must add both to the loader
 * (0x700 voice at activation; 0x708 rain at params 0,4,...,28). */
#define RICH_HOLYC_SFX_VOICE       0x700u /* VO_HYDRO_STORM */
#define RICH_HOLYC_SFX_RAIN        0x708u /* RIC_HYDRO_STORM_ATTACK */

/* Pools.  Hydro pool 8 (research 4.2: measured concurrency 4-6,
 * +slack; pool-full retries instead of dropping).  Pendings 4 =
 * stacked-cast insurance far beyond the FSM pl_t3 serialisation. */
#define RICH_HOLYC_MAX_HYDRO       8
#define RICH_HOLYC_MAX_PEND        4

/* Render budgets. */
#define RICH_HOLYC_MAX_ENTRIES     64   /* low OAM pool 0..63 (cap) */
#define RICH_HOLYC_MAX_REQ         64   /* dynamic tile-variant homes */
#define RICH_HOLYC_LINE_BASES      9    /* 11.25-degree undirected bases */
#define RICH_HOLYC_PAL_ID          5u   /* synthesised blue ramp, prio 11 */
#define RICH_HOLYC_PAL_PRIO        11u
#define RICH_HOLYC_PRIO            3u   /* SNES OBJ priority bits */

/* Clear all crash state (level load / reset): pools, factories,
 * tint state, RNG reseed to 1, per-frame stream. */
void RichHolyC_Reset(void);

/* Advance one gameplay tick.  Call every tick after rich_fsm_step
 * with the same (fsm, out) pair plus tick = fsm->tick.  Detects
 * activation via the one-tick out->spawn_crash == 16, plays voice
 * 0x700 there, spawns E011 params 0..47 at T+47+6k, plays rain SFX
 * 0x708 at params 0,4,...,28, latches tint (+ FSM latch call, see
 * header) at params==1, and writes fsm->pl_t3 = 16 per native call
 * sites.  Own tick counter drives all scheduling (pause-safe). */
void RichHolyC_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick);

/* Emit this frame's rain OAM entries (low pool only, round-robin)
 * and lazily register palette id 5.  Call once per mode-20 frame
 * AFTER RichAgDraw_Frame (or with Agunea suppressed -- see header
 * arbitration).  Silent while Agunea entries > 0. */
void RichHolyC_Draw(void);

/* Upload this frame's recorded tile variants to VRAM.  Call from
 * RichSub_Upload (mode-20 gate lives at the smw_rtl.c call site),
 * after the gated Agunea upload and before RichVramPager_Frame.
 * No-op unless live and this frame's Draw recorded requests. */
void RichHolyC_Upload(void);

/* Live hydro entities + active BP12 factories (0..12 in practice
 * far fewer; upload gating / Agunea-suppression key). */
int RichHolyC_Count(void);

/* Attempt hook, kept for dispatcher symmetry.  Deliberate no-op:
 * the crash attempt consumes no grunt/RNG draw (native tryCrash
 * draws nothing; activation is detected in RichHolyC_Tick). */
void RichHolyC_OnAttempt(void);

#endif /* RICHTER_PORT */
#endif /* RICH_HOLY_CRASH_H */
