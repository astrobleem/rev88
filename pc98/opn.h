/* Original mechanical-effect translation for the 26/K YM2203.
 * Three FM tone channels, including brief exhaust/induction effects.
 * The SSG is intentionally untouched: its unscaled envelope clicked.
 * No musical sequence or guest hardware address interface. */
#ifndef SFX26K_H
#define SFX26K_H
#include "voice.h"
typedef int (*FXOPNWrite)(unsigned char,unsigned char);
typedef struct {
    unsigned hz[3];
    unsigned char level[3],tl[3][4],active,programmed,cue;
} FXOPN;

/* Reset-divider clock: FM sample rate 3993600/72, unit-multiplier
 * phase step = FNUM*2^block/2, 20-bit phase accumulator.
 * Direct native Hertz, no PSG pitch floor or musical pitch table. */
static unsigned fxo_pitch(unsigned hz,unsigned char *hi)
{
    unsigned long n;
    unsigned block=0;
    if(hz<18||hz>4000){*hi=0;return 0;}
    n=(unsigned long)hz*38UL;
    while(n>2047 && block<7){n=(n+1)>>1;block++;}
    if(n>2047)n=2047;
    *hi=(unsigned char)((block<<3)|((unsigned)n>>8));
    return (unsigned)n;
}
static void fxo_init(FXOPN *s)
{
    unsigned i,k;
    s->active=s->programmed=s->cue=0;
    for(i=0;i<3;i++){
        s->hz[i]=0;s->level[i]=15;
        for(k=0;k<4;k++)s->tl[i][k]=127;
    }
}
static int fxo_off(FXOPN *s,unsigned i,FXOPNWrite put)
{
    if(!(s->active&(1U<<i)))return 0;
    /* A carrier's hardware release fades it out. Do not jump TL to
       127 while it is audible, which creates a hard discontinuity. */
    if(put(0x28,(unsigned char)i))return -1;
    s->active&=(unsigned char)~(1U<<i);
    return 0;
}
static int fxo_mute(FXOPN *s,FXOPNWrite put)
{
    unsigned i;int err=0;
    for(i=0;i<3;i++)if(fxo_off(s,i,put))err=1;
    s->cue=0;
    return err?-1:0;
}
/* Algorithm 4: two independent modulation/carrier pairs. Slots 0,4
 * are modulators, 8,12 carriers, as in the existing qualified 26K
 * transport. Three mechanical timbres: exhaust, harmonics, compressor.
 * Optional grittier test variant retains the same bounded envelope. */
static const unsigned char fxo_mult[3][4]={{1,1,1,2},{1,2,1,1},{1,2,1,1}};
#ifdef REV_PC98_GRIT
static const unsigned char fxo_base[3][4]={{23,30,14,30},{29,39,24,39},{36,46,28,43}};
#define FXO_FEEDBACK(i) ((i)==0?4:3)
#else
static const unsigned char fxo_base[3][4]={{30,38,12,29},{35,46,21,37},{37,47,27,43}};
#define FXO_FEEDBACK(i) ((i)==0?3:2)
#endif
static int fxo_program(unsigned i,FXOPNWrite put)
{
    unsigned k,o;
    if(put(0x28,(unsigned char)i))return -1;
    for(k=0;k<4;k++){
        o=k*4+i;
        if(put((unsigned char)(0x30+o),fxo_mult[i][k])||
           put((unsigned char)(0x40+o),127)||
           put((unsigned char)(0x50+o),25)||
           put((unsigned char)(0x60+o),10)||
           put((unsigned char)(0x70+o),16)||
           put((unsigned char)(0x80+o),0x3f)||
           put((unsigned char)(0x90+o),0))return -1;
    }
    return put((unsigned char)(0xb0+i),(unsigned char)((FXO_FEEDBACK(i)<<3)|4));
}
static int fxo_gain(FXOPN *s,unsigned i,unsigned level,int fresh,FXOPNWrite put)
{
    unsigned k,a,old;
    for(k=0;k<4;k++){
        a=fxo_base[i][k]+(k>=2?level*3:level/2);
        if(a>127)a=127;
        old=s->tl[i][k];
        /* Slew audible TL changes a maximum of two steps per update.
           First key-on sets the gain while the envelope is silent. */
        if(!fresh){
            if(a>old+2)a=old+2;
            else if(old>a+2)a=old-2;
        }
        if(a!=old){
            if(put((unsigned char)(0x40+4*k+i),(unsigned char)a))return -1;
            s->tl[i][k]=(unsigned char)a;
        }
    }
    s->level[i]=(unsigned char)level;return 0;
}
static int fxo_render(FXOPN *s,const FXOPNFrame *f,FXOPNWrite put)
{
    unsigned i,t,a,n,on;unsigned char hi;
    if(!f->cue)return fxo_mute(s,put);
    s->cue=1;
    for(i=0;i<3;i++){
        t=f->hz[i];a=f->loss[i];on=s->active&(1U<<i);
        if(t<18||t>4000||a>=15){if(fxo_off(s,i,put))return -1;continue;}
        /* Mark before the first write: partial programming is cleaned too. */
        if(!on){
            s->active|=(unsigned char)(1U<<i);
            if(!(s->programmed&(1U<<i))){
                if(fxo_program(i,put))return -1;
                s->programmed|=(unsigned char)(1U<<i);
            }
        }
        if(fxo_gain(s,i,a,!on,put))return -1;
        if(!on||s->hz[i]!=t){
            n=fxo_pitch(t,&hi);
            /* The OPN FNUM high latch must be set before its low commit. */
            if(put((unsigned char)(0xa4+i),hi)||put((unsigned char)(0xa0+i),(unsigned char)n))return -1;
            s->hz[i]=t;
        }
        if(!on&&put(0x28,(unsigned char)(0xf0|i)))return -1;
    }
    /* SSG envelope amplitude cannot be scaled. Its full-level pulses
       were audible as clicks; the third FM voice still models exhaust
       pops, valve release and shifts, with a true hardware envelope. */
    return 0;
}
#endif
