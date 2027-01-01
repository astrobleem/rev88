#include <assert.h>
#include <stdio.h>
#include "motor.h"
#include "synth.h"
#include "lt_keys.h"

static lt_chip psg[2];
static unsigned bytes[2];

static void output(void *ctx, lt_u8 value)
{
    (void)value;
    ++*(unsigned *)ctx;
}

static void step(Motor *m, int keys, int n)
{
    int i, j;
    while (n--) {
        motor_step(m, keys);
        keys &= GAS | BRAKE | CLUTCH;
        bytes[0]=bytes[1]=0;
        exhaust(&psg[0],m);
        second_bank(&psg[1],m);
        assert(m->gear >= 0 && m->gear <= GEARS);
        assert(m->cycle>=0 && m->cycle<7200);
        assert(m->rpm >= 0 && m->rpm <= m->redline);
        assert(m->shaft >= 0 && m->shaft <= 19000);
        assert(m->wheel>=m->shaft && m->wheel<=19000);
        assert(m->wheel_phase>=0 && m->wheel_phase<=255);
        assert(!m->spin || (m->grip==STREET && m->wheel-m->shaft>=55));
        assert(!m->tc || (m->grip==TRACTION && m->wheel==m->shaft));
        assert(m->throttle >= 0 && m->throttle <= 16);
        assert(m->boost >= 0 && m->boost <= 40);
        assert(m->nm >= 0 && m->nm <= (m->size_nm>0 ? 1958 : 1524));
        assert(m->hp == motor_power(m->rpm,m->nm));
        for (j=0; j<2; ++j) {
            assert(bytes[j]<=11);
            for (i=0; i<4; ++i) {
                if (m->muted || m->state==OFF || m->mix==2)
                    assert(psg[j].attenuation[i]==15);
                else if (i<3 && m->state==RUN)
                    assert(psg[j].period[i]>0 && psg[j].period[i]<=1023);
            }
        }
    }
}

static void speedometer(void)
{
    Motor m, heavy, blown;
    int n;
    motor_init(&m);
    m.rpm=5800;
    assert(!motor_speed(&m));
    m.shaft=3400;
    assert(motor_speed(&m)==62);
    m.metric=1;
    assert(motor_speed(&m)==100);
    m.shaft=19000;
    assert(motor_speed(&m)==559);
    motor_init(&m);
    m.mass=0;
    step(&m,GAS,180);
    assert(!motor_speed(&m));
    step(&m,GAS | SHIFT_UP,165);
    n=motor_speed(&m);
    assert(n>0);
    step(&m,GAS | SHIFT_UP,4);
    assert(motor_speed(&m) >= n-1);
    n=m.shaft;
    step(&m,CLUTCH | GAS,20);
    assert(m.shaft==n-40 && m.gear==2);
    n=motor_speed(&m);
    step(&m,NEUTRAL,4);
    assert(motor_speed(&m) >= n-1 && !m.gear);
    step(&m,BRAKE,170);
    assert(!motor_speed(&m));

    /* Same load and gear, independent of the free-rev flywheel. */
    motor_init(&m);
    step(&m,0,120);
    heavy=blown=m;
    heavy.flywheel=24;
    blown.induction=2;
    step(&m,GAS | SHIFT_UP,36);
    step(&heavy,GAS | SHIFT_UP,36);
    step(&blown,GAS | SHIFT_UP,36);
    assert(heavy.shaft==m.shaft);
    /* At stock weight the extra torque breaks traction. Compare road
       speed with enough weight to keep both engines hooked up. */
    assert(blown.spin && !m.spin && wheel_speed(&blown)>wheel_speed(&m));
    m.mass=blown.mass=2000;
    motor_stage(&m);
    motor_stage(&blown);
    step(&m,GAS,36);
    step(&blown,GAS,36);
    assert(!m.spin && !blown.spin && blown.shaft>m.shaft);
}

static void engine(int model)
{
    Motor m;
    int i, rpm, shaft;
    motor_init(&m);
    for (i=0; i<model; ++i) step(&m,SWAP,1);
    step(&m,0,60);
    assert(m.state==RUN && !m.gear && m.engine==model);
    m.mass=0;  /* Regression test for the original unloaded roller. */
    assert(m.rpm >= m.idle-25 && m.rpm <= m.idle+25);
    for (i=0; !m.cut && i<120; ++i) step(&m,GAS,1);
    assert(m.limiting && m.cut && !m.shaft);
    step(&m,HARD_SOFT | HOLD,60);
    assert(!m.cut && m.limiting && m.rpm==m.redline);
    assert(psg[0].period[2]!=psg[1].period[2]);
    step(&m,BRAKE,90);
    assert(!m.hold && m.rpm <= m.idle+25);
    step(&m,SHIFT_UP | GAS,360);
    assert(m.gear==1 && m.rpm==m.redline);
    rpm=m.rpm;
    shaft=m.shaft;
    step(&m,SHIFT_UP | GAS,12);
    assert(m.gear==2 && m.rpm<rpm && m.shaft>shaft-100);
    step(&m,GAS,350);
    step(&m,SHIFT_DN,1);
    assert(m.gear==2);
    shaft=m.shaft;
    step(&m,CLUTCH | GAS,50);
    assert(m.shaft<shaft && m.rpm==m.redline);
    step(&m,BRAKE,170);
    assert(!m.shaft);
    step(&m,NEUTRAL,1);
    assert(m.gear==0);
    step(&m,MIX,1);
    assert(m.mix==1 && psg[0].attenuation[3]<15);
    step(&m,MIX,1);
    assert(m.mix==2);
    step(&m,MIX,1);
    assert(m.mix==0 && psg[0].attenuation[3]<15);
    step(&m,MUTE,1);
    assert(m.muted);
    step(&m,MUTE,1);
    step(&m,IGNITE,1);
    assert(m.state==OFF && !m.rpm);
    step(&m,IGNITE,1);
    assert(m.state==CRANK);
}

static void tuners(void)
{
    Motor a,b;
    int i,j,normal,pitch;
    motor_init(&a);
    step(&a,0,60);
    motor_measure(&a);
    assert(a.peak_nm==400 && a.peak_hp==295);
    pitch=motor_pitch(&a);
    motor_tune(&a,1);
    assert(motor_pitch(&a)>pitch);
    b=a;
    motor_tune(&a,3);
    step(&a,GAS,15);
    step(&b,GAS,15);
    assert(a.rpm>b.rpm && a.nm>b.nm);
    a=b;
    motor_tune(&a,9);
    step(&a,GAS,5);
    step(&b,GAS,5);
    assert(a.rpm<b.rpm);
    motor_measure(&a);
    normal=a.peak_hp;
    motor_tune(&a,14);
    motor_measure(&a);
    assert(a.peak_hp>normal && a.induction==1);
    b=a;
    motor_tune(&b,14);
    step(&a,GAS,1);
    step(&b,GAS,1);
    assert(b.induction==2 && b.boost==2*b.psi && a.boost<b.boost);
    for (j=0;j<2;++j) {
        for (i=0;i<60;++i) {
            int k;
            for (k=j;k<14;k+=2) motor_tune(&a,k);
            step(&a,GAS,1);
            motor_measure(&a);
        }
        assert(a.cylinders==(j?12:1) && a.torque==(j?700:100));
        assert(a.flywheel==(j?24:4) && a.psi==(j?20:0));
        assert(a.redline==(j?8500:4000) && a.idle==(j?1600:600));
        assert(a.cut_ticks==(j?9:2));
    }
    step(&a,RESET,1);
    assert(a.torque==400 && a.cylinders==8 && a.psi==8 && !a.induction);
}

int main(void)
{
    int i;
    unsigned long seed=1;
    Motor m;
    ltkb_decoder d;
    ltkb_state k;
    for (i=0;i<2;++i) {
        lt_init(&psg[i],output,&bytes[i]);
        assert(lt_claim(&psg[i],1,15));
    }
    for (i=0;i<ENGINES;++i) engine(i);
    speedometer();
    tuners();
    motor_init(&m);
    for (i=0;i<(int)DEMO_END;++i) step(&m,demo_keys(i),1);
    assert(m.gear==2);
    for (i=0;i<2500;++i) {
        seed=(seed * 1664525UL + 1013904223UL) & 0xffffffffUL;
        if (!(i%100)) motor_grip(&m,m.grip==STREET ? TRACTION : STREET);
        m.page=i%3;
        motor_tune(&m,(int)((seed>>16)%15));
        step(&m,(int)(seed>>18) & ((i%7)?31:16383),16);
    }
    ltkb_decoder_init(&d);
    ltkb_feed(&d,0x11); ltkb_feed(&d,0x12);
    ltkb_take(&d,&k);
    assert(ltkb_held(&k,0x11) && ltkb_pressed(&k,0x12));
    ltkb_feed(&d,0x12); ltkb_feed(&d,0x92);
    ltkb_take(&d,&k);
    assert(ltkb_held(&k,0x11) && !ltkb_pressed(&k,0x12));
    assert(ltkb_released(&k,0x12));
    for (i=0;i<2;++i) assert(lt_stop(&psg[i],1,15));
    puts("Engine, dyno, tuning, keyboard and twin PSG checks passed.");
    return 0;
}
