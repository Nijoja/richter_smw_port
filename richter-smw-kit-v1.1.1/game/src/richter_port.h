/* richter_port.h - glue header for Richter port (snesrev/smw).
 * Standalone: no snesrev includes. Contract shared types are emitted
 * with the exact names from CONTRACT.md.
 * TCC 0.9.27 compatible, C89-ish (no // comments in code paths that
 * need C89, no C99-only constructs).
 */
#ifndef RICHTER_PORT_H
#define RICHTER_PORT_H

#include <stdint.h>

#include "richter_input.h" /* sole owner of RichInput (fork-local adapter) */

/* ---- Contract shared types (CONTRACT.md:46-55) ---- */
typedef struct { int16_t x, y; uint16_t tile; uint8_t pal, prio, hflip, vflip; } RichOam;
typedef struct { uint8_t w, h; int8_t ax, ay; uint16_t oamFirst, oamCount; uint8_t hurtRow; } RichPose;
typedef struct { uint8_t pose, hurt; uint8_t dur; } RichStep;
typedef struct { uint8_t first, count; uint16_t ticks; } RichClip;
typedef struct { int8_t x, y; uint8_t w, h; } RichHurtRow;

/* ---- Integration glue (invented — see INTEGRATION.md) ---- */
/* RichInput moved to richter_input.h (fork-local adapter, M0). The old
 * 13-field struct and RichSyncInputFromSMW() were removed: the map was
 * wrong (X=attack, B/A=subweapon) and must not survive. */

/* RichState retained: it is not part of the input adapter and is still
 * referenced by the stub signatures below. */
typedef struct {
  uint8_t clip;      /* anim clip index */
  uint8_t step;      /* step index inside clip */
  uint8_t tick;      /* tick inside step */
  uint8_t pose;      /* current pose id 1..212, 0 = hidden */
  uint8_t hurt;      /* hurt-row index 0..17 */
  uint16_t hearts;   /* 0..99 (cap 99) */
  uint16_t hp;       /* current HP */
  uint8_t hpMax;
  uint8_t subweapon; /* 0 none, 1..n subweapon id */
  uint8_t invTimer;  /* invincibility ticks remaining */
  uint8_t facing;    /* 0 = left, 1 = right (mirrors player_facing_direction) */
  uint8_t grounded;  /* 1 if on ground this tick */
  uint8_t airTicks;
} RichState;

/* RichSubweapon retired with the P0 scaffold: it was never referenced
 * by any stub signature or other translation unit in the fork. */
/* atlas package — consumed by integration.
 * rich_tiles / rich_oam / rich_pal / rich_poses live in atlas .c;
 * these accessors are the supported query path (invented). */
uint16_t RichAtlas_GetTileCount(void);
uint16_t RichAtlas_GetOamCount(void);
uint8_t  RichAtlas_GetPoseCount(void);
void     RichAtlas_CopyTilesForPose(uint8_t pose, uint8_t *dst); /* dst holds 32 B/tile; returns nothing, reads pose table */

/* anim package — step API (invented) */
void RichAnim_Init(RichState *st);
void RichAnim_Play(RichState *st, uint8_t clip);
uint8_t RichAnim_GetClipCount(void);
uint8_t RichAnim_GetStepCount(void);
const char *RichAnim_GetClipName(uint8_t clip);
void RichAnim_Tick(RichState *st, const RichInput *in, uint8_t grounded, uint8_t facing);

/* statemap package — clip selection (invented) */
uint8_t RichStateMap_SelectClip(const RichInput *in, uint8_t grounded, uint8_t currentClip);

/* combat package — whip/subs (invented) */
void RichCombat_Init(RichState *st);
void RichCombat_Tick(RichState *st, const RichInput *in);
uint8_t RichCombat_GetSubweaponCount(void);

/* hud package (invented) */
void RichHud_Init(void);
void RichHud_Draw(const RichState *st);

/* economy package — pure C (invented) */
uint16_t RichEcon_AddHearts(RichState *st, uint16_t n);
uint8_t RichEcon_SpendHearts(RichState *st, uint16_t cost);

/* integration-owned — see richter_input.h (rich_input_update) */
void RichValidateBudget(void); /* must abort if tile budget exceeded */
uint16_t RichOamEmitCenter(int16_t feetX, int16_t feetY, uint8_t pose, int16_t screenX, int16_t screenY);

#endif
