#ifndef REV88_TIMBRE_H
#define REV88_TIMBRE_H
#include "motor.h"

/* Acoustic controls shared by the DOS voices and the W16SFX encoder. */
int exhaust_pulse(const Motor *m);
int collector_hz(const Motor *m,int root,int old);
int motor_firing(const Motor *m);
int compressor_hz(const Motor *m);
int valve_loss(const Motor *m);
int speaker_hz(const Motor *m, int solo);
unsigned tone_period(unsigned hz);
#endif
