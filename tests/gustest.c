/* GF1 port sink. Test address splitting, PIO sample formats, looping,
   hardware key state and shutdown without requiring a DOS machine. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "builds.h"
#include "gus.h"
#include "timbre.h"
#ifndef __WATCOMC__
#define __far
#endif
#include "effects.h"

#define BASE 0x240
static unsigned channel,reg,lo,addr,reset,mode,enabled;
static unsigned regs[32][16];
static unsigned char ram[12288];
static unsigned long writes;

unsigned gus_in(unsigned port)
{
    assert(port==BASE+0x107);
    return enabled ? ram[addr] : 0xff;
}

void gus_out(unsigned port,unsigned value)
{
    ++writes;
    assert(value<=255);
    switch (port-BASE) {
    case 0: assert(value==1); break;
    case 0x102: assert(value<32); channel=value; break;
    case 0x103: reg=value; lo=0; break;
    case 0x104: lo=value; break;
    case 0x105:
        if (reg<14) {
            if (!reg || reg==13) assert(!(value&0x20)); /* no IRQ */
            if (reg==12) assert(value<16);
            regs[channel][reg]=(value<<8)|lo;
        } else if (reg==0x4c) {
            assert(value<4);
            reset=value;
        } else if (reg==0x43) {
            addr=(value<<8)|lo;
            assert(addr<sizeof(ram));
        } else if (reg==14) mode=1+(value&31);
        else {
            assert(reg==0x44 || reg==0x45 || reg==0x41 || reg==0x49);
            assert(value==0);
        }
        break;
    case 0x107: if (enabled) ram[addr]=(unsigned char)value; break;
    default: assert(0);
    }
}

static unsigned address(unsigned ch,unsigned idx)
{
    assert(!(regs[ch][idx+1]&511));
    return (regs[ch][idx]<<7)+(regs[ch][idx+1]>>9);
}

static void quiet(void)
{
    int i;
    for (i=0;i<32;i++) {
        assert(!regs[i][9]);
        assert(regs[i][0]==0x300);
    }
}

static void config(void)
{
    static const char *bad[]={
        0, "", "240", "240,3,3", "0x240,3,3,5,5", "200,3,3,5,5",
        "270,3,3,5,5", "245,3,3,5,5", "240,3,,5,5", "240,3,3,5,5x",
        "240,8,3,5,5", "240,3,3,5,16", "240,3,3,5,5,0", "999999,1,1,2,2"
    };
    unsigned i,b=0;
    for (i=0;i<sizeof(bad)/sizeof(*bad);i++) assert(!gus_config(bad[i],&b));
    assert(!b);
    assert(gus_config("240,3,3,5,5",&b) && b==BASE);
    assert(gus_config(" 260, 7, 7, 11, 11 ",&b) && b==0x260);
}

static void samples(void)
{
    unsigned i,low,high;
    for (i=0;i<10;i++) {
        low=address(i,2);
        high=address(i,4);
        assert(low<high && high<sizeof(ram));
        assert(!i || low==address(i-1,4)+1);
        assert(ram[low]==ram[high]); /* interpolation guard */
    }
    low=address(9,4)+1;
    assert(low+sizeof(pcm)<=sizeof(ram));
    for (i=0;i<sizeof(pcm);i++) assert(ram[low+i]==(pcm[i]^128));
}

int main(void)
{
    unsigned i,slot;
    unsigned long before;
    Build b;
    Motor *m=&b.motor;
    config();
    assert(!gus_open(0x241,pcm,offsets) && !writes);
    assert(!gus_open(BASE,pcm,offsets));   /* floating bus */
    assert(reset==1);
    enabled=1;
    assert(gus_open(BASE,pcm,offsets) && mode==14 && reset==3);
    quiet();
    samples();
    for (slot=1;slot<=FACTORY_COUNT;slot++) {
        factory_build(slot,&b);
        m->card=1;
        for (i=0;i<DEMO_END;i++) {
            motor_step(m,demo_keys(i));
            gus_play(m);
            if (!i) assert(regs[10][9] && !regs[10][0]);
            if (m->state==RUN) {
                assert(regs[motor_firing(m)*2][0]==0x800);
                assert(regs[motor_firing(m)*2][1]==2U*motor_pitch(m));
                assert(regs[motor_firing(m)*2+1][9]);
            }
        }
        gus_quiet();
        quiet();
    }
    factory_build(2,&b);
    motor_stage(m);
    m->card=1;
    m->ticks=65500U;
    m->pop=3;
    m->shift=8;
    m->vent=19;
    gus_play(m);
    for (i=11;i<14;i++) {
        assert(regs[i][9] && !regs[i][0] && regs[i][1]==186);
        assert(regs[i][12]==(7U<<8));
        assert(address(i,2)==address(i,10));
        assert(address(i,2)<address(i,4) && address(i,4)<sizeof(ram));
    }
    assert(regs[0][12]==(4U<<8) && regs[1][12]==(11U<<8));
    m->pop=m->shift=m->vent=0;
    m->wheel=1200;
    gus_play(m);
    assert(!m->shaft && regs[9][1]==((88U+200+m->rpm/24)&~1U));
    before=writes;
    gus_play(m);
    assert(writes==before); /* no retrigger on a sustained pitch */
    for (i=1;i<=720;i++) {
        m->ticks++;
        gus_play(m);
        assert(writes-before==i/120); /* select only, no key-on */
        if (!(i%120)) assert(channel==0);
    }
    m->firing=2;
    m->card=2;
    gus_play(m);
    assert(!regs[0][9] && !regs[1][9] && regs[4][9] && regs[5][9]);
    m->muted=1;
    gus_play(m);
    quiet();
    m->muted=0;
    gus_play(m);
    m->card=0;
    gus_play(m);
    quiet();
    m->card=1;
    gus_play(m);
    gus_close();
    quiet();
    assert(reset==1);
    before=writes;
    gus_play(m);
    gus_close();
    assert(writes==before);
    puts("GF1 setup, loop bank, independent effects, pan and stop passed.");
    return 0;
}
