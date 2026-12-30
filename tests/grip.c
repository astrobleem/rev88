/* Tire grip, driven-wheel angle and simultaneous pedal input at 60 Hz. */
#include <assert.h>
#include <stdio.h>
#include "builds.h"

static int gas(const Motor *m)
{
    int shift=!m->shift && m->gear<GEARS && m->rpm>=m->redline-100;
    return shift ? GAS|SHIFT_UP : GAS;
}

static void launch(void)
{
    Build b;
    Motor *street=&b.motor, tc;
    int i;
    factory_build(4,&b);
    assert(street->grip==STREET);
    tc=*street;
    motor_grip(&tc,TRACTION);
    motor_stage(street);
    motor_stage(&tc);
    for (i=1;i<=342;i++) {
        motor_step(street,gas(street));
        motor_step(&tc,gas(&tc));
        assert(!street->tc && !tc.spin && !tc.smoke && tc.wheel==tc.shaft);
        assert(street->wheel>=street->shaft);
        if (i==10) {
            assert(street->spin && tc.tc && tc.nm<street->nm);
            assert(street->wheel>tc.shaft && tc.shaft>street->shaft);
        }
        if (i==60) {
            assert(wheel_speed(street)>60 && motor_speed(street)<20);
            assert(!street->finished && street->elapsed==60);
        }
        if (i==284) assert(tc.finished && !street->finished);
    }
    assert(street->finished && street->best==342 && tc.best==284);
    motor_grip(&tc,TRACTION);
    assert(tc.best==284);
    motor_grip(&tc,STREET);
    assert(!tc.best && tc.last==284 && tc.elapsed==-1 && !tc.tc);

    /* No torque cut or wheelspin on a weak engine, even at full gas. */
    factory_build(6,&b);
    tc=*street;
    motor_grip(&tc,TRACTION);
    motor_stage(street);
    motor_stage(&tc);
    for (i=0;i<240;i++) {
        int keys=i<60 ? GAS|BRAKE : GAS;
        motor_step(street,keys);
        motor_step(&tc,keys);
        assert(street->wheel==street->shaft && !street->spin && !tc.tc);
        assert(street->shaft==tc.shaft && street->nm==tc.nm);
        assert(!street->smoke && !tc.smoke);
        if (i<60) assert(!street->shaft && !street->elapsed);
    }
    assert(street->shaft && street->elapsed==tc.elapsed);
}

static void pedals(void)
{
    Build b;
    Motor *m=&b.motor;
    long turn=0;
    int i,phase,limited=0,fast=0;
    factory_build(4,&b);
    motor_stage(m);
    for (i=0;i<180;i++) {
        motor_step(m,GAS|BRAKE);
        assert(m->brake && !m->shaft && !motor_speed(m));
        assert(!m->elapsed && !m->finished && !m->best);
        assert(m->rpm<=m->redline && (long)m->wheel*110/64<=m->redline);
        if (m->limiting && m->cut && m->rpm==m->redline) limited=1;
        if (wheel_speed(m)>=60) fast=1;
        /* A 4.08:1 final drive needs 60 * 60 * 4.08 RPM-ticks per turn. */
        turn+=m->wheel;
        assert(m->wheel_travel==turn%14688L);
        phase=(int)((turn%14688L)*256/14688L);
        assert(m->wheel_phase>=phase && m->wheel_phase<=phase+1 && m->wheel_phase<256);
    }
    assert(fast && limited && m->spin && m->smoke==240);
    m->metric=1;
    assert(!motor_speed(m) && wheel_speed(m)==(m->wheel+17)/34);

    /* Release the brake. Start timing on motion, even while sliding. */
    for (i=1;i<=60;i++) {
        motor_step(m,GAS);
        assert(!m->brake && m->spin && m->shaft && m->elapsed==i);
    }
    for (i=0;i<100;i++) motor_step(m,0);
    assert(!m->spin && !m->smoke && m->wheel==m->shaft && !m->limiting);
    /* With road speed, braking overrides gas and cancels the latch. */
    motor_step(m,HOLD);
    assert(m->hold);
    motor_step(m,GAS|BRAKE);
    assert(!m->hold && m->shaft && m->throttle<4);
    for (i=0;i<100;i++) motor_step(m,BRAKE);
    assert(!m->wheel && !m->shaft && !m->elapsed);

    motor_stage(m);
    assert(!m->wheel_phase && !m->wheel_travel);
    for (i=0;i<60;i++) motor_step(m,GAS|BRAKE);
    assert(m->spin);
    motor_grip(m,TRACTION);
    assert(!m->wheel && !m->spin);
    for (i=0;i<60;i++) motor_step(m,GAS|BRAKE);
    assert(m->tc && !m->shaft && !m->wheel && !m->spin);
    motor_step(m,GAS);
    assert(m->shaft && m->shaft==m->wheel && m->elapsed==1);
}

static void limits(void)
{
    Motor m;
    int i;
    motor_init(&m);
    motor_stage(&m);
    /* Cross both edges of the slip indicator's hysteresis. In neutral
       the tire coasts down by 3 * mass / 64 on each sampled tick. */
    m.gear=0;
    m.wheel=109+3*m.mass/64;
    motor_step(&m,GAS|BRAKE);
    assert(!m.spin);
    m.wheel=110+3*m.mass/64;
    motor_step(&m,GAS|BRAKE);
    assert(m.spin);
    m.wheel=55+3*m.mass/64;
    motor_step(&m,GAS|BRAKE);
    assert(m.spin);
    m.wheel=54+3*m.mass/64;
    motor_step(&m,GAS|BRAKE);
    assert(!m.spin);

    /* The largest phase sum exceeds INT_MAX on a 16-bit target. */
    motor_stage(&m);
    m.gear=0;
    m.shaft=m.wheel=19000;
    m.wheel_travel=14687;
    motor_step(&m,0);
    assert(m.wheel_travel==(m.wheel+14687L)%14688L);

    motor_stage(&m);
    m.mass=500;
    m.torque=700;
    m.induction=2;
    m.psi=20;
    m.redline=8500;
    m.soft=1;
    for (i=0;i<180;i++) motor_step(&m,GAS|BRAKE);
    assert(m.spin && m.limiting && !m.cut && m.rpm==m.redline);
    assert(!m.shaft && !m.elapsed);
    motor_stage(&m);
    for (i=0;i<120;i++) motor_step(&m,GAS|NEUTRAL);
    assert(m.limiting && !m.wheel_phase && !m.wheel && !m.spin && !m.smoke);

    /* The unloaded bench has no tire load or simultaneous-pedal hold. */
    m.mass=0;
    motor_stage(&m);
    for (i=0;i<60;i++) motor_step(&m,GAS|BRAKE);
    assert(!m.throttle && !m.wheel);
    for (i=0;i<60;i++) motor_step(&m,GAS);
    assert(!m.spin && !m.tc && !m.smoke && m.wheel && m.wheel==m.shaft);
}

static void smoke(void)
{
    Build b;
    Motor *m=&b.motor;
    int i,prev=0;
    factory_build(4,&b);
    motor_stage(m);
    m->ticks=65510U;
    for (i=0;i<120;i++) {
        motor_step(m,GAS|BRAKE);
        assert(m->smoke>=prev && m->smoke<=prev+4 && m->smoke<=240);
        prev=m->smoke;
        if (i==20) assert(prev>0 && prev<120);
    }
    assert(prev==240 && !m->elapsed && m->flame);
    motor_grip(m,TRACTION);
    assert(m->smoke==prev && !m->wheel);
    for (i=0;i<80;i++) {
        motor_step(m,GAS|BRAKE);
        assert(!m->wheel && !m->spin && m->smoke==prev-3);
        prev=m->smoke;
    }
    assert(!m->smoke && !m->flame && !m->elapsed);
    motor_grip(m,STREET);
    for (i=0;i<28;i++) motor_step(m,GAS|BRAKE);
    assert(m->smoke>0);
    motor_stage(m);
    assert(!m->smoke);
    m->gear=0;
    m->wheel=350;
    motor_step(m,0);
    assert(m->spin && !m->smoke);
}

static void roller(void)
{
    Build b;
    int i;
    Motor *m=&b.motor;
    factory_build(4,&b);
    motor_stage(m);
    for (i=0;i<130;i++) motor_step(m,GAS|BRAKE);
    assert(m->smoke && m->spin && m->squat);
    m->page=VEHICLE;
    for (i=0;i<30 && m->mass;i++) motor_tune(m,0);
    assert(!m->mass && !m->smoke && !m->spin && !m->squat && !m->wheel);
    for (i=0;i<120;i++) {
        motor_step(m,GAS);
        assert(m->wheel==m->shaft && !m->spin && !m->smoke && !m->tc);
        assert(!m->squat && !m->heave);
    }
    assert(m->wheel>0 && m->flame);
    motor_tune(m,1);
    assert(m->mass==500 && !m->smoke);
}

static void suspension(void)
{
    Build b;
    Motor *m=&b.motor;
    int i,peak=0,phase=0;
    factory_build(4,&b);
    assert(motor_puff(m)<0);
    motor_stage(m);
    for (i=0;i<24;i++) {
        int t=motor_puff(m);
        assert(t>=0 && t<8 && !m->squat && !m->heave);
        phase|=1<<t;
        motor_step(m,0);
    }
    assert(phase==255);
    for (i=0;i<120;i++) {
        motor_step(m,GAS|BRAKE);
        assert(m->squat>=0 && m->squat<=160 && motor_puff(m)<0);
        if (m->squat>peak) peak=m->squat;
    }
    assert(peak>=80 && peak>m->squat && m->squat>32);
    motor_grip(m,TRACTION);
    for (i=0;i<48;i++) motor_step(m,GAS|BRAKE);
    assert(!m->squat && !m->heave && motor_puff(m)<0);
    for (i=0;i<30;i++) motor_step(m,GAS);
    assert(m->squat && m->shaft);
    for (i=0;i<120;i++) motor_step(m,CLUTCH);
    assert(!m->squat && !m->heave && motor_puff(m)>=0);
    motor_step(m,IGNITE);
    assert(motor_puff(m)<0);
    motor_step(m,IGNITE);
    assert(motor_puff(m)<0);
}

int main(void)
{
    launch();
    pedals();
    limits();
    smoke();
    suspension();
    roller();
    puts("Street tires, traction control, wheel angle, smoke and pedal checks passed.");
    return 0;
}
