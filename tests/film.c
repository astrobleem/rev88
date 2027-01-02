/* Actual F7 rendering in DOS and W16 layouts. "frames" emits a full
   indexed reel on a host. "sample" writes selected packed frames to
   PIPE.RAW for byte comparisons with the 8086 assembly fast paths. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "pipe.h"
#include "builds.h"

#ifdef REV_ART_BANKS
#include "artsizes.h"
static unsigned char bank[ART_SIZE];
const unsigned char *art_data=bank;
#ifdef REV_ART_STREAM
static unsigned char scratch[6000];
int art_failed;
const unsigned char *art_get(unsigned id,unsigned size)
{
    char path[32];FILE *f;
    assert(size<=sizeof(scratch));sprintf(path,"ART%u.BIN",id);f=fopen(path,"rb");
    assert(f && fread(scratch,1,size,f)==size && fgetc(f)==EOF && !ferror(f) && !fclose(f));return scratch;
}
void art_drop(void){}
#endif
#endif
#define BYTES 32768U
#ifdef __WATCOMC__
#include <malloc.h>
static FilmByte __far *screen, __far *reference;
#else
#define _fmemcpy memcpy
#define _fmemset memset
static FilmByte screen[BYTES], reference[BYTES];
static FilmByte prior[BYTES], marked[200][160];
#endif
static FILE *sample;
static unsigned shot;
static unsigned rows[200];
static int frames;
static int changes;

void pipe_damage(int x,int y,int w,int h)
{
    assert(x>=0 && y>=0 && w>0 && h>0 && x+w<=320 && y+h<=200);
#ifndef __WATCOMC__
    /* Any changed byte must be in a region the converted adapters
       will actually copy from the packed Tandy surface. */
    while (h--) memset(marked[y++]+x/2,1,((x+w+1)/2)-x/2);
#endif
    ++changes;
}

const FilmByte __far *pipe_expand(FilmByte __far *dst,const FilmByte __far *r,unsigned left)
{
    FilmByte __far *start=dst;
    while (left) {
        unsigned tag=*r++, count=tag+1, distance=0;
        if (tag&128) {
            distance=1+((tag&15)<<8)+*r++;
            assert((unsigned)(dst-start)>=distance);
            count=3+((tag>>4)&7);
            if (count==10) count+=*r++;
        }
        assert(count<=left);
        left-=count;
        while (count--) {
            *dst=distance ? *(dst-distance) : *r++;
            ++dst;
        }
    }
    return r;
}

void pipe_unpack(const FilmByte __far *r,int first,int lines)
{
    int bank;
    for (bank=0;bank<4;bank++) {
        FilmByte __far *dst=screen+rows[first+bank];
        unsigned left=((lines+3-bank)/4)*160;
        r=pipe_expand(dst,r,left);
    }
    pipe_damage(0,first,320,lines);
}

static void draw(const Motor *m,int fresh)
{
    int i,x,y;
    changes=0;
#ifndef __WATCOMC__
    memcpy(prior,screen,BYTES);
    memset(marked,0,sizeof(marked));
#endif
    pipe_render(m,fresh,screen,rows);
    if (fresh) assert(changes);
#ifndef __WATCOMC__
    for (y=0;y<200;y++)
        for (x=0;x<160;x++) {
            unsigned offset=rows[y]+x;
            if (prior[offset]!=screen[offset] && !marked[y][x]) {
                fprintf(stderr,"Missing damage at %d,%d on frame %u\n",2*x,y,shot);
                assert(0);
            }
        }
#endif
    for (i=0;i<4;i++)
        for (x=8000;x<8192;x++) assert(screen[i*8192+x]==0xcd);
    if (sample && (shot%31==0 || shot==360)) {
        FilmByte line[160];
        for (y=0;y<200;y++) {
            _fmemcpy(line,screen+rows[y],160);
            assert(fwrite(line,1,160,sample)==160);
        }
    }
    ++shot;
    if (frames) {
        for (y=0;y<200;y++) {
            for (x=0;x<160;x++) {
                int c=screen[rows[y]+x];
                putchar(c>>4);
                putchar(c&15);
            }
        }
    }
}

static int diff(int left,int top,int right,int bottom)
{
    int changes=0,x,y;
    for (y=top;y<bottom;y++) {
        for (x=left/2;x<right/2;x++) {
            unsigned at=rows[y]+x;
            if (screen[at]!=reference[at]) ++changes;
        }
    }
    return changes;
}

int main(int argc,char **argv)
{
    int i;
    Build b;
    Motor *m=&b.motor;
#ifdef REV_ART_BANKS
    FILE *art=fopen("wheel.bin","rb");
    assert(art && fread(bank,1,ART_WHEEL_SIZE,art)==ART_WHEEL_SIZE);
    assert(fgetc(art)==EOF && !ferror(art) && !fclose(art));
#endif
    frames=argc>1 && !strcmp(argv[1],"frames");
    if (argc>1 && !strcmp(argv[1],"sample")) {
        sample=fopen("PIPE.RAW","wb");
        assert(sample);
    }
#ifdef __WATCOMC__
    screen=_fmalloc(BYTES);
    reference=_fmalloc(BYTES);
    assert(screen && reference);
#endif
    _fmemset(screen,0xcd,BYTES);
    for (i=0;i<200;i++) rows[i]=(i&3)*8192+(i>>2)*160;
    factory_build(4,&b);
    motor_stage(m);
    m->ticks=65500U;
    /* Cold reference, then a running engine at rest. */
    i=frames;
    frames=0;
    m->state=OFF;
    draw(m,1);
    _fmemcpy(reference,screen,BYTES);
    /* Move just the wheel. Check the shoulder beside the pipe, the
       five rows the bumper can obscure and the last visible rows on
       the stand. Neither the pipe nor the parked body should move. */
    {
        int k, mass=m->mass;
        for (k=0;k<3;k++) {
            if (k==2) m->mass=0;
            m->wheel=k==1 ? 1000 : 50;
            m->wheel_phase=0;
            draw(m,1);
            _fmemcpy(reference,screen,BYTES);
            m->wheel_phase=4;
            draw(m,1);
            assert(diff(144,81,168,86)>2);
            assert(diff(144,86,156,122)>15);
            assert(diff(156,136,220,141)>5);
            assert(!diff(0,0,144,136));
            m->squat=160;
            if (m->mass) {
                draw(m,0);
                _fmemcpy(reference,screen,BYTES);
                m->wheel_phase=0;
                draw(m,1);
                assert(!diff(144,81,168,86));
                assert(diff(144,86,156,122)>15);
            }
            m->squat=0;
        }
        m->mass=mass;
        m->wheel=m->wheel_phase=0;
        draw(m,1);
        _fmemcpy(reference,screen,BYTES);
    }
    m->state=RUN;
    frames=i;
    shot=0;
    draw(m,1);
    assert(diff(0,76,96,116)>10);
    assert(!diff(96,0,320,200));
    /* Hold both pedals, turn on TC, let the old smoke clear. */
    for (i=0;i<360;i++) {
        if (i==240) motor_grip(m,TRACTION);
        motor_step(m,GAS|BRAKE);
        draw(m,0);
        assert(!m->shaft && !m->elapsed);
        if (i==180) {
            assert(diff(0,75,110,132)>250);
            assert(diff(156,66,202,115)>45);
            assert(diff(244,55,280,104)>60);
            assert(diff(10,138,142,178)>200);
        }
        assert(!diff(0,182,320,200));
    }
    assert(!m->smoke && !m->wheel && !m->spin && !m->squat);
    assert(!diff(0,75,110,133));
    assert(!diff(0,134,142,180));
    frames=0;
    _fmemcpy(reference,screen,BYTES);
    for (i=0;i<8;i++) {
        motor_step(m,GAS|BRAKE);
        draw(m,0);
        assert(!diff(0,0,320,200));
    }
    /* Check the idle loop and all suspension poses for exact restoration,
       including clipped travel, early reversals and large dropped steps. */
    motor_stage(m);
    m->state=OFF;
    draw(m,1);
    _fmemcpy(reference,screen,BYTES);
    for (i=0;i<20;i++) {
        m->squat=(i*5%6)*32;
        draw(m,0);
        if (m->squat) assert(diff(0,0,132,75)>100);
        assert(!diff(0,145,320,200));
    }
    m->squat=0;
    draw(m,0);
    assert(!diff(0,0,320,200));
    m->state=RUN;
    for (i=0;i<24;i++) {
        motor_step(m,0);
        draw(m,0);
        assert(diff(0,76,96,116)>10);
        assert(!diff(96,0,320,200) && !diff(0,116,96,200));
    }
    motor_step(m,IGNITE);
    draw(m,0);
    assert(!diff(0,0,320,200));

    /* Neutral moves the gas, never the tread, rim or contact patch.
       Sample late and at irregular intervals as on a slow machine. */
    motor_stage(m);
    draw(m,1);
    for (i=0;i<180;i++) {
        motor_step(m,NEUTRAL|GAS);
        if (i%11==3) draw(m,0);
        assert(!diff(142,8,320,180));
        assert(!diff(0,132,142,180));
    }
    assert(diff(0,75,110,132)>150);
    motor_step(m,IGNITE);
    draw(m,0);
    assert(!diff(0,0,320,200));
    /* Re-enter partway through a burnout. No cached pixel from the
       previous page should affect the rebuilt picture. */
    motor_grip(m,STREET);
    motor_stage(m);
    for (i=0;i<165;i++) {
        motor_step(m,GAS|BRAKE);
        if (i%19==8) draw(m,0);
    }
    draw(m,1);
    _fmemcpy(reference,screen,BYTES);
    _fmemset(screen,0xcd,BYTES);
    draw(m,1);
    assert(!diff(0,0,320,200));
    motor_step(m,IGNITE);
    draw(m,0);
    assert(!m->smoke && !m->wheel && !m->flame);
    assert(diff(0,128,160,179)>250);
    /* The stand is selected by zero mass. The stationary guard,
       bearing support and tire contact should stay free of smoke.
       The rollers follow the wheel even when no pedal is held. */
    motor_stage(m);
    m->mass=0;
    draw(m,1);
    _fmemcpy(reference,screen,BYTES);
    for (i=0;i<60;i++) {
        motor_step(m,GAS|NEUTRAL);
        draw(m,0);
        assert(!diff(116,0,320,200) && !diff(0,136,116,200));
    }
    motor_stage(m);
    for (i=0;i<120;i++) {
        motor_step(m,GAS);
        draw(m,0);
        assert(!diff(0,136,130,182) && !diff(268,158,320,182));
        assert(!m->smoke && !m->spin && m->wheel==m->shaft);
        if (i>80 && i<84) assert(diff(220,48,280,125)>25);
    }
    for (i=0;i<7 && !diff(138,144,216,169);i++) {
        motor_step(m,0);
        draw(m,0);
    }
    assert(diff(138,144,216,169)>15);
    for (i=0;i<100;i++) {
        motor_step(m,BRAKE);
        draw(m,0);
    }
    assert(!m->wheel && !m->smoke);
    _fmemcpy(reference,screen,BYTES);
    for (i=0;i<24;i++) {
        motor_step(m,0);
        draw(m,0);
        assert(!diff(128,0,320,182) && !diff(0,136,128,182));
    }
    m->mass=500;
    draw(m,0);
    assert(diff(0,140,132,182)>300);
    m->mass=0;
    draw(m,0);
    assert(!diff(0,150,320,182));
    /* A free tire can spin against a line lock. It cannot scroll
       the asphalt. Once rolling the texture comes from shaft travel
       alone, even when the independent wheel is stopped. */
    motor_stage(m);
    m->mass=1400;
    m->state=OFF;
    m->wheel=19000;
    draw(m,1);
    _fmemcpy(reference,screen,BYTES);
    for (i=0;i<20;i++) {
        m->ticks+=3;
        track_step(m,0);
        draw(m,0);
        assert(!diff(0,166,320,200));
    }
    m->wheel=0;
    m->shaft=3200;
    for (i=0;i<40;i++) {
        m->ticks+=3;
        track_step(m,m->shaft);
        track_step(m,m->shaft);
        track_step(m,m->shaft);
        draw(m,0);
        assert(diff(0,169,320,182)>5);
        assert(!diff(0,182,320,200));
        _fmemcpy(reference,screen,BYTES);
    }
    /* One second at 30, half at 60, a quarter at 120. Require the
       same two layers pixel for pixel even with only one repaint,
       a fresh camera and an accumulator wrap. No extra sample shots. */
    {
        unsigned long base=0xffff8000UL;
        int j, steps;
        m->road_phase=base;
        m->shaft=1642;
        for (j=0;j<60;j++) {
            track_step(m,m->shaft);
            m->ticks++;
            pipe_render(m,0,screen,rows);
        }
        _fmemcpy(reference,screen,BYTES);
        for (steps=30;steps>=15;steps/=2) {
            m->road_phase=base;
            m->shaft=(int)(98520L/steps);
            pipe_render(m,1,screen,rows);
            assert(diff(0,169,320,182)>5);
            for (j=0;j<steps;j++) track_step(m,m->shaft);
            m->ticks+=steps;
            pipe_render(m,0,screen,rows);
            assert(!diff(0,166,320,182));
            pipe_render(m,1,screen,rows);
            assert(!diff(0,166,320,182));
        }
    }
    m->shaft=0;
    draw(m,0);
    _fmemcpy(reference,screen,BYTES);
    for (i=0;i<10;i++) {
        m->ticks+=3;
        track_step(m,0);
        draw(m,0);
        assert(!diff(0,0,320,200));
    }
    /* At rest the lamps illuminate without pitching the car. At road
       speed the body rises independently from the still-planted wheel. */
    m->brake=1;
    draw(m,0);
    assert(diff(0,0,180,60)>100 && !diff(0,60,320,200));
    m->squat=-128;
    draw(m,0);
    assert(diff(0,65,144,130)>160);
    assert(!diff(214,55,300,160) && !diff(0,146,320,200));
    m->lift=AERO_LIFT;
    m->squat=-80;
    m->brake=0;
    draw(m,0);
    assert(!diff(214,55,300,160) && !diff(0,146,320,200));
    m->lift=AERO_AIR;
    m->clearance=8;
    draw(m,0);
    assert(diff(214,55,300,160)>250 && diff(0,146,72,157)>30);
    assert(diff(184,159,285,168)>50 && !diff(0,168,320,200));
    /* A launch clipped at the top must be reversible even after
       skipped frames and a brake transition while airborne. */
    for (i=0;i<77;i++) {
        m->squat=((i*7)%11-5)*32;
        m->brake=i%3==0;
        m->clearance=(i*5)%9;
        m->lift=m->clearance ? AERO_AIR : AERO_GROUND;
        m->flame=i%9;
        m->ticks+=5;
        draw(m,0);
        assert(!diff(0,168,320,200));
    }
    m->lift=AERO_GROUND;
    m->brake=m->squat=m->clearance=m->flame=0;
    draw(m,0);
    assert(!diff(0,0,320,200));
    /* Compare a long sequence of incremental repaints with a cold
       frame. Freeze tire angle and speed to avoid the shutter loop. */
    draw(m,1); /* resynchronize the paint line after the fast shutter */
    for (i=0;i<88;i++) {
        m->squat=((i*5)%11-5)*32;
        m->brake=(i/7)&1;
        m->clearance=(i*7)%9;
        m->lift=m->clearance ? AERO_AIR : AERO_GROUND;
        m->flame=i%8;
        m->smoke=(i%6<2) ? 145 : 0;
        m->ticks+=7;
        draw(m,0);
        _fmemcpy(reference,screen,BYTES);
        draw(m,1);
        assert(!diff(0,0,320,200));
    }
    /* Dense haze may rebuild W16's lower surface while the tail
       light changes above it. Also jump directly between both stops. */
    m->lift=AERO_GROUND;
    m->clearance=m->flame=0;
    m->smoke=240;
    for (i=0;i<30;i++) {
        m->squat=i%6<3 ? -160 : 160;
        m->brake=i&1;
        m->ticks+=3;
        draw(m,0);
        _fmemcpy(reference,screen,BYTES);
        draw(m,1);
        assert(!diff(0,0,320,200));
    }
    /* Long irregular stretches of running, landing, braking and
       staging. A discrete contact change may coincide with a skipped
       repaint or a wrap of either independent phase clock. */
    motor_init(m);
    m->mass=1200; m->torque=700; m->redline=8500; m->cylinders=12;
    m->induction=2; m->psi=20; m->gearbox_type=BOX_AUTO;
    m->final_drive=476; m->grip=TRACTION;
    motor_stage(m);
    m->ticks=63500U;
    draw(m,1);
    for (i=0;i<4250;i++) {
        motor_step(m,i<3403 ? GAS : BRAKE);
        if (i%59==7 || i%107==11 || (i>3320 && i<3525 && i%3==1))
            draw(m,0);
    }
    assert(!m->shaft && !m->wheel && !m->lift && !m->squat);
    motor_stage(m);
    m->state=OFF;
    draw(m,0);
    _fmemcpy(reference,screen,BYTES);
    draw(m,1);
    /* A stopped wheel can finish on a different angle. Everything
       outside its fixed bounds should match a clean stage. */
    assert(!diff(0,0,144,182) && !diff(0,166,320,182));
    if (sample) assert(!fclose(sample));
#ifdef __WATCOMC__
    _ffree(reference);
    _ffree(screen);
#endif
    if (argc<2 || strcmp(argv[1],"frames"))
        puts("F7 road, brake, lift, wheel, smoke, flame and display bank checks passed.");
    return 0;
}
