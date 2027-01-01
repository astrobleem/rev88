/* Exercise the real W16 adapter against a host-side sound broker. */
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "builds.h"
#include "w16/audio.h"

/* Independent receiver for the 22-byte W16SFX frame. */
typedef struct W16SoundFrame {
    WORD cue, retrigger, ticks;
    WORD reg[8];
} Packet;

static int present, omit, fail, owns, releases, frames, attempts;
static unsigned long now;
static WORD route;
static Packet last;

#ifdef WONDERLAND_TEST
#include "SFXALT.H"
static FXFM fm;
static unsigned long fm_writes, speaker_tones;

static void fm_write(unsigned char reg,unsigned char data)
{
    (void)data;
    assert(reg>=0x20);
    fm_writes++;
}
#endif

#ifdef OPN_TEST
#include "SFX26K.H"
static FXOPN opn;
static unsigned opn_keys, opn_attacks, opn_noise, opn_mixer;
static int opn_write(unsigned char reg,unsigned char data)
{
    if (reg==0x28) {
        unsigned mask=1U<<(data&3);
        assert(mask<8);
        if (data&0xf0) {
            opn_keys|=mask;
            ++opn_attacks;
        } else opn_keys&=~mask;
    } else if (reg==6) assert(data>=1 && data<=31);
    else if (reg==7) opn_mixer=data;
    else if (reg==8) opn_noise=data;
    return 0;
}
#endif

static WORD acquire(void)
{
    assert(!owns);
    attempts++;
#ifdef OPN_TEST
    if (route==4) {
        opn_mixer=0xda;
        fxo_init(&opn,(unsigned char)opn_mixer);
    }
#endif
    owns=route!=0;
    return route;
}

static void release(void)
{
    assert(owns);
    owns=0;
    releases++;
}

static WORD receive(const Packet *p)
{
    unsigned i;
    assert(owns && sizeof(*p)==22);
    assert(p->retrigger<=1 && p->cue<=7 && p->ticks>=1 && p->ticks<=6);
    for (i=0;i<8;i+=2) {
        assert(p->reg[i]==0xffff || p->reg[i]<=(i==6 ? 7 : 1023));
        assert(p->reg[i+1]<=15);
        if (!p->cue) assert(p->reg[i+1]==15);
    }
    if (p->cue && !last.cue) assert(p->retrigger);
#ifdef WONDERLAND_TEST
    {
        FXSoundFrame f;
        assert(sizeof(f)==sizeof(*p));
        memcpy(&f,p,sizeof(f));
        assert(fxs_valid(&f));
        if (route==2) {
            fxa_fm_render(&fm,&f,p->retrigger,fm_write);
            if (!f.cue) assert(!fm.active);
        } else if (route==3 && fxa_speaker(&f)) {
            assert(f.cue);
            speaker_tones++;
        }
#ifdef OPN_TEST
        if (route==4) {
            assert(!fxo_render(&opn,&f,opn_write));
            if (p->cue) {
                assert(opn_keys==7);
                if (p->reg[7]<14) assert(opn_noise);
            } else {
                assert(!opn_keys && !opn_noise && opn_mixer==0xda);
            }
        }
#endif
    }
#endif
    last=*p;
    frames++;
    return !fail;
}

HMODULE GetModuleHandle(const char *name)
{
    assert(!strcmp(name,"W16SFX"));
    return present;
}

FARPROC GetProcAddress(HMODULE module, const char *name)
{
    assert(module && module==present);
    if (!strcmp(name,"Acquire")) return omit==1 ? 0 : (FARPROC)acquire;
    if (!strcmp(name,"Frame")) return omit==2 ? 0 : (FARPROC)receive;
    assert(!strcmp(name,"Release"));
    return omit==3 ? 0 : (FARPROC)release;
}

static void unavailable(void)
{
    Motor m;
    motor_init(&m);
    audio_open();
    audio_update(&m,now);
    assert(!strcmp(audio_name(),"NO AUDIO"));
    audio_close();
    assert(!owns && !frames);
}

static void run(int slot)
{
    Build b;
    Motor *m=&b.motor;
    int i, audible=0, changes=0;
    factory_build(slot,&b);
    m->mix=2; /* Loading a DOS speaker-only build must not silence the PSG. */
    for (i=0;i<360;i++) {
        Packet before=last;
        int key=i<260 ? GAS : 0;
        if (i==125 || i==210) key|=SHIFT_UP;
        motor_step(m,key);
        audio_update(m,now+=35);
        assert(m->mix==2);
        if (last.cue && (last.reg[1]<15 || last.reg[3]<15 ||
                         last.reg[5]<15 || last.reg[7]<15)) audible++;
        if (memcmp(before.reg,last.reg,sizeof(last.reg))) changes++;
    }
    assert(audible>120 && changes>8);
    m->muted=1;
    audio_update(m,now+=35);
    assert(!last.cue);
    m->muted=0;
    audio_update(m,now+=35);
    /* A V-twin's intentionally silent exhaust gap can coincide with
       unmute. Require sound on the next bounded group of firings. */
    if (m->config==CONFIG_V_TWIN && route==3)
        for (i=0;i<8 && !last.cue;++i) {
            motor_step(m,0);
            audio_update(m,now+=35);
        }
    assert(last.cue);
    audio_silence();
    assert(!last.cue);
    m->state=OFF;
    audio_update(m,now+=35);
    assert(!last.cue);
}

/* Three simulated minutes per route across the millisecond wrap. Run
   the engine at 60 Hz, calling the adapter much faster to stress pacing.
   The bounded retry loop must never burst or change healthy pacing. */
static void continuous(void)
{
    Build b;
    int i, sent=0, cuts=0;
    unsigned long previous=0;
    factory_build(4,&b);
    now=ULONG_MAX-1000UL;
    for (i=0;i<10800;i++) {
        int n=frames, key=i<9600 ? GAS : 0;
        if (i==2400 || i==4800) key|=SHIFT_UP;
        if (i==6000) key|=NEUTRAL;
        motor_step(&b.motor,key);
        if (b.motor.cut) cuts++;
        now+=i%3==2 ? 16 : 17;
        audio_update(&b.motor,now);
        audio_update(&b.motor,now);
        if (frames!=n) {
            assert(frames==n+1);
            if (sent) assert(now-previous>=25);
            previous=now;
            sent++;
        }
    }
    assert(cuts>0 && sent>3000 && sent<=5400);
    assert(last.cue && last.ticks==6);
    now+=500;
    i=frames;
    audio_update(&b.motor,now);
    assert(frames==i+1 && last.retrigger);
    audio_update(&b.motor,now+=25);
    assert(last.cue && !last.retrigger);
    b.motor.muted=1;
    audio_update(&b.motor,++now);
    assert(!last.cue);
    i=frames;
    audio_update(&b.motor,now+=400);
    assert(frames==i);
}

/* Keep a steady pull long enough to reveal a one-shot AdLib envelope.
   Stagger restarts one voice at a time, even through clock wrap. The
   YM2203 sustains all three patches without retriggering them. */
static void steady(void)
{
    Build b;
    Motor *m=&b.motor;
    int age[3]={0,0,0}, i, j;
#ifdef OPN_TEST
    unsigned before=opn_attacks;
#endif
    factory_build(4,&b);
    motor_stage(m);
    m->rpm=3900;
    m->boost=20;
    m->throttle=16;
    now=ULONG_MAX-1000UL;
    for (i=0;i<180;i++) {
        int active=0;
        audio_update(m,now+=33);
        assert(last.cue && last.retrigger==(i==0));
        assert(last.reg[0]>last.reg[2] && last.reg[2]>last.reg[4]);
        for (j=0;j<3;j++) {
            if (last.reg[j*2+1]<15) {
                active++;
                age[j]++;
            } else age[j]=0;
            if (route==2) assert(age[j]<=14);
        }
        assert(active>=(route==4 ? 3 : 2));
    }
    if (route==4) {
        audio_update(m,now+=80);
        assert(last.cue && !last.retrigger);
    }
    m->cut=m->cut_ticks;
    m->pop=2;
    audio_update(m,now+=33);
    assert(last.reg[7]<14 && last.reg[1]>=10);
#ifdef OPN_TEST
    if (route==4) assert(opn_attacks==before+3 && opn_noise);
#endif
    audio_silence();
    assert(!last.cue);
}

int main(void)
{
    static const char *const names[]={"NO AUDIO","TANDY PSG","ADLIB FM","SPEAKER","PC98 26K"};
    int slot;
    route=1;
    unavailable();  /* Missing module. */
    present=1;
    for (omit=1;omit<=3;omit++) unavailable();
    omit=0;
    route=0;
    unavailable();  /* Device busy. */
    route=5;
    unavailable();  /* Unknown device. */
    assert(releases==1);
    for (route=1;route<=4;route++) {
        audio_open();
        assert(owns && !last.cue && !strcmp(audio_name(),names[route]));
        for (slot=1;slot<=FACTORY_COUNT;slot++) run(slot);
        if (route==2 || route==4) steady();
        continuous();
        audio_close();
        audio_close();
        assert(!owns && !last.cue && releases==route+1);
    }
    route=1;
    audio_open();
    {
        Motor m;
        int n;
        motor_init(&m);
        audio_update(&m,now+=50);
        assert(last.cue && owns);
        fail=1;
        audio_update(&m,now+=50);
        n=frames;
        audio_update(&m,now+=50);
        assert(frames==n);
    }
    assert(!owns && !strcmp(audio_name(),"NO AUDIO"));
    audio_close();
    assert(releases==6);
    fail=0;
    /* Busy installed broker recovers automatically after one interval. */
    {
        Motor m;int n;
        motor_init(&m);motor_stage(&m);m.throttle=8;route=0;
        audio_open();n=attempts;assert(!owns);
        now=ULONG_MAX-500UL;
        audio_update(&m,now);audio_update(&m,now+=900);
        assert(attempts==n&&!owns);
        route=3;
        audio_update(&m,now+=100);assert(attempts==n+1&&owns&&last.cue);
        audio_close();assert(!owns&&!last.cue);
        /* A missing module or missing export is never retried in the background. */
        present=0;audio_open();n=attempts;audio_update(&m,now+=20000);assert(attempts==n);
        audio_close();present=1;
        /* A persistently failing installed route gets exactly 3 retries. */
        route=0;audio_open();n=attempts;
        audio_update(&m,now+=10);
        for(slot=0;slot<3;slot++){audio_update(&m,now+=1000);audio_update(&m,++now);}
        assert(attempts==n+3&&!owns);
        audio_update(&m,now+=10000);assert(attempts==n+3);
        /* Closing cancels pending work. Manual O-style reopen is allowed. */
        audio_close();route=3;audio_update(&m,now+=10000);assert(!owns);
        audio_open();assert(owns);audio_close();
        /* A failed write never consumes more than the same session budget. */
        route=3;audio_open();audio_update(&m,now+=35);fail=1;
        audio_update(&m,now+=35);assert(!owns);n=attempts;
        audio_update(&m,++now);
        for(slot=0;slot<3;slot++){audio_update(&m,now+=1000);audio_update(&m,++now);}
        assert(attempts==n+3&&!owns);
        fail=0;audio_update(&m,now+=10000);assert(!owns&&attempts==n+3);
        audio_close();
    }
    puts("Bounded automatic audio retries: busy recovery, wrap, absent module, persistent failure and close passed.");
#ifdef WONDERLAND_TEST
    assert(fm_writes && speaker_tones);
    puts("Wonderland frame validator, AdLib renderer and speaker mapping passed.");
#endif
#ifdef OPN_TEST
    puts("PC-98 helper FM sustain, noise, key-off and SSG mixer restore passed.");
#endif
    puts("W16 broker detection, frame bounds, four backends and mute paths passed.");
    return 0;
}
