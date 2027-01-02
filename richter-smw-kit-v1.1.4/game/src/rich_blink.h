/* rich_blink.h — crash-only E31 blink envelope (session19 engine.js:5213-5271
 * restricted to crash rows 2/0/7).  Rows 0/7 (the pinwheel flashes spawned by
 * Hydro Storm, Bible, Stopwatch, Rebound, Vibhuti and Agunea crashes) report
 * the native RicSetInvincibilityFrames(1,10) refresh every tick they blink
 * (pl_blueprints.c:2104-2106); richter_step.c turns that into the player's
 * PL_T_INVINCIBLE mirror.  Row 2 (Dagger, Axe, Grand Cross) has no refresh. */
#ifndef RICH_BLINK_H
#define RICH_BLINK_H

#include <stdint.h>

void RichBlink_Reset(void);                  /* level load (from RichSub_Reset) */
void RichBlink_OnCrashEvent(uint8_t crashId); /* spawn handling, native dedup */
void RichBlink_Tick(void);                   /* once per RichSub_Tick, after spawn block */
int  RichBlink_AnyActive(void);              /* any instance alpha>0 this frame */
int  RichBlink_AnyPinwheel(void);            /* any live pinwheel instance */
int  RichBlink_InvincibleRefresh(void);      /* row 0/7 blinked this tick (native 10f refresh) */
void RichBlink_EntryAdd(int band, int sector, uint16_t addRGB[3]);
/* addRGB[ch] = summed additive amounts (0..~85) over live instances:
 * slice instances use quadChan[band], pinwheel instances quadChan[sector],
 * each already gradient-averaged and envelope/div-scaled (0..128);
 * add = (31 * sumS) >> 7 per channel. */

#endif /* RICH_BLINK_H */
