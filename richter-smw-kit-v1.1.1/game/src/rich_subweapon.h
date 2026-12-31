/* rich_subweapon.h - custom SotN subweapon projectile/effect layer.
 *
 * The port has no general entity system; SMW sprite slots are not used for
 * projectiles.  This module owns a fixed pool, consumes the FSM's one-tick
 * spawn events, runs the per-family update/draw/despawn hooks, and notifies
 * the FSM when a normal projectile leaves play (chainLimit).
 *
 * W1 scope: lifecycle + pools + factory delays + crash controllers + the
 * damage/block bridges.  Per-family motion/art land in later waves; until
 * then a debug test bolt and a placeholder normal prove the pipeline.
 *
 * The module reads only the FSM output; all SMW globals stay behind the
 * bridges below, which are implemented in richter_step.c.
 */
#ifndef RICH_SUBWEAPON_H
#define RICH_SUBWEAPON_H

#include <stdint.h>
#include "richter_fsm.h"

#define RICH_SUB_MAX 192
#define RICH_SUB_KIND_TEST 0xFE

/* VRAM homes for weapon art must start after the arm span (body ends
 * 0x623F, rope 0x6240/50, arm ends 0x651F).  Every uploader checks this. */
#define RICH_SUB_HOME_FIRST 0x6520u
#define RICH_SUB_HOME_LIMIT 0x7FF0u

/* HUD world-instance span (falling prize / eject): bank-0 slots 0x56..0x5E
 * singles-decomposed, 0x5F = eject sparkle tile (richter_draw.c).  No family
 * allocator may emit these slots (see rich_vibhuti_crash.c occ reserve,
 * rich_bible_normal.c / rich_flame_fx.h relocations). */
#define RICH_HUD2_FIRST 0x56u
#define RICH_HUD2_LAST  0x5Eu
#define RICH_HUD2_SPARKLE_HOME 0x5Fu

/* Bible-normal strip reserve: bank-0 stream-tail cells borrowed in 0xC0/0x80
 * rooms while a Bible book/page is live (rich_bible_normal.c bible_home_for).
 * HOME = quad-origin test; SLOT = member-slot test for single-slot users
 * (Holy-N vial/glass). Guards are inert when no Bible is live. */
#define RICH_SUB_BIBLE_STRIP_RESERVE_HOME(h) \
  ((h) == 0xCEu || ((h) >= 0xE2u && (h) <= 0xEEu && !((h) & 1u)))
#define RICH_SUB_BIBLE_STRIP_RESERVE_SLOT(s) \
  ((s) == 0xCEu || (s) == 0xCFu || (s) == 0xDEu || (s) == 0xDFu || \
   ((s) >= 0xE2u && (s) <= 0xEFu) || ((s) >= 0xF2u && (s) <= 0xFFu))
#define RICH_SUB_BIBLE_STRIP_RESERVE_ACTIVE() \
  (RichVramPager_BossStripActive() && RichBibleN_Count() > 0)

/* Eject sparkle disc reserve: bank-0 cells 27-30 member slots
 * {C6,C7,D6,D7, C8,C9,D8,D9, CA,CB,DA,DB, CC,CD,DC,DD} (16 slots; NOT the
 * contiguous range C6..DD).  Agunea-universe borrowers only.  Active only
 * while a sparkle disc is drawn (RichHudItem_SparkDiscActive, richter_draw.c;
 * latched across frozen/fade frames).  Disjoint from the Bible strip reserve
 * above (cells >=31).  Guards mirror the Bible reserve: drop the group. */
int RichHudItem_SparkDiscActive(void);
#define RICH_SPARK_DISC_ACTIVE() (RichHudItem_SparkDiscActive())
#define RICH_SPARK_DISC_SLOT(s) \
  ((((s) >> 4) == 0xCu || ((s) >> 4) == 0xDu) && (((s) & 0xFu) >= 6u) && (((s) & 0xFu) <= 0xDu))
#define RICH_SPARK_DISC_HOME(h) \
  ((h) == 0xC6u || (h) == 0xC8u || (h) == 0xCAu || (h) == 0xCCu)

/* Attack-source kinds for the boss damage adapter (richter_step.c).
 * Phase 1 counts every counted hit as exactly 1 regardless of kind; the
 * kind is carried for future weighting (crash weight, rect tuning). */
#define RICH_SUB_DMG_SUB 0
#define RICH_SUB_DMG_WHIP 1
#define RICH_SUB_DMG_SPECIAL 2
#define RICH_SUB_DMG_CRASH 3
#define RICH_SUB_DMG_AGUNEA 4

/* Bridges (richter_step.c): return >0 on a hit/reaction. */
int RichSub_DamageRect(int16_t cx, int16_t cy, int16_t hw, int16_t hh);
int RichSub_DamageRectKind(int16_t cx, int16_t cy, int16_t hw, int16_t hh,
                           int kind);
/* Same sprite-rect damage pass, also reporting the first hit's sprite slot
 * (0..11) and its pixel centre for persistent weapon latch targets. */
int RichSub_DamageRectTarget(int16_t cx, int16_t cy, int16_t hw, int16_t hh,
                             int *slot, int32_t *tx, int32_t *ty);
int RichSub_DamageRectTargetEx(int16_t cx, int16_t cy, int16_t hw, int16_t hh,
                               int *slot, int32_t *tx, int32_t *ty, int kind);
/* Read an SMW sprite slot's pixel centre and whether it is still a live,
 * hittable sprite (for re-resolving a latched target). Returns 0 if the slot
 * is out of range. */
int RichSub_GetSpriteCenter(int slot, int32_t *x, int32_t *y, int *alive);
/* 0x80 (Iggy/Larry tilting-platform) terrain test for world point
 * (wx,wy), mirroring the vanilla extended-sprite caller
 * (smw_02.c:2943-2945): raw world point + (4,8), current
 * misc_m7_rotation un-negated, no mirror conversion.  Returns 0 in
 * every non-0x80 room (0xC0/0xC1 included).  If surfWy != NULL and
 * the point tests solid, *surfWy receives the topmost solid row at
 * this x (scanning up, <= wy) - the tile-top snap convention
 * (unk18 = surfWy - wy <= 0) the holy/vibhuti probes expect. */
int RichSub_TiltingSolid(int32_t wx, int32_t wy, int32_t *surfWy);
/* 1 only in Morton-family mode-9 boss rooms (nmito 0xC0): vanilla bg sprites
 * own most low OAM entries there, so AllocLow can starve even after the
 * per-frame ResetSpritesFunc(0) in GameMode14_InLevel_0086C7.  Used solely
 * as the Cross-normal AllocHighAsc spill gate. */
int RichSub_BossC0Active(void);
int RichSub_HitBlock(int16_t wx, int16_t wy);

/* Called from richter_fsm.c trySubweapon for every valid PL_W attempt
 * (before the blueprint/chain/heart guards).  Consumes the Agunea grunt RNG
 * draw for plw 9 even when the throw is later rejected. */
void RichSub_OnSubweaponAttempt(uint8_t plw);

void RichSub_Reset(void);
void RichSub_Tick(RichFsm *fsm, const RichFsmOut *out);
/* Called from the OAM emit phase after the whip; weapon entries claim low
 * slots first so ghosts keep the high half. */
void RichSub_Draw(void);
/* Called from SmwDrawPpuFrame between RichUploadPlayer() and the pager.
 * Mode-20 contract: the caller must only invoke this in in-level gameplay
 * (misc_game_mode == 20); weapon VRAM homes must never be written in
 * overworld/title/menu modes, where the base game owns the shared OBJ page
 * and has no shadow restore path. */
void RichSub_Upload(void);
int RichSub_LiveCount(void);
/* Stopwatch time-freeze query (normal PLW 6 + crash 27): 1 while either
 * stopwatch module is in its freeze window.  Polled once per frame at the
 * smw_00.c ProcessNormalSprites() call site to scope sprite locking to
 * that single call (see smw_00.c GameMode14_InLevel). */
int RichSub_FreezeActive(void);
/* Flame-whip particle VRAM guard (C3): 1 while any crash family, Agunea or
 * dagger-normal is live. Flame homes (bank-1 cells 24-27) and the ember slot
 * 0x54 are reachable by HolyC/ReboundC (cell 24), Agunea (cells 7-60),
 * VibhutiC singles and dagger-normal T2 (0x54), so flame draw/upload are
 * suppressed under this guard. */
int RichSub_FlameHomeBlocked(void);

#endif /* RICH_SUBWEAPON_H */
