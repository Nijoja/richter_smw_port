/* richter_port.c - P0 scaffold. Empty when RICHTER_PORT is off, so the
 * vanilla build stays byte-identical. Signature reconciliation is tracked in
 * port/RECONCILE.md and lands in P3. */
#ifdef RICHTER_PORT
/* richter_port_stub.c - standalone stubs, no snesrev headers.
 * TCC 0.9.27 compatible. All package APIs return zero; atlas data
 * tables are empty placeholders sized to contract minima so the
 * 512-tile budget check can run.
 */
#include "richter_port.h"

uint16_t RichAtlas_GetTileCount(void) { return 0; }
uint16_t RichAtlas_GetOamCount(void)  { return 0; }
uint8_t  RichAtlas_GetPoseCount(void) { return 212; }
void RichAtlas_CopyTilesForPose(uint8_t pose, uint8_t *dst) { (void)pose; (void)dst; }

void RichAnim_Init(RichState *st) { if (st) { st->clip = 0; st->step = 0; st->tick = 0; st->pose = 0; st->hurt = 0; } }
void RichAnim_Play(RichState *st, uint8_t clip) { if (st) { st->clip = clip; st->step = 0; st->tick = 0; } }
uint8_t RichAnim_GetClipCount(void) { return 34; }
uint8_t RichAnim_GetStepCount(void) { return 261; }
const char *RichAnim_GetClipName(uint8_t clip) { (void)clip; return ""; }
void RichAnim_Tick(RichState *st, const RichInput *in, uint8_t grounded, uint8_t facing) {
  (void)in; (void)grounded; (void)facing;
  if (st) st->pose = 0;
}

uint8_t RichStateMap_SelectClip(const RichInput *in, uint8_t grounded, uint8_t currentClip) {
  (void)in; (void)grounded; return currentClip;
}

void RichCombat_Init(RichState *st) { if (st) { st->subweapon = 0; st->invTimer = 0; } }
void RichCombat_Tick(RichState *st, const RichInput *in) { (void)st; (void)in; }
uint8_t RichCombat_GetSubweaponCount(void) { return 0; }

void RichHud_Init(void) {}
void RichHud_Draw(const RichState *st) { (void)st; }

uint16_t RichEcon_AddHearts(RichState *st, uint16_t n) {
  if (!st) return 0;
  st->hearts = (uint16_t)(st->hearts + n);
  if (st->hearts > 99) st->hearts = 99;
  return st->hearts;
}
uint8_t RichEcon_SpendHearts(RichState *st, uint16_t cost) {
  if (!st) return 0;
  if (st->hearts < cost) return 0;
  st->hearts = (uint16_t)(st->hearts - cost);
  return 1;
}

/* RichSyncInputFromSMW retired (M0): the P0 map (X=attack, B/A=subweapon)
 * was wrong. Use rich_input_update() from richter_input.h instead. */

void RichValidateBudget(void) {
  /* budget check hook: abort if tile count would exceed 512 */
  if (RichAtlas_GetTileCount() > 512) { while(1) {} }
}

uint16_t RichOamEmitCenter(int16_t feetX, int16_t feetY, uint8_t pose, int16_t screenX, int16_t screenY) {
  (void)feetX; (void)feetY; (void)pose; (void)screenX; (void)screenY;
  return 0;
}

#endif /* RICHTER_PORT */
