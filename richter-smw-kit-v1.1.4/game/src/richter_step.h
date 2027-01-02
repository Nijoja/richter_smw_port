/* richter_step.h - M3-A shadow bridge: SotN FSM observes real SMW frames.
 *
 * Shadow mode: rich_step_tick() runs the verified FSM once per in-level
 * gameplay frame on the real input latch, but never publishes position,
 * velocity, pose or any other SMW state.  Vanilla physics is untouched.
 *
 * The body of richter_step.c is compiled only under RICHTER_PORT so the
 * vanilla build stays byte-identical to upstream.
 *
 * No variables.h here on purpose: smw_rtl.h includes this header before
 * variables.h in every fork TU, and variables.h's macros collide with the
 * rich_input_is_gameplay_active() parameter names.
 */
#ifndef RICHTER_STEP_H
#define RICHTER_STEP_H

#include <stdint.h>

/* Deterministic reset, seeded from the current SMW player position. */
void rich_step_reset(void);

/* Current SMW camera origin (mirror_current_layer1_xpos/ypos), integer px.
 * Used by weapon logic as the aguneaScreen viewport (fixed-camera levels keep
 * their canonical mirror; no camera state is written by this bridge). */
void rich_step_camera(int32_t *x, int32_t *y);

/* Sublevel/pipe transition: re-init motion from the new SMW position while
 * preserving hearts/subweapon.  Called from InitializeLevelRAM(). */
void rich_step_level_load(void);

/* Advance at most once per game frame (s_stepped latch). */
void rich_step_tick(void);

/* Clear the per-frame latch.  Called from GameMode14_InLevel_00C47E, which
 * runs every in-level frame (PlayerState00 is not called while paused or in
 * a message, so clearing the latch there would skip the first frame after
 * unpause). */
void rich_step_frame_begin(void);

uint8_t rich_step_owns(void);

/* SolidSpriteBlock platform-support hook (smw_01.c calls, RICHTER_PORT
 * builds only). TryCarrySnap: forced vanilla-identical snap when contact
 * fails for the tracked support slot. NoteSnap: record support after a
 * successful vanilla/forced snap. Definitions live under RICHTER_PORT in
 * richter_step.c; both are no-ops (return 0 / record nothing) whenever
 * Richter does not own the frame, so shadow mode is unaffected. */
int RichStep_PlatTryCarrySnap(uint8_t k);
void RichStep_PlatNoteSnap(uint8_t k);
void RichStep_PlatNoteSnapRect(uint8_t k, int32_t clip_x, int32_t clip_w);
uint8_t rich_step_clip(void);
uint8_t rich_step_state(void);
uint8_t rich_step_pose(void);
/* 1 while the native PL_T_INVINCIBLE timer is running (crash i-frames).
 * The five crash states (FLAME_WHIP / HYDROSTORM / THROW_DAGGERS /
 * SUBWEAPON_CRASH / STAND_IN_AIR) refresh it to 16 frames per tick
 * (pl_main.c:683-690) and the pinwheel crash blink rows 0/7 refresh 10
 * while flashing (pl_blueprints.c:2104-2106).  DamagePlayer_Hurt() ignores
 * hits for Richter while this returns 1 (no hurt, no subweapon drop, no
 * death). */
uint8_t rich_step_invincible(void);

/* ---- water / swim overlay ------------------------------------------------
 * In water levels / while swimming, vanilla SMW keeps owning the player's
 * motion (rich_step_owns() stays 0, nothing is published); the FSM runs a
 * grounded combat-only sandbox instead: normal whip/brandish and normal
 * subweapon throws work, special moves and item crash stay disabled.
 * rich_step_water() reports the last tick's overlay state for the emit
 * hooks (RichAfterimageEmit uses it like rich_step_owns()). */
uint8_t rich_step_water(void);
/* 1 while a water-mode whip/brandish/subweapon lock drives the body pose,
 * or while the Phase-1 0x80 crouch stance (unlocked) drives it. */
uint8_t rich_step_water_lock(void);
/* SMW-style facing (0 = left, 1 = right) for drawing the body/whip: the
 * water action lock's FSM facing wins so vanilla swim steering cannot flip
 * the sprite away from a live whip; otherwise vanilla facing. */
uint8_t rich_step_draw_facing(void);

/* Append one CSV row for `frame` (no-op when RICHTER_TRACE is unset). */
void rich_step_trace(uint32_t frame);

/* Autopilot injection: call from PollJoypadInputs after the P1/P2 merge and
 * before rich_input_update().  Does nothing unless RICHTER_AUTOPILOT loaded
 * successfully and the current poll is an in-level gameplay poll. */
void rich_autopilot_inject(uint8_t *hold1, uint8_t *press1,
                           uint8_t *hold2, uint8_t *press2);

/* 1 after the table has been served (or a shadow invariant aborted the run).
 * main.c uses this to leave the normal SDL teardown path. */
int rich_autopilot_finished(void);

/* Flush/close the trace on normal process exit. */
void rich_port_shutdown(void);

/* Whip bridge segments for draw and trace (see rich_whip_bridge.h).
 * Defined in rich_whip_bridge.c; declared here so richter_draw.c and the
 * trace see it without including the bridge header. */
int rich_step_whip_segs(int32_t fx[15], int32_t fy[15],
                        int32_t *step, int32_t *aim, int32_t *arm_frame);
/* 1 while the live whip was spawned with flame (poison_timer > 0 at spawn;
 * frozen per rope), 0 otherwise. Defined in rich_whip_bridge.c. */
int rich_step_whip_flame(void);

/* ---- SMW item-box mirror of the SotN subweapon (Agunea wave) -------------
 * Vanilla box value 5 means "a mapped SotN subweapon is held" (only PLW 9 /
 * Agunea today).  s_fsm.subweapon stays the inventory truth; the mirror in
 * richter_step.c keeps box==5 exactly while a mapped subweapon is held, so
 * DropReservedItem() spawns falling sprite 120 on hit and the HUD can draw
 * the prize frame.  Death/pit/time-up never write the box, so held state
 * persists through respawn exactly like a vanilla reserve item. */
uint8_t rich_step_subweapon(void);
uint8_t rich_step_box_plw(void);
/* HUD-primary pending prize: the newest per-sprite-seeded live prize
 * (see rich_step_prize_* below); lazily validated/promoted on read. */
uint8_t rich_step_pending_plw(void);
uint8_t rich_step_pending_slot(void); /* sprite slot k, or 0xFF when none */

/* SotN eject state (ported decomp EntityPrizeDrop step 7/3/4; two slots).
 * The OLD held subweapon ejects behind the player on a swap pickup and is
 * recollectible (swap-back) once settled.  Slot range 0..1; out-of-range
 * reads return 0.  pos reports the Q8 world centre. */
#define RICH_EJECT_FLIGHT  0u
#define RICH_EJECT_SPARKLE 1u
#define RICH_EJECT_SETTLE  2u
#define RICH_EJECT_BLINK   3u
uint8_t rich_step_eject_plw(uint8_t slot);
uint8_t rich_step_eject_phase(uint8_t slot);
uint16_t rich_step_eject_alive(uint8_t slot);
uint8_t rich_step_eject_sparkle(uint8_t slot);
int rich_step_eject_dot(uint8_t slot); /* flight dot ready (native tick 6) */
int rich_step_eject_flash_white(uint8_t slot); /* flash>=0x18 (white-strobe eligible) */
void rich_step_eject_pos(uint8_t slot, int32_t *x, int32_t *y);
/* Asset-array-43 index of the currently loaded level (3 = Top Secret Area),
 * or -1 when unknown.  Cached in rich_step_level_load() where the level-load
 * log identifies the level; read-only. */
int rich_step_current_level(void);
/* Room-003 item-box set variant: 0 on the 1st room-003 load of this
 * process, 1 on the 2nd, alternating thereafter.  Read by the smw_02.c
 * test-room block mapping (variant 0 = Dagger/Axe/Rebound/Vibhuti,
 * variant 1 = Cross/Stopwatch/Bible/Holy; Agunea box is invariant). */
int rich_step_box_set_variant(void);
/* items_frames[] index for plw's prize frame (14..22 -> 0..8), or -1 when
 * the plw is out of range.  PLWs 1..9 are enabled (boxes4); unmapped
 * values fall back safely (no box mirror, no icon, vanilla 120 draw). */
int rich_step_plw_hud_frame(uint8_t plw);
/* Grant a subweapon (FORCE_PLW first-init and future block grants): sets the
 * FSM inventory and, for a mapped plw on character 0, box=5. */
void rich_step_grant_subweapon(uint8_t plw);
/* DropReservedItem cleared box 5 and spawned falling sprite 120 at slot:
 * pending_plw takes the held plw, the inventory is cleared. */
void rich_step_on_drop_box5(uint8_t slot);
/* Seeded pending pickup (block prizes): register falling sprite 120 at slot
 * as a per-sprite prize seed (and the HUD-primary) WITHOUT touching the held
 * box or FSM inventory -- the plw is granted only on pickup via
 * rich_step_on_recollect(), which reads the slot's own seed. */
void rich_step_begin_pending(uint8_t plw, uint8_t slot);
/* Frame-mixed deterministic whole-game block-prize cycle
 * [1,2,3,4,7,8,5,6,9]: peek indexes by (s_block_prize_idx + s_frame % 9)
 * % 9, so the current game frame pseudo-randomly rotates the starting
 * point, while commit() still advances s_block_prize_idx by 1 (mod 9)
 * per converted block.  Same-frame blocks advance differently,
 * consecutive-frame blocks shift by +2 combined, and identical
 * inputs/frame timing replay deterministically.  The loop index resets
 * on new game; s_frame resets in rich_step_reset().
 * rich_step_next_block_prize() returns the next PLW and
 * advances (peek+commit); safe only where slot allocation cannot fail
 * (resolved r5 in {1,2,4}).  rich_step_block_prize_peek() returns the
 * frame-mixed current cycle PLW without advancing, and
 * rich_step_block_prize_commit() advances by 1 (mod 9): two-phase callers
 * for r5==12 (Yoshi-egg blocks) must peek up front and commit ONLY at the
 * spawn use-site, because the r5==12 high-priority allocation can fail
 * (FindFreeNormalSpriteSlot_HighPriority -> early return) before it.
 * Protected: 1-Up/P-Switch/Star/vine/no-item/multi-coin blocks.  See
 * rich_step_begin_pending() for the single pending slot caveat. */
uint8_t rich_step_next_block_prize(void);
uint8_t rich_step_block_prize_peek(void);
void rich_step_block_prize_commit(void);
/* Per-sprite prize storage (loose/dynamic expansion): PLW 1..9 in
 * spr_unused_table1fd6[slot] (12 slots, cleared by sprite init at smw_07.c:50).
 * Seed AFTER the slot's final InitializeNormalSpriteRAMTables.  The legacy
 * single pending slot is retained as the HUD-primary (newest registration);
 * grants are per-sprite, so simultaneous prizes never orphan. */
int     rich_step_prize_convert_ok(void); /* char0 && !boss-strip; gate for ALL conversions */
uint8_t rich_step_prize_plw(uint8_t slot);
uint8_t rich_step_prize_live_plw(uint8_t slot); /* mapped seed iff slot is a live
    sprite-120 prize (status!=0 && id==120 && seed mapped), else 0 */
void    rich_step_prize_seed(uint8_t slot, uint8_t plw);
uint8_t rich_step_prize_alloc(uint8_t slot); /* frame-mixed cycle peek+commit, then seed */
void    rich_step_prize_clear(uint8_t slot);
/* Falling sprite 120 (slot k) touched: if it carries a per-sprite seed,
 * restore inventory+box=5, clear the seed and eject a previously held
 * different subweapon.  Returns 1 when restored (caller plays the pickup
 * SFX and skips the vanilla effect). */
int rich_step_on_recollect(uint8_t slot);
/* A vanilla pickup stored over box 5 (decision: vanilla replaces): clear
 * the held SotN inventory.  A falling pending item is left recoverable. */
void rich_step_on_vanilla_replace(void);
/* Bowser-end box clear consumed box 5: held and falling SotN item are lost
 * (consistent with vanilla consuming the reserve at Bowser defeat). */
void rich_step_on_box5_cleared(void);
/* Falling item despawned / slot reused (slot 0xFF = any): pending is lost. */
void rich_step_on_pending_lost(uint8_t slot);
/* New game (box zeroed by vanilla): clear the mirror, re-arm the one-shot
 * FORCE_PLW override and the no-subweapon seed (PL_W_NONE; Flame Whip crash)
 * for the next level load. */
void rich_step_on_new_game(void);

/* HUD prize icon/falling draw, defined in richter_draw.c.  BeginFrame is
 * called once per in-level frame from the status-bar draw (before sprite
 * processing) so falling-sprite entries emitted during ProcessNormalSprites
 * and the box icon emitted post-sprites share one palette assignment. */
void RichHudItem_BeginFrame(void);
int RichHudItem_DrawFalling(int sx, int sy, uint8_t prio, uint8_t plw);
void RichHudItem_DrawOverworld(void);
void RichHudItem_Upload(void);
void RichHudItem_FrameMode14(void);
/* Called every rendered frame outside modes 14/20: restores the single
 * mode-14 palette row (if taken) before any level palette buffering can
 * snapshot the mirror, and drops any stale HUD entry list. */
void RichHudItem_ExitOverworld(void);

#endif /* RICHTER_STEP_H */
