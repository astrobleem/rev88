/* Road position is independent of wheelspin and elapsed-time records. */
#include <stdio.h>
#include <assert.h>
#include "motor.h"
int main(void)
{
    Motor m;
    unsigned i;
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
    assert(m.road_phase);
    m.road_phase=65535U;
    m.shaft=19000;
    for(i=0;i<5000;i++) {
        unsigned long n=(unsigned long)(i+1)*19000UL;
        track_step(&m,m.shaft);
        assert(m.oval_pos==(n/44064UL)%64);
        assert(m.oval_travel==n%44064UL);
        assert(m.road_phase==(unsigned short)(65535U+(i+1)*356U));
    }
    m.shaft=0;
    i=m.road_phase;
    track_step(&m,1);
    assert(m.road_phase==i);
    motor_stage(&m);
    assert(!m.oval_pos && !m.oval_travel && !m.road_phase);
    puts("Dashboard inset: 5,000 road ticks, 16-bit bounds, burnout/dyno stationary, stage reset PASS");
    return 0;
}
