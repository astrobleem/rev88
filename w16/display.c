/* Use negotiated device-indexed rows on enhanced W16. Stock releases
   expand changed runs into solid GDI rectangles without a DIB overlay. */
#include <windows.h>
#include <string.h>
#include "front.h"
#include "display.h"
#include "packed4.h"
#include "lt_gfx.h"

typedef unsigned char Byte;
static HWND window;
static Byte pixels[LT_GFX_BYTES];
static int sx, mono, repaint, packed;
static unsigned ymap[201];
static HBRUSH brush[16];
/* Retain up to 16 recently drawn 16x8 tiles. A tag mismatch only costs
   a redraw. A second full framebuffer would crowd out W16's file bank. */
static struct { unsigned tag; Byte bytes[8][8]; } cache[16];
static const Byte ega[16][3]={
    {0,0,0},{0,0,170},{0,170,0},{0,170,170},
    {170,0,0},{170,0,170},{170,85,0},{170,170,170},
    {85,85,85},{85,85,255},{85,255,85},{85,255,255},
    {255,85,85},{255,85,255},{255,255,85},{255,255,255}
};
static unsigned long damage[25];
static int reduced, pending;
int display_pending(void) { return pending; }
static HGLOBAL film;
static Byte __far *image;
static void camera_cache(int active)
{
    if (active==reduced) return;
    reduced=active;
    /* One cached nibble per 2x2 camera cell. Release this optional
       block before doing any garage I/O. A memory miss keeps the
       ordinary tagged tile path. */
    if (active) {
#ifndef REV_ART_STREAM
        film=GlobalAlloc(GMEM_FIXED,80*88);
        if (film) image=GlobalLock(film);
#endif
    } else if (film) {
        if (image) GlobalUnlock(film);
        GlobalFree(film);
        film=NULL;
        image=NULL;
    }
}
static const Byte average[256] = {
    0,1,8,8,4,5,8,8,8,8,8,3,6,5,6,7,
    1,1,8,9,5,5,8,9,8,9,3,9,5,9,7,7,
    8,8,2,3,8,8,8,7,8,3,10,10,6,7,10,7,
    8,9,3,3,8,9,8,7,3,9,10,11,7,7,7,11,
    4,5,8,8,4,5,6,6,6,5,6,7,12,12,12,7,
    5,5,8,9,5,5,5,13,5,9,7,7,12,13,7,13,
    8,8,8,8,6,5,6,7,6,8,7,7,12,12,7,7,
    8,9,7,7,6,13,7,7,7,7,7,11,7,13,14,15,
    8,8,8,3,6,5,6,7,8,9,7,7,6,13,7,7,
    8,9,3,9,5,9,8,7,9,9,7,11,13,13,7,7,
    8,3,10,10,6,7,7,7,7,7,10,11,7,7,14,15,
    3,9,10,11,7,7,7,11,7,11,11,11,7,7,15,15,
    6,5,6,7,12,12,12,7,6,13,7,7,12,13,14,7,
    5,9,7,7,12,13,12,13,13,13,7,7,13,13,7,15,
    6,7,10,7,12,7,7,14,7,7,14,15,14,7,14,15,
    7,7,7,11,7,13,7,15,7,7,15,15,7,15,15,15,
};

unsigned char __far *window_pixels(void) { return pixels; }

int display_open(HWND w, int width, int height)
{
    int i;
    window=w;
    sx=width>=640 ? 2 : 1;
    mono=width==640 && height==200;
    packed=mono ? 0 : -1;
    for (i=0;i<=200;i++) ymap[i]=((unsigned)i*(height/10))/20;
    for (i=0;i<16;i++) {
        brush[i]=CreateSolidBrush(RGB(ega[i][0],ega[i][1],ega[i][2]));
        if (!brush[i]) return 0;
    }
    return 1;
}

void display_leave_camera(void)
{
    camera_cache(0);
    pending=0;
    repaint=1;
    /* F7 may reopen the camera before the next timer draws the bench.
       In that case rebuild the entire replacement cache from the image. */
    window_mark(0,0,320,200);
}

void display_close(void)
{
    int i;
    camera_cache(0);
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
        /* Avoid a FillRect call for every individual dither dot. Group
           the four samples of each F7 picture cell. The HUD and all
           bench controls retain their full resolution. */
        int half=reduced && j<182;
        int at=half ? (j&~1) : j;
        Byte __far *past=image && y<176 ? image+at*40+(x>>2) : NULL;
        const Byte *line=pixels+(at&3)*8192U+(at>>2)*160+(x>>1);
        int pos=0,left=0,ink=-1;
        unsigned seen=0;
        while(pos<16) {
            Byte b=*line++,was=*old;
            if (half) {
                int c=average[(average[b]<<4)|average[line[8191]]];
                b=(Byte)(c*17);
                if (past) {
                    int off=pos>>2;
                    Byte v=past[off];
                    was=(Byte)(((pos&2) ? v&15 : v>>4)*17);
                    if (j&1) past[off]=(Byte)((pos&2) ? (v&240)|c : (v&15)|(c<<4));
                }
            }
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

/* A dirty tile row can be sent as a single horizontal extent. Consecutive
   source rows in one four-bank group have a constant stride of 8192.
   Stop at a bank wrap or a change in the vertical stretch factor. */
static int draw_packed(HDC dc,DWORD begin)
{
    Packed4 b;
    int row;
    b.sx=(Byte)sx;
    b.pitch=8192;
    for(row=0;row<25;row++) {
        DWORD m=damage[row];
        int left=0,w=0,i=row*8;
        if(!m) continue;
        while(!(m&1)) { left+=16; m>>=1; }
        while(m) { w+=16; m>>=1; }
        b.left=(short)(left*sx);
        b.width=(WORD)w;
        while(i<(row+1)*8) {
            b.bits=pixels+(i&3)*8192U+(i>>2)*160+(left>>1);
            b.top=(short)ymap[i];
            b.sy=(Byte)(ymap[i+1]-ymap[i]);
            b.rows=1;
            ++i;
            while((i&3) && ymap[i+1]-ymap[i]==b.sy) {
                ++b.rows;
                ++i;
            }
            if(Escape(dc,W16_PACKED4,sizeof(b),(LPCSTR)&b,NULL)<=0) return 0;
        }
        damage[row]=0;
        /* Let USER deliver pedal, shift and exit events between bands.
           The next timer continues the snapshot. WM_PAINT and the
           bench always run to completion. */
        if (window_audio_progress()-begin>=60 && !repaint && window_camera()) {
            while (++row<25)
                if (damage[row]) { pending=1; break; }
            break;
        }
    }
    return 1;
}

static void render(HDC dc)
{
    int row,cleared=0;
    RECT bg;
    DWORD begin=GetTickCount();
    pending=0;
    if (packed<0) {
        WORD query=W16_PACKED4;
        packed=Escape(dc,QUERYESCSUPPORT,sizeof(query),(LPCSTR)&query,NULL)>0;
    }
    if (packed) {
        if (draw_packed(dc,begin)) {
            repaint=0;
            return;
        }
        /* A later rejection may have followed a partially sent frame.
           Rebuild every cell through ordinary GDI and stay on that path. */
        packed=0;
        repaint=1;
        window_mark(0,0,320,200);
    }
    camera_cache(window_camera());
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
                int slot=(row*11+col)&15, same;
                /* At least four complete cache misses in a horizontal band
                   can be cleared together without disturbing a cached tile. */
                if(!image && !cleared && !skip && (mask&15)==15 && col<=16 &&
                   cache[slot].tag!=tag &&
                   cache[(slot+1)&15].tag!=tag+1 &&
                   cache[(slot+2)&15].tag!=tag+2 &&
                   cache[(slot+3)&15].tag!=tag+3) {
                    bg.left=col*16*sx;
                    bg.right=(col+4)*16*sx;
                    bg.top=ymap[row*8];
                    bg.bottom=ymap[row*8+8];
                    if(FillRect(dc,&bg,brush[0])) skip=4;
                }
                same=!cleared && !skip && !repaint && ((image && row<22) || cache[slot].tag==tag);
                tile(dc,row*8,col*16,&cache[slot].bytes[0][0],same,cleared||skip);
                if(skip) --skip;
                cache[slot].tag=tag;
                /* Yield to the USER queue between batches of complete
                   tiles. The packed snapshot stays fixed until the
                   remaining damage has been painted. Finish any group
                   we have already cleared, as well as WM_PAINT. */
                if (window_audio_progress()-begin>=80 && reduced &&
                    !repaint && !cleared && !skip) {
                    damage[row]&=~((2UL<<col)-1);
                    pending=1;
                    return;
                }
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
