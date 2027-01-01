/* richter_input.c - fork-local SMW joypad -> RichInput translator.
 *
 * Semantics are byte-identical to out/reconcile/richter_input.c; only
 * the file-static helper is renamed (rich_bit -> ri_bit, trap #7) and
 * string.h is avoided (reset is a byte loop) so <stdint.h> stays the
 * only dependency. rich_state_init() is deliberately NOT copied: it
 * depends on the reconcile RichState/RichAnim layout, which the fork
 * does not share (the fork's richter_draw.c uses the real anim package
 * directly).
 *
 * Bit derivation (READ-ONLY sources):
 *   fork/smw-richter/src/smw_00.c:575-595  PollJoypadInputs
 *   fork/smw-richter/src/smw_00.c:591      hold1 |= hold2 & 0xC0
 *   fork/smw-richter/src/smw_00.c:593      press1 |= press2 & 0x40
 *   fork/smw-richter/src/common_rtl.h:139-156  kJoypadH_x / kJoypadL_x
 *   fork/smw-richter/smw.ini:58-61,103     key/gamepad order
 *
 * No allocation, no I/O, no globals. C99; TCC 0.9.27 clean.
 *
 * The body is compiled only under RICHTER_PORT so the vanilla build
 * stays byte-identical to upstream.
 */
#include "richter_input.h"

#ifdef RICHTER_PORT

/* Extract a mask as 0/1. */
static uint8_t ri_bit(uint8_t v, uint8_t mask)
{
    return (uint8_t)((v & mask) != 0);
}

void rich_input_reset(RichInput *in)
{
    uint8_t *p; uint32_t i;
    if (!in) return;
    p = (uint8_t *)in;
    for (i = 0; i < sizeof(*in); i++)
        p[i] = 0;
}

void rich_input_update(RichInput *in,
                       uint8_t hold1, uint8_t press1,
                       uint8_t hold2, uint8_t press2)
{
    uint8_t e1, e2;      /* hold bits that rose since the last call */
    uint8_t aHeld, xHeld, lHeld, rHeld;
    uint8_t aPressed, xPressed, lPressed, rPressed;
    uint8_t bEdge, yEdge;

    if (!in) return;

    e1 = (uint8_t)(hold1 & (uint8_t)~in->prevHold1);
    e2 = (uint8_t)(hold2 & (uint8_t)~in->prevHold2);

    in->hold1 = hold1;
    in->press1 = press1;
    in->hold2 = hold2;
    in->press2 = press2;

    /* ---- D-pad ---------------------------------------------------- */
    in->right = ri_bit(hold1, RICH_PAD1_RIGHT);
    in->left  = ri_bit(hold1, RICH_PAD1_LEFT);
    in->down  = ri_bit(hold1, RICH_PAD1_DOWN);
    in->up    = ri_bit(hold1, RICH_PAD1_UP);

    in->rightPressed = (uint8_t)(ri_bit(press1, RICH_PAD1_RIGHT) |
                                 ri_bit(e1, RICH_PAD1_RIGHT));
    in->leftPressed  = (uint8_t)(ri_bit(press1, RICH_PAD1_LEFT) |
                                 ri_bit(e1, RICH_PAD1_LEFT));
    in->downPressed  = (uint8_t)(ri_bit(press1, RICH_PAD1_DOWN) |
                                 ri_bit(e1, RICH_PAD1_DOWN));
    in->upPressed    = (uint8_t)(ri_bit(press1, RICH_PAD1_UP) |
                                 ri_bit(e1, RICH_PAD1_UP));

    /* ---- A / X / L / R: exact, hold2 is not merged ---------------- */
    aHeld = ri_bit(hold2, RICH_PAD2_A);
    xHeld = ri_bit(hold2, RICH_PAD2_X);
    lHeld = ri_bit(hold2, RICH_PAD2_L);
    rHeld = ri_bit(hold2, RICH_PAD2_R);

    aPressed = (uint8_t)(ri_bit(press2, RICH_PAD2_A) |
                         ri_bit(e2, RICH_PAD2_A));
    xPressed = (uint8_t)(ri_bit(press2, RICH_PAD2_X) |
                         ri_bit(e2, RICH_PAD2_X));
    lPressed = (uint8_t)(ri_bit(press2, RICH_PAD2_L) |
                         ri_bit(e2, RICH_PAD2_L));
    rPressed = (uint8_t)(ri_bit(press2, RICH_PAD2_R) |
                         ri_bit(e2, RICH_PAD2_R));

    in->aHeld = aHeld;
    in->xHeld = xHeld;
    in->lHeld = lHeld;
    in->rHeld = rHeld;
    in->aPressed = aPressed;
    in->xPressed = xPressed;
    in->lPressed = lPressed;
    in->rPressed = rPressed;

    /* ---- B: hold1 bit7 is B|A. B-only is recoverable while A is up.
     * press1 bit7 is B's own edge (A's edge is in press2 bit7). The
     * fallback excludes an A edge so an A press is not reported as B. */
    in->bHeld = (uint8_t)(ri_bit(hold1, RICH_PAD1_B) & (uint8_t)!aHeld);
    bEdge = (uint8_t)(ri_bit(e1, RICH_PAD1_B) &
                      (uint8_t)!ri_bit(e2, RICH_PAD2_A) &
                      (uint8_t)!aHeld);
    in->bPressed = (uint8_t)(ri_bit(press1, RICH_PAD1_B) | bEdge);

    /* ---- Y: hold1 bit6 is Y|X. Y-only is recoverable while X is up.
     * press1 bit6 is Y|X; subtract a simultaneous X press. */
    in->yHeld = (uint8_t)(ri_bit(hold1, RICH_PAD1_Y) & (uint8_t)!xHeld);
    yEdge = (uint8_t)(ri_bit(e1, RICH_PAD1_Y) &
                      (uint8_t)!ri_bit(e2, RICH_PAD2_X) &
                      (uint8_t)!xHeld);
    in->yPressed = (uint8_t)((ri_bit(press1, RICH_PAD1_Y) &
                              (uint8_t)!ri_bit(press2, RICH_PAD2_X)) | yEdge);

    /* ---- semantic actions ----------------------------------------- */
    /* Jump mirrors SMW (B or A) and SotN (Cross or Circle). */
    in->jumpHeld    = (uint8_t)(ri_bit(hold1, RICH_PAD1_B) | aHeld);
    in->jumpPressed = (uint8_t)(in->bPressed | aPressed);

    /* Whip: Y, or the source's shoulder alternate L. A Y edge counts as
     * held for its own tick so pressed implies held. */
    in->attackPressed = (uint8_t)(in->yPressed | lPressed);
    in->attackHeld    = (uint8_t)(in->yHeld | lHeld | in->attackPressed);

    /* Item Crash: X (SotN Triangle), or R. */
    in->crashHeld    = (uint8_t)(xHeld | rHeld);
    in->crashPressed = (uint8_t)(xPressed | rPressed);

    /* SMW run is Y|X; exposed because vanilla physics reads it too. */
    in->runHeld    = ri_bit(hold1, RICH_PAD1_Y);
    in->runPressed = (uint8_t)(ri_bit(press1, RICH_PAD1_Y) |
                               ri_bit(e1, RICH_PAD1_Y));

    /* Select / Start. */
    in->selectHeld    = ri_bit(hold1, RICH_PAD1_SELECT);
    in->selectPressed = (uint8_t)(ri_bit(press1, RICH_PAD1_SELECT) |
                                  ri_bit(e1, RICH_PAD1_SELECT));
    in->startHeld     = ri_bit(hold1, RICH_PAD1_START);
    in->startPressed  = (uint8_t)(ri_bit(press1, RICH_PAD1_START) |
                                  ri_bit(e1, RICH_PAD1_START));

    /* Subweapon: Up + attack tap, or Select as a dedicated alternate.
     * Up must already be held when the attack edge arrives. */
    in->subHeld    = (uint8_t)((in->up & in->attackHeld) | in->selectHeld);
    in->subPressed = (uint8_t)((in->attackPressed & in->up) | in->selectPressed);

    in->prevHold1 = hold1;
    in->prevHold2 = hold2;
}

int rich_input_is_gameplay_active(uint8_t game_mode, uint8_t display_message,
                                  uint8_t flag_pause, uint8_t freeze_player,
                                  uint8_t sprites_locked, uint8_t end_level,
                                  uint8_t player_state)
{
    if (game_mode != 20) return 0;
    if (display_message) return 0;
    if (flag_pause) return 0;
    if (freeze_player) return 0;
    if (sprites_locked) return 0;
    if (end_level) return 0;
    if (player_state != 0) return 0;
    return 1;
}

int rich_input_is_in_level(uint8_t game_mode, uint8_t player_state,
                           uint8_t flag_pause, uint8_t freeze_player,
                           uint8_t end_level)
{
    if (game_mode != 20) return 0;
    if (player_state != 0) return 0;
    if (flag_pause) return 0;
    if (freeze_player) return 0;
    if (end_level) return 0;
    return 1;
}

#endif /* RICHTER_PORT */
