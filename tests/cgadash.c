/* Compare the packed REVGA dashboard to the portable painter with
   full redraws. Sweep both halves of the tachometer and stress digit
   widths, unit changes and transitions between the two views. */
#include <stdio.h>
#include <dos.h>
#include <string.h>
#include <assert.h>
#include "builds.h"
#include "pcgfx.h"
volatile int card_type;
static Build b;
static FILE *f;
static int count;

static void draw(int view)
{
    static unsigned char block[800];
    const unsigned char __far *vram=MK_FP(0xb800,0);
    int y;
    if (view) pipe_draw(&b.motor);
    else panel_draw(&b.motor);
    for (y=0;y<200;y++) {
        _fmemcpy(block+80*(y%10),vram+(y&1)*8192U+(y>>1)*80,80);
        if (y%10==9) assert(fwrite(block,1,sizeof(block),f)==sizeof(block));
    }
    ++count;
}

int main(int argc,char **argv)
{
    Motor *m=&b.motor;
    int i;
    static const int nums[] = {
        0,1,10,11,19,20,99,100,109,110,999,1000,1010,1009,1099,1100,
        1101,1299,1300,990,90,9,0,4,0,99,100,101,999,1001,2001,2000
    };
    if (argc!=2 || (f=fopen(argv[1],"wb"))==NULL) return 1;
    if (!panel_open(CGA)) return 2;
    factory_build(4,&b);
    motor_stage(m);
    motor_measure(m);
    for (i=0;i<=342;i++) {
        m->rpm=(i<=170 ? i : (342-i)%171)*50;
        m->hp=nums[i%32];
        m->nm=nums[31-(i%32)];
        m->throttle=i%17;
        m->boost=i%31;
        m->shaft=41*i;
        m->wheel=47*i;
        m->gearbox_type=(i/30)%7;
        m->gear=(i/5)%(motor_gear_count(m)+1);
        m->page=(i>4 && i%127<100) ? VEHICLE : i%2;
        m->elapsed=i%31==0 ? -1 : (i*19U)%6000;
        m->finished=i%29==0;
        m->last=600+i;
        m->best=400-i;
        m->quarter=i%27==0 ? -1 : (i*17U)%6000;
        m->q_last=i%15 ? 772+i : 0;
        m->q_best=i%3 ? 660-i : 0;
        m->trap=i%37==0 ? ROAD_MAX : 0;
        m->last_trap=m->q_last ? 25*i : 0;
        m->best_trap=m->q_best ? 9100-i : 0;
        m->config=i%30<4 ? CONFIG_ROTARY : CONFIG_LEGACY;
        m->cylinders=m->config==CONFIG_ROTARY ? 2 : i%12+1;
        m->bore=120-i%61;
        m->stroke=120-i%71;
        motor_geometry(m);
        m->metric=i/43%2;
        m->grip=(i/15)%2 ? TRACTION : STREET;
        m->lift=(i/50)%3;
        m->oval_pos=i%64;
        draw(0);
    }
    factory_build(4,&b);
    m->page=VEHICLE;
    motor_stage(m);
    for (i=0;i<250;i++) {
        motor_step(m,i<125 ? GAS:i<160 ? BRAKE: GAS|BRAKE);
        m->metric=i/23%2;
        if (i%53<3) motor_measure(m);
        draw(i%53>=3);
    }
    draw(0);
    panel_close();
    fclose(f);
    printf("%d dash frames.\n",count);
    return 0;
}
