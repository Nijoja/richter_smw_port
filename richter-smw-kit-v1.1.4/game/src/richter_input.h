/* richter_input.h - fork-local SMW joypad -> RichInput adapter.
 *
 * Self-contained copy of the verified adapter semantics from
 * out/reconcile/richter_input.{h,c} + out/reconcile/richter_port.h
 * (RichInput). This header is the sole owner of RichInput in the fork:
 * the obsolete 13-field RichInput / RichSyncInputFromSMW scaffold in
 * richter_port.h was removed (see port/gen/fork_input_selftest/
 * SESSION_NOTES_M0.md).
 *
 * Include order: include this header directly; it defines its own
 * RichInput and pad masks and must NOT include reconcile or fork
 * richter_port.h (no cross-includes per CONTRACT.md). richter_port.h
 * includes THIS header for the RichInput used by its stub signatures.
 *
 * The four input bytes are the post-PollJoypadInputs values from
 * src/smw_00.c:575-595. They are NOT raw $4218/$4219:
 *
 *   hold1 bit7 = B|A   (line 591 ORs hold2 & 0xC0 into hold1)
 *   hold1 bit6 = Y|X
 *   press1 bit7 = B press only; A press stays in press2 bit7
 *   press1 bit6 = Y press | X press (line 593 ORs press2 & 0x40)
 *
 * Consequences used by the adapter:
 *   - jumpHeld  = B|A (hold1 bit7); jumpPressed = B press | A press.
 *   - attackHeld= Y only, recovered as (hold1 bit6 & ~hold2 bit6), or L.
 *   - attackPressed excludes an X press via ~(press2 bit6), so pressing X
 *     for Item Crash does not also start a whip.
 *   - crashHeld = X|R, crashPressed = X press | R press.
 *   - subPressed = attackPressed while Up is held, or a Select press.
 *     Holding Up after the attack tap does not re-fire.
 *   - runHeld = Y|X exactly as SMW sees bit6.
 *
 * Rising edges are produced from both the hardware press bytes and a
 * prevHold1/prevHold2 latch.
 *
 * C99; TCC 0.9.27 clean. Only <stdint.h> is included.
 */
#ifndef RICHTER_INPUT_H
#define RICHTER_INPUT_H

#include <stdint.h>

/* Number of semantic action edges exposed: jump, attack, sub, crash,
 * run, start (directions are tracked separately). Documentation only. */
#define RICH_INPUT_ACTION_EDGES 6

/* ------------------------------------------------------------------ */
/* Verified SMW controller masks (see richter_input.c for derivation) */
/*   hold1 = JOY1H, then OR (hold2 & 0xC0):                          */
/*     bit7 = B or A     bit6 = Y or X     bit5 Select  bit4 Start    */
/*     bit3 Up           bit2 Down         bit1 Left    bit0 Right    */
/*   hold2 = JOY1L & 0xF0:                                            */
/*     bit7 A            bit6 X            bit5 L       bit4 R        */
/*   press1 = raw JOY1H edges, then OR (press2 & 0x40):               */
/*     bit7 B press only (A press is NOT mirrored here)               */
/*     bit6 Y press or X press                                        */
/*   press2 = raw JOY1L & 0xF0 edges: A, X, L, R presses              */
/* ------------------------------------------------------------------ */
#define RICH_PAD1_B      0x80u
#define RICH_PAD1_Y      0x40u
#define RICH_PAD1_SELECT 0x20u
#define RICH_PAD1_START  0x10u
#define RICH_PAD1_UP     0x08u
#define RICH_PAD1_DOWN   0x04u
#define RICH_PAD1_LEFT   0x02u
#define RICH_PAD1_RIGHT  0x01u
#define RICH_PAD1_DIRS   0x0Fu

#define RICH_PAD2_A 0x80u
#define RICH_PAD2_X 0x40u
#define RICH_PAD2_L 0x20u
#define RICH_PAD2_R 0x10u

/* ------------------------------------------------------------------ */
/* RichInput                                                          */
/*   One tick of input. Every field is normalised to 0/1. `*Held` is  */
/*   the state after SMW's merge; `*Pressed` is a rising edge.        */
/* ------------------------------------------------------------------ */
typedef struct {
    /* D-pad */
    uint8_t left, right, up, down;
    uint8_t leftPressed, rightPressed, upPressed, downPressed;

    /* Richter actions. Canonical mapping:
     *   jump    B or A            (SotN Cross / Circle)
     *   attack  Y, or L alt       (SotN Square; source also maps shoulders)
     *   sub     Up + attack, or Select dedicated
     *   crash   X, or R alt       (SotN Triangle)
     *   run     Y or X            (SMW run; also drives vanilla physics)
     */
    uint8_t jumpHeld, jumpPressed;
    uint8_t attackHeld, attackPressed;
    uint8_t subHeld, subPressed;
    uint8_t crashHeld, crashPressed;
    uint8_t runHeld, runPressed;

    uint8_t startHeld, startPressed;
    uint8_t selectHeld, selectPressed;

    /* Raw SNES buttons. B and Y are exact only while A / X are released:
     * hold1 bit7 is B|A and bit6 is Y|X. The *Pressed fields for B and
     * Y are exact (press1 is built before the merge). */
    uint8_t bHeld, bPressed;
    uint8_t yHeld, yPressed;
    uint8_t aHeld, aPressed;
    uint8_t xHeld, xPressed;
    uint8_t lHeld, lPressed;
    uint8_t rHeld, rPressed;

    /* Raw SMW bytes, kept for tests, replay and integration overrides. */
    uint8_t hold1, press1, hold2, press2;

    /* Previous holds; the adapter's own rising-edge latch. */
    uint8_t prevHold1, prevHold2;
} RichInput;

/* Zero every field, including the previous-hold latch. NULL is ignored. */
void rich_input_reset(RichInput *in);

/* Consume one poll of the four bytes written by PollJoypadInputs().
 * Call once per tick. press1/press2 may be zero when a caller only has
 * holds; the internal prevHold latch still produces correct rising
 * edges. NULL is ignored. */
void rich_input_update(RichInput *in,
                       uint8_t hold1, uint8_t press1,
                       uint8_t hold2, uint8_t press2);

/* Pure gameplay gate (no globals, no I/O): returns 1 only when
 * game_mode == 20 && !display_message && !flag_pause &&
 * !freeze_player && !sprites_locked && !end_level &&
 * player_state == 0, else 0. */
int rich_input_is_gameplay_active(uint8_t game_mode, uint8_t display_message,
                                  uint8_t flag_pause, uint8_t freeze_player,
                                  uint8_t sprites_locked, uint8_t end_level,
                                  uint8_t player_state);

/* Narrow in-level predicate for vanilla-control suppression. It deliberately
 * ignores display_message and sprites_locked: both can be set while the player
 * still runs physics (level-start pan, message-box bounce), and suppressing
 * the vanilla A/Y/L/R paths must not depend on them. */
int rich_input_is_in_level(uint8_t game_mode, uint8_t player_state,
                           uint8_t flag_pause, uint8_t freeze_player,
                           uint8_t end_level);

#endif /* RICHTER_INPUT_H */
