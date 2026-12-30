/* Five two-operator OPL voices. All pitch and level changes are driven
   by the same 60 Hz motor updates as the PIT and Tandy chips. */
#include "fm.h"
#include "timbre.h"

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
        {1,1,32,6},   /* firing bank */
        {2,1,24,10},  /* collector */
        {2,1,43,2},   /* impeller */
        {1,1,35,4},   /* transmission */
        {5,1,7,14}    /* turbulent air and impacts */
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
        reg(0xe3+op,i==4 ? 1 : 0);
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
    int p, pulse, lift, load, air, whine, rasp, bark, split;
    unsigned t=m->ticks;
    trim=(m->card==2 ? 5 : 0)+m->level*3;
    if (m->muted || m->state==OFF) {
        fm_silence();
        return;
    }
    if (m->state==CRANK) {
        int tooth=m->cycle%3600;
        int gap=tooth<1300 ? 0 : 11;
        reg(0x40,25);
        voice_hz(0,38+m->rpm/11,13+gap);
        voice_hz(1,0,63);
        voice_hz(2,0,63);
        voice_hz(3,0,63);
        voice_hz(4,105+m->rpm/4+tooth/50,24+gap);
        return;
    }

    p=motor_pitch(m);
    pulse=exhaust_pulse(m);
    load=m->throttle>>1;
    bark=m->exhaust;
    lift=m->cut ? 37 : m->shift ? 22 : 0;
    /* Keep the bank low and round. Open the modulator with throttle
       instead of letting the bright collector drown the lower voice.
       Alternate the voice pairs when native audio shares the IRQ. */
    if (m->card!=2 || (t&1)) {
        split=m->firing-pulse;
        reg(0x40,40-2*bark-load+(lift>>2));
        voice_hz(0,p,17-load+2*pulse+lift);
        voice_hz(1,p*2+split,33-2*bark-load-pulse+lift);
    }
    if (m->card!=2 || !(t&1)) {
        whine=compressor_hz(m);
        voice_hz(2,whine,48-3*m->whine-(m->boost>>2)+lift/3);
        voice_hz(3,m->gear && !m->clutch ? track_hz(m,80+m->shaft/6+m->rpm/24) : 0,
                 43-m->gear+lift/2);
    }
    air=0;
    rasp=63;
    if (m->pop) {
        air=track_hz(m,54+14*m->pop*m->pop);
        rasp=33-bark-4*m->pop;
    } else if (m->shift>=7) {
        air=track_hz(m,65+(m->shift-7)*38);
        rasp=21+(8-m->shift)*8;
    } else if (m->induction==1 && m->bov && m->vent) {
        air=track_hz(m,182+20*m->vent);
        rasp=23+3*valve_loss(m);
    } else if (m->throttle && !lift) {
        air=p+((int)(t&3)-1)*m->firing;
        rasp=47-bark*2-load;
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
    /* A shift takes the single DMA voice for 80 ms. If that shift
       opened the valve, start its tail five ticks later. */
    if (m->induction==1 && m->bov &&
        (m->vent==19 || (m->shift==3 && m->vent==14)))
        return m->bov==1 ? FX_HISS : FX_FLUTTER;
    return FX_NONE;
}
