/* Write the actual two CGA banks, scanline by scanline. Compile twice
   with and without PC_GRAPHICS to compare the four-color compositor
   against a full conversion of the ordinary 16-color F7 renderer. */
#include <stdio.h>
#include <assert.h>
#include <dos.h>
#include <string.h>
#include "pipe.h"
#include "pcgfx.h"
#include "builds.h"

static lt_gfx_surface s;
static unsigned rows[200];
static FILE *f;
static int frame;
#ifdef CGA_STRESS
static unsigned seed=17;
static unsigned next(unsigned n)
{
    seed=(seed*25173U+13849U)&65535U;
    return (seed>>2)%n;
}

#endif

void pipe_damage(int x,int y,int w,int h)
{
    assert(x>=0 && y>=0 && w>0 && h>0 && x+w<=320 && y+h<=200);
    ga_mark(x,y,w,h);
}

const FilmByte __far *pipe_expand(FilmByte __far *d,const FilmByte __far *p,unsigned n)
{
    while (n) {
        unsigned tag=*p++,length=tag+1,dist=0;
        if (tag&128) {
            length=3+((tag>>4)&7);
            dist=1+((tag&15)<<8)+*p++;
            if (length==10) length+=*p++;
        }
        assert(length<=n);
        n-=length;
        while (length--) {
            *d=dist ? *(d-dist) : *p++;
            ++d;
        }
    }
    return p;
}

void pipe_unpack(const FilmByte __far *p,int start,int h)
{
    int i;
    for (i=0;i<4;i++)
        p=pipe_expand(s.pixels+rows[start+i],p,160*((h+3-i)/4));
    ga_mark(0,start,320,h);
}

static void draw(Motor *m,int fresh)
{
    static unsigned char block[800];
    const unsigned char __far *vram=MK_FP(0xb800,0);
    int y;
    pipe_render(m,fresh,s.pixels,rows);
#ifndef PC_GRAPHICS
    /* Include every pixel, even if the incremental marks missed it. */
    ga_mark(0,0,320,200);
#endif
    ga_flush();
    for (y=0;y<200;y++) {
        _fmemcpy(block+80*(y%10),vram+(y&1)*8192U+(y>>1)*80,80);
        if (y%10==9) assert(fwrite(block,1,sizeof(block),f)==sizeof(block));
    }
    ++frame;
}

int main(int argc,char **argv)
{
    Build b;
    Motor *m=&b.motor;
    int i;
    if (argc!=2 || (f=fopen(argv[1],"wb"))==NULL) return 1;
    if (!ga_open(&s,CGA)) return 2;
    for (i=0;i<200;i++) rows[i]=(i&3)*8192U+(i>>2)*160;
    factory_build(4,&b);
    motor_stage(m);
    m->ticks=65520U;
    draw(m,1);
    for (i=0;i<540;i++) {
        int keys=i<50 ? NEUTRAL|GAS : i<295 ? GAS|BRAKE : i<460 ? GAS : BRAKE;
        if (i==50) motor_stage(m);
        if (i==215) motor_grip(m,TRACTION);
        motor_step(m,keys);
        if (i%5==2 || i%41==0) draw(m,i==205);
    }
    m->mass=0;
    motor_stage(m);
    for (i=0;i<120;i++) {
        motor_step(m,i<68 ? GAS : BRAKE);
        if (i%3==0) draw(m,0);
    }
    motor_init(m);
    m->mass=1200; m->torque=700; m->redline=8500; m->cylinders=12;
    m->induction=2; m->psi=20; m->gearbox_type=BOX_AUTO;
    m->final_drive=476; m->grip=TRACTION;
    motor_stage(m);
    for (i=0;i<4096;i++) {
        motor_step(m,i<3403 ? GAS : BRAKE);
        if (i%137==0 || (i>=3370 && i<3450 && i%3==0)) draw(m,0);
    }
    motor_stage(m);
    for (i=0;i<100;i++) {
        m->ticks+=3;
        m->wheel_phase=i*23&255;
        m->wheel=i*127%1900;
        m->squat=((i/4)%11-5)*32;
        m->smoke=(i%11)*24;
        m->brake=i%4==1;
        m->flame=i%9;
        m->clearance=i%10<6 ? 0 : i%9;
        m->lift=m->clearance ? AERO_AIR : AERO_GROUND;
        draw(m,i%37==0);
    }
#ifdef CGA_STRESS
    /* Deliberately join unlikely states and exercise odd dirty edges.
       Both binaries get the same 16-bit sequence. */
    for (i=0;i<1600;i++) {
        m->ticks+=1+next(13);
        m->state=RUN;
        m->mass=next(19) ? 1100 : 0;
        m->shaft=next(9) ? next(18999) : 0;
        m->road_phase+=(unsigned long)next(19000)*13;
        m->wheel_phase=next(256);
        m->wheel=next(4) ? next(18999) : 0;
        m->squat=((int)next(11)-5)*32;
        m->smoke=m->mass && next(5)<2 ? next(241) : 0;
        m->brake=next(2);
        m->flame=next(2) ? next(10) : 0;
        m->throttle=next(3);
        m->rpm=m->idle;
        m->clearance=next(4) ? 0 : next(9);
        m->lift=m->clearance ? AERO_AIR : AERO_GROUND;
        draw(m,i%87==0);
    }
#endif
    ga_close();
    assert(!fclose(f));
    printf("%d CGA frames captured.\n",frame);
    return 0;
}
