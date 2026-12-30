/* Five two-operator OPL voices. All pitch and level changes are driven
   by the same 60 Hz motor updates as the PIT and Tandy chips. */
#include "fm.h"

static FMOutput write_fm;
static unsigned char cache[256];
static int trim;
static const unsigned char slot[] = {0,1,2,8,9};

static void reg(unsigned address, unsigned value)
{
    if (cache[address] != value) {
        cache[address]=(unsigned char)value;
        write_fm(address,value);
    }
}

void fm_init(FMOutput output)
{
    /* Modulator multiplier, carrier multiplier, modulator level, feedback. */
    static const unsigned char patch[5][4] = {
        {1,1,17,10}, {3,2,23,12}, {2,1,34,2}, {1,1,30,4}, {7,1,4,14}
    };
    unsigned i;
    write_fm=output;
    for (i=0;i<256;i++) cache[i]=255;
    reg(0x01,0x20);              /* Waveform select */
    reg(0xbd,0);                 /* Melodic mode */
    reg(0x08,0);
    for (i=0;i<5;i++) {
        unsigned op=slot[i];
        reg(0xb0+i,0);
        reg(0xa0+i,0);
        reg(0x40+op+3,63);
        reg(0x20+op,0x20+patch[i][0]);
        reg(0x23+op,0x20+patch[i][1]);
        reg(0x40+op,patch[i][2]);
        reg(0x60+op,0xf3);
        reg(0x63+op,0xf3);
        reg(0x80+op,0x0f);
        reg(0x83+op,0x0f);
        reg(0xe0+op,0);
        reg(0xe3+op,i==1 || i==4 ? 1 : 0);
        reg(0xc0+i,patch[i][3]);
    }
}

void fm_silence(void)
{
    int i;
    for (i=0;i<5;i++) {
        reg(0x43+slot[i],63);
        reg(0xb0+i,0);
    }
}

static void voice_hz(unsigned ch, int hz, int attenuation)
{
    unsigned block=0, f;
    attenuation+=trim;
    if (hz<=0 || attenuation>=63) {
        reg(0x43+slot[ch],63);
        reg(0xb0+ch,0);
        return;
    }
    if (hz>3000) hz=3000;
    /* f-number = Hz * 2^20 / 49716 / 2^block. */
    f=(unsigned)hz*21U+(unsigned)hz/11;
    while (f>1023) { f>>=1; ++block; }
    reg(0x43+slot[ch],attenuation<0 ? 0 : attenuation);
    reg(0xa0+ch,f&255);
    reg(0xb0+ch,0x20+(block<<2)+(f>>8));
}

void fm_play(const Motor *m)
{
    static const signed char lope[] = {0,-4,2,1,3,-1,1,-2};
    int p, beat, pulse, lift, air, whine, rasp;
    unsigned t=m->ticks;
    trim=(m->card==2 ? 4 : 0)+m->level*3;
    if (m->muted || m->state==OFF) {
        fm_silence();
        return;
    }
    if (m->state==CRANK) {
        voice_hz(0,45+m->rpm/9,(t&4) ? 14 : 23);
        voice_hz(1,0,63);
        voice_hz(2,0,63);
        voice_hz(3,0,63);
        voice_hz(4,117+(t&7)*13,(t&4) ? 17 : 30);
        return;
    }
    beat=lope[t&7]*m->firing;
    p=motor_pitch(m)+beat;
    pulse=(beat<0 ? -beat : beat);
    lift=m->cut ? 42 : m->shift ? 20 : 0;
    /* Combustion bark changes with load, firing pattern and baffles. */
    /* Alternate FM voice pairs when the speaker and PSGs are also
       playing. Keep percussion at 60 Hz even in this heavier mix. */
    if (m->card!=2 || (t&1)) {
        reg(0x40,26-m->exhaust*2-(m->throttle>>1));
        voice_hz(0,p,15+lift+pulse-(m->throttle>>1));
        voice_hz(1,p+3-beat/2,29+lift-m->exhaust*2-(m->throttle>>1));
    }
    if (m->card!=2 || !(t&1)) {
        whine=0;
        if (m->whine && m->induction==2) whine=145+(m->rpm>>2);
        if (m->whine && m->induction==1 && m->boost)
            whine=380+(m->rpm>>3)+m->boost*24;
        voice_hz(2,track_hz(m,whine),44-m->whine*4-(m->boost>>2)+lift/2);
        voice_hz(3,m->gear && !m->clutch ? track_hz(m,90+m->shaft/8+m->rpm/16) : 0,
                 38-m->gear+lift/2);
    }
    air=0;
    rasp=63;
    if (m->pop) {
        air=65+42*m->pop;
        rasp=15-m->exhaust;
    } else if (m->induction==1 && m->bov && m->vent) {
        air=track_hz(m,260+24*m->vent);
        rasp=40-m->vent+((m->bov==2 && (m->vent&2)) ? 19 : 0);
    } else if (m->throttle && !lift) {
        air=p+beat;
        rasp=48-m->exhaust*2-m->throttle/2;
    }
    voice_hz(4,air,rasp);
}

/* One trigger per event. Give the shift its own clunk even when an
   exhaust pop or a valve release starts on the same tick. */
int effect(const Motor *m)
{
    if (m->muted || m->state==OFF) return FX_NONE;
    if (m->state==CRANK) return m->starter==28 ? FX_CRANK : FX_NONE;
    if (m->shift==8) return FX_SHIFT;
    if (m->pop==3 || (m->pop==2 && m->cut==m->cut_ticks)) return FX_POP;
    /* The induction step decrements a fresh 20-tick vent immediately. */
    if (m->induction==1 && m->bov && m->vent==19)
        return m->bov==1 ? FX_HISS : FX_FLUTTER;
    return FX_NONE;
}

/* Accept only complete A, I and D tokens. A partial or unsupported
   configuration leaves music-card FM available without claiming DMA. */
int blaster_config(const char *s, unsigned *port, unsigned *irq, unsigned *dma)
{
    unsigned a=0,i=0,d=0;
    while (*s) {
        unsigned token,radix,value=0;
        if (*s==' ' || *s=='\t') { ++s; continue; }
        token=*s++ & 0xdf;
        if (token!='A' && token!='I' && token!='D') {
            while (*s && *s!=' ' && *s!='\t') ++s;
            continue;
        }
        radix=token=='A' ? 16 : 10;
        while (*s && *s!=' ' && *s!='\t') {
            if (*s<'0' || *s>'9' || value>0xff) return 0;
            value=value*radix+(*s++-'0');
        }
        if (token=='A') a=value;
        if (token=='I') i=value;
        if (token=='D') d=value;
    }
    if (a<0x210 || a>0x280 || (a&15) || (i!=5 && i!=7) ||
        (d!=1 && d!=3)) return 0;
    *port=a;
    *irq=i;
    *dma=d;
    return 1;
}
