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
        if (!m->shift && m->gear<GEARS && m->rpm>=m->redline-100) keys|=SHIFT_UP;
        motor_step(m,keys);
        if (!start && m->shaft) start=t;
        if (m->finished) {
            assert(start && m->elapsed==t-start+1 && m->shaft>=SIXTY_MPH);
            return m->elapsed;
        }
    }
    assert(0);
    return 0;
}

static void factory_times(void)
{
    /* Street times in factory slot order. The lightest vehicle can lose
       grip and actually take longer to reach 60 than a heavier one. */
    static const int ticks[][3]={
        {343,324,467}, {344,333,378}, {401,566,823}, {343,342,341},
        {343,340,393}, {1189,1727,2622}, {344,336,417}, {365,459,664}
    };
    Build b;
    Motor *m=&b.motor;
    int i, light, standard, heavy;
    char a[6],s[6],h[6];
    puts("Street              1000 kg  1400 kg  2000 kg");
    for (i=1;i<=SLOT_COUNT;i++) {
        factory_build(i,&b);
        assert(m->mass==STOCK_KG && m->grip==STREET);
        standard=pull(m);
        assert(m->best==standard);
        m->page=VEHICLE;
        while (m->mass>1000) motor_tune(m,0);
        assert(!m->best && m->last==standard);
        light=pull(m);
        while (m->mass<2000) motor_tune(m,1);
        assert(!m->best && m->last==light);
        heavy=pull(m);
        assert(light==ticks[i-1][0] && standard==ticks[i-1][1] && heavy==ticks[i-1][2]);
        track_time(light,a);
        track_time(standard,s);
        track_time(heavy,h);
        printf("%-16s    %s s  %s s  %s s\n",b.name,a,s,h);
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
    for (t=0;t<500 && !m->finished;t++) motor_step(m,GAS);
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

int main(void)
{
    factory_times();
    clock_checks();
    puts("Vehicle and 0-60 checks passed.");
    return 0;
}
