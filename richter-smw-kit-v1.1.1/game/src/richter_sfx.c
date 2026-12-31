/* richter_sfx.c - original SotN sampled SFX for the SMW port.
 * Wavs are hud-demo/assets/sfx_samples (37800 Hz mono PCM16) copied to
 * sfx/ next to smw.exe. They are converted once to the SDL device
 * format (S16 stereo at device freq) via SDL audio conversion and
 * mixed over the SPC buffer with a tiny one-shot voice pool.
 * ids are SotN SFXREF values (audio.js / engine.js). */
#include <string.h>
#include <stdio.h>
#include "richter_sfx.h"
#include "common_rtl.h"
#include <SDL.h>

static void RichSfxLog(const char *m) { FILE *f = fopen("sfx_log.txt", "a"); if (f) { fprintf(f, "%s\n", m); fclose(f); } }

#define RICH_SFX_IDS 30
#define RICH_SFX_VOICES 8
typedef struct RichSfxClip {
  uint16_t id;
  int16_t *data;
  int nSamples; /* interleaved samples */
} RichSfxClip;
typedef struct RichSfxVoice {
  RichSfxClip *clip;
  int pos;
  int active;
} RichSfxVoice;
static RichSfxClip s_clips[RICH_SFX_IDS];
static uint16_t s_ids[RICH_SFX_IDS] = {
  0x705, 0x706, 0x707, 0x6F9, 0x6FA, 0x6FB, 0x647, 0x64B,
  /* W4 Agunea: swish at shot setup, thunder per latch wave / crash shuffle,
   * yell on crash activation.  Source WAVs live in out/session19/assets/
   * sfx_samples and are shipped in sfx/. */
  0x60C, 0x665, 0x6FC,
  /* Boxes4: 0x6A4 tink (dagger/rebound wall bounce), 0x672 vibhuti-crash
   * sweep, 0x623 rebound-crash volley, 0x636 rebound-crash bang,
   * 0x635 spiral-axe latch bang, 0x62F spiral-axe appear.  Loader path
   * is "sfx/sfx_0x%X.wav" (uppercase hex), matching dist/sfx/. */
  0x6A4, 0x672, 0x623, 0x636, 0x635, 0x62F,
  /* Boxes8: 0x69F cross spawn, 0x701 Grand Cross voice, 0x6DF Grand
   * Cross root, 0x661 Grand Cross beam, 0x6A1 stopwatch tick, 0x6AD
   * stopwatch alert, 0x6B2 bible scrape, 0x8C3 bible swish, 0x625
   * bible-crash volume, 0x68A holy vial shatter, 0x700 Hydro Storm
   * voice, 0x708 Hydro Storm rain.  WAVs in sfx/ (uppercase hex). */
  0x69F, 0x701, 0x6DF, 0x661, 0x6A1, 0x6AD, 0x6B2, 0x8C3, 0x625, 0x68A,
  0x700, 0x708,
  /* Flame Whip attack sfx (poison_timer > 0). */
  0x6B5
};
static RichSfxVoice s_voices[RICH_SFX_VOICES];
static int s_ready;

static int RichSfxLoadWavMono(const char *path, int16_t **out, int *nFrames, int *rate) {
  FILE *f = fopen(path, "rb");
  uint8_t hdr[44];
  int16_t *pcm;
  int bytes, frames;
  if (!f) return 0;
  if (fread(hdr, 1, 44, f) != 44) { fclose(f); return 0; }
  if (memcmp(hdr, "RIFF", 4) || memcmp(hdr + 8, "WAVE", 4)) { fclose(f); return 0; }
  *rate = (int)(hdr[24] | (hdr[25] << 8) | (hdr[26] << 16) | (hdr[27] << 24));
  {
    int dataLen = hdr[40] | (hdr[41] << 8) | (hdr[42] << 16) | (hdr[43] << 24);
    frames = dataLen / 2;
    pcm = (int16_t *)malloc((size_t)dataLen + 2);
    if (!pcm || fread(pcm, 1, dataLen, f) != (size_t)dataLen) { free(pcm); fclose(f); return 0; }
  }
  fclose(f);
  (void)bytes;
  *out = pcm;
  *nFrames = frames;
  return 1;
}

/* Linear resample mono -> stereo at device freq, interleaved. */
static int16_t *RichSfxResample(const int16_t *mono, int nMono, int srcRate, int dstRate, int channels, int *outN) {
  int nDst, i;
  double step = (double)srcRate / (double)dstRate;
  int16_t *dst;
  if (dstRate <= 0) return NULL;
  nDst = (int)((double)nMono / step) * channels;
  dst = (int16_t *)calloc((size_t)nDst, sizeof(int16_t));
  if (!dst) return NULL;
  for (i = 0; i < nDst / channels; i++) {
    double pos = (double)i * step;
    int idx = (int)pos;
    double frac = pos - (double)idx;
    int16_t a = mono[idx];
    int16_t b = (idx + 1 < nMono) ? mono[idx + 1] : mono[nMono - 1];
    int16_t v = (int16_t)((double)a + (double)(b - a) * frac);
    for (int c = 0; c < channels; c++) dst[i * channels + c] = v;
  }
  *outN = nDst;
  return dst;
}

void RichSfxInit(int freq, int channels) {
  int i;
  char lb[160];
  FILE *f = fopen("sfx_log.txt", "w");
  if (f) { fprintf(f, "init freq=%d ch=%d\n", freq, channels); fclose(f); }
  (void)freq; (void)channels;
  s_ready = 0;
  memset(s_clips, 0, sizeof(s_clips));
  memset(s_voices, 0, sizeof(s_voices));
  for (i = 0; i < RICH_SFX_IDS; i++) {
    char path[64];
    int16_t *mono = NULL;
    int nFrames = 0, rate = 0;
    int16_t *dst = NULL;
    int nDst = 0;
    sprintf(path, "sfx/sfx_0x%X.wav", (unsigned)s_ids[i]);
    if (!RichSfxLoadWavMono(path, &mono, &nFrames, &rate)) {
      sprintf(lb, "miss 0x%X", (unsigned)s_ids[i]); RichSfxLog(lb);
      continue;
    }
    dst = RichSfxResample(mono, nFrames, rate, freq, channels, &nDst);
    free(mono);
    if (!dst) { sprintf(lb, "resamplefail 0x%X", (unsigned)s_ids[i]); RichSfxLog(lb); continue; }
    s_clips[i].id = s_ids[i];
    s_clips[i].data = dst;
    s_clips[i].nSamples = nDst;
    sprintf(lb, "load 0x%X n=%d rate=%d", (unsigned)s_ids[i], nDst, rate);
    RichSfxLog(lb);
  }
  s_ready = 1;
  RichSfxLog("ready");
}

void RichSfxPlay(uint16_t id) {
  char lb[96];
  sprintf(lb, "play 0x%X ready=%d", (unsigned)id, s_ready); RichSfxLog(lb);
  int i, v;
  RichSfxClip *c = NULL;
  if (!s_ready) return;
  for (i = 0; i < RICH_SFX_IDS; i++) if (s_clips[i].id == id && s_clips[i].data) { c = &s_clips[i]; break; }
  if (!c) return;
  RtlApuLock();
  v = -1;
  for (i = 0; i < RICH_SFX_VOICES; i++) if (!s_voices[i].active) { v = i; break; }
  if (v < 0) v = 0; /* steal oldest slot */
  s_voices[v].clip = c;
  s_voices[v].pos = 0;
  s_voices[v].active = 1;
  RtlApuUnlock();
}

void RichSfxMix(int16_t *buf, int frames, int channels) {
  int v, f, ch;
  if (!buf || !s_ready) return;
  for (v = 0; v < RICH_SFX_VOICES; v++) {
    RichSfxVoice *vc = &s_voices[v];
    int n;
    if (!vc->active) continue;
    n = vc->clip->nSamples;
    for (f = 0; f < frames; f++) {
      int base = f * channels;
      for (ch = 0; ch < channels; ch++) {
        int idx = base + ch;
        int sa = (vc->pos + (base - 0) + ch); /* interleaved pos in samples */
        (void)idx;
        if (sa < n) {
          int x = buf[base + ch] + (int)(vc->clip->data[sa] / 4);
          if (x > 32767) x = 32767;
          if (x < -32768) x = -32768;
          buf[base + ch] = (int16_t)x;
        }
      }
    }
    vc->pos += frames * channels;
    if (vc->pos >= n) vc->active = 0;
  }
}
