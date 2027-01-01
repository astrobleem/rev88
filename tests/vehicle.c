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
        if (!m->shift && m->gear<motor_gear_count(m) && m->rpm>=m->redline-100) keys|=SHIFT_UP;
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

/* Final drive tunes engine torque and mechanical coupling, never road
   position, tire speed, elapsed time units or visual wheel angle. */
static void final_drive_checks(void)
{
    Build a,b;
    Motor *tall=&a.motor,*shorter=&b.motor;
    int i, ratio, old, t;
    char text[5];

    factory_build(3,&a);
    assert(tall->final_drive==FINAL_DRIVE_STOCK);
    motor_stage(tall);
    tall->page=VEHICLE;
    tall->shaft=3283;
    tall->wheel=4400;
    tall->elapsed=47;
    tall->best=52;
    motor_tune(tall,2);
    assert(tall->final_drive==FINAL_DRIVE_STOCK-FINAL_DRIVE_STEP);
    assert(tall->shaft==3283 && tall->wheel==4400);
    assert(tall->elapsed<0 && !tall->best);
    old=tall->final_drive;
    motor_tune(tall,4);
    assert(tall->final_drive==old);
    for (i=0;i<200;i++) motor_tune(tall,2);
    assert(tall->final_drive==FINAL_DRIVE_MIN);
    for (i=0;i<200;i++) motor_tune(tall,3);
    assert(tall->final_drive==FINAL_DRIVE_MAX);
    motor_drive_text(FINAL_DRIVE_STOCK,text);
    assert(!strcmp(text,"4.08"));
    motor_drive_text(FINAL_DRIVE_MIN,text);
    assert(!strcmp(text,"2.48"));
    motor_drive_text(FINAL_DRIVE_MAX,text);
    assert(!strcmp(text,"5.52"));

    for (ratio=FINAL_DRIVE_MIN;ratio<=FINAL_DRIVE_MAX;ratio+=FINAL_DRIVE_STEP) {
        motor_stage(tall);
        tall->final_drive=ratio;
        tall->shaft=3283;
        tall->wheel=4400;
        track_step(tall,0);
        assert(motor_speed(tall)==60 && wheel_speed(tall)==80);
        tall->metric=1;
        assert(motor_speed(tall)==97 && wheel_speed(tall)==129);
        assert(!tall->finished);
        tall->shaft=3284;
        track_step(tall,3283);
        assert(tall->finished && tall->elapsed==2);
        tall->metric=0;
    }

    /* Modest torque avoids grip saturation for the first acceleration
       comparison. A shorter axle accelerates the tires and roller faster. */
    factory_build(3,&a);
    b=a;
    tall->final_drive=FINAL_DRIVE_MIN;
    shorter->final_drive=FINAL_DRIVE_MAX;
    motor_stage(tall);
    motor_stage(shorter);
    for (t=0;t<60;t++) {
        motor_step(tall,GAS);
        motor_step(shorter,GAS);
    }
    assert(shorter->shaft>tall->shaft);
    motor_stage(tall);
    motor_stage(shorter);
    tall->mass=shorter->mass=0;
    for (t=0;t<60;t++) {
        motor_step(tall,GAS);
        motor_step(shorter,GAS);
    }
    assert(shorter->shaft>tall->shaft && !tall->spin && !shorter->spin);

    /* Same actual road speed: a downshift is legal on the tall axle,
       but would cause a mechanical over-rev on the short axle. */
    factory_build(1,&a);
    b=a;
    motor_stage(tall);
    motor_stage(shorter);
    tall->final_drive=FINAL_DRIVE_MIN;
    shorter->final_drive=FINAL_DRIVE_MAX;
    tall->shaft=tall->wheel=shorter->shaft=shorter->wheel=10000;
    tall->gear=shorter->gear=6;
    motor_step(tall,SHIFT_DN|CLUTCH);
    motor_step(shorter,SHIFT_DN|CLUTCH);
    assert(tall->gear==5 && shorter->gear==6);

    /* Stress maximum boosted force and a short axle with traction,
       then verify the same real road threshold is used by the clock. */
    factory_build(4,&a);
    tall->torque=700;
    tall->psi=20;
    tall->mass=1000;
    tall->final_drive=FINAL_DRIVE_MAX;
    motor_grip(tall,TRACTION);
    assert(pull(tall)>0 && tall->wheel==tall->shaft && tall->best);
}

static void gearbox_checks(void)
{
    static const int counts[]={6,4,5,6,6,6,1};
    static const int shifts[]={8,12,4,5,9,6,3};
    Build a,b;
    Motor *m=&a.motor,*n=&b.motor;
    int k,i,t;
    factory_build(1,&a);
    for(k=BOX_STOCK;k<=GEARBOX_MAX;k++) {
        m->gearbox_type=k;
        motor_stage(m);
        assert(motor_gear_count(m)==counts[k]);
        motor_step(m,NEUTRAL|CLUTCH);
        assert(!m->gear && !m->shift);
        for(i=1;i<=counts[k];i++) {
            motor_step(m,SHIFT_UP|CLUTCH);
            assert(m->gear==i && m->shift==shifts[k]);
        }
        motor_step(m,SHIFT_UP|CLUTCH);
        assert(m->gear==counts[k]);
        motor_stage(m);
        m->final_drive=FINAL_DRIVE_STOCK;
        assert(pull(m)>0);
    }
    factory_build(3,&a);
    b=a;
    m->gearbox_type=BOX_STOCK;
    n->gearbox_type=BOX_MUSCLE;
    motor_stage(m); motor_stage(n);
    for(t=0;t<60;t++) {
        motor_step(m,GAS); motor_step(n,GAS);
    }
    assert(n->shaft>m->shaft);
    n->page=VEHICLE;
    n->shaft=3284; n->wheel=4500; n->best=80;
    motor_tune(n,5);
    assert(n->gearbox_type==BOX_RALLY && !n->gear && !n->shift);
    assert(n->shaft==3284 && n->wheel==4500 && !n->best);
    n->gearbox_type=BOX_MUSCLE;
    n->final_drive=FINAL_DRIVE_MAX;
    n->shaft=n->wheel=19000;
    n->gear=2;
    motor_step(n,SHIFT_DN|CLUTCH);
    assert(n->gear==2);
    n->final_drive=FINAL_DRIVE_STOCK;
    motor_step(n,SHIFT_DN|CLUTCH);
    assert(n->gear==2); /* native 16-bit unsigned saturation */
}

static void automatic_checks(void)
{
    Build a;
    Motor *m=&a.motor;
    int t, changed=0,prev=1;
    factory_build(1,&a);
    m->gearbox_type=BOX_AUTO;
    motor_stage(m);
    for(t=0;t<MAX_TIME && !m->finished;t++) {
        motor_step(m,GAS);
        if(m->gear!=prev) { assert(m->gear==prev+1); changed++; prev=m->gear; }
    }
    assert(m->finished && changed && m->gear>1);
    for(t=0;t<1200;t++) motor_step(m,BRAKE);
    assert(!m->shaft && m->gear==1);
    m->gear=5; m->shaft=m->wheel=4300;
    m->rpm=2200; m->auto_hold=m->shift=0; m->throttle=16;
    motor_step(m,GAS);
    assert(m->gear==4 && m->shift);
    motor_step(m,NEUTRAL);
    for(t=0;t<100;t++) motor_step(m,GAS);
    assert(!m->gear);
    motor_step(m,SHIFT_UP|GAS);
    assert(m->gear==1);
}

static void cvt_checks(void)
{
    Build a;
    Motor *m=&a.motor;
    int t,previous;
    factory_build(1,&a);
    m->gearbox_type=BOX_CVT;
    motor_stage(m);
    assert(m->cvt_ratio==CVT_MAX && motor_gear_count(m)==1);
    for(t=0;t<MAX_TIME && !m->finished;t++) {
        previous=m->cvt_ratio;
        motor_step(m,GAS);
        assert(m->gear==1 && !m->shift);
        assert(m->cvt_ratio>=CVT_MIN && m->cvt_ratio<=CVT_MAX);
        assert(m->cvt_ratio-previous>=-2 && m->cvt_ratio-previous<=1);
    }
    assert(m->finished && m->cvt_ratio<CVT_MAX);
    for(t=0;t<300;t++) motor_step(m,GAS);
    assert(m->rpm>4000 && m->gear==1);
    for(t=0;t<1200;t++) motor_step(m,BRAKE);
    assert(!m->shaft && m->cvt_ratio==CVT_MAX);
    motor_step(m,NEUTRAL);
    previous=m->cvt_ratio;
    for(t=0;t<100;t++) motor_step(m,GAS);
    assert(!m->gear && m->cvt_ratio==previous);
    motor_step(m,SHIFT_UP);
    assert(m->gear==1);
    motor_step(m,SHIFT_UP);
    assert(m->gear==1);
}

int main(void)
{
    factory_times();
    clock_checks();
    final_drive_checks();
    gearbox_checks();
    automatic_checks();
    cvt_checks();
    puts("Vehicle and 0-60 checks passed.");
    return 0;
}
