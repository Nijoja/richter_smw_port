/* rich_oam_emit.h - Richter OAM emission for the native SMW port.
 * Contract: port/CONTRACT.md. Findings: port/out/oam/OAM_EMISSION.md.
 *
 * Standalone: includes no snesrev headers and no other port package
 * headers. The atlas tables (rich_oam / rich_poses) are declared
 * locally with the exact CONTRACT.md layouts; the definition lives
 * in out/atlas/richter_atlas.c. Link both translation units together.
 *
 * Encoding (chosen, after alias pose 147 -> 146):
 *   greedy merge in (y,x) scan: full 2x2 (any 8-aligned origin)
 *   quad -> one 16x16 entry; else right domino, else down domino,
 *   else single 8x8. Result over the 104 used poses (incl. alias):
 *   entries min 4, max 9 (poses 148, 151); window 64..73 fits,
 *   no sprite slot is taken.
 *
 * VRAM slot layout (tileBase-relative 8x8 slots, TL/TR/BL/BR at
 *   slot, slot+1, slot+16, slot+17 -- SNES fetch, ppu.c:807):
 *   merged entry m (emit order): slot = 2*m (m <= 7 in this atlas).
 *   single s (emit order): slot = 32 + s.
 * Footprint worst case: merged 7 + singles 4 -> slots 0..35
 * (36 slots; player region 0x6000-0x61FF is 32, the extra 4 are
 * the approved 0x6000-0x623F window).
 */
#ifndef RICH_OAM_EMIT_H
#define RICH_OAM_EMIT_H

#include <stdint.h>

#ifndef RICH_PORT_TYPES_DEFINED
#define RICH_PORT_TYPES_DEFINED
typedef struct { int16_t x, y; uint16_t tile; uint8_t pal, prio, hflip, vflip; } RichOam;
typedef struct { uint8_t w, h; int8_t ax, ay; uint16_t oamFirst, oamCount; uint8_t hurtRow; } RichPose;
#endif

#define RICH_OAM_POSE_COUNT 212
#define RICH_OAM_ALIAS_FROM 147
#define RICH_OAM_ALIAS_TO 146
#define RICH_OAM_HARDWARE_ENTRIES 128
#define RICH_OAM_RECOMMENDED_WINDOW_FIRST_ENTRY 64
#define RICH_OAM_WINDOW_ENTRIES 10
#define RICH_OAM_SLOT_BUDGET 36

/* OamEnt-shaped emit record: 4 bytes, xpos/ypos/charnum/flags,
 * matching snesrev OamEnt (types.h:109-114). */
typedef struct { uint8_t xpos, ypos, charnum, flags; } RichOamEnt;

extern const RichOam rich_oam[];
extern const RichPose rich_poses[RICH_OAM_POSE_COUNT];

/* Emit one pose.
 *   screenX/screenY: player position, i.e. canvas pixel (32,40)
 *     (out/anim/feet.json). Canvas (cx,cy) -> screen for facing 0:
 *     (screenX + cx - 32, screenY + cy - 40). Facing != 0 mirrors
 *     about canvas x=32 and sets the hflip flag.
 *   pose: 1..212 (0 and >212 emit nothing, return 0). Pose 147 is
 *     aliased to pose 146 (blade-dash arc fix: 146 plays twice instead of 147 then 148).
 *   tileBase: VRAM slot base added to charnum (0 in tests).
 *   windowFirstEntry: first OAM entry of the window (0..127).
 *     Recommended 64 (entries 64..73).
 *   entryBase/sizeBase: entryBase points at windowFirstEntry*4
 *     byte in oam_buf; sizeBase points at size buffer entry
 *     windowFirstEntry. Writes at most maxEntries entries,
 *     clamped to entries <128.
 * Returns the number of entries written (<= maxEntries). */
uint16_t RichOam_Emit(int16_t screenX, int16_t screenY, uint8_t pose,
                      uint8_t facing, uint16_t tileBase,
                      uint16_t windowFirstEntry,
                      uint8_t *entryBase, uint8_t *sizeBase,
                      uint16_t maxEntries);

/* Fill the tile-upload plan for one pose.
 *   slotToAtlasTile[k] (k = tileBase-relative slot) receives the
 *   pose-relative atlas tile ordinal (first appearance of the
 *   rich_oam tile id when scanning the pose's rich_oam entries in
 *   stored (y,x) order; 0..39, so 0xFF is free) or 0xFF for a
 *   blank quadrant / unreferenced slot that must be zeroed.
 *   Resolve an ordinal to a global rich_tiles index via that
 *   same first-appearance scan over rich_oam.
 *   slotBase is the VRAM base the caller will add (recorded for
 *   the caller; indexing is slot-relative).
 * Returns the footprint (highest referenced slot + 1); entries
 * past it are untouched. Only indices < slotCount are written;
 * the caller must check the return against slotCount. */
uint16_t RichOam_UploadPlan(uint8_t pose, uint16_t slotBase,
                            uint8_t *slotToAtlasTile, uint16_t slotCount);

#endif /* RICH_OAM_EMIT_H */
