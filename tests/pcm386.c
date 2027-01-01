/* Same generated waves and 16-bit DSP mixer on a host and in DOS.
   Exercise controls at a fixed set of snapshots, independent of IRQ timing. */
#include <assert.h>
#include <stdio.h>
#include "builds.h"
#include "timbre.h"
#include "mix386.h"
#ifndef __WATCOMC__
#define __far
#endif
#include "effects.h"

static unsigned char buffer[PCM_BLOCK+2];
static unsigned short digest;

static unsigned render(const Motor *m,unsigned blocks)
{
    unsigned changed=0,i;
    mix_controls(m,compressor_hz(m));
    while (blocks--) {
        buffer[0]=42;
        buffer[PCM_BLOCK+1]=63;
        mix_block(buffer+1,pcm,offsets);
        assert(buffer[0]==42 && buffer[PCM_BLOCK+1]==63);
        for (i=1;i<=PCM_BLOCK;i++) {
            unsigned sample=buffer[i];
            assert(sample>=19 && sample<=237);
            digest=(unsigned short)(digest*33U+sample);
            if (sample!=128) ++changed;
        }
    }
    return changed;
}

static unsigned tone(Motor *m)
{
    mix_reset();
    digest=0;
    assert(render(m,32)>PCM_BLOCK);
    return digest;
}

int main(void)
{
    Build b;
    Motor *m=&b.motor;
    int slot,k;
    unsigned clean,full;
    for (slot=1;slot<=FACTORY_COUNT;slot++) {
        factory_build(slot,&b);
        mix_reset();
        m->card=1;
        m->state=CRANK;
        m->starter=28;
        assert(render(m,4)>0);
        m->state=RUN;
        m->rpm=m->idle;
        assert(render(m,80)>PCM_BLOCK);
        m->throttle=16;
        m->boost=2*m->psi;
        for (k=0;k<100;k++) {
            m->rpm=m->idle+(int)((long)(m->redline-m->idle)*k/99);
            render(m,2);
        }
        assert(render(m,32)>PCM_BLOCK);
        m->muted=1;
        assert(!render(m,4));
        m->muted=0;
        m->card=2;
        assert(render(m,8)>0);
        m->card=0;
        assert(!render(m,4));
        m->card=1;
        assert(render(m,8)>0);
        m->state=OFF;
        assert(!render(m,4));
    }
    printf("Factory PCM %u\n",(unsigned)digest);
    factory_build(7,&b);
    m->card=1;
    m->state=RUN;
    m->rpm=m->redline=8500;
    m->bore=m->stroke=120;
    m->torque=700;
    m->induction=2;
    m->boost=40;
    m->psi=20;
    m->throttle=16;
    m->whine=5;
    m->wheel=m->shaft=ROAD_MAX;
    m->exhaust=5;
    assert(m->cylinders==12);
    full=tone(m);
    assert(tone(m)==full);
    m->bore=60;
    m->stroke=50;
    assert(tone(m)!=full);
    m->config=CONFIG_V_CROSS;
    m->cylinders=8;
    clean=tone(m);
    m->config=CONFIG_V_FLAT;
    assert(tone(m)!=clean);
    printf("Maximum V12 %u cross-plane %u\n",full,clean);

    factory_build(2,&b);
    m->state=RUN;
    m->card=1;
    m->rpm=3200;
    m->induction=1;
    m->bov=2;
    m->gearbox_type=BOX_STOCK;
    m->shift=5;
    m->vent=19;
    m->pop=3;
    full=tone(m);
    m->pop=0;
    assert(tone(m)!=full);
    m->pop=3;
    m->vent=0;
    assert(tone(m)!=full);
    m->vent=19;
    m->gearbox_type=BOX_CVT; /* No gear knock, same cut and vent. */
    assert(tone(m)!=full);
    printf("Three simultaneous effects %u\n",full);
    return 0;
}
