#include <stdio.h>
#include <string.h>
#include <signal.h>
#include "pc98.h"
#include "builds.h"

volatile int card_type=0;
static Motor live;
static volatile int quit;
static int demo,request,pipe_view,qa;
static unsigned toggles,layouts,mutes,gasticks;
static void __watcall interrupted(int sig) {(void)sig;quit=1;}
#define PRESS(x) pc98_pressed(x)
#define HELD(x) pc98_held(x)
static int read_keys(void)
{
    static int repeat[14];
    int i,s,keys=0;
    pc98_keys_poll();
    if(!demo && (PRESS(0x63)||PRESS(0x64)||PRESS(0x65))){
        request=PRESS(0x63)?SAVE_BUILD:PRESS(0x64)?LOAD_BUILD:FACTORY;
        memset(repeat,0,sizeof repeat);return 0;
    }
    if(!demo&&PRESS(0x68)){pipe_view=pipe_view==1?0:1;++toggles;}
    if(PRESS(0x0f)||PRESS(0x2c))pipe_view=0;
    for(i=0;i<14;i++){
        s=i<12?i+1:0x29+i-12;
        if(!HELD(s)&&!(i==11&&HELD(0x4d)))repeat[i]=0;
        else if(PRESS(s)||(i==11&&PRESS(0x4d))||!repeat[i]){
            pipe_view=0;motor_tune(&live,i);repeat[i]=(PRESS(s)||(i==11&&PRESS(0x4d)))?21:4;
        }else --repeat[i];
    }
    if(PRESS(0x16))live.metric^=1;
    if(PRESS(0x0f))live.page=(live.page+1)%3;
    if(PRESS(0x2c))live.page=live.page==VEHICLE?0:VEHICLE;
    if(PRESS(0x14))motor_stage(&live);
    if(PRESS(0x21))motor_grip(&live,live.grip==TRACTION?STREET:TRACTION);
    if(PRESS(0x17))motor_tune(&live,14);
    if(PRESS(0x22)){motor_config_next(&live);pipe_view=0;++layouts;}
    if(PRESS(0x20))keys|=HOLD;
    if(PRESS(0x25))keys|=HARD_SOFT;
    if(PRESS(0x2d))keys|=POPS;
    if(HELD(0)||HELD(0x60))quit=1;
    if(HELD(0x11)||HELD(0x3a))keys|=GAS;
    if(HELD(0x1e)||HELD(0x3d)||HELD(0x40))keys|=BRAKE;
    if(HELD(0x34))keys|=CLUTCH;
    if(PRESS(0x10)||PRESS(0x3b))keys|=SHIFT_DN;
    if(PRESS(0x12)||PRESS(0x3c)||PRESS(0x49))keys|=SHIFT_UP;
    if(PRESS(0x1c))keys|=IGNITE;
    if(PRESS(0x2b))keys|=SWAP;
    if(PRESS(0x2f)){keys|=MUTE;++mutes;}
    if(PRESS(0x13))keys|=RESET;
    if(PRESS(0x2e))keys|=NEUTRAL;
    return keys;
}
int main(int argc,char **argv)
{
    unsigned long now,prev,delta,late=0;
    unsigned credit=0,frames=0,steps=0,notice=0;
    int i,keys,enabled=0,muted=0,metric=0,test=0;
    for(i=1;i<argc;i++){
        if(!stricmp(argv[i],"/DEMO"))demo=1;
        else if(!stricmp(argv[i],"/QA"))qa=1;
        else if(!stricmp(argv[i],"/26K"))enabled=1;
        else if(!stricmp(argv[i],"/26K:88"))enabled=2;
        else if(!stricmp(argv[i],"/MUTE"))muted=1;
        else if(!stricmp(argv[i],"/KMH"))metric=1;
        else if(!stricmp(argv[i],"/PIPE"))pipe_view=1;
        else if(!stricmp(argv[i],"/TEST"))test=1;
        else {
            puts("REV98 [/26K | /26K:88] [/MUTE] [/KMH] [/DEMO] [/PIPE] [/TEST]");
            puts("NEC PC-9801 conventional DOS; /26K selects idle standard YM2203.");
            return 1;
        }
    }
    if(!pc98_platform()){puts("REV98 requires supported NEC PC-9801 DOS.");return 2;}
    if(!panel_open(0)){puts("REV98 requires 640x400 graphics hidden at DOS prompt.");return 2;}
    signal(SIGINT,interrupted);
    motor_init(&live);live.metric=metric;live.muted=muted;
    if(!test)pc98_audio_open(enabled);
    motor_measure(&live);panel_draw(&live);
    pc98_keys_reset();prev=pc98_clock();
    while(!quit){
        now=pc98_clock();delta=pc98_delta(now,prev);prev=now;
        if(test){if(pc98_pending())break;
            if(delta)credit+=(unsigned)delta;
            if(credit>=600)break;continue;}
        if(delta>100){late+=delta-100;delta=100;}
        credit+=(unsigned)delta*60U;
        if(credit<100)continue;
        keys=read_keys();
        if(request){
            pc98_audio_stop();
            pipe_view=0;motor_measure(&live);panel_draw(&live);
            garage(&live,request);request=0;notice=120;credit=0;
            pc98_keys_reset();prev=pc98_clock();continue;
        }
        while(credit>=100&&!quit){
            credit-=100;
            if(demo){
                if(live.ticks>=DEMO_END){quit=1;break;}
                keys=demo_keys(live.ticks)|(keys&MUTE);
            }
            motor_step(&live,keys);++steps;if(keys&GAS)++gasticks;
            keys&=GAS|BRAKE|CLUTCH;
        }
        if(quit)break;
        pc98_audio_frame(&live,now);
        if(pipe_view&&notice){garage_notice(NULL);notice=0;}
        if(pipe_view==1)pipe_draw(&live);
        else{motor_measure(&live);panel_draw(&live);}
        if(notice && !--notice)garage_notice(NULL);
        ++frames;
    }
    panel_close();
    if(demo)printf("REV98 ticks %u frames %u late_cs %lu OPN writes %lu audio_ok %d\n",
                   steps,frames,late,pc98_audio_writes(),pc98_audio_ok());
    if(qa)printf("QA ticks %u frames %u pipe %u layout %u mute %u gas %u muted %d rpm %d gearbox %d final %d config %d OPN writes %lu audio_ok %d\n",steps,frames,toggles,layouts,mutes,gasticks,live.muted,live.rpm,live.gearbox_type,live.final_drive,live.config,pc98_audio_writes(),pc98_audio_ok());
    return 0;
}
