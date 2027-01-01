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
    /* Original F7 art is static across every road speed, including
       AIR. Wheel/exhaust/roller movement is independent of status. */
    motor_stage(m);
    m->mass=1400;
    m->state=OFF;
    m->wheel=19000;
    m->shaft=0;
    draw(m,1);
    _fmemcpy(reference,screen,BYTES);
    for (i=0;i<=19000;i+=500) {
        m->shaft=i;
        m->ticks+=3;
        track_step(m,m->shaft);
        draw(m,0);
        assert(!diff(0,170,320,200));
    }
    _fmemcpy(reference,screen,BYTES);
    m->lift=AERO_LIFT;
    draw(m,0);
    assert(!diff(0,170,320,200));
    m->lift=AERO_AIR;
    draw(m,0);
    assert(!diff(0,170,320,200));
    m->lift=AERO_GROUND;
    draw(m,0);
    assert(!diff(0,170,320,200));
    if (sample) assert(!fclose(sample));
#ifdef __WATCOMC__
    _ffree(reference);
    _ffree(screen);
#endif
    if (argc<2 || strcmp(argv[1],"frames"))
        puts("Wheel, smoke, flame and display bank checks passed.");
    return 0;
}
