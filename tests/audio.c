#include <assert.h>
#include <stdio.h>
#include "builds.h"
#include "fm.h"
#include "timbre.h"

static unsigned char registers[256];
static int writes;

static void emit(unsigned address, unsigned value)
{
    assert(address<256 && value<256);
    registers[address]=(unsigned char)value;
    ++writes;
}

static void config(void)
{
    unsigned a, i, d;
    assert(blaster_config("A220 I7 D1 H5 T6",&a,&i,&d));
    assert(a==0x220 && i==7 && d==1);
    assert(blaster_config("  d3 i5  a240  p330 t4",&a,&i,&d));
    assert(a==0x240 && i==5 && d==3);
    assert(!blaster_config("",&a,&i,&d));
    assert(!blaster_config("I7 D1",&a,&i,&d));
    assert(!blaster_config("A220 I7",&a,&i,&d));
    assert(!blaster_config("A220 I1 D1",&a,&i,&d));
    assert(!blaster_config("A220 I5 D2",&a,&i,&d));
    assert(!blaster_config("A220 I5 D0",&a,&i,&d));
    assert(!blaster_config("A221 I5 D1",&a,&i,&d));
    assert(!blaster_config("A220 I55 D1",&a,&i,&d));
    assert(!blaster_config("A220 I5 D1x",&a,&i,&d));
}

static void silent(void)
{
    int k;
    for (k=0;k<5;k++) assert(!(registers[0xb0+k]&32));
}

static void run(int build)
{
    Build b;
    Motor *m=&b.motor;
    int t, key, events[6]={0,0,0,0,0,0};
    factory_build(build,&b);
    m->card=1;
    for (t=0;t<420;t++) {
        key=(t>=45 && t<262) || (t>=303 && t<400) ? GAS : 0;
        if (t==300 || t==370) key|=SHIFT_UP;
        motor_step(m,key);
        writes=0;
        fm_play(m);
        assert(writes<=16);
        ++events[effect(m)];
        assert(registers[0xb0]&32);
        if (m->state==RUN) {
            if (!m->cut) assert(registers[0xb1]&32);
            assert(!!(registers[0xb3]&32)==!!m->gear);
            if (m->induction==2 && m->whine && !m->cut) assert(registers[0xb2]&32);
        }
        writes=0;
        fm_play(m);
        assert(!writes);
    }
    assert(events[FX_CRANK]==1 && events[FX_SHIFT]==2);
    if (m->pops) assert(events[FX_POP]);
    if (build==5) assert(events[FX_FLUTTER]);
    if (build==8) assert(events[FX_HISS]);
    fm_silence();
    m->card=2;
    /* The layered mix updates alternate pairs of FM voices. */
    for (t=0;t<2;t++) {
        motor_step(m,GAS);
        fm_play(m);
    }
    assert(registers[0xb0]&32);
    assert(registers[0xb3]&32);
    motor_step(m,MUTE);
    fm_play(m);
    silent();
    assert(effect(m)==FX_NONE);
    motor_step(m,MUTE|IGNITE);
    fm_play(m);
    silent();
}

/* A 16-bit host should yield the same rounded periods as the C
   reference. Exercise the odd divisors where the old path lost pitch. */
static void tuning(void)
{
    Build b;
    Motor *m=&b.motor;
    int gain, tick, n, stride, hz, pulse;
    unsigned i;
    for (i=110;i<25000;i++)
        assert(tone_period(i)==(111860UL+i/2)/i);
    assert(tone_period(0)==tone_period(110));
    factory_build(4,&b);
    motor_stage(m);
    m->rpm=4200;
    m->throttle=16;
    m->boost=20;
    m->firing=0;
    m->exhaust=0;
    hz=motor_pitch(m);
    assert(hz==140);
    assert(compressor_hz(m)>hz*4);
    /* The pitch of a belt drive follows revs on lift. The turbo
       depends on boost. Mixed PIT bass never gets whine slices. */
    n=compressor_hz(m);
    m->boost=0;
    assert(compressor_hz(m)==n);
    m->induction=1;
    assert(compressor_hz(m)==0);
    m->boost=20;
    assert(compressor_hz(m)>hz*3);
    for (stride=1;stride<=4;stride*=2) {
        for (gain=0;gain<=5;gain++) {
            m->whine=gain;
            n=0;
            for (tick=0;tick<23;tick++) {
                m->ticks=(unsigned short)(tick*stride);
                assert(speaker_hz(m,0)==hz);
                if (speaker_hz(m,1)>hz) n++;
            }
            assert(n==gain);
        }
    }
    m->cycle=7190;
    motor_step(m,GAS);
    assert(m->cycle==4190);
    m->rpm=700;
    m->firing=2;
    m->cycle=0;
    pulse=exhaust_pulse(m);
    m->cycle=6380;
    assert(exhaust_pulse(m)>pulse);
    m->cut=4;
    assert(!speaker_hz(m,1));
    m->pop=2;
    assert(speaker_hz(m,1)>0);
    m->muted=1;
    assert(!speaker_hz(m,1));
}

static void shifting(void)
{
    Build b;
    Motor *m=&b.motor;
    int i, valve;
    for (valve=0;valve<=2;valve++) {
        factory_build(2,&b);
        motor_stage(m);
        m->rpm=4500;
        m->boost=20;
        m->throttle=16;
        m->bov=valve;
        motor_step(m,GAS|SHIFT_UP);
        assert(effect(m)==FX_SHIFT);
        for (i=1;i<=20;i++) {
            int expected=FX_NONE;
            if (i==5 && valve) expected=valve==1 ? FX_HISS : FX_FLUTTER;
            motor_step(m,GAS);
            assert(effect(m)==expected);
        }
    }
}

int main(void)
{
    int i;
    config();
    tuning();
    shifting();
    fm_init(emit);
    silent();
    for (i=1;i<=FACTORY_COUNT;i++) run(i);
    fm_silence();
    silent();
    puts("FM, effect triggers and BLASTER parsing passed.");
    return 0;
}
