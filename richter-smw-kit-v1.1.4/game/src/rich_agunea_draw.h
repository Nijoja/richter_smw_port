/* rich_agunea_draw.h - W4 Agunea rendering (OAM, palettes, VRAM upload).
 *
 * Consumes the tick-exact RichAgState produced by rich_agunea_game.c and
 * the generated W3 art in rich_subweapon_art.c.  Called from the shared
 * dispatch points:
 *   rich_subweapon.c:RichSub_Draw()    -> RichAgDraw_Frame(&s_ag)
 *   smw_rtl.c:RichSub_Upload()         -> RichAgDraw_Upload()
 *   rich_subweapon.c:RichSub_Reset()   -> RichAgDraw_Reset()
 *
 * Constraints locked by W2/W3:
 *   - OAM entries: low half 0..63 via RichOam_AllocLow; write 16x16 or 8x8
 *     with RichOam_WriteEx (sets size bit 0x02, x bit, tags SotN).
 *   - Palettes: logical ids 4/5/6 registered with the blue row (generated
 *     agunea_pal[0] with shot-line purple indices 5/6, see
 *     rich_agunea_draw.c), agunea_pal[1..2] (white, flash), priorities
 *     10/11/12 (weapon > arm/rope/ghosts).
 *   - VRAM: homes >= RICH_SUB_HOME_FIRST (0x6520), <= RICH_SUB_HOME_LIMIT
 *     (0x7FF0); upload with SmwCopyToVram before RichVramPager_Frame().
 *     A 16x16 entry home must have its 4 tiles at home, home+1, home+16,
 *     home+17 within the 0x6000 page (pager vp_member layout).
 *   - No base sprite is recoloured or hidden; overflow drops weapons
 *     deterministically, never base entries.
 */
#ifndef RICH_AGUNEA_DRAW_H
#define RICH_AGUNEA_DRAW_H

#include "rich_agunea_game.h"

/* Clear per-level render caches (call from RichSub_Reset). */
void RichAgDraw_Reset(void);

/* Emit this frame's weapon OAM entries and register palette ids. */
void RichAgDraw_Frame(const RichAgState *st);

/* Suppress the next RichAgDraw_Frame call(s): when on, Frame emits
 * nothing, registers no palettes, and RichAgDraw_LastEntries() reads 0.
 * Used by RichSub_Draw arbitration when the Rebound family owns the
 * shared VRAM homes this frame.  The host clears the flag at the start
 * of RichSub_Draw each frame (RichAgDraw_SetSuppressed(0)). */
void RichAgDraw_SetSuppressed(int on);

/* Upload the Agunea VRAM tile layout (idempotent; called from
 * RichSub_Upload before RichVramPager_Frame, in-level frames only:
 * misc_game_mode == 20 -- see rich_subweapon.h). */
void RichAgDraw_Upload(void);

/* Diagnostics for headless verification (see RICHTER_AG_PROBE). */
int RichAgDraw_LastEntries(void);
int RichAgDraw_LastDropped(void);
int RichAgDraw_LastPaletteMask(void);

#endif /* RICH_AGUNEA_DRAW_H */
