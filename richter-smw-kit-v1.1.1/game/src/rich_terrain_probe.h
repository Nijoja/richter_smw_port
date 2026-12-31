/* rich_terrain_probe.h - shared read-only terrain classification for the
 * Richter subweapon probes (groundfix).
 *
 * Root cause this fixes: the subweapon probes copied RichHitBlockAt's
 * page-1 interactive-BLOCK test (hi != 0 && lo in [0x11,0x6E), excluding
 * 63) as if it were a terrain solidity rule.  That test exists only to
 * keep phantom block-item reactions off page-0 background tiles - it is
 * not SMW's collision classification.  Room 003's ground (StdObj21
 * WideScaleGroundLedge, object 0x14 size 0x2F at tile row 8) is written
 * as a top row of (hi=1, lo=0x00) over two fill rows of (hi=0, lo=0x3F):
 * the old test rejects the top row (lo < 0x11), so every subweapon flew
 * through the floor while ? blocks (hi=1, lo=0x1F/0x20) still worked.
 *
 * Vanilla terrain classes for a map16 tile read through Entry2 /
 * LmHook_ModifyMap16IDForSpecialBlocks (smw_01.c sprite collision
 * HandleNormalSpriteLevelColl_0192C9/01933B/01928E/019523, smw_00.c
 * player RunPlayerBlockCode_EB77): the returned hi byte is non-zero
 * exactly for terrain-collision tiles, in three low-byte classes -
 *   lo < 0x11        top-surface tiles ($0100-$0110): floor when the
 *                    probe enters the tile top (sprite code: top 5 px);
 *   0x11 <= lo < 0x6E full-solid terrain and blocks (incl. lo=0x3F
 *                    pipe walls, which vanilla sprite walls include);
 *   lo >= 0x6E       slopes / upside-down slopes (surface by shape).
 * hi == 0 is page-0 data: decorative/background/fill tiles (e.g.
 * StdObj21's lo=0x3F fill under the surface row) and special tiles
 * handled by block code, never terrain.  Palette-switch tiles that
 * become solid are returned with a non-zero hi by
 * ModifyMap16IDForSpecialBlocks, so they classify correctly here.
 *
 * RichTerrain_TileSolid() is the direction-agnostic point-probe
 * reduction of those classes used by the SotN-style subweapon probes:
 * a tile is SOLID iff its post-Modify hi byte is non-zero.  Slopes
 * therefore read as flat solid (conservative; rebound already did
 * this, slope surface-Y fidelity stays deferred) and lo<0x11 ground
 * tops read solid at any probe depth (a point sample that lands
 * mid-tile on a ground face still registers, matching SotN's
 * point-in-tile CheckCollision rather than vanilla's entry-window
 * floor test).  Callers keep their own effect-bit mapping (SOLID,
 * SOLID|SIDE, bool) and address resolution; this helper only
 * classifies an already-read (hi, lo) pair.  It has no side effects
 * and never calls the reactive RichSub_HitBlock/RichHitBlockAt.
 */
#ifndef RICH_TERRAIN_PROBE_H
#define RICH_TERRAIN_PROBE_H

#ifdef RICHTER_PORT
#include <stdint.h>

/* 1 if the map16 tile (hi = post-Modify high byte, lo = low byte as
 * returned by GetPlayerLevelCollisionMap16ID_Entry2 or by the manual
 * scratch+LmHook_ModifyMap16IDForSpecialBlocks read) is terrain-solid
 * for a subweapon point probe, else 0.  See the file header for the
 * vanilla classes this reduces and the slope/top-tile simplifications. */
int RichTerrain_TileSolid(uint8_t hi, uint8_t lo);

#endif /* RICHTER_PORT */
#endif /* RICH_TERRAIN_PROBE_H */
