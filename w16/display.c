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


static void scan(HDC dc,int y,int x,Byte *old,int same)
{
    const Byte *line=pixels+(y&3)*8192U+(y>>2)*160+(x>>1);
    int end=x+16;
    RECT r;
    int ink=-1;
    r.top=ymap[y];
    r.bottom=ymap[y+1];
    while (x<end) {
        int i;
        Byte b=*line++, was=*old;
        *old++=b;
        if (same && b==was && ink<0) {
            x+=2;
            continue;
        }
        for (i=0;i<2;i++,x++) {
            int c;
            if (same && !((b^was)&0xf0)) c=-1;
            else {
                c=b>>4;
                if (mono) c=c==0 || c==1 || c==3 ? 0 : 15;
            }
            if (c!=ink) {
                r.right=x*sx;
                if (ink>=0) FillRect(dc,&r,brush[ink]);
                r.left=r.right;
                ink=c;
            }
            b<<=4;
            was<<=4;
        }
    }
    if (ink>=0) {
        r.right=x*sx;
        FillRect(dc,&r,brush[ink]);
    }
}

static void render(HDC dc)
{
    int row;
    for (row=0;row<25;row++) {
        DWORD mask=damage[row];
        int col=0;
        while (mask) {
            if (mask&1) {
                unsigned tag=row*20+col+1;
                int slot=(row*11+col)&63, i;
                int same=!repaint && cache[slot].tag==tag;
                for (i=0;i<8;i++)
                    scan(dc,row*8+i,col*16,cache[slot].bytes[i],same);
                cache[slot].tag=tag;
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
