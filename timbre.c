/* Integer acoustic controls. Sampled from one motor snapshot, so a
   second PSG or an extra W16 repaint never advances an oscillator. */
#include "timbre.h"

/* Signed attenuation around a four-stroke cycle. A rough idle has a
   pair of compression peaks and a longer gap on a cross-plane bank.
   Fade the deep modulation before the slowest audio clock aliases it. */
/* Low-rate envelopes sample genuine bank/pair geometry. Audio-rate
   cycles are supplied by chip oscillators rather than a 60 Hz impulse train.
   Scale cycle first so every four-stroke phase product fits in 16 bits. */
static int layout_pulse(const Motor *m)
{
    unsigned p=(unsigned)m->cycle, q=p>>3, t=m->ticks&7;
    int v=0;
    if (m->rpm>=2000) {
        if (m->config==CONFIG_V_TWIN) return (t==0 || t==5)-(t==2 || t==7);
        if (m->config==CONFIG_V_CROSS) return (t==1 || t==6)-(t==3 || t==7);
        if (m->config==CONFIG_BOXER) return (t==2)-(t==5);
        return 0;
    }
    switch (m->config) {
    case CONFIG_INLINE:
        p=q*(unsigned)m->cylinders%900U;
        v=p<110 ? -1 : p>650 ? 1 : 0;
        break;
    case CONFIG_V_CROSS:
        /* One bank of a cross-plane V8: 0, 270, 450, 540 degrees,
           then 180 degrees until the next cycle. */
        p-=p<2700 ? 0 : p<4500 ? 2700 : p<5400 ? 4500 : 5400;
        v=p<430 ? -2 : p<1000 ? -1 : p>1600 ? 2 : 1;
        break;
    case CONFIG_V_FLAT:
        p=q*(unsigned)(m->cylinders>>1)%900U;
        v=p<180 ? -2 : p>685 ? 1 : 0;
        break;
    case CONFIG_BOXER:
        p=q*(unsigned)(m->cylinders>>1)%900U;
        v=p<120 ? -1 : p<450 ? 0 : p<530 ? -1 : 1;
        break;
    case CONFIG_V_TWIN:
        /* 45-degree common-pin V-twin, 315/405 degree spacing. */
        if (p>=3150) p-=3150;
        v=p<450 ? -3 : p<1200 ? -1 : p>2400 ? 3 : 1;
        break;
    case CONFIG_ROTARY:
        /* Two rotors = four events in two shaft revolutions. */
        p=q*4U%900U;
        v=p<160 ? -1 : p>710 ? 1 : 0;
        break;
    }
    if (m->rpm>1150) v/=2;
    return v;
}

int collector_hz(const Motor *m,int root,int old)
{
    switch (m->config) {
    case CONFIG_INLINE: return root*2;
    case CONFIG_V_CROSS: return root*3;
    case CONFIG_V_FLAT: return root*4;
    case CONFIG_BOXER: return root+(root>>1);
    case CONFIG_V_TWIN: return root*2;
    case CONFIG_ROTARY: return root*3;
    default: return old;
    }
}

int motor_firing(const Motor *m)
{
    if (m->config==CONFIG_LEGACY) return m->firing;
    if (m->config==CONFIG_V_CROSS) return 2;
    if (m->config==CONFIG_V_TWIN) return 1;
    return 0;
}

int exhaust_pulse(const Motor *m)
{
    static const signed char shape[3][8] = {
        { -1, 0, 1, 0,-1, 0, 1, 0 },
        { -2,-1, 1, 2,-1, 1, 0, 2 },
        { -2, 1,-1, 0, 2,-2, 1, 3 }
    };
    int v;
    if (m->config) return layout_pulse(m);
    if (m->rpm>=2000) {
        /* At speed keep a little irregularity without sampling a
           crank-rate LFO above the Nyquist frequency. */
        unsigned t=m->ticks&7;
        if (m->firing==1) return (t==1)-(t==6);
        if (m->firing==2) return (t==0)+(t==5)-(t==2)-(t==7);
        return 0;
    }
    v=shape[m->firing][m->cycle/900];
    if (m->cylinders<=3) v+=m->cycle<1800 ? -1 : 1;
    if (m->rpm>1150) v/=2;
    return v;
}

/* Belt speed stays tied to crank RPM on lift. The turbine follows the
   pressure model, including its spool delay and pressure decay. */
int compressor_hz(const Motor *m)
{
    if (m->whine) {
        if (m->induction==2) return 64+m->rpm/4;
        if (m->induction==1 && m->boost)
            return 300+(m->rpm>>4)+m->boost*28;
    }
    return 0;
}

/* Loss in 2 dB steps, relative to the start of a 20-tick discharge.
   The second valve closes between progressively weaker surges. */
int valve_loss(const Motor *m)
{
    int age=20-m->vent;
    return (age>>1)+((m->bov==2 && (age&2)) ? 8 : 0);
}

/* Round 111860 / Hz, including odd SN76489 periods. After the clamp,
   a single 8086 DIV is sufficient. DX:AX = 0x1b4f4 + floor(hz/2). */
#if defined(__WATCOMC__) && defined(__I86__)
static unsigned divide_tone(unsigned hz);
#pragma aux divide_tone = "mov ax,bx" "shr ax,1" "mov dx,1" "add ax,0b4f4h" "adc dx,0" "div bx" parm [bx] value [ax] modify exact [ax dx]
#endif
unsigned tone_period(unsigned hz)
{
    if (hz<110) hz=110;
#if defined(__WATCOMC__) && defined(__I86__)
    return divide_tone(hz);
#else
    return (unsigned)((111860UL+hz/2)/hz);
#endif
}

/* One square wave. Keep the bass uninterrupted in a layered mix.
   On its own the speaker borrows short slices for the valve and blower.
   The 23-tick pattern visits every slot even when the W16 host takes
   only every second or fourth motor tick. */
int speaker_hz(const Motor *m,int solo)
{
    static const signed char grit[16]={0,-2,1,0,2,0,-1,1,0,1,-1,0,2,0,-2,0};
    static const unsigned char borrow[23]={
        1,6,6,6,5,6,6,6,6,3,6,6,6,6,2,6,6,6,4,6,6,6,6
    };
    int hz, pulse, air, edge;
    if (m->muted || m->state==OFF) return 0;
    if (m->state==CRANK) {
        if (m->cycle<800 || (m->cycle>3600 && m->cycle<4200)) return 0;
        return 34+m->rpm/9+(m->cycle%3600)/150;
    }
    if (m->pop) return 42+10*m->pop*m->pop;
    if (m->cut) return 0;
    edge=grit[m->ticks&15];
    if (solo && m->induction==1 && m->bov && m->vent && valve_loss(m)<9)
        return 155+24*m->vent+edge*42;
    if (m->shift) return m->shift>=7 ? 49+m->shift*3 : 0;
    hz=motor_pitch(m);
    pulse=exhaust_pulse(m);
    if (pulse>=3 && !m->throttle) return 0;
    hz-=pulse;
    if (solo) {
        /* A quiet compressor stays behind the exhaust at idle. */
        if (m->throttle>=8 && m->whine && m->whine>=borrow[m->ticks%23U]) {
            air=compressor_hz(m);
            if (air) return (air+hz)>>1;
        }
        hz+=edge*m->exhaust/2;
    }
    return hz<19 ? 19 : hz;
}
