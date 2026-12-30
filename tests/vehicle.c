#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "builds.h"

/* Always stage at idle. The single has to shift into second. */
static int pull(Motor *m)
{
    int t, start=0;
    motor_stage(m);
    for (t=1;t<=MAX_TIME;t++) {
        int keys=GAS;
        if (!m->shift && m->rpm>=m->redline-100) keys|=SHIFT_UP;
        motor_step(m,keys);
        if (!start && m->shaft) start=t;
        if (m->finished) {
            assert(start && m->elapsed==t-start+1 && m->shaft>=3284);
            return m->elapsed;
        }
    }
    assert(0);
    return 0;
}

static void factory_times(void)
{
    Build b;
    Motor *m=&b.motor;
    int i, light, standard, heavy;
    char s[6];
    for (i=1;i<=SLOT_COUNT;i++) {
        factory_build(i,&b);
        assert(m->mass==STOCK_KG);
        standard=pull(m);
        assert(m->best==standard);
        track_time(standard,s);
        printf("%-16s  %s s\n",b.name,s);
        m->page=VEHICLE;
        while (m->mass>1000) motor_tune(m,0);
        assert(!m->best && m->last==standard);
        light=pull(m);
        while (m->mass<2000) motor_tune(m,1);
        heavy=pull(m);
        assert(light<standard && standard<heavy);
        if (i==4) assert(standard==149 && light==107 && heavy==213);
        while (m->mass<3000) motor_tune(m,1);
        motor_tune(m,1);
        assert(m->mass==3000);
        while (m->mass) motor_tune(m,0);
        motor_tune(m,0);
        assert(m->mass==0);
        motor_tune(m,1);
        assert(m->mass==500);
    }
}

static void clock_checks(void)
{
    Build b;
    Motor *m=&b.motor;
    int t, first;
    char s[6];
    factory_build(4,&b);
    motor_stage(m);
    for (t=0;t<100;++t) motor_step(m,CLUTCH|GAS);
    assert(m->rpm>4000 && !m->shaft && !m->elapsed);
    first=pull(m);
    for (t=0;t<50;t++) motor_step(m,GAS);
    assert(m->elapsed==first && m->best==first);
    motor_stage(m);
    assert(m->last==first && !m->elapsed && m->best==first);
    for (t=0;t<50;t++) motor_step(m,GAS);
    for (t=0;t<20;t++) motor_step(m,CLUTCH|GAS);
    assert(m->elapsed==70);
    m->metric=1;
    for (t=0;t<250 && !m->finished;t++) motor_step(m,GAS);
    assert(m->finished && m->elapsed>first && m->best==first);
    for (t=0;t<200;t++) motor_step(m,BRAKE);
    assert(!m->shaft && m->finished);
    for (t=0;t<50;t++) motor_step(m,GAS);
    assert(!m->finished && m->elapsed==50);
    m->page=1;
    motor_tune(m,2);
    assert(m->best==first && m->elapsed==50);
    m->page=VEHICLE;
    motor_tune(m,1);
    assert(!m->best && m->elapsed<0);
    for (t=0;t<200;t++) motor_step(m,GAS);
    assert(!m->finished && !m->best);
    motor_stage(m);
    m->metric=0;
    m->shaft=3283;
    track_step(m,0);
    assert(motor_speed(m)==60 && !m->finished);
    m->shaft++;
    track_step(m,3283);
    assert(m->finished && m->elapsed==2);
    motor_stage(m);
    m->elapsed=MAX_TIME;
    m->shaft=100;
    track_step(m,99);
    assert(m->elapsed<0);
    track_time(MAX_TIME,s);
    assert(!strcmp(s,"99.98"));
    track_time(1,s);
    assert(!strcmp(s," 0.02"));
    track_time(0,s);
    assert(!strcmp(s,"--.--"));
}

static void oval(void)
{
    Motor a, b;
    int t, higher=0, lower=0;
    motor_init(&a);
    a.oval=1;
    a.shaft=3672; /* 30 m/s, one lap in exactly 768 ticks. */
    for (t=0;t<768;t++) {
        track_step(&a,3672);
        assert(a.position>=0 && a.position<256 && a.level>=0 && a.level<=7);
        if (track_hz(&a,1595)>1595) higher=1;
        if (track_hz(&a,1595)<1595) lower=1;
    }
    assert(a.lap==2 && !a.travel && !a.position && higher && lower);
    a.mic=0;
    for (t=0;t<768;t++) {
        track_step(&a,3672);
        assert(a.pitch_scale==128 && !a.level);
    }
    assert(a.lap==3);
    motor_stage(&a);
    b=a;
    b.mic=1;
    for (t=0;t<1100;t++) {
        int keys=GAS | ((t==340 || t==580) ? SHIFT_UP : 0);
        motor_step(&a,keys);
        motor_step(&b,keys);
        assert(a.rpm==b.rpm && a.shaft==b.shaft && a.position==b.position);
        assert(a.best==b.best && a.hp==b.hp && a.muted==b.muted);
    }
    assert(a.lap>=2 && a.best);
    b.oval=0;
    t=b.position;
    motor_step(&b,GAS);
    assert(b.position==t && !b.level && b.pitch_scale==128);
}

int main(void)
{
    factory_times();
    clock_checks();
    oval();
    puts("Vehicle, 0-60 and oval checks passed.");
    return 0;
}
