/* rich_palette.h - per-frame logical OBJ palette registry.
 *
 * OAM palette bits (1..3) carry a *logical* id, not a physical CGRAM row.
 * RichFixPalette() assigns physical rows from rows the base game is not
 * using and rewrites the PPU OAM copy.  This registry lets the weapon layer
 * register its own palette words for a logical id on the current frame
 * (ids 4/5 are free; 1/2 are free while the arm/rope are not drawn, and
 * 3/6/7 while ghosts are absent).
 *
 * Body id 0 is always assigned first.  Arm 5, rope 6 (whip rows are
 * assigned ahead of weapon rows; they are only seen while the whip is
 * drawn).  Weapon ids carry priority 10..19, blink/wash/flame finishes
 * 24..27, ghost fades 30..32.  A non-body id with no free row is
 * hidden, never stealing a base row.
 */
#ifndef RICH_PALETTE_H
#define RICH_PALETTE_H

#include <stdint.h>

/* Call once per in-level frame before any RichPal_Register(). */
void RichPal_BeginFrame(void);

/* Register 16 BGR555 words for a logical id this frame.  priority 10..19
 * puts the id ahead of the dynamic finishes (24..27) and ghost fades
 * (30..32) but behind arm/rope (5/6).  Id 0 is reserved for the body. */
void RichPal_Register(uint8_t id, const uint16_t *words, uint8_t priority);

/* Bitmask of ids registered by the weapon layer this frame. */
uint16_t RichPal_WeaponMask(void);

#endif /* RICH_PALETTE_H */
