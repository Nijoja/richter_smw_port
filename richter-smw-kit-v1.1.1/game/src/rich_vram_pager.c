#ifdef RICHTER_PORT

#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#include "snes/snes.h"
#include "consts.h"
#include "funcs.h"
#include "variables.h"
#include "common_rtl.h"

#include "rich_render_policy.h"
#include "rich_vram_pager.h"

#define VP_TILES     512
#define VP_CELLS     128
#define VP_MAXGROUPS 128
#define VP_KEYSPACE  2048
#define VP_EMPTY     0xFFFFu

static uint8_t s_shadow[VP_TILES][32];
static uint8_t s_shadow_valid;
static uint8_t s_capture_pending;
static uint16_t s_tag[128];
static uint8_t s_stamp;
static uint8_t s_any;
static uint8_t s_frzLatch;
static uint8_t s_fadeLatch;
static uint8_t s_frzSet[128];
static uint8_t s_frzOam[128][4]; /* OAM bytes at snapshot: xpos,ypos,charnum,flags */
static uint8_t s_snap[10][5];
static uint8_t s_snap_stamp, s_snap_valid;
static int s_snap_first, s_snap_cnt;
static int16_t s_key2place[VP_KEYSPACE];

typedef struct VpGroup {
  uint16_t key;
  uint16_t origin;
  uint8_t is16;
  uint8_t sotn;
  uint8_t src[4][32];
} VpGroup;

static VpGroup s_grp[VP_MAXGROUPS];
static int s_ngrp;
static uint8_t s_used[VP_TILES];
static int s_fail_logged;
static int s_stripSpillLogged;
static int s_stripTruncEnt;   /* SotN entries dropped at the group cap */
static int s_stripDropGrp;    /* SotN groups dropped at placement (bank-0 full) */
static int s_stripBank1;      /* emergency bank-1 placements (must stay 0) */
static uint32_t s_stripFrame; /* Frame() calls reaching the registry (probe throttle) */
static uint8_t s_stripCap[256][32];   /* bank-1 RAM staging shadow */
static uint8_t s_stripCapValid[256];
static int s_stripCapMissEnt;         /* entries dropped: no capture */

static uint16_t vp_word(uint16_t slot) {
  return (uint16_t)(0x6000u + (uint16_t)(slot << 4));
}

void RichVramPager_CaptureShadow(void) {
  int s;
  RichPolicy_Init();
  if (!g_ppu) return;
  for (s = 0; s < VP_TILES; s++)
    memcpy(s_shadow[s], &g_ppu->vram[0x6000u + (uint16_t)(s << 4)], 32);
  s_shadow_valid = 1;
  memset(s_frzSet, 0, sizeof(s_frzSet));
  s_stripSpillLogged = 0;
  s_stripTruncEnt = 0;
  s_stripDropGrp = 0;
  s_stripBank1 = 0;
  memset(s_stripCapValid, 0, sizeof(s_stripCapValid));
  s_stripCapMissEnt = 0;
}

void RichVramPager_OnLevelLoad(void) {
  /* The definitive shadow is captured at the end of GameMode12_PrepareLevel,
   * after ExAnimation and before any SotN upload. */
  s_capture_pending = 0;
}

void RichVramPager_BeforePlayerUpload(void) {
  /* No-op: captured at the end of GameMode12_PrepareLevel instead. */
}

void RichVramPager_MarkSotnSlot(int slot) {
  (void)slot;
}

void RichVramPager_BeginFrame(void) {
  RichPolicy_Init();
  s_snap_valid = 0;
  s_frzLatch = ((misc_game_mode == 20 || misc_game_mode == 7) &&
                (flag_pause || misc_display_message)) ? 1u : 0u;
  if (misc_game_mode == 20 || misc_game_mode == 7) s_fadeLatch = 1u;
  else if (misc_game_mode != 2 && misc_game_mode != 11 &&
           misc_game_mode != 15 && misc_game_mode != 21 &&
           misc_game_mode != 24) s_fadeLatch = 0u;
  s_stamp = (uint8_t)(s_stamp + 1u);
  if (s_stamp == 0u) {
    memset(s_tag, 0, sizeof(s_tag));
    s_stamp = 1u;
  }
  s_any = 0;
}

int RichVramPager_InRichterFade(void) {
  return s_fadeLatch &&
         (misc_game_mode == 2 || misc_game_mode == 11 ||
          misc_game_mode == 15 || misc_game_mode == 21 ||
          misc_game_mode == 24);
}

void RichVramPager_Tag(int entry) {
  if (entry < 0 || entry >= 128) return;
  s_tag[entry] = s_stamp;
  s_any = 1;
}

int RichVramPager_IsSotn(int entry) {
  if (entry < 0 || entry >= 128) return 0;
  return s_any && s_tag[entry] == s_stamp;
}

void RichVramPager_SetPalette(int entry, uint8_t row) {
  uint8_t *ent;
  if (entry < 0 || entry >= 128 || !g_ppu) return;
  ent = (uint8_t *)g_ppu->oam + entry * 4;
  ent[3] = (uint8_t)((ent[3] & (uint8_t)~0x0Eu) | (uint8_t)((row & 7u) << 1));
}

void RichVramPager_Hide(int entry) {
  uint8_t *ent;
  if (entry < 0 || entry >= 128 || !g_ppu) return;
  ent = (uint8_t *)g_ppu->oam + entry * 4;
  ent[1] = 0xF0;
}

int RichVramPager_BossStripActive(void) {
  return (misc_nmito_use_flag & 0x80) && !(misc_nmito_use_flag & 1);
}

int RichVramPager_StripCaptureActive(void) {
  RichPolicy_Init();
  return RichVramPager_BossStripActive() && s_shadow_valid &&
         g_richPolicy.vram_pager;
}

int RichVramPager_StripCaptureTile(uint16_t vram_addr,
                                   const uint8_t *src, int n) {
  int slot;
  if (!src || n != 32 || (vram_addr & 0xFu) != 0u) return 0;
  if (vram_addr < 0x7000u || vram_addr >= 0x8000u) return 0;
  if (!RichVramPager_StripCaptureActive()) return 0;
  slot = (int)((vram_addr - 0x7000u) >> 4);
  if (slot < 0 || slot >= 256) return 0;
  memcpy(s_stripCap[slot], src, 32);
  s_stripCapValid[slot] = 1u;
  return 1;
}

/* Member slot of a 16x16 fetch group (ppu.c:807), or VP_EMPTY if the
 * origin would leave the 256-tile page (vanilla base art never does). */
static uint16_t vp_member(uint16_t home, int right, int down) {
  uint16_t c = (uint16_t)(home & 0xFFu);
  int bank = (home >> 8) & 1;
  int r = (c >> 4) & 0xF;
  int col = c & 0xF;
  int ur = r + down;
  int uc = (col + right) & 0xF;
  if (ur > 15) return VP_EMPTY;
  return (uint16_t)(bank * 256 + (ur << 4) + uc);
}

/* Base (non-SotN) tile source.  Slots 6..9 / 22..25 are the vanilla dynamic
 * sprite GFX pairs (UploadPlayerGFX pairs at byte offsets 6 and 8,
 * smw_00.c:2516-2529): Podoboo ($33) sets ptr[6]=0x8600/0x8800 every frame
 * and draws charnums 0x06/0x16/0x07/0x17; Yoshi ($35) also uses pair 8, Baby
 * Yoshi ptr[6].  In the Richter port UploadPlayerGFX is bypassed and
 * RichUploadPlayer overwrites live VRAM slots 6..9/22..25 before the pager
 * runs, so they must be sourced from the RAM buffers the pointers name, not
 * from the level-load shadow (which never held those dynamic pixels).
 * player_number_of_tiles_to_update (the vanilla 0..10 pair loop bound) is
 * stale in Richter modes because PlayerDraw never calls PlayerGFXRt_00F636,
 * so the pair set is hard-coded.  ptr==0 falls back to the shadow (legitimate
 * dynamic users always set the pointer before the pager runs; unconditional
 * g_ram+0x2000 fallback would poison dormant slot references). */
static void vp_read(uint8_t dst[32], uint16_t slot, int sotn) {
  const uint8_t *src;
  if (slot >= VP_TILES) {
    memset(dst, 0, 32);
    return;
  }
  if (sotn) {
    if (slot >= 256u && RichVramPager_StripCaptureActive() &&
        s_stripCapValid[slot - 256u])
      src = s_stripCap[slot - 256u];
    else
      src = (const uint8_t *)&g_ppu->vram[vp_word(slot)];
  } else if ((slot >= 6u && slot <= 9u) || (slot >= 22u && slot <= 25u)) {
    int idx = (slot < 16u) ? (int)(slot & ~1u) : (int)((slot - 16u) & ~1u);
    uint16_t ptr = (slot < 16u)
        ? *(const uint16_t *)&graphics_dynamic_sprite_pointers_top_lo[idx]
        : *(const uint16_t *)&graphics_dynamic_sprite_pointers_bottom_lo[idx];
    if (ptr != 0 && (uint32_t)ptr + 64u <= 0x20000u) /* g_ram[0x20000] */
      src = g_ram + ptr + (slot & 1u) * 32u; /* second tile of the 0x40 copy */
    else
      src = s_shadow[slot];
  } else {
    src = s_shadow[slot];
  }
  memcpy(dst, src, 32);
}

static uint16_t vp_entry_home(int e) {
  return (uint16_t)((((uint16_t)oam_buf[e].flags & 1u) << 8) | oam_buf[e].charnum);
}

/* After game logic each frame: if this frame tagged entries, remember exactly
 * that set and its OAM bytes.  Independent of the per-frame stamp, so the
 * snapshot survives 8-bit stamp wrap (long pauses/messages) and skipped draws. */
void RichVramPager_SnapshotTagged(void) {
  int e;
  if (!s_any) return;
  if (misc_game_mode != 20 && misc_game_mode != 7 &&
      !RichVramPager_InRichterFade()) return;
  for (e = 0; e < 128; e++) {
    if (s_tag[e] == s_stamp) {
      s_frzSet[e] = 1u;
      s_frzOam[e][0] = oam_buf[e].xpos;
      s_frzOam[e][1] = oam_buf[e].ypos;
      s_frzOam[e][2] = oam_buf[e].charnum;
      s_frzOam[e][3] = oam_buf[e].flags;
    } else if (misc_game_mode == 20 || misc_game_mode == 7) {
      s_frzSet[e] = 0u; /* today: replace. In fade: keep previous bit/bytes. */
    }
  }
}

/* At draw, on a frozen frame with no fresh tags (pause/message skipped
 * PlayerDraw), re-stamp the snapshot set.  Only entries whose OAM is
 * byte-identical are re-tagged, so DisplayMessage's switch-block OAM writes in
 * entries 0-7 are never misclassified as SotN. */
void RichVramPager_RetagPreviousFrame(void) {
  int e;
  if (s_any) return;
  if (misc_game_mode != 20 && misc_game_mode != 7 &&
      !RichVramPager_InRichterFade()) return;
  if (!s_frzLatch && !flag_pause && !misc_display_message &&
      !RichVramPager_InRichterFade()) return;
  for (e = 0; e < 128; e++) {
    if (!s_frzSet[e]) continue;
    if (oam_buf[e].xpos == s_frzOam[e][0] && oam_buf[e].ypos == s_frzOam[e][1] &&
        oam_buf[e].charnum == s_frzOam[e][2] && oam_buf[e].flags == s_frzOam[e][3]) {
      s_tag[e] = s_stamp;
      s_any = 1;
    }
  }
}

/* Snapshot the Richter body OAM window right after RichPlayerDraw emits and
 * tags it.  At draw time, a tagged entry in the window whose live OAM/size no
 * longer matches the snapshot was overwritten by a vanilla sprite handler
 * (e.g. Spr083's forced OAM index during the post-bump window) - drop its
 * SotN tag so the pager/palette treat it as the base sprite instead. */
void RichVramPager_SnapshotWindow(int first, int count) {
  int i;
  if (first < 0 || count <= 0 || first + count > 128) return;
  if (count > 10) count = 10;
  for (i = 0; i < count; i++) {
    memcpy(s_snap[i], (const uint8_t *)oam_buf + (first + i) * 4, 4);
    s_snap[i][4] = sprites_oamtile_size_buffer[first + i];
  }
  s_snap_first = first;
  s_snap_cnt = count;
  s_snap_stamp = s_stamp;
  s_snap_valid = 1;
}

/* First free 2x2 cell origin in cells [lo,hi), or -1.  Cell mapping as
 * before: bank = cell>>6, ci = cell&63, row = ((ci>>3)&7)*2,
 * col = (ci&7)*2, origin = bank*256 + row*16 + col. */
static int vp_find_quad_cell(int lo, int hi) {
  int cell;
  for (cell = lo; cell < hi; cell++) {
    int bank = cell >> 6;
    int ci = cell & 63;
    int row = ((ci >> 3) & 7) * 2;
    int col = (ci & 7) * 2;
    uint16_t o = (uint16_t)(bank * 256 + row * 16 + col);
    if (!s_used[o] && !s_used[o + 1] && !s_used[o + 16] && !s_used[o + 17])
      return (int)o;
  }
  return -1;
}

static int vp_find_free_slot(int lo, int hi) {
  int s;
  for (s = lo; s < hi; s++) if (!s_used[s]) return s;
  return -1;
}

int RichVramPager_Frame(void) {
  int e, i;
  int baseQ = 0, baseS = 0, placedSotnQ = 0;

  if (!s_any) return 0;
  /* Tag validation: drop SotN tags on body-window entries that a later
   * vanilla sprite handler overwrote this frame (see SnapshotWindow).  Also
   * clear the frozen-frame snapshot bit so a pause/message frame cannot
   * re-tag the overwritten entry from RichVramPager_SnapshotTagged. */
  if (s_snap_valid && s_snap_stamp == s_stamp) {
    int si;
    for (si = 0; si < s_snap_cnt; si++) {
      int e = s_snap_first + si;
      if (s_tag[e] != s_stamp) continue;
      if (memcmp((const uint8_t *)oam_buf + e * 4, s_snap[si], 4) != 0 ||
          sprites_oamtile_size_buffer[e] != s_snap[si][4]) {
        s_tag[e] = 0;
        s_frzSet[e] = 0;
      }
    }
  }
  if (!s_shadow_valid || !g_richPolicy.vram_pager) return 0;
  if (misc_game_mode != 20 && misc_game_mode != 7 &&
      !RichVramPager_InRichterFade()) return 0;
  if (!g_ppu) return 0;
  const int strip = RichVramPager_BossStripActive();
  s_stripFrame++;

  /* Resync the PPU OAM copy with this frame's game OAM (the same bytes
   * UploadOAMBuffer copies in NMI) so relocation applies to exactly what
   * will be sampled.  oam_buf is left untouched: it must keep the game's
   * original charnums or the next frame's scan would read relocated
   * charnums as if they were home slots. */
  memcpy(g_ppu->oam, g_ram + 0x200, 0x200);
  memcpy(g_ppu->highOam, g_ram + 0x400, 0x20);

  s_ngrp = 0;
  for (i = 0; i < VP_KEYSPACE; i++) s_key2place[i] = -1;
  memset(s_used, 0, sizeof(s_used));

  /* 1. Registry: one fetch group per distinct (owner, size, home). */
  { int pass; const int npass = strip ? 2 : 1;
  for (pass = 0; pass < npass; pass++)
  for (e = 0; e < 128; e++) {
    VpGroup *g;
    uint16_t home, key;
    uint16_t m0, m1, m2, m3;
    int is16, sotn;
    if (oam_buf[e].ypos >= 0xE0) continue;
    is16 = (sprites_oamtile_size_buffer[e] & 2u) ? 1 : 0;
    sotn = (s_tag[e] == s_stamp) ? 1 : 0;
    if (strip && (int)sotn != pass) continue; /* pass 0: base, pass 1: SotN */
    home = vp_entry_home(e);
    key = (uint16_t)(((uint16_t)sotn << 10) | ((uint16_t)is16 << 9) | home);
    if (s_key2place[key] >= 0) continue;
    if (is16) {
      m0 = vp_member(home, 0, 0); m1 = vp_member(home, 1, 0);
      m2 = vp_member(home, 0, 1); m3 = vp_member(home, 1, 1);
      if (m0 == VP_EMPTY || m1 == VP_EMPTY ||
          m2 == VP_EMPTY || m3 == VP_EMPTY) {
        m0 = home; m1 = (uint16_t)(home + 1u);
        m2 = (uint16_t)(home + 16u); m3 = (uint16_t)(home + 17u);
      }
    } else { m0 = m1 = m2 = m3 = home; }
    if (strip && sotn && RichVramPager_StripCaptureActive() &&
        (((m0 >= 256u && m0 < VP_TILES) && !s_stripCapValid[m0 - 256u]) ||
         (is16 && (m1 >= 256u && m1 < VP_TILES) && !s_stripCapValid[m1 - 256u]) ||
         (is16 && (m2 >= 256u && m2 < VP_TILES) && !s_stripCapValid[m2 - 256u]) ||
         (is16 && (m3 >= 256u && m3 < VP_TILES) && !s_stripCapValid[m3 - 256u]))) {
      s_stripCapMissEnt++;
      continue; /* unregistered: s_key2place[key] stays -1 (:314),
                   rewrite hides the entry (:473-475); never BG bytes */
    }
    if (s_ngrp >= VP_MAXGROUPS) {
      if (strip && sotn) { s_stripTruncEnt++; continue; }
      if (!s_fail_logged) {
        s_fail_logged = 1;
        fprintf(stderr, "VRAM_PAGER: >%d groups\n", (int)VP_MAXGROUPS);
      }
      return -1;
    }
    g = &s_grp[s_ngrp];
    g->key = key;
    g->is16 = (uint8_t)is16;
    g->sotn = (uint8_t)sotn;
    g->origin = VP_EMPTY;
    if (is16) {
      vp_read(g->src[0], m0, sotn);
      vp_read(g->src[1], m1, sotn);
      vp_read(g->src[2], m2, sotn);
      vp_read(g->src[3], m3, sotn);
    } else {
      vp_read(g->src[0], m0, sotn);
    }
    s_key2place[key] = (int16_t)s_ngrp;
    s_ngrp++;
  }
  }

  /* 2. Placement.  Normal mode (unchanged): quads in registry order into
   * cells 0..127, singles into slots 0..511, abort -1 on exhaustion.
   * Strip mode: bank 0 only (cells 0..63, slots 0..255), base groups
   * first (pass 0) with a slot reserve for base singles, SotN overflow
   * dropped (origin stays VP_EMPTY; hidden at rewrite); a base group
   * that cannot fit bank 0 spills to bank 1 + one-time log. */
  {
    int pass;
    const int npass2 = strip ? 2 : 1;
    int sotnQcap = VP_CELLS;
    baseQ = 0; baseS = 0; placedSotnQ = 0;
    if (strip) {
      int reserveQ;
      for (i = 0; i < s_ngrp; i++)
        if (!s_grp[i].sotn) { if (s_grp[i].is16) baseQ++; else baseS++; }
      sotnQcap = 64 - baseQ;
      reserveQ = (256 - baseS) / 4 - baseQ;
      if (sotnQcap > reserveQ) sotnQcap = reserveQ;
      if (sotnQcap < 0) sotnQcap = 0;
    }
    for (pass = 0; pass < npass2; pass++) {
      /* quads */
      for (i = 0; i < s_ngrp; i++) {
        int found;
        if (!s_grp[i].is16) continue;
        if (strip && (int)s_grp[i].sotn != pass) continue;
        if (strip && s_grp[i].sotn && placedSotnQ >= sotnQcap) continue;
        found = vp_find_quad_cell(0, strip ? 64 : VP_CELLS);
        if (found < 0 && strip && !s_grp[i].sotn) {
          found = vp_find_quad_cell(64, VP_CELLS); /* emergency only */
          if (found >= 0 && !s_stripSpillLogged) {
            s_stripSpillLogged = 1;
            fprintf(stderr, "VRAM_PAGER: boss-strip base spill\n");
          }
        }
        if (found < 0) {
          if (strip && s_grp[i].sotn) continue; /* dropped: origin VP_EMPTY */
          if (!s_fail_logged) {
            s_fail_logged = 1;
            fprintf(stderr, "VRAM_PAGER: no free quad cell\n");
          }
          return -1;
        }
        if (strip && s_grp[i].sotn) placedSotnQ++;
        s_grp[i].origin = (uint16_t)found;
        s_used[found] = s_used[found + 1] =
            s_used[found + 16] = s_used[found + 17] = 1;
      }
      /* singles */
      for (i = 0; i < s_ngrp; i++) {
        int s;
        if (s_grp[i].is16) continue;
        if (strip && (int)s_grp[i].sotn != pass) continue;
        s = vp_find_free_slot(0, strip ? 256 : VP_TILES);
        if (s < 0 && strip && !s_grp[i].sotn) {
          s = vp_find_free_slot(256, VP_TILES); /* emergency only */
          if (s >= 0 && !s_stripSpillLogged) {
            s_stripSpillLogged = 1;
            fprintf(stderr, "VRAM_PAGER: boss-strip base spill\n");
          }
        }
        if (s < 0) {
          if (strip && s_grp[i].sotn) continue; /* dropped */
          if (!s_fail_logged) {
            s_fail_logged = 1;
            fprintf(stderr, "VRAM_PAGER: no free single slot\n");
          }
          return -1;
        }
        s_grp[i].origin = (uint16_t)s;
        s_used[s] = 1;
      }
    }
  }

  /* 3. Upload each group from its source; remember the placement. */
  for (i = 0; i < s_ngrp; i++) {
    VpGroup *g = &s_grp[i];
    if (g->origin == VP_EMPTY) {
      s_key2place[g->key] = -1; /* dropped: rewrite hides SotN entries */
      if (strip && g->sotn) s_stripDropGrp++;
      continue;
    }
    if (strip && g->origin >= 256) s_stripBank1++;
    if (g->is16) {
      SmwCopyToVram(vp_word(g->origin), g->src[0], 32);
      SmwCopyToVram(vp_word((uint16_t)(g->origin + 1u)), g->src[1], 32);
      SmwCopyToVram(vp_word((uint16_t)(g->origin + 16u)), g->src[2], 32);
      SmwCopyToVram(vp_word((uint16_t)(g->origin + 17u)), g->src[3], 32);
    } else {
      SmwCopyToVram(vp_word(g->origin), g->src[0], 32);
    }
    s_key2place[g->key] = (int16_t)g->origin;
  }

  /* 4. Rewrite the PPU OAM copy: charnum + page bit only. */
  for (e = 0; e < 128; e++) {
    uint16_t home, key;
    int is16, sotn, o;
    uint8_t *ent;
    if (oam_buf[e].ypos >= 0xE0) continue;
    is16 = (sprites_oamtile_size_buffer[e] & 2u) ? 1 : 0;
    sotn = (s_tag[e] == s_stamp) ? 1 : 0;
    home = vp_entry_home(e);
    key = (uint16_t)(((uint16_t)sotn << 10) | ((uint16_t)is16 << 9) | home);
    o = (int)s_key2place[key];
    if (o < 0) {
      if (strip && sotn) RichVramPager_Hide(e);
      continue;
    }
    ent = (uint8_t *)g_ppu->oam + (e * 4);
    ent[2] = (uint8_t)(o & 0xFF);
    ent[3] = (uint8_t)((ent[3] & (uint8_t)~1u) | (uint8_t)((o >> 8) & 1u));
  }

  if (strip) {
    static int stripProbeOn = -1;
    static uint32_t lastBlocked;
    static uint32_t lastCaptured;
    if (stripProbeOn < 0)
      stripProbeOn = getenv("RICHTER_STRIP_PROBE") != 0;
    if (stripProbeOn && (s_stripFrame % 60u) == 0u) {
      uint32_t blocked = g_richVramGuardBlocked;
      fprintf(stderr,
          "STRIP_PROBE groups=%d baseQ=%d baseS=%d sotnQPlaced=%d "
          "truncEnt=%d dropGrp=%d bank1=%d guardBlockedDelta=%u "
          "capMiss=%d capturedDelta=%u\n",
          s_ngrp, baseQ, baseS, placedSotnQ, s_stripTruncEnt,
          s_stripDropGrp, s_stripBank1,
          (unsigned)(blocked - lastBlocked), s_stripCapMissEnt,
          (unsigned)(g_richVramGuardCaptured - lastCaptured));
      lastBlocked = blocked;
      lastCaptured = g_richVramGuardCaptured;
    }
  }

  return s_ngrp;
}

#endif /* RICHTER_PORT */
