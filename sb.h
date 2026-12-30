#ifndef SB_H
#define SB_H
#include "motor.h"

enum { NO_CARD, FM_ONLY, SOUND_BLASTER };
extern volatile int card_type;
void card_open(int requested);
void card_resume(void);
void card_play(const Motor *m);
int card_suspend(void);
unsigned card_samples(void);
void card_close(void);
#endif
