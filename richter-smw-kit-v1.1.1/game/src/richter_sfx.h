#ifndef RICHTER_SFX_H
#define RICHTER_SFX_H
#include <stdint.h>
/* Loads session-19/hud-demo WAVs from sfx/ (exe dir) after audio opens.
 * Call RichSfxInit(freq, channels) once, RichSfxPlay(id) from game thread
 * (state entries), RichSfxMix(buf, frames, channels) from AudioCallback. */
void RichSfxInit(int freq, int channels);
void RichSfxPlay(uint16_t id);
void RichSfxMix(int16_t *buf, int frames, int channels);
#endif
