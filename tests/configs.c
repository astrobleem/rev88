/* Explicit layout geometry, frame validity and legacy preset protection. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "motor.h"
#include "builds.h"
#include "timbre.h"
#include "w16/frame.h"

/* Compare captured typed frames, not preset names. Keep every other
   physical and tuning parameter identical for each legal layout. */
static void capture(SoundFrame trace[24],int cfg,int cylinders,int device)
{
    Motor m;
    int i;
    motor_init(&m);
    motor_stage(&m);
    m.state=RUN; m.rpm=950; m.throttle=6;
    m.cylinders=cylinders; m.config=cfg;
    stream_start();
    stream_mute(&trace[0]);
    for (i=0;i<24;++i) {
        m.cycle=(i*317)%7200; m.ticks=(unsigned)i;
        if (i) trace[i]=trace[i-1];
        assert(stream_sample(&trace[i],device,&m,100UL+50UL*(unsigned)i)
               || !trace[i].cue);
        assert(stream_valid(&trace[i]));
    }
}

static void distinct(void)
{
    static const int eight[]={CONFIG_LEGACY,CONFIG_INLINE,CONFIG_V_CROSS,
                              CONFIG_V_FLAT,CONFIG_BOXER};
    static const int two[]={CONFIG_INLINE,CONFIG_V_TWIN,CONFIG_ROTARY};
    SoundFrame a[24],b[24];
    int i,j,dev;
    for (dev=TANDY;dev<=PC98_26K;++dev) {
        for (i=0;i<5;++i) {
            capture(a,eight[i],8,dev);
            for (j=i+1;j<5;++j) {
                capture(b,eight[j],8,dev);
                assert(memcmp(a,b,sizeof(a))!=0);
            }
        }
        for (i=0;i<3;++i) {
            capture(a,two[i],2,dev);
            for (j=i+1;j<3;++j) {
                capture(b,two[j],2,dev);
                assert(memcmp(a,b,sizeof(a))!=0);
            }
        }
    }
}

int main(void)
{
    Motor m;
    Build b;
    SoundFrame f;
    int cfg, n, r, phase, i, dev;
    unsigned rev;
    unsigned long checks=0;
    for (i=1;i<=FACTORY_COUNT;++i) {
        factory_build(i,&b);
        assert(motor_config_valid(b.motor.config,b.motor.cylinders));
        if (i<=SLOT_COUNT) assert(!b.motor.config);
        else assert(b.motor.config);
    }
    motor_init(&m);
    for (cfg=1;cfg<=MOTOR_CONFIG_MAX;++cfg) {
        motor_config_next(&m);
        assert(m.config==cfg && motor_config_valid(cfg,m.cylinders));
    }
    motor_config_next(&m);
    assert(!m.config);
    m.config=CONFIG_V_CROSS; m.cylinders=8;
    motor_tune(&m,1); assert(m.cylinders==8);
    m.config=CONFIG_V_FLAT; m.cylinders=8;
    motor_tune(&m,1); assert(m.cylinders==10);
    motor_tune(&m,0); assert(m.cylinders==8);
    m.config=CONFIG_V_TWIN; m.cylinders=2;
    motor_tune(&m,1); assert(m.cylinders==2);
    assert(!motor_config_valid(CONFIG_V_CROSS,6));
    assert(!motor_config_valid(CONFIG_BOXER,5));
    assert(!motor_config_valid(CONFIG_ROTARY,3));

    motor_init(&m); motor_stage(&m);
    m.rpm=900; m.cylinders=8; m.config=CONFIG_V_CROSS;
    m.cycle=0; assert(exhaust_pulse(&m)==-2);
    m.cycle=2700; assert(exhaust_pulse(&m)==-2);
    m.cycle=4500; assert(exhaust_pulse(&m)==-2);
    m.cycle=5400; assert(exhaust_pulse(&m)==-2);
    m.config=CONFIG_V_TWIN; m.cylinders=2;
    m.cycle=0; assert(exhaust_pulse(&m)==-3);
    m.cycle=3149; assert(exhaust_pulse(&m)==3);
    m.cycle=3150; assert(exhaust_pulse(&m)==-3);
    m.cycle=7199; assert(exhaust_pulse(&m)==3);
    m.rpm=6000;
    m.config=CONFIG_ROTARY; assert(motor_pitch(&m)==200);
    m.config=CONFIG_INLINE; assert(motor_pitch(&m)==104);
    m.config=CONFIG_LEGACY; assert(motor_pitch(&m)==60);
    assert(collector_hz(&m,100,333)==333);
    m.config=CONFIG_V_FLAT; assert(collector_hz(&m,100,333)==400);
    m.config=CONFIG_BOXER; assert(collector_hz(&m,100,333)==150);

    motor_init(&m); motor_stage(&m);
    m.config=CONFIG_INLINE; motor_measure(&m); rev=curve_revision;
    m.config=CONFIG_V_FLAT; motor_measure(&m);
    assert(curve_revision!=rev);

    for (cfg=0;cfg<=MOTOR_CONFIG_MAX;++cfg)
        for (n=1;n<=12;++n) {
            if (!motor_config_valid(cfg,n)) continue;
            for (r=600;r<=8500;r+=100) {
                motor_init(&m); motor_stage(&m);
                m.config=cfg; m.cylinders=n; m.rpm=r; m.throttle=12;
                for (phase=0;phase<7200;phase+=113) {
                    m.cycle=phase;
                    assert(motor_pitch(&m)>0 && motor_pitch(&m)<1000);
                    assert(exhaust_pulse(&m)>=-4 && exhaust_pulse(&m)<=4);
                    assert(speaker_hz(&m,1)>0);
                    assert(motor_curve(&m,r,40)>0 && motor_curve(&m,r,40)<1600);
                    ++checks;
                }
                for (dev=TANDY;dev<=PC98_26K;++dev) {
                    stream_start(); stream_mute(&f);
                    assert(stream_sample(&f,dev,&m,100UL));
                    assert(stream_valid(&f));
                    m.muted=1;
                    assert(stream_sample(&f,dev,&m,200UL));
                    assert(!f.cue && stream_valid(&f));
                    m.muted=0;
                }
            }
        }
    distinct();
    printf("engine layouts: %lu bounded rate/phase cases, all four frame routes pass\n",checks);
    return 0;
}
