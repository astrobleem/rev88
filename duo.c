/* Two AY-3-8910s (Mindscape) or two SAA1099s (Creative Music System).
   Each bank has its own pulse, overtone and air path. The extra CMS
   channels add stereo valve gear and a lower band of exhaust noise. */
#include <string.h>
#include "duo.h"
#include "timbre.h"

static void (*output)(unsigned,unsigned);
static unsigned port;
static int game, active;
static unsigned short now,last_write;
static unsigned char shadow[64];

static void send(unsigned index)
{
    unsigned p=port+((index>>4)&2);
    /* SAA1099 uses the odd port for register selection, AY the even. */
    output(p+game,index&31);
    output(p+!game,shadow[index]);
    last_write=now;
}

static void reg(unsigned index, unsigned data)
{
    if (shadow[index]==data) return;
    shadow[index]=(unsigned char)data;
    send(index);
}

void duo_open(int cms, unsigned base, void (*write_port)(unsigned,unsigned))
{
    unsigned i,b;
    port=base;
    output=write_port;
    game=cms;
    active=0;
    memset(shadow,255,sizeof(shadow));
    for (b=0;b<=32;b+=32) {
        if (game) {
            reg(b+28,2);                    /* reset phase, outputs off */
            for (i=0;i<6;i++) {
                reg(b+i,0);
                reg(b+8+i,0);
            }
            for (i=16;i<19;i++) reg(b+i,0);
            reg(b+20,0x1b);                 /* tone channels 0,1,3,4 */
            reg(b+21,0x24);                 /* noise channels 2,5 */
            reg(b+22,0x23);                 /* low noise clocks from 0 */
            reg(b+24,0);
            reg(b+25,0);
            reg(b+28,1);
        } else {
            for (i=8;i<11;i++) reg(b+i,0);
            reg(b+7,0x3f);
            for (i=0;i<7;i++) reg(b+i,0);
        }
    }
}

void duo_quiet(void)
{
    unsigned b,i;
    if (!active) return;
    for (b=0;b<=32;b+=32) {
        if (game) {
            for (i=0;i<6;i++) reg(b+i,0);
        } else {
            for (i=8;i<11;i++) reg(b+i,0);
            reg(b+7,0x3f);
        }
    }
    active=0;
}

void duo_close(void)
{
    duo_quiet();
    if (game && output) {
        reg(28,0);
        reg(60,0);
    }
    output=0;
}

/* PicoMEM Mindscape clock 2386363 / 16. CMS master 7159090 / 4
   gives the divider at octave 7. After the pitch floor each dividend
   fits a single 8086 DIV with a 16-bit quotient. */
#if defined(__WATCOMC__) && defined(__I86__)
static unsigned ay_period(unsigned hz);
#pragma aux ay_period = "mov ax,bx" "shr ax,1" "add ax,469ch" "mov dx,2" "div bx" parm [bx] value [ax] modify exact [ax dx]
static unsigned cms_period(unsigned hz);
#pragma aux cms_period = "mov ax,4f4dh" "mov dx,1bh" "div bx" parm [bx] value [ax] modify exact [ax dx]
#else
static unsigned ay_period(unsigned hz) { return (unsigned)((149148UL+hz/2)/hz); }
static unsigned cms_period(unsigned hz) { return (unsigned)(1789773UL/hz); }
#endif

static void ay(unsigned index, int hz)
{
    unsigned n=ay_period(hz<37 ? 37 : hz);
    reg(index,n&255);
    reg(index+1,n>>8);
}

static void cms(unsigned index, int hz)
{
    unsigned oct=7, n=cms_period(hz<28 ? 28 : hz);
    unsigned pair=16+(index&32)+((index&7)>>1);
    /* Keep a guard bit while normalizing so pitch rounds to nearest.
       Frequencies are shared in pairs only at the octave register. */
    if (n>511) {
        while (n>=1024) { --oct; n>>=1; }
        --oct;
        n=(n+1)>>1;
        if (n==512) n=511;
    }
    if (n<256) n=256;
    if (index&1) oct=(oct<<4)|(shadow[pair]&7);
    else oct|=shadow[pair]&0x70;
    reg(index+8,511-n);
    reg(pair,oct);
}

static int volume(int v)
{
    return v<0 ? 0 : v>15 ? 15 : v;
}

/* AY attenuation is logarithmic. CMS amplitude is linear with a
   separate nibble for each side. Retain some bass on the back straight. */
static void stereo(unsigned index,int gain,int pan)
{
    int v=volume(gain), l=v, r=v;
    if (pan>0) l-=(v*pan+4)>>3;
    else r-=(4-v*pan)>>3;
    reg(index,l+(r<<4));
}

/* Listener outside the front straight at position 40. Cross the
   microphone quickly, then sweep back more slowly at the far side. */
static int balance(const Motor *m)
{
    int d=m->position-40;
    if (!m->oval || !m->mic) return 0;
    if (d>128) d-=256;
    if (d>60) return (128-d)>>4;
    if (d< -60) return -((128+d)>>4);
    return d>12 ? 6 : d< -12 ? -6 : d/2;
}

static void bank(const Motor *m, unsigned b, int p, int pulse)
{
    int load=m->throttle>>2;
    int bark=m->exhaust;
    int lift=m->cut ? 9 : m->shift ? 5 : 0;
    int trim=m->level+(m->card==2);
    int root, edge, bass, high, air, rate, pan, gear;
    if (m->state==CRANK) {
        int tooth=m->cycle%3600;
        int drag=(tooth<1300)==(!b) ? 0 : 5;
        root=40+m->rpm/10+(b ? 12 : 0);
        edge=143+m->rpm/2+tooth/42+(b ? 84 : 0);
        bass=11-drag;
        high=8-drag;
        rate=20;
        air=9-drag;
        lift=10;
    } else if (!b) {
        /* Main bank. Noise and second harmonic open up under load. */
        root=p;
        edge=p*2+m->firing-pulse;
        bass=11+(load>>1)-pulse-lift;
        high=5+bark+load/2+pulse/2-lift;
        air=1+bark+load-lift;
        rate=30-load;
        if (m->pop) {
            edge=70+26*m->pop*m->pop;
            high=7+m->pop*2;
            rate=12+6*m->pop;
            air=7+2*m->pop;
        } else if (m->shift>=7) {
            edge=65+(m->shift-7)*50;
            high=11;
            air=9;
        }
    } else {
        /* Subharmonic cam pulse, staggered across the two banks.
           At low revs double it to stay in the divider range. */
        root=(p>>1)+m->firing+pulse;
        if (root<38) root+=p;
        bass=8+(bark>>1)+load/2+pulse-lift;
        edge=compressor_hz(m);
        if (edge) high=3+m->whine+(m->boost>>4)-lift/2;
        else {
            edge=3*p+pulse;
            high=3+load+bark/2-lift;
        }
        air=load+2-lift;
        rate=17;
        if (m->induction==1 && m->bov && m->vent) {
            rate=30-m->vent;
            air=12-valve_loss(m);
        }
    }
    if (!game) {
        ay(b,root);
        ay(b+2,edge);
        reg(b+6,rate);
        reg(b+7,0x1c); /* A/B tones, C noise only. Leave I/O as input. */
        reg(b+8,volume(bass-trim));
        reg(b+9,volume(high-trim));
        reg(b+10,volume(air-trim));
    } else {
        pan=m->oval && m->mic ? balance(m) : b ? 3 : -3;
        cms(b,root);
        cms(b+1,edge);
        /* Low noise clocked by this bank and independent high hiss. */
        reg(b+22,rate>=22 ? 0x23 : rate>=15 ? 0x13 : 3);
        stereo(b,bass-trim,pan);
        stereo(b+1,high-4-trim,pan);
        stereo(b+2,3+load+bark/2-lift-trim,pan);
        stereo(b+5,air-5-trim,pan);
        /* Less prominent partials need only half-rate updates. */
        if (!active || m->card==2 || (m->ticks&1)==!!b) {
            gear=b && m->gear && !m->clutch;
            cms(b+3,gear ? track_hz(m,90+m->shaft/6+m->rpm/24) :
                    (b ? 4 : 3)*p+pulse);
            cms(b+4,p+(p>>1)+(b ? 1 : -1)*(pulse+2));
            stereo(b+3,(gear ? 1+m->whine : load)-lift-trim,pan);
            stereo(b+4,1+bark-lift-trim,pan);
        }
    }
}

void duo_play(const Motor *m)
{
    int p,pulse;
    if (!output) return;
    if (!m->card || m->state==OFF || m->muted) {
        duo_quiet();
        return;
    }
    now=m->ticks;
    p=motor_pitch(m);
    pulse=exhaust_pulse(m);
    /* On an XT sharing the interrupt with the native mix, alternate
       chips. Start both banks together. Mute is always immediate. */
    if (!active || m->card!=2 || !(m->ticks&1)) bank(m,0,p,pulse);
    if (!active || m->card!=2 || (m->ticks&1)) bank(m,32,p,pulse);
    /* PicoMEM gates its mixer after four seconds without I/O. Refresh
       an unchanged volume after two seconds, without resetting phase. */
    if ((unsigned short)(now-last_write)>=120) send(game ? 0 : 8);
    active=1;
}
