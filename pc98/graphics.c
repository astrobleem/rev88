/* Native 640x400 NEC planar graphics, doubling each original game pixel.
 * The source remains the common packed mode-9 surface. Only edited boxes
 * are converted. The NEC plane order is blue, green, red, intensity. */
#include <conio.h>
#include <dos.h>
#include <string.h>
#include "pcgfx.h"
#include "pc98.h"

typedef unsigned char Byte;
typedef struct { Byte left,end,top,bottom; } Box;
static Box boxes[80];
static unsigned count, seg;
static Byte __far *canvas;
static Byte map[4][256],priorpal[16][3],prioridx;
static Byte prior_draw,prior_display,prior_mode;
static int opened,colors,pal_readable;
static const unsigned planes[4]={0xa800,0xb000,0xb800,0xe000};
/* EGA-equivalent logical color indices, mapped directly to B/G/R/I bits.
   On 8-color configurations collapse bright/dark variants to visible
   high-contrast base colors (notably both grays remain visible). */
static const Byte eight[16]={0,1,2,3,4,5,6,7,7,1,2,3,4,5,6,7};
static const Byte rgb[16][3]={
    {0,0,0},{1,2,5},{0,8,3},{0,7,8},{9,1,2},{8,1,7},{10,5,2},{9,10,11},
    {3,4,5},{4,7,15},{5,15,7},{2,15,15},{15,3,3},{15,5,11},{15,13,2},{15,15,15}
};
int ga_cga(void) {return 0;}

static void build_map(void)
{
    unsigned p,b,c,d;
    for(p=0;p<(unsigned)colors;p++)for(b=0;b<256;b++){
        c=b>>4;d=b&15;
        if(colors==3){c=eight[c];d=eight[d];}
        map[p][b]=(Byte)(((c>>p)&1)*12+((d>>p)&1)*3);
    }
}

int ga_open(lt_gfx_surface *s,int ignored)
{
    unsigned i;
    Byte cap;
    (void)ignored;
    if(opened||!pc98_platform())return 0;
    cap=pc98_bda(0x54c);
    /* DOS text prompt only, avoid clobbering a visible graphics app;
       640x480/256-color and PC-H98 variants are not this port. */
    if((cap&0x80)||(pc98_bda(0x54d)&0x80)||
       (pc98_bda(0x597)&3)==3)return 0;
    if(_dos_allocmem(0x800,&seg))return 0;
    canvas=(Byte __far *)MK_FP(seg,0);
    colors=(cap&4)?4:3;
    prior_draw=(Byte)(inp(0xa6)&1);
    prior_display=(Byte)(inp(0xa4)&1);
    prior_mode=(Byte)((pc98_bda(0x597)&3)+1);
    pc98_bios(0x0d00,0); /* text hidden, not erased */
    pc98_bios(0x1200,0); /* hide hardware cursor */
    pc98_bios(0x4200,0xc000); /* color, 640x400, bank 0 */
    outp(0xa4,0);outp(0xa6,0);
    if(colors==4){
        outp(0x6a,1);
        /* Not every 9801 has readable palette ports. On readable boards
           restore every component, otherwise graphics remains hidden at exit. */
        prioridx=(Byte)inp(0xa8);
        pal_readable=prioridx<=15;
        for(i=0;i<16;i++){
            outp(0xa8,i);
            priorpal[i][1]=(Byte)inp(0xaa);
            priorpal[i][0]=(Byte)inp(0xac);
            priorpal[i][2]=(Byte)inp(0xae);
            if((priorpal[i][0]|priorpal[i][1]|priorpal[i][2])&0xf0)pal_readable=0;
            outp(0xaa,rgb[i][1]);outp(0xac,rgb[i][0]);outp(0xae,rgb[i][2]);
        }
    }
    build_map();
    lt_gfx_init(s,canvas);
    _fmemset(canvas,0,32768);
    opened=1;
    count=0;
    return 1; /* show after the first complete dirty upload */
}

void ga_close(void)
{
    unsigned i;
    if(!opened)return;
    pc98_bios(0x4100,0);
    if(colors==4 && pal_readable){
        for(i=0;i<16;i++){
            outp(0xa8,i);outp(0xaa,priorpal[i][1]);
            outp(0xac,priorpal[i][0]);outp(0xae,priorpal[i][2]);
        }
        outp(0xa8,prioridx);
    }
    pc98_bios(0x4200,((unsigned)prior_mode<<14)|((unsigned)prior_display<<12));
    outp(0xa4,prior_display);outp(0xa6,prior_draw);
    pc98_bios(0x0c00,0);pc98_bios(0x1100,0);
    _dos_freemem(seg);
    count=0;opened=0;
}

void ga_mark(int x,int y,int width,int height)
{
    int a,b,right,bottom;
    Box *r;
    if(width<=0||height<=0)return;
    right=x+width;bottom=y+height;
    if(x<0)x=0;if(y<0)y=0;
    if(right>320)right=320;if(bottom>200)bottom=200;
    if(x>=right||y>=bottom)return;
    a=x>>3;b=(right+7)>>3;
    if(count){
        r=&boxes[count-1];
        if(r->top<=y&&r->bottom>=bottom&&r->left<=b&&r->end>=a){
            if(a<r->left)r->left=(Byte)a;
            if(b>r->end)r->end=(Byte)b;
            return;
        }
    }
    if(count==80||(width==320&&height==200)){
        count=0;a=0;b=40;y=0;bottom=200;
    }
    r=&boxes[count++];r->left=(Byte)a;r->end=(Byte)b;
    r->top=(Byte)y;r->bottom=(Byte)bottom;
}

static void band(const Box *r,unsigned first,unsigned end)
{
    unsigned p,y,n;
    for(p=0;p<(unsigned)colors;p++){
        Byte *m=map[p];
        unsigned __far *vr=(unsigned __far *)MK_FP(planes[p],0);
        for(y=first;y<end;y++){
            const Byte __far *s=canvas+((y&3)*8192U+(y>>2)*160U+r->left*4U);
            unsigned __far *d=vr+y*80U+r->left;
            n=r->end-r->left;
            do {
                unsigned w=(unsigned)(m[s[0]]<<4)|m[s[1]];
                unsigned hi=(unsigned)(m[s[2]]<<4)|m[s[3]];
                w|=hi<<8;
                d[0]=d[40]=w;
                d++;s+=4;
            }while(--n);
        }
    }
}

void ga_flush(void)
{
    unsigned i,y,end;
    if(!count||!opened)return;
    for(i=0;i<count;i++){
        const Box *r=&boxes[i];
        y=r->top;
        while(y<r->bottom){
            end=y+4U;if(end>r->bottom)end=r->bottom;
            band(r,y,end);y=end;
        }
    }
    count=0;
    if(opened==1){pc98_bios(0x4000,0);opened=2;}
}
