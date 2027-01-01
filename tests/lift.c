/* Synthetic high-speed contact cases; no real-world vehicle prediction. */
#include "motor.h"
#include <assert.h>
#include <stdio.h>

static void at(Motor *m,int mass,int v)
{
    motor_init(m);
    motor_stage(m);
    m->mass=mass;
    m->gear=0;
    m->shaft=m->wheel=v*122;
}
int main(void)
{
    Motor a,b;
    int i,lo,hi,ground,air,previous,max_gap=0,flight=0,braking=0;
    /* Brake lift is a signed spring. Only the body moves at normal
       speeds, and the tail settles again before the next pull. */
    at(&a,1400,40);
    for (i=0;i<20;i++) {
        motor_step(&a,BRAKE);
        assert(a.brake && !a.clearance && !a.air_ticks);
        if (a.squat<braking) braking=a.squat;
    }
    assert(braking<=-112 && braking>=-160);
    for (i=0;i<48;i++) motor_step(&a,0);
    assert(!a.brake && !a.squat && !a.heave && a.shaft);
    for (i=0;i<300;i++) motor_step(&a,BRAKE);
    assert(!a.shaft && !a.squat && !a.heave && a.brake);
    at(&a,1400,134);
    motor_step(&a,0);
    assert(a.lift==AERO_LIFT && !a.clearance && a.squat<0);
    at(&a,1400,135);
    assert(motor_speed(&a)>300);
    motor_step(&a,0);
    assert(a.lift==AERO_AIR && !a.spin && !a.tc);
    air=motor_speed(&a);
    at(&b,3000,155);
    motor_step(&b,0);
    assert(b.lift!=AERO_AIR); /* not every car lifts */
    at(&a,500,96);
    motor_step(&a,0);
    assert(a.lift==AERO_AIR); /* a lighter body unloads earlier */
    at(&a,1400,135);
    b=a;
    motor_step(&a,BRAKE);
    motor_step(&b,0);
    assert(a.lift==AERO_AIR && a.shaft==b.shaft);
    assert(a.wheel<b.wheel && !a.spin);
    at(&a,1400,134);
    a.lift=AERO_AIR;
    motor_step(&a,0);
    assert(a.lift==AERO_AIR); /* hysteresis */
    a.shaft=130*122;
    motor_step(&a,0);
    assert(a.lift==AERO_LIFT && a.wheel>=a.shaft);
    at(&a,1400,135);
    a.lift=AERO_AIR;
    a.gear=1;
    a.wheel=0;
    a.rpm=4000;
    a.throttle=16;
    previous=a.shaft;
    for(i=0;i<70;i++) {
        motor_step(&a,GAS);
        assert(a.shaft<=previous+20 && a.shaft>=previous-40);
        assert(a.rpm<=a.redline);
        previous=a.shaft;
    }
    assert(a.lift!=AERO_AIR);
    ground=motor_speed(&a);
    at(&a,0,150);
    motor_step(&a,GAS);
    assert(!a.lift && a.wheel==a.shaft); /* dyno unaffected */
    at(&a,1400,120);
    b=a;
    motor_step(&a,BRAKE);
    motor_step(&b,0);
    lo=b.shaft-a.shaft;
    at(&a,1400,40);
    b=a;
    motor_step(&a,BRAKE);
    motor_step(&b,0);
    hi=b.shaft-a.shaft;
    assert(lo>0 && lo<hi && hi==22);
    at(&a,1400,135);
    a.lift=AERO_AIR;
    a.wheel=1000;
    motor_grip(&a,TRACTION);
    assert(a.wheel==1000);
    motor_stage(&a);
    assert(a.lift==AERO_GROUND && !a.clearance && !a.air_ticks && !a.squat);
    /* Actual acceleration, not a synthetic speed assignment: reach
       takeoff on a high-output 1200 kg automatic in about a minute. */
    motor_init(&a);
    motor_stage(&a);
    a.mass=1200; a.torque=700; a.redline=8500; a.cylinders=12;
    a.induction=2; a.psi=20; a.gearbox_type=BOX_AUTO;
    a.final_drive=476; a.grip=TRACTION;
    for (i=0;i<5000 && a.lift!=AERO_AIR;i++) {
        assert(!a.clearance && !a.air_ticks);
        motor_step(&a,GAS);
        if (a.lift==AERO_LIFT && motor_speed(&a)>240)
            assert(a.squat<=-32 && !a.clearance);
    }
    assert(a.lift==AERO_AIR && motor_speed(&a)==283 && i==3380);
    assert(a.clearance==1 && a.air_ticks==1 && a.squat<0);
    printf("Actual tuned run reached AIR in %d ticks at %d mph.\n",i,motor_speed(&a));
    b=a;
    b.page=VEHICLE;
    for (i=0;i<20 && b.mass;i++) motor_tune(&b,0);
    assert(!b.mass && !b.clearance && !b.air_ticks && !b.squat && !b.lift);
    while (a.lift==AERO_AIR && flight<99) {
        assert(!a.spin && !a.smoke && !a.tc && a.squat<0);
        assert(a.clearance>0 && a.clearance<=8);
        if (a.clearance>max_gap) max_gap=a.clearance;
        previous=a.clearance;
        motor_step(&a,++flight<24 ? GAS : BRAKE);
        assert(a.clearance>=previous-1 && a.clearance<=previous+1);
    }
    assert(max_gap==8 && flight==43 && a.lift==AERO_LIFT);
    assert(!a.clearance && !a.air_ticks && a.heave>0);
    for (i=0;i<800;i++) motor_step(&a,BRAKE);
    assert(!a.shaft && !a.wheel && !a.lift && !a.squat && !a.heave);
    printf("Takeoff, free tire and landing passed (%d AIR ticks, %d rows).\n",flight,max_gap);
    printf("Lift contact: AIR %d mph; recovered %d mph; partly unloaded brake %d vs %d.\n",air,ground,lo,hi);
    return 0;
}
