/* Portable synthesis and pacing. No clock, OS or hardware calls. */
#include "frame.h"
#include "synth.h"
#include "timbre.h"

#define MIN_GAP_MS 25
#define REARM_MS 60
#define OPN_REARM_MS 200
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
    int hz=speaker_hz(m,1);
    if (!hz) return 0;
    /* The PIT can play our lowest bank directly in DOS. Move that
       bank into the linked range here, avoiding a flat 55 Hz idle. */
    if (m->state==RUN && !m->shift && !m->pop && hz<73)
        hz=55+hz/4;
    clear_registers(f);
    if (hz<110) {
        if (hz<55) hz=55;
        f->reg[4]=55930U/hz;
        f->reg[6]=3;
        f->reg[7]=4;
    } else {
        f->reg[0]=tone_period(hz);
        f->reg[1]=4;
    }
    return 1;
}

static void psg_frame(SoundFrame *f,const Motor *m)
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
}

/* The two FM helpers map a 10-bit PSG period to a tone. Even though
   the chips can play lower, the wire bottoms out at 109 Hz. At idle
   use adjacent partials spaced by the missing low bank frequency.
   As the crank speeds up, the low voice takes over the bank itself. */
static void partial(SoundFrame *f,int slot,int hz,int loss)
{
    f->reg[slot]=tone_period(hz);
    f->reg[slot+1]=loss<0 ? 0 : loss>14 ? 14 : loss;
}

static void fm_frame(SoundFrame *f,int opn,const Motor *m)
{
    int p=motor_pitch(m), pulse=exhaust_pulse(m);
    int bottom=p<146 ? 110+(p>>2) : p;
    int load=m->throttle>>2;
    int lift=m->cut ? 10 : m->shift ? 6 : 0;
    int bark=5-m->exhaust, top, loss, noise=15, mode=6;
    if (m->state==CRANK) {
        int tooth=m->cycle%3600;
        int gap=tooth<1250 ? 0 : 5;
        partial(f,0,111+m->rpm/12,3+gap);
        partial(f,2,156+m->rpm/5,6+gap);
        partial(f,4,290+m->rpm,7+gap);
        f->reg[6]=6;
        f->reg[7]=4+gap;
        return;
    }

    /* The 26K host programs a different four-operator patch for each
       channel. Keep them keyed during cuts. An off/on costs a full
       patch reload. The third is reserved for blower or intake. */
    partial(f,0,bottom,5-load+lift+pulse+bark/2);
    partial(f,2,(m->config ? collector_hz(m,p,bottom+p) : bottom+p)
            +m->firing-pulse,6+bark+lift-load-pulse/2);
    top=compressor_hz(m);
    if (top) {
        loss=13-m->whine-(m->boost>>3)+lift/2;
    } else {
        top=bottom+2*p+pulse;
        if (m->config) top=bottom+collector_hz(m,p,2*p)+pulse;
        loss=9+bark+lift-load+(m->engine==0 ? 1 : 0);
    }

    if (m->pop) {
        /* Pop and discharge own the noise voice ahead of intake. */
        mode=m->pop==1 ? 6 : 5;
        noise=9-2*m->pop+bark/2;
        top=112+25*m->pop;
        loss=7-m->pop;
    } else if (m->induction==1 && m->bov && m->vent) {
        mode=m->vent>12 ? 4 : m->vent>5 ? 5 : 6;
        noise=3+valve_loss(m);
        if (!opn) {
            top=190+32*m->vent;
            loss=4+valve_loss(m);
        }
    } else if (m->shift>=6) {
        noise=5+(8-m->shift)*2;
        top=110+12*(m->shift-6);
        loss=noise;
    } else if (!lift && load>=2) {
        noise=14-load+bark;
        mode=7;
    }
    partial(f,4,top,loss);
    /* YM2203 SSG noise is independent of FM. The AdLib noise mapping
       is a metallic percussion patch, best used only for transients. */
    f->reg[6]=mode;
    f->reg[7]=noise>=14 || (!opn && mode==7) ? 15 : noise;
}

/* The W16SFX AdLib effect patch decays even as the pitch is updated.
   Release just one of three voices for one frame, in rotation, so the
   next sample re-keys it while the other two keep playing. Never send
   extra packets or restart the whole engine. YM2203 sustains naturally. */
static void refresh_adlib(SoundFrame *f,unsigned long now,int attack)
{
    static unsigned long last;
    static int slot=5;
    if (attack) {
        last=now;
        slot=5;
    } else if (now-last>=110) {
        f->reg[slot]=15;
        slot=slot==5 ? 1 : slot+2;
        last=now;
    }
}

/* Update only the current state. Missed callbacks never produce a burst.
   The 26K helper holds a sustained patch for up to 300 ms. Tolerate
   short repaint gaps without fully reprogramming all three channels,
   with margin for transport delay. The host still owns expiry. */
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
    attack=!started || !f->cue || gap>=(device==PC98_26K ? OPN_REARM_MS : REARM_MS);
    started=1;
    sent=now;
    if (device==SPEAKER) {
        if (!speaker_frame(f,m)) {
            if (!f->cue) return 0;
            stream_mute(f);
            return 1;
        }
    } else if (device==TANDY) psg_frame(f,m);
    else {
        fm_frame(f,device==PC98_26K,m);
        if (device==ADLIB) refresh_adlib(f,now,attack);
    }
    f->cue=1;
    f->retrigger=attack;
    f->ticks=6;
    return 1;
}
