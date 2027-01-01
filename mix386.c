/* Continuous mono exhaust for the 386. No floating point, files, DOS,
   hardware access or dynamic allocation here. A firing event launches a
   short pressure wave into a summing ring. Its tail keeps ringing during
   the next event, even across rapid RPM changes, shifts and fuel cuts. */
#include "mix386.h"
#include "fm.h"
#include "pulse.h"

#define RING 256 /* 160-sample pulse + at most 72 samples of delay */
#define WAVE 160
#define CYCLE (120L*PCM_HZ)
#define VOICES 4

static struct Mixer {
    short line[RING];
    unsigned index, seed, cylinder, count, firing, pitch, drive;
    long until;
    int rpm, energy, duct, rasp, air, whine, step, gear, gear_gain;
    int previous_shift, open, engine, short_pipe, hiss, running, last, wind;
    unsigned fx[VOICES], clip[VOICES], frac[VOICES];
} mix;

void PCM_FAR mix_reset(void)
{
    unsigned i;
    unsigned char *p=(unsigned char *)&mix;
    for (i=0;i<sizeof(mix);i++) p[i]=0;
    mix.seed=88;
}

/* Independent starter, linkage, afterfire and valve voices. A gear
   change can release pressure and close the throttle at the same tick. */
static void play(unsigned voice,unsigned event)
{
    mix.fx[voice]=0;
    mix.frac[voice]=0;
    mix.clip[voice]=event;
}

void PCM_FAR mix_controls(const Motor *m,int compressor)
{
    unsigned fire=m->config==CONFIG_V_CROSS ? 2 :
                  m->config==CONFIG_V_TWIN ? 3 :
                  m->config==CONFIG_BOXER ? 1 :
                  m->config ? 0 : m->firing;
    unsigned count=m->config==CONFIG_ROTARY ? 4 : m->cylinders;
    int bore=m->bore ? m->bore : REF_BORE(m->engine);
    int stroke=m->stroke ? m->stroke : REF_STROKE(m->engine);
    int size=m->config==CONFIG_ROTARY ? 145 : bore+stroke;
    int load=m->shift || m->cut ? 0 : m->throttle;
    int power=11+m->exhaust+load+(m->boost>>3)+(m->torque>>6);
    if (!m->card || m->muted || m->state==OFF) {
        if (mix.running) mix_reset();
        return;
    }
    if (!mix.running || m->state==CRANK || mix.count!=count || mix.firing!=fire) {
        mix.until=0;
        mix.cylinder=0;
        mix.count=count;
        mix.firing=fire;
    }
    mix.running=1;
    if (m->state==CRANK && m->starter==28) play(0,FX_CRANK);
    if (m->shift && m->shift>mix.previous_shift && m->gearbox_type!=BOX_CVT)
        play(1,FX_SHIFT);
    mix.previous_shift=m->shift;
    if (m->pop==3 || (m->pop==2 && m->cut==m->cut_ticks)) play(2,FX_POP);
    if (m->induction==1 && m->bov && m->vent==19)
        play(3,m->bov==1 ? FX_HISS : FX_FLUTTER);
    if (m->state!=RUN) {
        mix.energy=mix.whine=mix.gear_gain=mix.air=mix.wind=0;
        mix.rpm=0;
        return;
    }
    mix.rpm=m->rpm;
    mix.duct=size<155 ? 0 : size<180 ? 1 : size<208 ? 2 : 3;
    mix.open=m->exhaust>=3 || load>12;
    mix.engine=m->config;
    mix.short_pipe=(m->config==CONFIG_V_FLAT || m->config==CONFIG_ROTARY);
    mix.energy=m->cut ? 0 : m->shift ? 4 : power;
    if (m->tc) mix.energy-=mix.energy>>2;
    mix.rasp=m->exhaust+2+(load>>2);
    mix.air=(m->rpm>>10)+load/3+(m->boost>>3);
    mix.wind=m->mass && m->lift!=AERO_AIR ? (m->shaft>>11)+(m->smoke>>4) : 0;
    mix.whine=compressor ? m->whine+((m->boost*m->whine)>>4) : 0;
    /* 65536 / 12500 is 5.24288 phase steps per hertz. */
    mix.step=compressor*5+(compressor>>2)-(compressor>>7);
    mix.gear=390+(m->wheel>>1)+(m->rpm>>3);
    mix.gear_gain=m->gear && !m->clutch ? 2+(load>>2) : 0;
    if (m->card==2) mix.energy-=mix.energy>>2;
    /* Avoid stale valve tails if the user removes the turbo. */
    if (m->induction!=1 || !m->bov) mix.clip[3]=0;
}

/* Time to the next ignition in RPM-samples. At eight cylinders the
   cross-plane bank fires at 0, 270, 450 and 540 crank degrees. The
   other bank arrives through the longer collector. */
static void stroke(void)
{
    unsigned n=mix.cylinder, bank=n&1, delayed, i, pos;
    int gain=mix.energy, jitter=(int)((mix.seed>>7)&31)-16;
    static const long spacing[13]={0,CYCLE,CYCLE/2,CYCLE/3,CYCLE/4,
        CYCLE/5,CYCLE/6,CYCLE/7,CYCLE/8,CYCLE/9,CYCLE/10,CYCLE/11,CYCLE/12};
    long interval=spacing[mix.count];
    const signed char PCM_FAR *wave;
    if (mix.firing==3) interval+=n ? CYCLE/16 : -CYCLE/16;
    if (mix.firing==2 && mix.count==8) bank=(0x96U>>n)&1;
    else if (mix.firing && mix.firing!=3) {
        if (n+1<mix.count || (n&1)) interval+=bank ? (interval>>3) : -(interval>>3);
    }
    if (mix.engine==CONFIG_INLINE) bank=0;
    if (mix.engine==CONFIG_BOXER) bank=(n>>1)&1;
    mix.cylinder=(n+1==mix.count) ? 0 : n+1;
    mix.until+=interval;
    if (!gain) return;
    /* The close bank dominates. Header length and a small amount of
       cycle variation give each exhaust stroke its own arrival time. */
    if (bank) gain-=mix.firing==2 ? (gain*3)>>3 : gain>>2;
    gain+=(gain*jitter)>>6;
    if (n==0) gain+=gain>>3;
    if (mix.rpm<1100 && mix.firing==2 && (n==1 || n==5)) gain>>=1;
    delayed=bank*(mix.short_pipe ? 4 : mix.firing ? 17 : 7);
    if (mix.rpm<1400) {
        delayed+=(mix.seed>>9)&31;
        if (mix.firing==2 && bank) delayed+=24;
    }
    else delayed+=(mix.seed>>9)&3;
    pos=(mix.index+delayed)&(RING-1);
    wave=pressure+((mix.duct*4+bank*2+mix.open)*WAVE);
    /* A pair at a time. Split only if the tail straddles wrap. */
    i=WAVE;
    while (i) {
        int span=RING-pos;
        short *d=mix.line+pos;
        if (span>(int)i) span=i;
        i-=span;
        pos=0;
        while (span>=2) {
            d[0]+=(wave[0]*gain+32)>>6;
            d[1]+=(wave[1]*gain+32)>>6;
            d+=2;
            wave+=2;
            span-=2;
        }
        if (span) *d+=(*wave++*gain+32)>>6;
    }
}

/* Mix the original effects at their native 8 kHz on top of the motor.
   16/25 is exactly 8000/12500. Never read past a clip's last byte. */
static void effects(short *out,const unsigned char PCM_FAR *fx,const unsigned *starts)
{
    unsigned v,i;
    for (v=0;v<VOICES;v++) {
        unsigned id=mix.clip[v],at=mix.fx[v],frac=mix.frac[v],end;
        if (!id) continue;
        if (!at) at=starts[id];
        end=starts[id+1];
        for (i=0;i<PCM_BLOCK && at<end;i++) {
            int x=(int)fx[at]-128;
            /* Every clip ends at the DAC midpoint. */
            out[i]+=x;
            frac+=16;
            if (frac>=25) { frac-=25; ++at; }
        }
        mix.fx[v]=at;
        mix.frac[v]=frac;
        if (at>=end) mix.clip[v]=0;
    }
}

void PCM_FAR mix_block(unsigned char PCM_FAR *dst,
                       const unsigned char PCM_FAR *fx,const unsigned *starts)
{
    unsigned i;
    short out[PCM_BLOCK];
    if (!mix.running) {
        for (i=0;i<PCM_BLOCK;i++) dst[i]=128;
        return;
    }
    for (i=0;i<PCM_BLOCK;i++) {
        int v,noise,tail;
        if (mix.until<=0 && mix.rpm) stroke();
        mix.until-=mix.rpm;
        v=mix.line[mix.index];
        mix.line[mix.index]=0;
        mix.index=(mix.index+1)&(RING-1);
        /* Fixed-width noise state, also on hosts with 32-bit int. */
        mix.seed=(mix.seed*25173U+13849U)&65535U;
        noise=(int)(mix.seed>>8)-128;
        mix.hiss+=(noise-mix.hiss+2)>>2;
        tail=v-mix.last;
        mix.last=v;
        v+=((tail*mix.rasp+8)>>4)+((mix.hiss*mix.air+32)>>6);
        if (mix.wind) v+=((noise-mix.hiss)*mix.wind)>>7;
        mix.pitch=(mix.pitch+mix.step+(mix.hiss>>2))&65535U;
        mix.drive=(mix.drive+mix.gear)&65535U;
        v+=(rotor[mix.pitch>>8]*mix.whine+rotor[mix.drive>>8]*mix.gear_gain+128)>>8;
        out[i]=(short)v;
    }
    effects(out,fx,starts);
    for (i=0;i<PCM_BLOCK;i++) {
        int v=out[i];
        dst[i]=shape[v< -512 ? 0 : v>511 ? 1023 : v+512];
    }
}
