/* rich_holy_normal.h - Holy Water normal (PLW 3 / BP6 -> E007 vial,
 * E008 flame, E035 glass, E005 ember variant 3) for the Richter-in-SMW
 * subweapon port.  Worker deliverable: NORMAL behaviour only.  Hydro
 * Storm (crash 16) is a separate module; nothing here owns PLW 3 crash.
 *
 * Sources (see reports/research_w9_holy_hydro.md +
 * reports/verify_w9_holy_hydro.md C1-C14):
 *  - Native family: pl_subweapon_holywater.c (E035 :14-106, E007
 *    :291-436, E008 :441-584, collision :220-284), E005 variant 3 in
 *    pl_blueprints.c:989-1228.  Session19 oracle HC module
 *    (engine.js:9055-10393) is statement-for-statement identical except
 *    the two documented holes (vial hitFlags, ember placeholder), where
 *    native wins per research SS3.2.
 *  - BP6 [7,1,1,0,1,3,8,1,1]: delay 8, origin 3 (follow player while not
 *    hit); player-created factory decrements on the creation tick, so
 *    vial step 0 runs at throw+7 at the player's live position.
 *  - Vial: speed exactly 6.0 px/tick, NO gravity in flight; right base
 *    0xDC0 (1 RNG draw) vx~+3.81 vy~+4.64, left base 0x9C0 (2 draws,
 *    first discarded) vx~-4.64 vy~+3.81 - asymmetric, preserved.
 *    Shatter on ground contact OR wall SIDE contact (C1: wall flip
 *    velX=-velX then colRes=1, shatters same tick) OR tick-start
 *    pre-hit (C2, exactly-once; post-update vial hit test suppressed).
 *    Tail: 80-tick invisible roll/fall (steps 3/4), flame factory every
 *    4 ticks at entry timers 76,72,...,0 (20 spawns).
 *  - Flame E008/BP7: 4 stacked GT4 quads, height 3..73, UV phase by
 *    GLOBAL tick&7 (all flames share phase), hitbox active only
 *    timer%4==0 && timer>=0x15, per-flame cooling fade when
 *    timer <= variant*2+0x18 (variant = factory param = vial unk82).
 *    Derived concurrent ceiling 20 (not hard-capped at measured 13).
 *  - Glass E035/BP40: 8 carriers + 8 G4 shards, 48 RNG draws in prim
 *    order at step 0, 20 ticks, gravity FIX(36/128), no pl_t3 write.
 *  - Ember E005 variant 3/BP4: 24 native RNG draws (6 tiles x4) at
 *    step 0; step-1 double-decrement of unk7C (case3 falls through
 *    into case4) destroys it on step-1 tick 16 (C4, not 31).  Pool 8.
 *    Visual: no OAM in v1 (1px tiles below SNES granularity; logic/RNG
 *    exact) - documented stub, research SS5.2.
 *  - Screen-space core (NO double camera subtraction in Draw): entity
 *    positions are screen Q16 (player world pos minus view at capture,
 *    then per-tick camera-delta compensation inside the update).
 *    Collision probes convert screen+view -> world (added once).
 *  - pl_t3 (crash lock): vial/flame updates write fsm->pl_t3 = 2 every
 *    live call except their death calls; glass/ember never write.
 *    rich_fsm_projectile_end(fsm,3) fires exactly once per throw
 *    (vial despawn / BP6 cancel / pool-full).
 *
 * RNG: self-contained BIOS LCG copy in this module (seed 1 at Reset,
 * state*0x41C64E6D+0x3039, out (state>>16)&0x7FFF) - same recurrence as
 * rich_agunea_game.c.  The shared oracle stream is not reachable from
 * the fixed Tick(fsm,out,tick) interface, so draws come from this
 * stream in oracle order: 1 grunt draw at the successful throw event,
 * vial angle (1 right / 2 left), glass 48, flame 3 (+2 at step 1),
 * ember 24.  Whip-bridge private stream divergence is pre-existing
 * and out of scope (research SS2.8).
 *
 * Tick order in RichHolyN_Tick (verify SS5.6 / research SS4.3):
 *   spawn event (grunt draw + BP6 creation) -> invuln-- ->
 *   vial pre-hit (step-1 only, last-tick box) -> entity updates in
 *   reverse spawn order (camera compensation, then step, then
 *   offscreen cull inside the wrapper; post-update hit test per entity
 *   immediately after its update, skipped when dead/culled, and
 *   suppressed entirely for the vial per C2) -> factory pass
 *   (entity-created factories skip their creation tick; origin
 *   follow/stun-cancel before delay decrement; spawn+step0 same pass,
 *   newborns get no update/hit test that tick).
 *
 * Draw/upload:
 *   - Draw gates on RichAgDraw_LastEntries()==0 (Axe precedent): while
 *     Agunea emitted entries this frame holy emits nothing and registers
 *     no palettes (its homes/palette ids 4/5/6 are shared).  Integration
 *     must ALSO suppress Agunea draw/upload on holy-live frames
 *     (RichAgDraw_SetSuppressed / skip Ag upload when
 *     RichHolyN_Count()>0), exactly as for Rebound/Axe.
 *   - Priorities: vial prio 3 (over body, inferred), flames/glass
 *     prio 2 (behind body prio 3 - S17 19/19 behind-body verdict).
 *   - OAM drop order (C5, 20-flame worst case = 1+8+80 = 89 > 64 pool):
 *     vial -> glass shards -> flames oldest-first, whole-flame atomic,
 *     quads bottom-first within a flame.  Drops counted.
 *   - Palettes via RichPal_Register only while emitting: id 4 vial
 *     holy_water_pal[0] (0x12F) prio 10, id 5 flame/glass
 *     holy_water_pal[1] (0x1B0) prio 11, id 6 faded flame
 *     (pal[1] scaled x0.5) prio 12.
 *   - VRAM homes (C3): aligned 2x2 cells starting slot 0x60, singles
 *     in row 14; bbox 0x60..0xEB, NEVER the HUD span 0x1EA..0x1FF
 *     (RichHudItem_Upload runs after RichSub_Upload and owns it).
 *     Upload only while live, mode-20 gate stays in smw_rtl.c.
 *     Flame tiles are the rebuilt GT4 slice bakes in
 *     rich_holy_extra_art.c (rich_holy_flame_tiles[phase][slice]);
 *     vial uses holy_water_tiles[0]/holy_water_frames[0].
 *
 * SFX used here (RichSfxPlay): shatter 0x68A at vial shatter; throw
 * grunt voices 0x6F9/0x6FA/0x6FB for buckets 0..2 (bucket = draw % 6,
 * 3..5 silent).  INTEGRATION MUST ADD loader ids 0x68A (and, for the
 * crash module, 0x708/0x700) to richter_sfx.c s_ids + ship
 * sfx/sfx_0x68A.wav (+0x708/0x700) into both sfx/ dirs; grunts are
 * already loaded.  Until then RichSfxPlay(0x68A) is a silent no-op.
 */
#ifndef RICH_HOLY_NORMAL_H
#define RICH_HOLY_NORMAL_H

#include <stdint.h>
#include "richter_fsm.h"

#ifdef RICHTER_PORT

/* PLW / blueprint / entity / subweapon-def constants (research SS1). */
#define RICH_HOLYN_PLW            3u
#define RICH_HOLYN_BP_VIAL        6
#define RICH_HOLYN_BP_FLAME       7
#define RICH_HOLYN_BP_EMBER       4
#define RICH_HOLYN_BP_GLASS       40
#define RICH_HOLYN_ENT_VIAL       7
#define RICH_HOLYN_ENT_FLAME      8
#define RICH_HOLYN_ENT_GLASS      35
#define RICH_HOLYN_ENT_EMBER      5
#define RICH_HOLYN_VIAL_ATTACK    5u
#define RICH_HOLYN_VIAL_NFI       32u
#define RICH_HOLYN_VIAL_CHAIN     1u
#define RICH_HOLYN_FLAME_ATTACK   8u
#define RICH_HOLYN_FLAME_NFI      16u
#define RICH_HOLYN_TAIL_TIMER     0x50   /* vial/flame ext.timer at arm */

/* Pools (research SS4.2, sized from derived ceilings + slack). */
#define RICH_HOLYN_MAX_VIAL       2      /* chainLimit 1 + slack */
#define RICH_HOLYN_MAX_FLAME      24     /* derived ceiling 20 + slack */
#define RICH_HOLYN_MAX_GLASS      2      /* one per shatter */
#define RICH_HOLYN_MAX_EMBER      8      /* C4: <=5 concurrent, >=8 */
#define RICH_HOLYN_MAX_FACTORY    16     /* transient queues */
/* BP6 delay 8 with created-tick decrement => step 0 at throw+7. */
#define RICH_HOLYN_VIAL_DELAY     7u

/* SFX ids played through RichSfxPlay (richter_sfx.h). 0x68A needs a
 * loader-table entry + WAV at integration (see header note). */
#define RICH_HOLYN_SFX_SHATTER    0x68Au
#define RICH_HOLYN_SFX_GRUNT_A    0x6F9u
#define RICH_HOLYN_SFX_GRUNT_B    0x6FAu
#define RICH_HOLYN_SFX_GRUNT_C    0x6FBu

/* Logical palette ids (shared with Agunea; gated draw, see header). */
#define RICH_HOLYN_PAL_VIAL       4u     /* holy_water_pal[0] 0x12F */
#define RICH_HOLYN_PAL_FLAME      5u     /* holy_water_pal[1] 0x1B0 */
#define RICH_HOLYN_PAL_FADED      6u     /* pal[1] scaled x0.5 */
#define RICH_HOLYN_PAL_PRIO_VIAL  10u
#define RICH_HOLYN_PAL_PRIO_FLAME 11u
#define RICH_HOLYN_PAL_PRIO_FADED 12u

/* OBJ priorities: vial 3 over body; flames/glass 2 behind body. */
#define RICH_HOLYN_PRIO_VIAL      3u
#define RICH_HOLYN_PRIO_BEHIND    2u

/* Clear all pools/factories, reseed the local RNG stream to 1, drop
 * draw/upload diagnostics.  Safe before the first Tick. */
void RichHolyN_Reset(void);

/* Advance one gameplay tick.  `tick` is the FSM/world tick for this
 * frame (fsm->tick); flame UV phase is tick&7 (global, like native
 * g_GameTimer&7).  Detects a successful PLW 3 throw via
 * out->spawn_subweapon == 3 (one-tick event), consumes the grunt draw,
 * creates the BP6 factory.  Integration must bypass the legacy
 * RichSubPend/bolt path for PLW 3 (it spawns 1 tick late). */
void RichHolyN_Tick(RichFsm *fsm, const RichFsmOut *out, uint32_t tick);

/* Emit vial/glass/flame OAM entries (low pool) for this rendered frame.
 * Must run after RichAgDraw_Frame (Ag gate).  Embers draw nothing. */
void RichHolyN_Draw(void);

/* Upload vial/flame-slice/glass tiles to their VRAM homes.  No-op
 * while RichHolyN_Count() == 0.  Caller (RichSub_Upload) must gate to
 * mode 20 and skip the Agunea upload on holy-live frames. */
void RichHolyN_Upload(void);

/* Live count: active vials+flames+glasses+embers + pending factories.
 * This is the upload gate and the integration live contributor. */
int RichHolyN_Count(void);

/* Attempt hook for PLW 3.  Intentionally a no-op: the grunt RNG draw is
 * consumed only on the successful throw event inside RichHolyN_Tick
 * (rejected throws draw nothing, oracle-accurate for non-Agunea). */
void RichHolyN_OnAttempt(void);

/* Diagnostics for the integration draw probe (mirror RichAgDraw_Last*).
 * Entries/dropped are reset at the start of every RichHolyN_Draw. */
int RichHolyN_LastEntries(void);
int RichHolyN_LastDropped(void);

#endif /* RICHTER_PORT */
#endif /* RICH_HOLY_NORMAL_H */
