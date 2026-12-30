/* Expand changed runs of packed 4-bit pixels into solid GDI rectangles.
   Keep to resident W16 calls. Loading its separate DIB overlay can fail
   on the smaller ELKS machines even when the NE import check passes. */
#include <windows.h>
#include <string.h>
#include "front.h"
#include "display.h"
#include "lt_gfx.h"

typedef unsigned char Byte;
static HWND window;
static Byte pixels[LT_GFX_BYTES];
static int sx, mono, repaint;
static unsigned ymap[201];
static HBRUSH brush[16];
/* Retain up to 64 recently drawn 16x8 tiles. A tag mismatch only costs
   a redraw. A second full framebuffer would crowd out W16's file bank. */
static struct { unsigned tag; Byte bytes[8][8]; } cache[64];
static const Byte ega[16][3]={
    {0,0,0},{0,0,170},{0,170,0},{0,170,170},
    {170,0,0},{170,0,170},{170,85,0},{170,170,170},
    {85,85,85},{85,85,255},{85,255,85},{85,255,255},
    {255,85,85},{255,85,255},{255,255,85},{255,255,255}
};
static unsigned long damage[25];

unsigned char __far *window_pixels(void) { return pixels; }

int display_open(HWND w, int width, int height)
{
    int i;
    window=w;
    sx=width>=640 ? 2 : 1;
    mono=width==640 && height==200;
    for (i=0;i<=200;i++) ymap[i]=((unsigned)i*(height/10))/20;
    for (i=0;i<16;i++) {
        brush[i]=CreateSolidBrush(RGB(ega[i][0],ega[i][1],ega[i][2]));
        if (!brush[i]) return 0;
    }
    return 1;
}

void display_close(void)
{
    int i;
    for (i=0;i<16;i++) if (brush[i]) DeleteObject(brush[i]);
    window=NULL;
}

void window_mark(int x,int y,int w,int h)
{
    int i;
    DWORD mask=(1UL<<((x+w+15)>>4))-(1UL<<(x>>4));
    for (i=y>>3;i<((y+h+7)>>3);i++) damage[i]|=mask;
}


/* Coalesce identical opaque spans across consecutive rows of a dirty tile.
   At most one active span per left coordinate; no image-sized buffer. */
typedef struct { Byte end, ink, top; } Span;

static void emit(HDC dc,int x,int y,int left,Span *s)
{
    RECT r;
    r.left=(x+left)*sx;
    r.right=(x+s->end)*sx;
    r.top=ymap[s->top];
    r.bottom=ymap[y];
    FillRect(dc,&r,brush[s->ink]);
    s->end=0;
}

static void span(HDC dc,int x,int y,int left,int right,int ink,
                 Span *active,unsigned *seen)
{
    Span *s=active+left;
    *seen|=1U<<left;
    if(s->end==right && s->ink==ink) return;
    if(s->end) emit(dc,x,y,left,s);
    s->end=(Byte)right;
    s->ink=(Byte)ink;
    s->top=(Byte)y;
}

static void tile(HDC dc,int y,int x,Byte *old,int same,int cleared)
{
    Span active[16];
    int i,j;
    memset(active,0,sizeof(active));
    for(j=y;j<y+8;j++) {
        const Byte *line=pixels+(j&3)*8192U+(j>>2)*160+(x>>1);
        int pos=0,left=0,ink=-1;
        unsigned seen=0;
        while(pos<16) {
            Byte b=*line++,was=*old;
            *old++=b;
            if(same && b==was && ink<0) {
                pos+=2;
                continue;
            }
            for(i=0;i<2;i++,pos++) {
                int c;
                if(same && !((b^was)&0xf0)) c=-1;
                else {
                    c=b>>4;
                    if(mono) c=c==0 || c==1 || c==3 ? 0 : 15;
                    if(cleared && !c) c=-1;
                }
                if(c!=ink) {
                    if(ink>=0) span(dc,x,j,left,pos,ink,active,&seen);
                    left=pos;
                    ink=c;
                }
                b<<=4;
                was<<=4;
            }
        }
        if(ink>=0) span(dc,x,j,left,pos,ink,active,&seen);
        for(i=0;i<16;i++) {
            if(active[i].end && !(seen&1)) emit(dc,x,j,i,&active[i]);
            seen>>=1;
        }
    }
    for(i=0;i<16;i++) if(active[i].end) emit(dc,x,j,i,&active[i]);
}

static void render(HDC dc)
{
    int row,cleared=0;
    RECT bg;
    /* A complete opaque invalidation may use one clipped black fill.
       Keep ordinary partial/delta redraws unchanged. */
    for(row=0;row<25 && damage[row]==0xfffffUL;row++);
    if(row==25) {
        bg.left=bg.top=0;
        bg.right=320*sx;
        bg.bottom=ymap[200];
        cleared=FillRect(dc,&bg,brush[0]);
        if(cleared) window_audio_progress();
    }
    for (row=0;row<25;row++) {
        DWORD mask=damage[row];
        int col=0, skip=0;
        while (mask) {
            if (mask&1) {
                unsigned tag=row*20+col+1;
                int slot=(row*11+col)&63, same;
                /* At least four complete cache misses in a horizontal band
                   can be cleared together without disturbing a cached tile. */
                if(!cleared && !skip && (mask&15)==15 && col<=16 &&
                   cache[slot].tag!=tag &&
                   cache[(slot+1)&63].tag!=tag+1 &&
                   cache[(slot+2)&63].tag!=tag+2 &&
                   cache[(slot+3)&63].tag!=tag+3) {
                    bg.left=col*16*sx;
                    bg.right=(col+4)*16*sx;
                    bg.top=ymap[row*8];
                    bg.bottom=ymap[row*8+8];
                    if(FillRect(dc,&bg,brush[0])) skip=4;
                }
                same=!cleared && !skip && !repaint && cache[slot].tag==tag;
                tile(dc,row*8,col*16,&cache[slot].bytes[0][0],same,cleared||skip);
                if(skip) --skip;
                cache[slot].tag=tag;
                window_audio_progress();
            }
            ++col;
            mask>>=1;
        }
        damage[row]=0;
    }
    repaint=0;
}

void display_paint(HDC dc)
{
    repaint=1;
    render(dc);
}

void window_flush(void)
{
    HDC dc=GetDC(window);
    if (dc) {
        render(dc);
        ReleaseDC(window,dc);
    }
}
