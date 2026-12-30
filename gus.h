#ifndef REV88_GUS_H
#define REV88_GUS_H
#include "motor.h"

#ifdef __WATCOMC__
#define GUS_FAR __far
#else
#define GUS_FAR
#endif

int gus_config(const char *config,unsigned *base);
int gus_open(unsigned base,const unsigned char GUS_FAR *pcm,const unsigned *offsets);
void gus_play(const Motor *m);
void gus_quiet(void);
void gus_close(void);

#endif
