#include <assert.h>
#include <stdio.h>
#include "builds.h"
#include "fm.h"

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

int main(void)
{
    int i;
    config();
    fm_init(emit);
    silent();
    for (i=1;i<=SLOT_COUNT;i++) run(i);
    fm_silence();
    silent();
    puts("FM, effect triggers and BLASTER parsing passed.");
    return 0;
}
