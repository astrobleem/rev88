/* Native visual/timing witness: the original panel/pipe renderer,
   fixed wheel and injected road speeds; no special production mode. */
#include <stdio.h>
#include <time.h>
#include <i86.h>
#include "motor.h"

static Motor m;
volatile int card_type; /* no optional audio card in visual witness */
static void render(int speed,int frames,int wait)
{
    int i;
    m.shaft=speed;
    for (i=0;i<frames;i++) {
        m.ticks+=3;
        track_step(&m,m.shaft);
        pipe_draw(&m);
        if (wait) delay(wait);
    }
}
int main(void)
{
    clock_t start,still,rolling;
    motor_init(&m);
    motor_stage(&m);
    m.state=OFF;
    m.rpm=4500;
    m.wheel=18000;
    m.gear=5;
    if (!panel_open(0)) return 2;
    render(0,1,0);
    start=clock();
    render(0,120,0);
    still=clock()-start;
    start=clock();
    render(5000,120,0);
    rolling=clock()-start;
#ifdef ROAD_LIFT
    render(0,26,60);
    m.brake=1;
    m.squat=-128;
    render(6000,20,60);
    m.brake=0;
    m.lift=AERO_LIFT;
    m.squat=-64;
    render(15000,26,60);
    m.lift=AERO_AIR;
    m.squat=-112;
    for (m.clearance=1;m.clearance<8;m.clearance++) render(16600,1,60);
    render(16600,12,60);
    for (;m.clearance;m.clearance--) render(16600,1,60);
    m.squat=-32;
    m.lift=AERO_LIFT;
    render(15300,26,60);
#endif
    panel_close();
    printf("still=%lu rolling=%lu CLOCKS_PER_SEC=%lu\n",
           (unsigned long)still,(unsigned long)rolling,(unsigned long)CLOCKS_PER_SEC);
    return 0;
}
