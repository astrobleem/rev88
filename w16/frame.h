#ifndef REV88_FRAME_H
#define REV88_FRAME_H
#include "motor.h"

enum { NONE, TANDY, ADLIB, SPEAKER, PC98_26K };

/* W16SFX / Wonderland SFXWIRE.H. Must stay in the guest's DGROUP.
   Each pair is a period (or noise mode) and attenuation. */
typedef struct W16SoundFrame {
    unsigned short cue, retrigger, ticks;
    unsigned short reg[8];
} SoundFrame;
typedef char check_frame_size[sizeof(SoundFrame)==22 ? 1 : -1];

void stream_start(void);
void stream_mute(SoundFrame *frame);
int stream_sample(SoundFrame *frame,int device,const Motor *m,unsigned long now);
int stream_valid(const SoundFrame *frame);
#endif
