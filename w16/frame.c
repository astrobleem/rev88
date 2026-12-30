/* Portable synthesis and pacing. No clock, OS or hardware calls. */
#include "frame.h"
#include "synth.h"

#define MIN_GAP_MS 25
#define REARM_MS 60
static lt_chip chip;
static Motor solo;
static unsigned long sent;
static int started;

/* libtandy keeps a complete register shadow even with no physical PSG. */
static void discard(void *context, lt_u8 value)
{
    (void)context;
    (void)value;
}

void stream_start(void)
{
    started=0;
    lt_init(&chip,discard,0);
    lt_claim(&chip,1,15);
}

int stream_valid(const SoundFrame *f)
{
    unsigned i;
    if (f->cue>1 || f->retrigger>1 || !f->ticks || f->ticks>6) return 0;
    for (i=0;i<8;i+=2) {
        if ((f->reg[i]!=0xffff && f->reg[i]>(i==6 ? 7 : 1023)) ||
            f->reg[i+1]>15 || (!f->cue && f->reg[i+1]!=15)) return 0;
    }
    return 1;
}

static void clear_registers(SoundFrame *f)
{
    unsigned i;
    for (i=0;i<8;i+=2) {
        f->reg[i]=0xffff;
        f->reg[i+1]=15;
    }
}

void stream_mute(SoundFrame *f)
{
    clear_registers(f);
    f->cue=f->retrigger=0;
    f->ticks=1;
}

/* The speaker broker picks the loudest PSG voice. Give it one low
   exhaust harmonic so the linked noise clock won't dominate the engine.
   Below the tone floor its linked-noise mapping supplies one more octave. */
static int speaker_frame(SoundFrame *f,const Motor *m)
{
    int hz;
    if (m->state==CRANK) hz=60+9*(m->ticks&7)+m->rpm/24;
    else if (m->pop) hz=60+16*m->pop;
    else if (m->shift || m->cut) {
        return 0;
    } else {
        hz=2*motor_pitch(m);
        if (m->firing) hz+=((int)(m->ticks&3)-1)*m->firing;
        if (m->induction==1 && m->bov && m->vent) {
            if (m->bov==1 || !(m->vent&2)) hz=track_hz(m,180+22*m->vent);
        } else if (((m->ticks*5U)&15)<(unsigned)m->whine) {
            if (m->induction==2) hz=track_hz(m,180+(m->rpm>>3));
            if (m->induction==1 && m->boost) hz=track_hz(m,340+12*m->boost)+hz/4;
        }
    }
    clear_registers(f);
    if (hz<110) {
        if (hz<55) hz=55;
        f->reg[4]=55930U/hz;
        f->reg[6]=3;
        f->reg[7]=4;
    } else {
        f->reg[0]=2*(55930U/hz);
        f->reg[1]=4;
    }
    return 1;
}

static void psg_frame(SoundFrame *f,int device,const Motor *m)
{
    unsigned i;
    /* A single broker route has no parallel bass speaker. Preserve the
       DOS mix in the saved build while using the PSG-only exhaust here. */
    solo=*m;
    solo.mix=1;
    exhaust(&chip,&solo);
    for (i=0;i<3;i++) {
        f->reg[2*i]=chip.period[i];
        f->reg[2*i+1]=chip.attenuation[i];
    }
    f->reg[6]=chip.noise;
    f->reg[7]=chip.attenuation[3];
    if ((device==ADLIB || device==PC98_26K) && chip.noise==3) {
        /* FM interprets PSG noise as a metallic hit. Render periodic
           exhaust as a sustained harmonic and keep white-noise effects. */
        int hz=3*motor_pitch(m);
        if (hz<110) hz=110;
        f->reg[4]=2*(55930U/hz);
        f->reg[5]=f->reg[7];
        f->reg[7]=15;
    }
}

/* Update only the current state. Missed callbacks never produce a burst.
   The 60 ms reattack threshold is a guest policy. The host owns expiry. */
int stream_sample(SoundFrame *f,int device,const Motor *m,unsigned long now)
{
    unsigned long gap=now-sent;
    int attack;
    if (m->muted || m->state==OFF) {
        if (!f->cue) return 0;
        stream_mute(f);
        return 1;
    }
    if (started && gap<MIN_GAP_MS) return 0;
    attack=!started || !f->cue || gap>=REARM_MS;
    started=1;
    sent=now;
    if (device==SPEAKER) {
        if (!speaker_frame(f,m)) {
            if (!f->cue) return 0;
            stream_mute(f);
            return 1;
        }
    } else psg_frame(f,device,m);
    f->cue=1;
    f->retrigger=attack;
    f->ticks=6;
    return 1;
}
