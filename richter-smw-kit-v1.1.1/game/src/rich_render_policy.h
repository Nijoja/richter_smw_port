/* rich_render_policy.h - toggleable render-budget policy for the port.
 *
 * The default is "strictly never drop a base-game sprite; cap SotN instead"
 * so that subweapon art can be throttled without ever corrupting vanilla
 * sprites.  Every knob is runtime-overridable (RICHTER_POLICY env) because
 * the subweapon workload may force a different balance later.
 */
#ifndef RICH_RENDER_POLICY_H
#define RICH_RENDER_POLICY_H

#include <stdint.h>

/* Base-sprite priority. */
#define RICH_BASE_NEVER_DROP     0u  /* (a) DEFAULT: base is inviolate */
#define RICH_BASE_HIDE_AND_LOG   1u  /* (b) opt-in: hide + log a base sprite */

/* Ghost palette handling when CGRAM rows run out. */
#define RICH_GHOST_PAL_HIDE      0u  /* DEFAULT: hide ghosts, never recolour */
#define RICH_GHOST_PAL_TIMESHARE 1u  /* opt-in: flicker ghosts across a row */

/* Grand Cross cost policy. */
#define RICH_GC_MERGE            0u  /* DEFAULT: 16x16 merge + streamed slices */
#define RICH_GC_WINDOW           1u
#define RICH_GC_FULL             2u

typedef struct RichRenderPolicy {
  uint8_t base_drop;       /* RICH_BASE_* */
  uint8_t ghost_palette;   /* RICH_GHOST_PAL_* */
  uint8_t vram_pager;      /* 1 = relocate tiles so base+SotN coexist */
  uint8_t palette_pager;   /* 1 = per-frame CGRAM row assignment (later) */
  uint8_t grandcross;      /* RICH_GC_* */
  uint8_t whip_entry_cap;  /* default 16 */
  uint8_t ghost_max;       /* default 3 */
  uint8_t ghost_entries;   /* default 10 */
} RichRenderPolicy;

extern RichRenderPolicy g_richPolicy;

/* Idempotent: sets defaults once, then applies RICHTER_POLICY once. */
void RichPolicy_Init(void);

/* Parse "k=v,k=v" overrides into g_richPolicy.  Keys:
 *   vram=0|1  pal=0|1  base=never|hide  ghost=hide|timeshare
 *   whipcap=N  ghostmax=N  ghostentries=N  gcmode=merge|window|full */
void RichPolicy_LoadEnv(const char *s);

/* Non-zero when the policy allows hiding a base sprite (never by default). */
int RichPolicy_MayHideBase(void);

#endif /* RICH_RENDER_POLICY_H */
