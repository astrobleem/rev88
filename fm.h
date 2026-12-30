#ifndef FM_H
#define FM_H
#include "motor.h"

typedef void (*FMOutput)(unsigned reg, unsigned value);
void fm_init(FMOutput output);
void fm_play(const Motor *m);
void fm_silence(void);

enum { FX_NONE, FX_CRANK, FX_SHIFT, FX_POP, FX_HISS, FX_FLUTTER };
int effect(const Motor *m);
int blaster_config(const char *s, unsigned *port, unsigned *irq, unsigned *dma);
#endif
