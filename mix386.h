#ifndef REV88_MIX386_H
#define REV88_MIX386_H
#include "motor.h"

/* Only entered from the opt-in 386 path in sb.c. The same fixed-point
   mixer can run on a host with no DSP, IRQ or game clock. */
#ifdef __WATCOMC__
#define PCM_FAR __far
#else
#define PCM_FAR
#endif
#define PCM_HZ 12500
#define PCM_BLOCK 128U
#define PCM_BLOCKS 8U
#define PCM_BYTES (PCM_BLOCK*PCM_BLOCKS)

void PCM_FAR mix_reset(void);
void PCM_FAR mix_controls(const Motor *m,int compressor);
void PCM_FAR mix_block(unsigned char PCM_FAR *dst,
                       const unsigned char PCM_FAR *fx,const unsigned *starts);
#endif
