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
    int i,lo,hi,ground,air,previous;
    at(&a,1400,134);
    motor_step(&a,0);
    assert(a.lift==AERO_LIFT);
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
    assert(a.lift==AERO_GROUND);
    /* Actual acceleration, not a synthetic speed assignment: reach
       takeoff on a high-output 1200 kg automatic in about a minute. */
    motor_init(&a);
    motor_stage(&a);
    a.mass=1200; a.torque=700; a.redline=8500; a.cylinders=12;
    a.induction=2; a.psi=20; a.gearbox_type=BOX_AUTO;
    a.final_drive=476; a.grip=TRACTION;
    for (i=0;i<5000 && a.lift!=AERO_AIR;i++) motor_step(&a,GAS);
    assert(a.lift==AERO_AIR && motor_speed(&a)>280 && i<5000);
    printf("Actual tuned run: %d ticks to AIR at %d mph.\n",i,motor_speed(&a));
    printf("Lift contact: AIR %d mph; recovered %d mph; partly unloaded brake %d vs %d.\n",air,ground,lo,hi);
    return 0;
}
