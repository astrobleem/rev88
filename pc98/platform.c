/* Native NEC PC-9800 DOS foreground interfaces. Never invokes IBM BIOS. */
#include <dos.h>
#include <conio.h>
#include <i86.h>
#include <string.h>
#include "pc98.h"

unsigned char pc98_bda(unsigned off)
{
    return *(volatile unsigned char __far *)MK_FP(0,off);
}

static unsigned flags_value(void);
#pragma aux flags_value = "pushf" "pop ax" value [ax] modify exact [ax]
static unsigned machine_status(void);
#pragma aux machine_status = 0x0f 0x01 0xe0 value [ax] modify exact [ax]

int pc98_platform(void)
{
    /* PC-9801 DOS software traditionally recognizes the NEC-specific
       INT 1Dh ROM entry at FD80:xxxx. This simple read cannot execute a
       conflicting IBM service. Refuse unrecognized profiles and v86/PM. */
    unsigned seg=*(volatile unsigned __far *)MK_FP(0,0x76);
    if (seg!=0xfd80U) return 0;
    if ((flags_value()&0xf000U)!=0xf000U && (machine_status()&1))
        return 0;
    return !(pc98_bda(0x501)&8); /* no high-resolution PC-H98 variant */
}

void pc98_bios(unsigned ax,unsigned cx)
{
    union REGS r;
    memset(&r,0,sizeof r);
    r.x.ax=ax; r.x.cx=cx;
    int86(0x18,&r,&r);
}

int pc98_key(void)
{
    union REGS r;
    memset(&r,0,sizeof r);
    int86(0x18,&r,&r); /* blocking native keyboard, AH=00 */
    return r.h.al;
}

static int buffered(void)
{
    union REGS r;
    memset(&r,0,sizeof r);
    r.h.ah=0x05;
    int86(0x18,&r,&r); /* BH=1 if buffer supplied a key */
    return r.h.bh ? r.x.ax : -1;
}

int pc98_pending(void) { return buffered()>=0; }

static unsigned char held[16],pressed[16];
void pc98_keys_reset(void)
{
    unsigned n;
    for(n=0;n<16;n++) held[n]=pc98_bda(0x52a+n);
    memset(pressed,0,sizeof pressed);
    for(n=0;n<32 && buffered()>=0;n++) {}
}

void pc98_keys_poll(void)
{
    unsigned i,n;
    int b;
    unsigned char old[16];
    memcpy(old,held,sizeof old);
    /* The BIOS IRQ maintains the native make/break matrix. Read it rather
       than installing an ISR or confusing BIOS typematic with held keys. */
    for(i=0;i<16;i++) {
        held[i]=pc98_bda(0x52a+i);
        pressed[i]=(unsigned char)(held[i]&~old[i]);
    }
    for(n=0;n<16;n++) {
        b=buffered();
        if(b<0)break;
        i=(unsigned)b>>8;
        if(i<128 && !((old[i>>3]|held[i>>3])&(1U<<(i&7)))) {
            pressed[i>>3]|=(unsigned char)(1U<<(i&7));
        }
    }
}
int pc98_pressed(unsigned s) {return s<128 && (pressed[s>>3]&(1U<<(s&7)));}
int pc98_held(unsigned s) {return s<128 && ((pressed[s>>3]|held[s>>3])&(1U<<(s&7)));}

/* DOS clock in hundredths, independent of IBM PIT/BIOS. Day wrap is
   normalized; no timer/interrupt vectors or hardware timers are changed. */
static unsigned long dos_clock(void)
{
    union REGS r;
    memset(&r,0,sizeof r);
    r.h.ah=0x2c;
    intdos(&r,&r);
    return ((unsigned long)r.h.ch*3600UL+
            (unsigned)r.h.cl*60U+r.h.dh)*100UL+r.h.dl;
}
/* PC-98 DOS RTC is usually only whole seconds. Interpolate from
   GDC vertical retrace (56.4Hz on 24KHz displays); coarse RTC corrects
   missed edges when rendering, without changing any timer/IRQ state. */
unsigned long pc98_clock(void)
{
    static unsigned long clock=0,wall=0;
    static unsigned calls,vs,frac;
    unsigned cur=inp(0x60)&0x20;
    if(!clock||!(++calls&63)){
        wall=dos_clock();
        if(!clock || (wall>clock && wall-clock<=200UL) ||
           (clock>8639000UL&&wall<1000UL))clock=wall;
        else if(wall>clock+200UL)clock=wall;
    }
    if(cur&&!vs&&pc98_delta(clock,wall)<99){
        clock+=1;frac+=77;
        if(frac>=100){++clock;frac-=100;}
        if(clock>=8640000UL)clock-=8640000UL;
    }
    vs=cur;
    return clock;
}
unsigned long pc98_delta(unsigned long now,unsigned long prev)
{
    if(now>=prev)return now-prev;
    if(prev>8639000UL&&now<1000UL)return 8640000UL-prev+now;
    return 0; /* wall clock adjusted backwards, not an enormous catch-up */
}
