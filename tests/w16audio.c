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

static int present, omit, fail, owns, releases, frames;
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

static WORD acquire(void)
{
    assert(!owns);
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
    m->oval=1;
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
    assert(last.cue);
    audio_silence();
    assert(!last.cue);
    m->state=OFF;
    audio_update(m,now+=35);
    assert(!last.cue);
}

/* Three simulated minutes per route across the millisecond wrap. Run
   the engine at 60 Hz, calling the adapter much faster to stress pacing.
   The silent route after a dropped writer must stay silent until reopened. */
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
        for (slot=1;slot<=SLOT_COUNT;slot++) run(slot);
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
#ifdef WONDERLAND_TEST
    assert(fm_writes && speaker_tones);
    puts("Wonderland frame validator, AdLib renderer and speaker mapping passed.");
#endif
    puts("W16 broker detection, frame bounds, four backends and mute paths passed.");
    return 0;
}
