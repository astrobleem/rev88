/* Decode raw board writes independently of the synthesizer. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "builds.h"
#include "duo.h"

static int cms, pending, holding, refreshes;
static unsigned base, chip, index_reg, writes, peak;
static unsigned char r[2][32];

static void emit(unsigned port,unsigned value)
{
    assert(port>=base && port<base+4 && value<256);
    if (!pending) {
        assert((port&1)==(unsigned)cms);
        chip=(port-base)>>1;
        index_reg=value;
        pending=1;
    } else {
        unsigned k=index_reg;
        assert(((port-base)>>1)==chip && (port&1)!=(unsigned)cms);
        if (cms) {
            assert(k<6 || (k>=8 && k<14) || (k>=16 && k<=18) ||
                   (k>=20 && k<=22) || k==24 || k==25 || k==28);
            if (k>=16 && k<=18) assert(!(value&0x88));
            if (k==20 || k==21) assert(value<=63);
            if (k==22) assert(!(value&0xcc));
        } else {
            assert(k<=10);
            if (k<6 && (k&1)) assert(value<16);
            if (k==6) assert(value<32);
            if (k==7) assert(value<64);
            if (k>=8) assert(value<16);
        }
        if (r[chip][k]==value) {
            assert(holding && chip==0 && k==(cms ? 0U : 8U));
            ++refreshes;
        }
        r[chip][k]=(unsigned char)value;
        pending=0;
        writes++;
    }
}

static void quiet(void)
{
    int i,j;
    assert(!pending);
    for (i=0;i<2;i++) {
        if (cms) {
            for (j=0;j<6;j++) assert(!r[i][j]);
        } else {
            assert(r[i][7]==63);
            for (j=8;j<11;j++) assert(!r[i][j]);
        }
    }
}

static void play(const Motor *m)
{
    writes=0;
    duo_play(m);
    if (writes>peak) peak=writes;
    assert(!pending && writes<=(cms ? 28U : 18U));
    writes=0;
    duo_play(m);
    assert(!writes);
}

/* Check the 8086 DIV shortcuts against the boards' clocks. */
static void sweep(void)
{
    Motor m;
    int i;
    motor_init(&m);
    motor_stage(&m);
    m.card=1;
    m.firing=0;
    m.engine=2;
    m.throttle=16;
    for (i=1;i<=12;i+=11) {
        m.cylinders=i;
        for (m.rpm=600;m.rpm<=8500;m.rpm+=29) {
            int hz=motor_pitch(&m);
            m.ticks++;
            play(&m);
            if (cms) {
                unsigned den=511-r[0][8];
                unsigned oct=r[0][16]&7;
                unsigned long num=13983UL<<oct;
                int observed=(int)((num+den/2)/den);
                int error;
                if (hz<28) hz=28;
                error=observed-hz;
                if (error<0) error=-error;
                assert(error<=1+hz/200);
            } else {
                if (hz<37) hz=37;
                assert((unsigned)(r[0][0]+(r[0][1]<<8))==(149148UL+hz/2)/hz);
            }
        }
    }
    if (cms) {
        /* Opposite stereo banks, both audible on each speaker. */
        unsigned pitch;
        assert((r[0][0]&15)>(r[0][0]>>4) && (r[0][0]>>4));
        assert((r[1][0]&15)<(r[1][0]>>4) && (r[1][0]&15));
        /* Bank B updates its transmission partial on odd ticks. */
        m.ticks|=1;
        play(&m);
        pitch=r[1][11];
        m.wheel=1200;
        play(&m);
        assert(!m.shaft && r[1][11]!=pitch);
    }
}

static void sequence(int slot)
{
    Build b;
    Motor *m=&b.motor;
    int i,key;
    factory_build(slot,&b);
    m->card=1;
    for (i=0;i<450;i++) {
        key=i>=50 && i<399 ? GAS : 0;
        if (i==180 || i==240) key|=SHIFT_UP;
        if (i==300) m->card=2;
        motor_step(m,key);
        play(m);
        if (i==80) {
            if (cms) {
                assert(r[0][28]==1 && r[1][28]==1);
                assert(r[0][20]==0x1b && r[1][21]==0x24);
                assert(r[0][0] && r[1][0]);
            } else {
                assert(r[0][7]==0x1c && r[1][7]==0x1c);
                assert(r[0][8] && r[1][8]);
            }
        }
    }
    motor_step(m,MUTE);
    play(m);
    quiet();
    motor_step(m,MUTE);
    play(m);
    assert(r[0][cms ? 0 : 8]);
    m->card=0;
    play(m);
    quiet();
    m->card=1;
    play(m);
    motor_step(m,IGNITE);
    play(m);
    quiet();
}

/* A V12 held at constant speed produces no modulation. A single
   harmless volume refresh keeps PicoMEM mixing across timer wrap. */
static void steady_hold(void)
{
    Build b;
    Motor *m=&b.motor;
    int i;
    factory_build(7,&b);
    motor_stage(m);
    m->card=1;
    m->ticks=65500U;
    m->rpm=m->redline;
    m->throttle=16;
    play(m);
    holding=1;
    refreshes=0;
    for (i=1;i<=720;i++) {
        m->ticks++;
        play(m);
        assert(refreshes==i/120);
    }
    holding=0;
}

int main(void)
{
    int i;
    for (cms=0;cms<=1;cms++) {
        peak=0;
        base=cms ? 0x240 : 0x310;
        memset(r,255,sizeof(r));
        duo_open(cms,base,emit);
        quiet();
        sweep();
        for (i=1;i<=FACTORY_COUNT;i++) sequence(i);
        steady_hold();
        duo_close();
        quiet();
        if (cms) assert(r[0][28]==0 && r[1][28]==0);
        printf("%s timing, ports, layering and mute passed (%u writes max).\n",
                cms ? "CMS" : "Mindscape",peak);
    }
    return 0;
}
