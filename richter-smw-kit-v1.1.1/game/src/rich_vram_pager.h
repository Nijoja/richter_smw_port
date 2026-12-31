/* rich_vram_pager.h - fetch-group OBJ VRAM relocation.
 *
 * The base game fills all 512 OBJ tiles per level (4 GFX files), and the
 * SotN body/rope/arm/fire uploads overwrite some of those charnums.  The
 * pager runs once per frame after all OAM and all SotN tile uploads:
 *
 *   1. scan the visible OAM, forming one "fetch group" per distinct
 *      (owner, size, home) -- 8x8 = 1 tile, 16x16 = rigid C,C+1,C+16,C+17;
 *   2. place every quad first on an even 2x2 cell, then singles in free
 *      slots (the proof guarantees this fits for <=128 OAM entries);
 *   3. upload each group from its source (base -> pristine shadow captured
 *      at UploadGraphicsFiles, SotN -> current VRAM just uploaded);
 *   4. rewrite the PPU OAM copy's charnum/page bit only.
 *
 * It writes g_ppu->oam, never oam_buf, so relocations never feed back into
 * the next frame's logic.  Overlapping base groups are duplicated (each
 * fetch group owns its own cell), which is the sound fix for origins that
 * differ by 1 or 16.
 */
#ifndef RICH_VRAM_PAGER_H
#define RICH_VRAM_PAGER_H

#include <stdint.h>

/* Call once after UploadGraphicsFiles has written the 4 sprite GFX files. */
void RichVramPager_CaptureShadow(void);

/* Level/sublevel load: the next gameplay draw must recapture the shadow after
 * the level's ExAnimation/dynamic OBJ uploads, before SotN overwrites VRAM. */
void RichVramPager_OnLevelLoad(void);

/* Call immediately before the SotN body upload; performs the deferred
 * post-ExAnimation shadow capture. */
void RichVramPager_BeforePlayerUpload(void);

/* Mark a VRAM slot written by SotN this frame (body/whip/arm upload). */
void RichVramPager_MarkSotnSlot(int slot);

/* Call once at the top of a game frame (clears the per-frame SotN tags). */
void RichVramPager_BeginFrame(void);

/* Mark an OAM entry as SotN-owned (body/arm/rope/ghost). */
void RichVramPager_Tag(int entry);

/* Non-zero if this frame tagged the OAM entry as SotN-owned. */
int RichVramPager_IsSotn(int entry);

/* Non-zero while misc_game_mode is a fade-out mode (2/11/15/21/24) whose
 * entry pass began in a Richter-drawn mode (20/7). Vanilla-origin fades
 * (overworld entry, star warp, presents, death message) see 0. */
int RichVramPager_InRichterFade(void);

/* Rewrite the PPU OAM copy's palette bits (bits 1-3) for one entry. */
void RichVramPager_SetPalette(int entry, uint8_t row);

/* Hide one entry in the PPU OAM copy (ypos = 0xF0). */
void RichVramPager_Hide(int entry);

/* 1 in Mode-1-strip boss rooms (misc_nmito_use_flag 0xC0 Morton-family /
 * 0x80 Iggy-Larry): BG1 char base is 0x7000 there (BG12NBA=7,
 * smw_00.c:541), so OBJ bank 1 is live background, not scratch. */
/* Pure function of misc_nmito_use_flag (set at LoadLevelHeader); safe to
 * call any time, no latch to reset on room transitions.  False in 0xC1
 * (pure Mode-7), normal levels, overworld/title (flag 1/2). */
int RichVramPager_BossStripActive(void);

/* 1 iff strip capture is live: BossStripActive() && shadow valid &&
 * vram pager policy on.  When 1, bank-1 SotN uploads in the Richter
 * window are captured to RAM instead of VRAM, bank-1 entries emit
 * visible, and vp_read sources bank-1 SotN tiles from the capture
 * buffer; the pager then relocates them to bank 0 as usual.  When 0
 * (incl. RICHTER_POLICY=vram=0) the batch-21 hide/drop applies. */
int RichVramPager_StripCaptureActive(void);
/* From SmwCopyToVram (common_rtl.c) for guard-held bank-1 writes.
 * Returns 1 if captured (caller must not write VRAM), else 0. */
int RichVramPager_StripCaptureTile(uint16_t vram_addr,
                                   const uint8_t *src, int n);

/* After game logic: remember this frame's tagged set + OAM for frozen
 * pause/message frames. */
void RichVramPager_SnapshotTagged(void);

/* At draw on frozen pause/message frames: re-tag unchanged snapshot entries. */
void RichVramPager_RetagPreviousFrame(void);

/* Snapshot the Richter body OAM window after RichPlayerDraw tags it, so
 * RichVramPager_Frame can drop tags on entries later overwritten by vanilla
 * sprite handlers. */
void RichVramPager_SnapshotWindow(int first, int count);

/* Run the relocation pass.  Returns groups placed, or -1 on overflow.
 * No-op unless g_richPolicy.vram_pager is set, the shadow is valid, at
 * least one SotN entry was tagged, and misc_game_mode is 20 or 7. */
int RichVramPager_Frame(void);

#endif /* RICH_VRAM_PAGER_H */
