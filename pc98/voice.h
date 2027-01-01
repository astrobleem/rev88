/* Native 26K audio uses direct Hz rather than the PSG transport's
   109 Hz minimum. Integer-only motor snapshot; no hardware accesses. */
#ifndef PC98_VOICE_H
#define PC98_VOICE_H
#include "motor.h"
typedef struct {
    unsigned hz[3];
    unsigned char loss[3];
    unsigned char cue,noise;
} FXOPNFrame;
void pc98_voice(FXOPNFrame *f,const Motor *m);
#endif
