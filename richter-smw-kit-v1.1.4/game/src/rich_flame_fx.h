/* rich_flame_fx.h - BP_20 flame sprites + BP_EMBERS bursts for the flame
 * whip (session19 engine.js spawnWhipFlame/updateWhipFire and the updateWhip
 * flame block). Ember variant 0 = D_80154D00 (1x1, unkA=3, no fade, cap-16
 * kill); the whip-fire.json extractor string (4x4/fade/PLAYER+3) describes a
 * different variant and is NOT implemented (verify report SS1.5 / C11). */
#ifndef RICH_FLAME_FX_H
#define RICH_FLAME_FX_H

#include <stdint.h>

#define RICH_FLAME_MAX        24   /* spawn <=1/tick, life 16t (C6) */
#define RICH_FLAME_MAX_EMBER 128   /* 1 burst/tick theoretical max (C6) */
#define RICH_FLAME_HOME0      0x160u /* bank-1 cells 24..27 slots */
#define RICH_FLAME_EMBER_HOME 0x54u  /* single slot (dagger T2 home; guarded below) */

typedef uint32_t (*RichFlameRng)(void *ctx);

typedef struct { uint8_t active, emberDone, t; int32_t fx, fy, vy; } RichFlame;
typedef struct { uint8_t active, t; int32_t fx, fy, vy; int32_t cap, delay; } RichFlameEmber;

void RichFlame_Reset(void);              /* pools + latches + walk (bridge_reset) */
void RichFlame_BridgeResetLatches(void); /* latches + walk only (do_spawn) */
void RichFlame_Tick(RichFlameRng rng, void *ctx); /* before bridge step (C2) */
void RichFlame_CrackTick(int flame, int animStep, int32_t poseTimer,
                         const int32_t fx[8], const int32_t fy[8],
                         RichFlameRng rng, void *ctx);
void RichFlame_BrandishTick(int flame, int32_t unk88Pre,
                            const int32_t fx[8], const int32_t fy[8],
                            RichFlameRng rng, void *ctx);
int  RichFlame_Count(void);
int  RichFlame_EmberCount(void);
int  RichFlame_SlotActive(int i);        /* draw iteration over pool slots */
int32_t RichFlame_SlotFx(int i);
int32_t RichFlame_SlotFy(int i);
uint8_t RichFlame_SlotT(int i);
int  RichFlame_SlotActiveEmber(int i);  /* ember pool draw iteration (SS4.5) */
int32_t RichFlame_SlotFxEmber(int i);
int32_t RichFlame_SlotFyEmber(int i);
void RichFlame_Upload(void);             /* mode-20 caller-gated; self-guards (C3/C4) */

#endif /* RICH_FLAME_FX_H */
