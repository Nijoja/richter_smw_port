/* rich_oam_alloc.h - shared OAM entry allocation for weapon effects.
 *
 * Body owns entries 64..73.  Weapons claim the low half first, except the
 * axe modules and behind-direction normal-Bible entries, which claim highs
 * ascending so they evaluate behind the body window 64..73
 * (axe_crash_layering verify C7; bible_normal_layering verify). Every
 * claim is limited to entries whose ypos is 0xF0.
 */
#ifndef RICH_OAM_ALLOC_H
#define RICH_OAM_ALLOC_H

#include <stdint.h>

/* Fill idx[] with up to want free entries, low half ascending.  Returns count. */
int RichOam_AllocLow(uint8_t *idx, int want);

/* Fill idx[] with up to want free entries, high half descending.  Returns count. */
int RichOam_AllocHigh(uint8_t *idx, int want);

/* Fill idx[] with up to want free entries, high half (74..127) ASCENDING.
 * First-come gets the lowest index and is therefore evaluated first by
 * the PPU; use when a module must stay ahead of its own later claims
 * (e.g. axe heads over axe ghosts) while staying behind the body
 * window 64..73. Sprite-vs-sprite order is OAM index on SNES hardware
 * too; OBJ priority bits rank sprites vs BG layers only. */
int RichOam_AllocHighAsc(uint8_t *idx, int want);

/* Write one 8x8 entry and tag it SotN-owned.  x/y are screen coordinates.
 * pal is the logical palette id (0..7); prio 0..3; flip bit0 = hflip. */
void RichOam_Write(uint8_t idx, int x, int y, uint16_t tile,
                   uint8_t pal, uint8_t prio, uint8_t flip);

/* Write one 8x8 or 16x16 SotN-owned entry (W4 weapon helper).
 * x/y are screen coordinates; home is the 9-bit VRAM tile index
 * (0x6000 page relative: charnum low 8 bits + flags bit0 page bit);
 * pal is the logical palette id (0..7); prio 0..3;
 * flip bit0 = hflip (0x40), bit1 = vflip (0x80);
 * is16 != 0 sets the 16x16 size bit (size buffer bit 0x02).
 * Entries whose y is outside 0..0xEF (or absurd x) are written hidden
 * (ypos 0xF0) so they never wrap onto the opposite screen edge. In
 * Mode-1-strip boss rooms (0xC0/0x80) entries whose home is in bank 1
 * (home & 0x100) are also written hidden: bank 1 holds BG1 strip
 * chars there and the upload guard blocks the corresponding tiles.
 * Suppressed while RichVramPager_StripCaptureActive() (tiles arrive
 * via RAM capture; VRAM bank 1 is still never written). */
void RichOam_WriteEx(uint8_t idx, int x, int y, uint16_t home,
                    uint8_t pal, uint8_t prio, uint8_t flip, uint8_t is16);

#define RICH_OAM_FLIP_H 0x01u
#define RICH_OAM_FLIP_V 0x02u

#endif /* RICH_OAM_ALLOC_H */
