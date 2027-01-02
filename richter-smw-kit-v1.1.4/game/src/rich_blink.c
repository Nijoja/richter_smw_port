/* rich_blink.c - crash-only E31 blink envelope (session19 engine.js:5213-5271
 * restricted to crash rows 2/0/7).  Rows 0/7 report the native
 * RicSetInvincibilityFrames(1,10) refresh each tick they blink
 * (pl_blueprints.c:2104-2106); the player-family i-frame timer itself lives
 * in richter_step.c (rich_step_invincible).  Row 2 has no refresh. */
#include "rich_blink.h"

#ifdef RICHTER_PORT

#include <string.h>

#include "richter_step.h" /* rich_step_water() */

typedef struct {
  uint8_t  active, step;        /* step 1 ramp, 2 hold, 3 fade */
  int16_t  alpha;               /* unk90, 0..256 (int16: fade goes negative) */
  uint16_t count;               /* hold countdown */
  uint16_t chanAvg[8][3];       /* per-quad/sector gradient-averaged chan, computed in Tick */
} RichBlinkInst;

static RichBlinkInst s_inst[3]; /* slot0=row2 slice, slot1=row0, slot2=row7 */
static uint8_t s_invRefresh;    /* a row 0/7 instance blinked alive this tick */
static uint8_t s_oct[8];        /* D_80154F7C octant indices (angle/512 mod 8) */
static const uint8_t kOctBase[8] = {64, 109, 128, 109, 64, 18, 0, 18}; /* ((rsinF(oct*512)+0x1000)>>6) */
static const struct { uint8_t pinwheel; uint16_t hold, divR, divB, divG; } kRow[3] = {
  {0, 64,  0x100, 0x7000, 0x7000},  /* param 2    -> slot0 slices */
  {1, 96,  0x100, 0x0100, 0x0100},  /* param 0x40 -> slot1 white pinwheel */
  {1, 112, 0x100, 0x0100, 0x7000},  /* param 0x47 -> slot2 magenta pinwheel */
};

void RichBlink_Reset(void) {
  int i;
  memset(s_inst, 0, sizeof(s_inst));
  s_invRefresh = 0;
  for (i = 0; i < 8; i++) s_oct[i] = (uint8_t)i;
}

static void blink_spawn(int slot) {
  int i;
  if (s_inst[slot].active) return; /* native keep-old dedup: the newcomer is
                                      destroyed before the octant reset
                                      (engine.js:4282), so no reset here either */
  memset(&s_inst[slot], 0, sizeof(s_inst[slot]));
  s_inst[slot].active = 1;
  s_inst[slot].step = 1;
  s_inst[slot].alpha = 0;
  s_inst[slot].count = 0;
  /* Native init reset D[i]=i<<9 then +=angleStep (engine.js:4299). */
  for (i = 0; i < 8; i++) s_oct[i] = (uint8_t)((i + 1) & 7);
}

void RichBlink_OnCrashEvent(uint8_t crashId) {
  /* Param map mirrors tryCrash (engine.js:5667-5716). */
  switch (crashId) {
    case 21: /* Dagger / Thousand Edge */
    case 20: /* Axe / Spiral Axe */
    case 12: /* Grand Cross */
      blink_spawn(0);
      break;
    case 16: /* Hydro Storm */
    case 26: /* Bible */
    case 27: /* Stopwatch */
    case 25: /* Rebound */
    case 24: /* Vibhuti */
    case 28: /* Agunea */
      blink_spawn(1); /* tryCrash order: 0x40 then 0x47 */
      blink_spawn(2);
      break;
    default: /* 15 Flame Whip and everything else: no E31 */
      break;
  }
}

void RichBlink_Tick(void) {
  int slot, i, ch;
  s_invRefresh = 0;
  if (rich_step_water()) { /* C8: cancel, never draw a frozen tint over the swim pose */
    for (slot = 0; slot < 3; slot++) s_inst[slot].active = 0;
    return;
  }
  for (slot = 2; slot >= 0; slot--) { /* row7 before row0 before row2 (engine.js:5452) */
    RichBlinkInst *in = &s_inst[slot];
    uint16_t divv[3];
    if (!in->active) continue;
    if (in->step == 1) {
      int a = (int)in->alpha + 10;
      in->alpha = (int16_t)(a > 256 ? 256 : a);
      if (in->alpha == 256) { in->count = kRow[slot].hold; in->step = 2; }
    } else if (in->step == 2) {
      if (--in->count == 0) in->step = 3;
    } else if (in->step == 3) {
      in->alpha = (int16_t)(in->alpha - 10);
      if (in->alpha < 0) { in->active = 0; continue; }
    } else {
      in->active = 0;
      continue;
    }
    /* Native draw of row 0/7 (pl_blueprints.c:2104-2106): every tick the
     * pinwheel blink is alive it calls RicSetInvincibilityFrames(1, 10).
     * The death tick above returns before the call (engine.js:5269). */
    if (slot == 1 || slot == 2) s_invRefresh = 1;
    /* Channels stored R,G,B; G takes divG (col 6), B takes divB (col 5)
     * (engine.js:5245-5246). */
    divv[0] = kRow[slot].divR;
    divv[1] = kRow[slot].divG;
    divv[2] = kRow[slot].divB;
    for (i = 0; i < 8; i++) {
      /* engine.js:5256-5267 increments D[i] at the end of each quad i inside
       * the same loop, so quad i=7's idx+1 vertex reads D[0] AFTER it was
       * already incremented this tick. */
      uint8_t o1 = (i == 7) ? (uint8_t)((s_oct[0] + 1u) & 7u)
                            : s_oct[(i + 1) & 7];
      for (ch = 0; ch < 3; ch++) {
        uint32_t c0 = (uint32_t)kOctBase[s_oct[i]] * (uint32_t)in->alpha / divv[ch];
        uint32_t c1 = (uint32_t)kOctBase[o1] * (uint32_t)in->alpha / divv[ch];
        in->chanAvg[i][ch] = (uint16_t)(kRow[slot].pinwheel
                                          ? (c0 + c1) / 3u
                                          : (c0 + c1) / 2u);
      }
    }
    for (i = 0; i < 8; i++) s_oct[i] = (uint8_t)((s_oct[i] + 1u) & 7u);
  }
}

int RichBlink_AnyActive(void) {
  int s;
  for (s = 0; s < 3; s++)
    if (s_inst[s].active && s_inst[s].alpha > 0) return 1;
  return 0;
}

int RichBlink_AnyPinwheel(void) {
  int s;
  for (s = 0; s < 3; s++)
    if (s_inst[s].active && kRow[s].pinwheel) return 1;
  return 0;
}

int RichBlink_InvincibleRefresh(void) { return s_invRefresh ? 1 : 0; }

void RichBlink_EntryAdd(int band, int sector, uint16_t addRGB[3]) {
  uint32_t sum[3];
  int s, ch;
  if (!addRGB) return;
  sum[0] = sum[1] = sum[2] = 0;
  if (band < 0) band = 0; else if (band > 7) band = 7;
  if (sector < 0) sector = 0; else if (sector > 7) sector = 7;
  for (s = 0; s < 3; s++) {
    int q;
    if (!s_inst[s].active) continue;
    q = kRow[s].pinwheel ? sector : band;
    for (ch = 0; ch < 3; ch++) sum[ch] += s_inst[s].chanAvg[q][ch];
  }
  for (ch = 0; ch < 3; ch++) addRGB[ch] = (uint16_t)((31u * sum[ch]) >> 7);
}

#endif /* RICHTER_PORT */
