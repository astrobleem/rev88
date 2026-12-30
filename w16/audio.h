#ifndef REV88_W16_AUDIO_H
#define REV88_W16_AUDIO_H
#include "motor.h"

/* The W16SFX broker selects one device. Call audio_update once after advancing
   the motor, audio_silence on pause or focus loss and audio_close on exit. */
void audio_open(void);
void audio_update(const Motor *m, unsigned long now_ms);
void audio_silence(void);
void audio_close(void);
const char *audio_name(void);
#endif
