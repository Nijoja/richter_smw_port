#ifdef RICHTER_PORT

#include <stdlib.h>
#include <string.h>

#include "rich_render_policy.h"

RichRenderPolicy g_richPolicy;

static int s_inited;
static int s_env_done;

static int key_is(const char *s, int n, const char *k) {
  size_t kn = strlen(k);
  return (int)kn == n && strncmp(s, k, kn) == 0;
}

static int val_is(const char *s, int n, const char *k) {
  size_t kn = strlen(k);
  return (int)kn == n && strncmp(s, k, kn) == 0;
}

void RichPolicy_LoadEnv(const char *s) {
  while (s && *s) {
    const char *eq = strchr(s, '=');
    const char *val, *end;
    int klen, vlen;
    if (!eq) break;
    klen = (int)(eq - s);
    val = eq + 1;
    end = strpbrk(val, ",;");
    vlen = end ? (int)(end - val) : (int)strlen(val);

    if (key_is(s, klen, "vram")) {
      g_richPolicy.vram_pager = (val[0] == '1') ? 1u : 0u;
    } else if (key_is(s, klen, "pal")) {
      g_richPolicy.palette_pager = (val[0] == '1') ? 1u : 0u;
    } else if (key_is(s, klen, "base")) {
      g_richPolicy.base_drop = val_is(val, vlen, "hide")
          ? RICH_BASE_HIDE_AND_LOG : RICH_BASE_NEVER_DROP;
    } else if (key_is(s, klen, "ghost")) {
      g_richPolicy.ghost_palette = val_is(val, vlen, "timeshare")
          ? RICH_GHOST_PAL_TIMESHARE : RICH_GHOST_PAL_HIDE;
    } else if (key_is(s, klen, "whipcap")) {
      int v = atoi(val);
      g_richPolicy.whip_entry_cap = (uint8_t)((v < 0) ? 0 : (v > 32 ? 32 : v));
    } else if (key_is(s, klen, "ghostmax")) {
      int v = atoi(val);
      g_richPolicy.ghost_max = (uint8_t)((v < 0) ? 0 : (v > 9 ? 9 : v));
    } else if (key_is(s, klen, "ghostentries")) {
      int v = atoi(val);
      g_richPolicy.ghost_entries = (uint8_t)((v < 0) ? 0 : (v > 10 ? 10 : v));
    } else if (key_is(s, klen, "gcmode")) {
      if (val_is(val, vlen, "window")) g_richPolicy.grandcross = RICH_GC_WINDOW;
      else if (val_is(val, vlen, "full")) g_richPolicy.grandcross = RICH_GC_FULL;
      else g_richPolicy.grandcross = RICH_GC_MERGE;
    }

    s = end ? end + 1 : val + vlen;
  }
}

void RichPolicy_Init(void) {
  if (!s_inited) {
    s_inited = 1;
    g_richPolicy.base_drop = RICH_BASE_NEVER_DROP;
    g_richPolicy.ghost_palette = RICH_GHOST_PAL_HIDE;
    g_richPolicy.vram_pager = 1u;   /* default on: the packing fix */
    g_richPolicy.palette_pager = 1u;/* default on: per-frame OBJ row pager */
    g_richPolicy.grandcross = RICH_GC_MERGE;
    g_richPolicy.whip_entry_cap = 16u;
    g_richPolicy.ghost_max = 3u;
    g_richPolicy.ghost_entries = 10u;
  }
  if (!s_env_done) {
    const char *env;
    s_env_done = 1;
    env = getenv("RICHTER_POLICY");
    if (env && *env) RichPolicy_LoadEnv(env);
  }
}

int RichPolicy_MayHideBase(void) {
  return g_richPolicy.base_drop == RICH_BASE_HIDE_AND_LOG;
}

#endif /* RICHTER_PORT */
