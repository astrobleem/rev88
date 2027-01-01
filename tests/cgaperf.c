/* Repeatable DOS draw workloads. No timer hook, key repeat or sound.
   Report total DOS clock ticks per pass. Run with a fixed CPU budget. */
#include <stdio.h>
#include <time.h>
#include "builds.h"
#include "pcgfx.h"

volatile int card_type;
static Build b;
static long pass(int scene)
{
    int i,j;
    long start;
    Motor *m=&b.motor;
    factory_build(4,&b);
    motor_stage(m);
    m->grip=TRACTION;
    m->gearbox_type=BOX_AUTO;
    if (scene==2) {
        m->grip=STREET;
        for (i=0;i<120;i++) motor_step(m,GAS|BRAKE);
    }
    if (scene==0) panel_draw(m);
    else pipe_draw(m);
    start=clock();
    for (i=0;i<120;i++) {
        for (j=0;j<3;j++) motor_step(m,scene==2 ? GAS|BRAKE : GAS);
        if (scene==0) panel_draw(m);
        else pipe_draw(m);
    }
    return clock()-start;
}
int main(void)
{
    long dash,road,smoke;
    if (!panel_open(CGA)) return 2;
    dash=pass(0);
    road=pass(1);
    smoke=pass(2);
    panel_close();
    printf("CGA clocks per 120 draws (%lu ticks/s)\n",(unsigned long)CLOCKS_PER_SEC);
    printf("dash %ld road %ld smoke %ld\n",dash,road,smoke);
    return 0;
}
