#ifndef SB_H
#define SB_H
#include "motor.h"

#include "cards.h"
extern volatile int card_type;
void card_open(int requested,unsigned port);
void card_resume(void);
void card_play(const Motor *m);
int card_suspend(void);
unsigned card_samples(void);
unsigned card_underruns(void);
void card_close(void);
#endif
