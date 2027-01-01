#include "motor.h"
#include "timbre.h"
#include "voice.h"

static void partial(FXOPNFrame *f,unsigned channel,int hz,int loss,const Motor *m)
{
    (void)m;
    hz=hz<18?18:hz>4000?4000:hz;
    f->hz[channel]=(unsigned)hz;
    f->loss[channel]=(unsigned char)(loss<0?0:loss>15?15:loss);
}

void pc98_voice(FXOPNFrame *f,const Motor *m)
{
    int p,pulse,load,muffler,cut,upper,loss,secondary;
    f->cue=f->noise=0;
    if(m->muted||m->state==OFF)return;
    f->cue=1;
    if(m->state==CRANK){
        int drag=m->cycle%3600<1250?0:4;
        partial(f,0,28+m->rpm/10,3+drag,m);
        partial(f,1,56+m->rpm/5,6+drag,m);
        partial(f,2,82+m->rpm/4,12,m);
        if(!drag)f->noise=4;
        return;
    }
    /* Retain the low bank/pair rhythm derived from RPM and cylinder
       layout. Native FM can actually generate these sub-109 Hz tones.
       The quieter parallel harmonics preserve the missing fundamental
       on small speakers, rather than replacing it with a treble whine. */
    p=motor_pitch(m);
    pulse=exhaust_pulse(m);
    load=m->throttle>>2;
    muffler=5-m->exhaust;
    cut=m->cut?11:m->shift?7:0;
    secondary=m->config==CONFIG_BOXER?p+(p>>1):2*p;
    partial(f,0,p+pulse/2,3-load+muffler/2+pulse+cut,m);
    partial(f,1,secondary-pulse,6-load+muffler/2-pulse+cut,m);
    upper=compressor_hz(m);
    if(upper){
        /* Induction remains audible but is below the exhaust mix. */
        upper=upper/2;
        loss=13-m->whine-(m->boost>>3)+cut/2;
    }else{
        upper=collector_hz(m,p,3*p);
        loss=11-load+muffler+cut;
        if(m->rpm<1400&&!load)loss=15;
    }
    /* Pops and valve releases take the spare FM voice briefly. The
       native renderer leaves SSG untouched to avoid unscaled clicks. */
    if(m->pop){
        upper=45+10*m->pop*m->pop;
        loss=5+muffler-m->pop;
        f->noise=1;
    }else if(m->induction==1&&m->bov&&m->vent){
        upper=100+m->vent*12;
        loss=9+valve_loss(m);
        if(m->vent>11)f->noise=2;
    }else if(m->shift>=6){
        upper=50+m->shift*5;
        loss=8;
        f->noise=3;
    }
    partial(f,2,upper,loss,m);
}
