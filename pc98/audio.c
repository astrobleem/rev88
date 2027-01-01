/* Explicitly selected standard NEC 26K only. No detection by writes,
   DMA, interrupt changes or raw guest command protocol. */
#include <conio.h>
#include "pc98.h"
#include "opn.h"
static FXOPN opn;
static FXOPNFrame frame;
static int active,failed,used;
static unsigned long writes,last,sampled,released;
static int rearming=-1;
static unsigned channel,port;
static int sampled_once;

static int wait_ready(void)
{
    unsigned n;
    for(n=0;n<4096;n++){
        unsigned status=inp(port);
        if(status==255)return 0;
        if(!(status&128))return 1;
    }
    return 0;
}
static int put(unsigned char r,unsigned char v)
{
    if(!wait_ready())return -1;
    outp(port,r);
    if(!wait_ready())return -1;
    outp(port+2,v);++writes;
    return 0;
}
static int get(unsigned char r)
{
    if(!wait_ready())return -1;
    outp(port,r);
    if(!wait_ready())return -1;
    return inp(port+2);
}
int pc98_audio_open(int enabled)
{
    int a,b,c,m,n,l,h,s;
    if(!enabled||!pc98_platform())return 0;
    port=enabled==2?0x88:0x188;
    if(!wait_ready())return 0;
    a=get(8);b=get(9);c=get(10);m=get(7);
    if(a!=0||b!=0||c!=0||m<0||m>255)return 0;
    n=get(6);l=get(11);h=get(12);s=get(13);
    if(n<0||l<0||h<0||s<0||n>31||s>15)return 0;
    fxo_init(&opn);sampled_once=0;rearming=-1;
    active=1;return 1;
}
void pc98_audio_stop(void)
{
    int err;
    if(!active||!used)return;
    err=fxo_mute(&opn,put);
    /* Native FM does not touch the SSG registers, so no SSG restore writes. */
    if(err){failed=1;active=0;}
    frame.cue=0;sampled_once=0;used=0;rearming=-1;
}
void pc98_audio_frame(const Motor *m,unsigned long cs)
{
    unsigned i,n;
    int attack;
    if(!active)return;
    /* Immediate mute/ignition-off; otherwise update the latest snapshot
       only every 30ms. Draw stalls never replay stale engine packets. */
    if(m->muted||m->state==OFF){
        if(frame.cue){frame.cue=0;rearming=-1;if(fxo_mute(&opn,put))goto fail;}
        return;
    }
    /* Service the brief release on every available foreground frame,
       independently of the slower motor/level sampling interval. */
    if(rearming>=0){
        i=(unsigned)rearming;
        if(!(opn.active&(1U<<i)))rearming=-1;
        else if(pc98_delta(cs,released)>=2){
            if(put(0x28,(unsigned char)(0xf0|i)))goto fail;
            rearming=-1;last=cs;
        }
    }
    if(sampled_once&&pc98_delta(cs,sampled)<3)return;
    sampled=cs;sampled_once=1;
    attack=!frame.cue;
    pc98_voice(&frame,m);used=1;
    if(attack){last=cs;rearming=-1;}
    if(fxo_render(&opn,&frame,put))goto fail;
    /* Never re-key a sounding operator at full volume. Release ONE
       bank, allow its envelope to fall almost silent, then re-arm.
       Other banks overlap; finite hardware decay still bounds crashes. */
    if(rearming<0&&pc98_delta(cs,last)>=6){
        for(n=0;n<3;n++){
            i=channel++%3;
            if(opn.active&(1U<<i)){
                if(put(0x28,(unsigned char)i))goto fail;
                rearming=(int)i;released=cs;
                break;
            }
        }
    }
    return;
fail:
    failed=1;pc98_audio_stop();active=0;
}
const char *pc98_audio_name(void){return active?"PC98 26K ":"NO AUDIO ";}
unsigned long pc98_audio_writes(void){return writes;}
int pc98_audio_ok(void){return active&&!failed;}
