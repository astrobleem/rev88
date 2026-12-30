/* Drive the Win16 drawing adapter against a memory DC on the host.
   Check a sliced update against a cold full repaint, including a
   mode switch during presentation, failed allocations and key-up. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "../w16/display.h"
#include "../w16/front.h"
#include "../w16/packed4.h"

typedef unsigned char Byte;
static Byte screen[480][640],reference[480][640],block[7040];
static unsigned long ticks;
static int width,height,view,allow,allocated,locked,brushes,delay;
static int calls,releases,progress,capable,queries,packets,fail;

int Escape(HDC dc,int fn,int size,LPCSTR data,void *out)
{
    const Packed4 *b=(const Packed4 *)data;
    int x,y,yy;
    assert(dc==screen && !out && height!=0);
    if(fn==QUERYESCSUPPORT) {
        assert(size==2 && *(const WORD *)data==W16_PACKED4);
        ++queries;
        return capable;
    }
    assert(capable && fn==W16_PACKED4 && size==sizeof(*b));
    if(++packets==fail) return 0;
    ticks+=delay;
    assert(b->rows && b->rows<=4 && b->pitch==8192);
    assert(b->sx==width/320 && b->sy && b->sy<=3);
    assert(b->left>=0 && b->left+b->width*b->sx<=width);
    assert(b->top>=0 && b->top+b->rows*b->sy<=height);
    for(y=0;y<b->rows;y++) {
        const Byte *p=b->bits+y*b->pitch;
        assert(p>=window_pixels() && p+b->width/2<=window_pixels()+32768);
        for(yy=0;yy<b->sy;yy++)
            for(x=0;x<b->width;x++)
                memset(screen[b->top+y*b->sy+yy]+b->left+x*b->sx,
                       (p[x>>1]>>((x&1)?0:4))&15,b->sx);
    }
    return 1;
}

int window_camera(void) { return view; }
unsigned long GetTickCount(void) { return ticks; }
unsigned long window_audio_progress(void) { ++progress; return ++ticks; }
void *GlobalAlloc(int flags,unsigned bytes)
{
    assert(view && !allocated && flags==GMEM_FIXED && bytes==sizeof(block));
    if (!allow) return NULL;
    allocated=1;
    memset(block,0x75,bytes);
    return block;
}
void *GlobalLock(HGLOBAL b)
{
    assert(allocated && b==block && !locked);
    if (allow==2) return NULL;
    locked=1;
    return block;
}
void GlobalUnlock(HGLOBAL b) { assert(b==block && locked); locked=0; }
void GlobalFree(HGLOBAL b)
{
    assert(b==block && allocated && !locked);
    allocated=0;
    ++releases;
}
HBRUSH CreateSolidBrush(DWORD color)
{
    assert(brushes<16 && color<0x1000000UL);
    return ++brushes;
}
void DeleteObject(HBRUSH b) { assert(brushes && b>=1 && b<=16); --brushes; }
HDC GetDC(HWND w) { assert(w==screen); return screen; }
void ReleaseDC(HWND w,HDC dc) { assert(dc==screen && w==screen); }
int FillRect(HDC dc,const RECT *r,HBRUSH b)
{
    int i;
    assert(dc==screen && b>=1 && b<=16);
    assert(r->left>=0 && r->right>r->left && r->right<=width);
    assert(r->top>=0 && r->bottom>r->top && r->bottom<=height);
    for (i=r->top;i<r->bottom;i++)
        memset(screen[i]+r->left,b-1,r->right-r->left);
    ++ticks;
    ++calls;
    return 1;
}

static void mark(int y,int n,int seed)
{
    int j,k;
    Byte *p=window_pixels();
    for (j=y;j<y+n;j++) {
        Byte *row=p+8192*(j&3)+160*(j>>2);
        for (k=0;k<160;k++) row[k]=(Byte)(j*13+65*k+seed);
    }
    window_mark(0,y,320,n);
}

static void complete(void)
{
    int count=0;
    do {
        window_flush();
        ++count;
        assert(count<510);
    } while (display_pending());
}

static void compare(void)
{
    memcpy(reference,screen,sizeof(screen));
    memset(screen,0xad,sizeof(screen));
    window_mark(0,0,320,200);
    display_paint(screen);
    assert(!display_pending() && !memcmp(reference,screen,sizeof(screen)));
}

static void exercise(int w,int h,int memory)
{
    int freed=releases;
    width=w;
    height=h;
    allow=memory;
    view=0;
    memset(screen,0xad,sizeof(screen));
    assert(display_open(screen,width,height));
    mark(0,200,1);
    complete();
    compare();
    view=1;
    mark(0,200,7);
    complete();
    assert((locked!=0)==(allow==1));
    mark(72,108,14);
    window_flush();
    assert(display_pending());
    complete();
    compare();
    if (locked) {
        calls=0;
        window_mark(0,0,320,176);
        complete();
        assert(!calls);
        /* Two F7 presses can land before another WM_TIMER. The old
           picture survives, but the replacement cache starts empty. */
        display_leave_camera();
        ++freed;
        mark(80,8,29);
        complete();
        calls=0;
        window_mark(0,0,320,176);
        complete();
        assert(!calls);
    }
    /* Repaint while motion is pending, then press F7 mid-frame. */
    mark(64,116,3);
    window_flush();
    assert(display_pending());
    window_mark(0,0,320,200);
    display_paint(screen);
    assert(!display_pending());
    compare();
    mark(40,96,4);
    window_flush();
    assert(display_pending());
    display_leave_camera();
    assert(!display_pending() && !locked && !allocated);
    view=0;
    mark(0,200,12);
    window_flush();
    assert(!display_pending() && !locked && !allocated);
    assert(releases==freed+(memory!=0));
    compare();
    view=1;
    mark(0,200,21);
    complete();
    display_close();
    assert(!brushes && !allocated && !locked);
    assert(releases==freed+2*(memory!=0));
}

static void check_pixels(void)
{
    int i,j,x,y;
    Byte *p=window_pixels();
    for(j=0;j<200;j++) {
        const Byte *line=p+8192*(j&3)+160*(j>>2);
        for(i=0;i<320;i++) {
            Byte c=(Byte)((line[i/2]>>((i&1)?0:4))&15);
            for(y=j*height/200;y<(j+1)*height/200;y++)
                for(x=i*width/320;x<(i+1)*width/320;x++) assert(screen[y][x]==c);
        }
    }
}

static void indexed(int w,int h)
{
    int previous;
    width=w; height=h;
    capable=allow=view=1;
    fail=calls=queries=packets=0;
    memset(screen,0xad,sizeof(screen));
    assert(display_open(screen,width,height));
    mark(0,200,123);
    complete();
    assert(queries==1 && packets>=50 && packets<=200 && !allocated && !calls);
    check_pixels();
    previous=packets;
    window_pixels()[3*8192+49*160+159]^=255;
    window_mark(318,199,2,1);
    window_mark(0,199,2,1);
    complete();
    assert(packets>previous && packets<=previous+8 && !calls);
    check_pixels();
    compare();
    delay=37;
    mark(0,200,77);
    window_flush();
    assert(display_pending());
    complete();
    check_pixels();
    mark(40,120,13);
    window_flush();
    assert(display_pending());
    window_mark(0,0,320,200);
    display_paint(screen);
    assert(!display_pending());
    check_pixels();
    mark(0,200,12);
    window_flush();
    assert(display_pending());
    display_leave_camera();
    assert(!display_pending());
    view=0;
    mark(0,200,17);
    window_flush();
    assert(!display_pending());
    check_pixels();
    delay=0;
    view=1;
    fail=packets+5;
    mark(80,64,42);
    complete();
    assert(calls && locked && packets==fail);
    compare();
    view=0;
    mark(0,200,11);
    complete();
    check_pixels();
    assert(queries==1 && packets==fail && !locked);
    display_close();
    assert(!brushes && !allocated);
}

int main(void)
{
    exercise(640,480,1);
    exercise(640,350,0);
    exercise(640,200,2);
    exercise(320,200,1);
    indexed(320,200);
    indexed(640,350);
    indexed(640,480);
    assert(progress);
    puts("W16 packed rows, fallback, camera batches, cache and redraw checks passed.");
    return 0;
}
