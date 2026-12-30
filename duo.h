#ifndef REV88_DUO_H
#define REV88_DUO_H
#include "motor.h"

/* One explicitly selected dual-chip board. No reads or autodetection. */
void duo_open(int cms, unsigned base, void (*write_port)(unsigned,unsigned));
void duo_play(const Motor *m);
void duo_quiet(void);
void duo_close(void);
#endif
