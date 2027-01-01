/* Road position is independent of wheelspin and elapsed-time records. */
#include <stdio.h>
#include <assert.h>
#include "motor.h"
int main(void)
{
    Motor m;
    unsigned i;
    unsigned long stop;
    motor_init(&m); motor_stage(&m);
    assert(!m.oval_pos && !m.oval_travel && !m.road_phase);
    m.shaft=0; m.wheel=19000;
    for(i=0;i<1000;i++) track_step(&m,0);
    assert(!m.oval_pos && !m.oval_travel && !m.road_phase);
    m.mass=0; m.shaft=19000;
    for(i=0;i<1000;i++) track_step(&m,m.shaft);
    assert(!m.oval_pos && !m.oval_travel && !m.road_phase);
    m.mass=1400; m.shaft=11016;
    for(i=0;i<256;i++) track_step(&m,m.shaft);
    assert(!m.oval_pos && !m.oval_travel);
    assert(m.road_phase==256UL*11016UL);
    /* Preserve every fraction at crawl speed, then cross both the old
       16-bit phase boundary and the 32-bit DOS accumulator wrap. */
    m.road_phase=0xffffffffUL;
    m.shaft=1;
    track_step(&m,1);
    assert((m.road_phase&0xffffffffUL)==0);
    m.oval_travel=0;
    m.road_phase=0xfffff000UL;
    m.shaft=19000;
    for(i=0;i<5000;i++) {
        unsigned long n=(unsigned long)(i+1)*19000UL;
        track_step(&m,m.shaft);
        assert(m.oval_pos==(n/44064UL)%64);
        assert(m.oval_travel==n%44064UL);
        assert((m.road_phase&0xffffffffUL)==((0xfffff000UL+n)&0xffffffffUL));
    }
    m.shaft=0;
    stop=m.road_phase;
    track_step(&m,1);
    assert(m.road_phase==stop);
    motor_stage(&m);
    assert(!m.oval_pos && !m.oval_travel && !m.road_phase);
    puts("Dashboard inset: 5,000 road ticks, 16-bit bounds, burnout/dyno stationary, stage reset PASS");
    return 0;
}
