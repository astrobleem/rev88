/* Run the same boundary checks under a host compiler and 16-bit Watcom. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "builds.h"

static void dimensions(const Motor *m,int each,int total,const char *liters)
{
    char s[6];
    assert(motor_cc(m,1)==each);
    assert(motor_cc(m,m->cylinders)==total);
    motor_liters(total,s);
    assert(!strcmp(s,liters));
}

static void geometry(void)
{
    Build b;
    Motor *m=&b.motor;
    int hp,nm,i;
    unsigned rev;
    factory_build(1,&b);
    dimensions(m,823,6581," 6.58");
    factory_build(2,&b);
    dimensions(m,500,2997," 3.00");
    factory_build(3,&b);
    dimensions(m,500,1998," 2.00");
    motor_measure(m);
    rev=curve_revision;
    hp=m->peak_hp;
    nm=m->peak_nm;
    m->page=VEHICLE;
    motor_tune(m,7);
    motor_measure(m);
    assert(curve_revision!=rev && m->peak_nm>nm && m->size_rpm>0);
    motor_tune(m,6);
    motor_tune(m,9);
    assert(m->size_nm>0 && m->size_rpm<0);
    motor_tune(m,8);
    motor_measure(m);
    assert(!m->bore && !m->stroke && !m->size_nm && !m->size_rpm);
    assert(hp==m->peak_hp && nm==m->peak_nm);
    for (i=0;i<100;i++) { motor_tune(m,6); motor_tune(m,8); }
    assert(motor_bore(m)==60 && motor_stroke(m)==50);
    dimensions(m,141,565," 0.57");
    for (i=0;i<100;i++) { motor_tune(m,7); motor_tune(m,9); }
    assert(motor_bore(m)==120 && motor_stroke(m)==120);
    m->q_best=900; m->best_trap=5000;
    motor_tune(m,7);
    motor_tune(m,9);
    assert(m->q_best==900 && m->best_trap==5000);
    m->page=0;
    for (i=0;i<24;i++) { motor_tune(m,1); motor_tune(m,3); }
    assert(!m->q_best && !m->best_trap && m->torque+m->size_nm==900);
    dimensions(m,1357,16286,"16.29");
    m->induction=1;
    m->psi=20;
    m->redline=8500;
    motor_measure(m);
    assert(m->peak_nm==1958 && m->peak_hp==1951);
    /* Force the 16-bit graph scaling path above 65535 / 31. */
    m->stroke=95;
    motor_geometry(m);
    motor_measure(m);
    assert(m->peak_hp>2114 && m->peak_nm==1958);
    m->stroke=120;
    motor_geometry(m);
    for (i=0;i<CONFIG_ROTARY;i++) motor_config_next(m);
    assert(m->config==CONFIG_ROTARY && !m->size_nm && !m->size_rpm);
    dimensions(m,654,1308," 1.31");
    m->page=VEHICLE;
    motor_tune(m,6); motor_tune(m,8);
    motor_config_next(m);
    assert(m->bore==120 && m->stroke==120 && m->size_nm==200);
    motor_step(m,RESET);
    dimensions(m,500,1998," 2.00");
}

static void dyno_setup(Build *b,int box,int axle)
{
    Motor *m=&b->motor;
    factory_build(2,b);
    m->mass=0;
    m->bore=m->stroke=120;
    m->torque=700;
    m->psi=20;
    m->lag=0;
    motor_geometry(m);
    m->gearbox_type=box;
    m->final_drive=axle;
    motor_stage(m);
}

/* The original signed product wraps only with 16-bit int. Check the
   fully spooled engine below the limiter, then accelerate from idle. */
static void dyno_torque(void)
{
    static const struct {
        int box, axle, rpm, shaft, load, ratio, delta;
    } cases[]={
        /* 1928 Nm reproduces the reported wrap. 1958 Nm is the peak. */
        {BOX_MUSCLE,408,4800,2226,1928,138,257},
        {BOX_CVT,   408,4800,2226,1928,138,257},
        {BOX_MUSCLE,408,3920,1818,1958,138,261},
        {BOX_CVT,   408,3920,1818,1958,138,261},
        /* Sweep across the signed limit at 244 * 134 and 244 * 135. */
        {BOX_CVT,   408,3920,1872,1958,134,253},
        {BOX_CVT,   408,3920,1858,1958,135,255},
        /* The nonstock axle path already scales with a long product. */
        {BOX_MUSCLE,248,3920,2991,1958,138,157},
        {BOX_CVT,   552,3920,1344,1958,138,353}
    };
    Build b;
    Motor *m=&b.motor;
    unsigned i;
    int t,prev,peak;
    for (i=0;i<sizeof(cases)/sizeof(cases[0]);i++) {
        dyno_setup(&b,cases[i].box,cases[i].axle);
        m->throttle=16;
        m->boost=40;
        m->rpm=cases[i].rpm;
        m->shaft=m->wheel=cases[i].shaft;
        /* The CVT raises reduction by one before applying torque. */
        if (cases[i].ratio<CVT_MAX) m->cvt_ratio=cases[i].ratio-1;
        assert(motor_curve(m,m->rpm,m->boost)==cases[i].load);
        motor_step(m,GAS);
        assert(m->gear==1 && motor_gear_ratio(m,1)==cases[i].ratio);
        if (m->shaft-cases[i].shaft!=cases[i].delta) {
            printf("%s at %d rpm: shaft delta %d, expected %d\n",
                   motor_gearbox_name(m),cases[i].rpm,m->shaft-cases[i].shaft,
                   cases[i].delta);
            fflush(stdout);
        }
        assert(m->shaft-cases[i].shaft==cases[i].delta);
        assert(m->wheel==m->shaft && !m->distance && !m->quarter);
    }
    /* With the wrap, both boxes oscillate below 60 mph indefinitely. */
    for (i=0;i<2;i++) {
        dyno_setup(&b,i ? BOX_CVT : BOX_MUSCLE,FINAL_DRIVE_STOCK);
        peak=0;
        for (t=0;t<23;t++) {
            prev=m->shaft;
            motor_step(m,GAS);
            assert(m->shaft>=prev);
            if (m->nm>peak) peak=m->nm;
        }
        assert(peak==1958 && !m->distance && !m->quarter);
        if (i) assert(m->finished && m->cvt_ratio<CVT_MAX);
        else assert(m->shaft==3246 && !m->finished);
    }
    puts("High-torque dyno checks passed for 4WIDE and CVT.");
}

static void travel(Motor *m,int speed,int n)
{
    while (n--) {
        int before=m->shaft;
        m->shaft=speed;
        track_step(m,before);
    }
}

static void clocks(void)
{
    Motor m;
    motor_init(&m);
    motor_stage(&m);
    m.wheel=ROAD_MAX;
    travel(&m,0,500);
    assert(!m.quarter && !m.distance);
    /* 100 km/h, 402.336 m, first crossing at 869.04576 ticks. */
    travel(&m,3400,825);
    assert(!m.trap_start && m.elapsed==1 && m.finished);
    travel(&m,3400,44);
    assert(m.trap_start && m.distance==2954600UL && !m.trap);
    travel(&m,3400,1);
    assert(m.quarter==870 && m.trap==3400 && m.q_best==870);
    assert(road_speed(m.trap,0)==62 && road_speed(m.trap,1)==100);
    travel(&m,9000,50);
    travel(&m,0,1);
    assert(m.quarter==870 && m.trap==3400);
    /* A quarter can finish before 60. Stopping early cancels a run. */
    travel(&m,2000,32);
    assert(m.q_last==870 && m.last_trap==3400);
    travel(&m,0,1);
    assert(!m.quarter && !m.distance && !m.trap_start);
    travel(&m,2000,1478);
    assert(m.quarter==1478 && m.trap==2000 && !m.finished);
    assert(m.q_best==870 && m.best_trap==3400);
    travel(&m,4000,1);
    assert(m.finished && m.elapsed==1479 && m.quarter==1478);
    motor_stage(&m);
    assert(m.q_last==1478 && m.last_trap==2000 && !m.trap);
    /* 20 ticks at 3600, then 75738 units at 6000 inside the trap.
       The average must include both speeds, including the partial tick. */
    m.distance=2807018UL;
    m.quarter=700;
    m.shaft=3600;
    travel(&m,3600,20);
    travel(&m,6000,13);
    assert(m.quarter==733 && m.trap==4529 && m.q_best==733);
    assert(m.best_trap==m.trap);
    m.metric=1;
    m.page=1;
    motor_tune(&m,2);
    assert(m.q_best==733 && m.trap);
    m.page=VEHICLE;
    motor_tune(&m,7);
    assert(m.quarter<0 && !m.trap && !m.q_best && !m.best_trap);
    assert(m.q_last==733 && m.last_trap==4529);
    travel(&m,19000,200);
    assert(!m.distance && !m.q_best);
    travel(&m,0,1);
    travel(&m,19000,156);
    assert(m.q_best==156 && m.trap>=18995 && m.trap<=ROAD_MAX);
    motor_step(&m,IGNITE);
    assert(m.q_last==156 && m.q_best==156 && !m.distance);
    motor_stage(&m);
    travel(&m,100,MAX_TIME+1);
    assert(m.quarter<0 && !m.trap);
    motor_stage(&m);
    m.mass=0;
    travel(&m,6000,900);
    assert(!m.quarter && !m.distance && !m.trap);
}

static int launch(int box,int tuned)
{
    Build b;
    Motor *m=&b.motor;
    int i,n,started=0;
    unsigned long sum=0;
    char sixty[6],et[6];
    factory_build(3,&b);
    m->page=VEHICLE;
    while (m->gearbox_type<box) motor_tune(m,5);
    if (tuned) {
        for (i=0;i<4;i++) motor_tune(m,7);
        for (i=0;i<6;i++) motor_tune(m,9);
        dimensions(m,585,2341," 2.34");
    }
    motor_grip(m,TRACTION);
    motor_stage(m);
    motor_measure(m);
    m->ticks=65500U;
    for (n=1;n<MAX_TIME;n++) {
        int keys=GAS;
        if (!box && !m->shift && m->rpm>=m->redline-100) keys|=SHIFT_UP;
        motor_step(m,keys);
        if (!started && m->shaft) started=n;
        sum+=(unsigned)m->shaft;
        if (sum>=2954756UL) break;
        assert(!m->trap && !m->q_best);
    }
    assert(started && m->trap && m->finished && m->quarter==n-started+1);
    assert(m->q_best==m->quarter && m->best_trap==m->trap);
    track_time(m->best,sixty);
    track_time(m->quarter,et);
    printf("Twin Cam %s %dx%d mm, %d cc, %d hp / %d Nm, 0-60 %s, 1/4 %s at %d mph\n",
           motor_gearbox_name(m),motor_bore(m),motor_stroke(m),motor_cc(m,4),
           m->peak_hp,m->peak_nm,sixty,et,road_speed(m->trap,0));
    return m->quarter;
}

int main(void)
{
    int stock;
    geometry();
    dyno_torque();
    clocks();
    stock=launch(BOX_AUTO,0);
    assert(launch(BOX_AUTO,1)<stock);
    launch(BOX_STOCK,0);
    launch(BOX_CVT,0);
    puts("Geometry, quarter-mile timing and trap speed passed.");
    return 0;
}
