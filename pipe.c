/* Wheel camera. All expensive sampling and lighting are done offline.
   At playback, the wheel, exhaust and body can be addressed independently,
   even when the video adapter drops repaints. */
#include <string.h>
#ifdef __WATCOMC__
#include <i86.h>
#endif
#include "pipe.h"
#if defined(__WATCOMC__) && defined(PC_GRAPHICS) && !defined(REV_PC98)
#include "pcgfx.h"
#define CGA_CAR
static int native_cga;
/* 91 rows of 80 bytes per CGA bank, and a 27 x 80 density map. */
#define CGA_DENSITY (bench_store+8192+91*80)
#else
#define native_cga 0
#endif

typedef FilmByte Byte;
typedef unsigned short Word;

/* Every copy here is between disjoint rows or sprite buffers. */
#if defined(__WATCOMC__) && !defined(REV_W16)
static void transfer(void __far *dst,const void __far *src,unsigned n);
#pragma aux transfer = \
    "push ds" "mov ds,dx" "cld" "shr cx,1" "rep movsw" "jnc even" "movsb" "even: pop ds" \
    parm [es di] [dx si] [cx] modify exact [si di cx]
static void chip_write(Byte __far *dst,const Byte *src);
#pragma aux chip_write = "cld" "movsw" "movsw" parm [es di] [si] modify exact [si di]
static void chip_read(Byte *dst,const Byte __far *src);
#pragma aux chip_read = "mov ax,es:[si]" "mov [di],ax" "mov ax,es:[si+2]" "mov [di+2],ax" \
    parm [di] [es si] modify exact [ax]
#else
#ifdef __WATCOMC__
#define transfer _fmemcpy
#else
#define transfer memcpy
#define _fmemset memset
#endif
#define chip_write(d,s) transfer(d,s,4)
#define chip_read(d,s) transfer(d,s,4)
#endif

#include "contact.h"
#ifdef REV_ART_BANKS
#include "wheel.h"
#else
#define FILM_BANK __far
#include "pipeart.h"
#endif
static Byte __far *surface;
static const unsigned *row;
static int cloudy,dyno;

#define TOP 72
#define END 180
#define STRIDE 160
#define COLS 80
#define VAPOR_BYTES (96*40/2)

#if flare_bytes > 152*150-STRIDE*(END-TOP)-1536
#error Enlarged flame frame exceeds the shared workspace
#endif
#ifndef REV_W16
/* Keep the clean metal and rubber behind moving smoke in the garage
   buffer. Only the portion touched by the plumes needs another copy. */
Byte bench_store[152*150];
static void shadow(int capture)
{
    int y;
    for (y=TOP;y<END;y++) {
        Byte __far *vis=surface+row[y];
        Byte *under=bench_store+STRIDE*(y-TOP);
        if (capture) transfer(under,vis,STRIDE);
        else transfer(vis,under,STRIDE);
    }
    if (!capture) pipe_damage(0,TOP,320,END-TOP);
}
#endif

static Byte __far *canvas(int y)
{
#ifndef REV_W16
    if (!native_cga && cloudy && y>=TOP && y<END) return bench_store+STRIDE*(y-TOP);
#endif
    return surface+row[y];
}

/* Logical rows move with the axle. Keep the clipped top of the picture
   instead of decompressing the entire car on every rebound. The first
   five rows hold suspension travel, the other eight are for AIR. */
static int rise;
#ifdef CGA_CAR
/* Packed CGA shifts the body at scanout. The 16-color renderer's
   clip rows can hold both bank addresses for a lap of the tire pen.
   Repeat the last 19 samples so a full streak can wrap in one pass. */
typedef struct {
    Byte *a,*b;
    Byte mask,ink;
} Stroke;
typedef char check_stroke_width[sizeof(Stroke)==6 ? 1 : -1];
static union {
    Stroke arc[256+19];
    Byte clip[5+8][STRIDE];
} overlay;
#define clipped overlay.clip
#else
static Byte clipped[5+8][STRIDE];
#endif

static Byte __far *at_height(int y,int height)
{
    if (y<height) return clipped[y+5];
    return canvas(y-height);
}

static Byte __far *car(int y)
{
    return at_height(y,rise);
}

/* Preserve the ground between and beside the tires. Only previously
   hidden asphalt is revealed under them. Forward copy on the way up,
   backward on the way down. The clipped logical rows retain their ID. */
static void fly(int to)
{
    int up=to>rise,i;
    for (i=0;i<FULL_ROWS+(int)sizeof(car_runs)/3;i++) {
        int k=up ? i : FULL_ROWS+(int)sizeof(car_runs)/3-1-i;
        int y=k,x=0,n=STRIDE;
        if (k>=FULL_ROWS) {
            const Byte *p=car_runs+3*(k-FULL_ROWS);
            y=p[0]; x=p[1]; n=p[2];
        }
        if (y>=to || y>=rise)
            transfer(at_height(y,to)+x,car(y)+x,n);
    }
    if (up) {
        const Byte *p=foot_runs;
        while (p<foot_runs+sizeof(foot_runs)) {
            int y=p[0],x=p[1],w=p[2];
            for (i=rise;i<to;i++)
                transfer(canvas(y-i)+x,under_tire+i*STRIDE+x,w);
            p+=3;
        }
    }
    rise=to;
    pipe_damage(0,0,320,168);
}

/* The CGA compositor projects exhaust patches onto the current
   body position before the suspension moves to the next position. */
static void body_patch(int y,int width,int height)
{
#ifdef CGA_CAR
    if (native_cga) {
        ga_patch(y,width,height);
        return;
    }
#endif
    if (y<0) { height+=y; y=0; }
    pipe_damage(0,y,width,height);
}

/* The stop-lamp patch travels with the body. Its inverse is the same
   XOR stream, so releasing the pedal recovers every original pixel. */
#ifdef CGA_CAR
/* Each XOR delta is taken after the nonlinear palette conversion.
   Byte offsets are relative to the start of a mode 04h scanline. */
static void cga_stop(int pose)
{
    const Byte *p=brake4;
    while (p<brake4+sizeof(brake4)) {
        Byte *d=GA_ROW(p[0]+pose)+p[1];
        int n=p[2];
        p+=3;
        while (n--) *d++^=*p++;
    }
    pipe_damage(0,6+pose,180,46);
}
#endif

static void brake_light(int drop)
{
    const Byte *p=brake_lens;
    while (p<brake_lens+sizeof(brake_lens)) {
        Byte __far *a=car(p[0]+drop)+p[1];
        int n=p[2];
        p+=3;
        while (n--) *a++^=*p++;
    }
    body_patch(6+drop-rise,180,46);
}

/* Shift damage along with the translated wheel. */
static void wheel_box(int x,int y,int w,int h)
{
    pipe_damage(x,y-rise,w,h);
}

/* Small chips in two depths of asphalt. Each chip has a projected
   origin and intercept. Its path runs down to the left, ending at the
   edge of the shot. Do not wrap vertically into another part of the
   floor or scroll the contact shadow along with the ground. */
static const Byte stones[][3]={
    {  0,174,1},{  8,174,0},{ 24,185,3},{ 42,178,2},{ 61,170,0},
    { 72,184,4},{ 76,183,0},{ 96,172,1},{118,177,0},{146,186,2},
    {158,174,3},{174,180,0},{194,186,3},{208,168,2},{211,169,0},
    {222,184,2},{238,172,4},{251,179,0},
    {  4,181,3},{ 18,180,0},{ 32,191,1},{ 44,176,2},{ 63,183,4},
    { 67,183,0},{ 89,188,2},{ 96,196,4},{108,185,0},{119,189,1},
    {124,190,2},{132,194,2},{140,180,1},{155,191,3},{160,190,0},
    {174,183,4},{181,193,2},{198,196,1},{209,184,0},{223,195,3},
    {227,195,1},{245,189,4}
};
#define STONES (sizeof(stones)/sizeof(stones[0]))
static struct Pebble { Byte y,x,ink[4]; } pebbles[STONES];
static unsigned used;

#ifdef CGA_CAR
/* Stamps are two or three CGA bytes wide. When the horizontal phase
   starts halfway through a byte, keep its two uncovered pixels. */
static void cga_stone(struct Pebble *p,int ink)
{
    static const Byte flecks[5][2]={
        {0x51,0x55},{0x40,0x51},{0x54,0x17},{0x55,0xd5},{0x14,0x0d}
    };
    Byte *d=GA_ROW(p->y)+(p->x>>1);
    if (ink<0) {
        d[0]=p->ink[0]; d[1]=p->ink[1];
        if (p->x&1) d[2]=p->ink[2];
    } else {
        int a=flecks[ink][0],b=flecks[ink][1];
        p->ink[0]=d[0]; p->ink[1]=d[1];
        if (p->x&1) {
            p->ink[2]=d[2];
            d[0]=(d[0]&240)|(a>>4);
            d[1]=(Byte)((a<<4)|(b>>4));
            d[2]=(Byte)((d[2]&15)|(b<<4));
        } else {
            d[0]=(Byte)a; d[1]=(Byte)b;
        }
    }
}
#endif

static void road(int phase,int distant)
{
    static const Byte fleck[][4]={
        {0x88,0x08,0x88,0x88},{0x80,0x00,0x88,0x08},
        {0x88,0x80,0x08,0x87},{0x88,0x88,0x78,0x88},
        {0x08,0x80,0x00,0x78}
    };
    unsigned i;
    /* Unwind overlapping stones in reverse painter order. Packed
       positions can start on odd bytes, including in the last row. */
    while (used) {
        struct Pebble *p=&pebbles[--used];
#ifdef CGA_CAR
        if (native_cga) { cga_stone(p,-1); continue; }
#endif
        chip_write(canvas(p->y)+p->x,p->ink);
    }
    if (phase>=0) for (i=0;i<STONES;i++) {
        const Byte *s=stones[i];
        int x=(s[0]-(i<18 ? distant : phase))&255;
        if (x<=156) {
            int y=s[1]-(x>>3);
            struct Pebble *p;
            Byte __far *d;
            if (y>181 || y<166 || (y<171 && x>=49 && x<134)) continue;
            p=&pebbles[used++];
            p->x=(Byte)x; p->y=(Byte)y;
#ifdef CGA_CAR
            if (native_cga) { cga_stone(p,s[2]); continue; }
#endif
            d=canvas(y)+x;
            chip_read(p->ink,d);
            chip_write(d,fleck[s[2]]);
        }
    }
}

/* Each tread bit expands to black or dark gray. Each rim sample
   selects one of four metal shades. Expand a full byte per lookup. */
static const Word lugs[16] = {
    0x0000,0x0800,0x8000,0x8800,0x0008,0x0808,0x8008,0x8808,
    0x0080,0x0880,0x8080,0x8880,0x0088,0x0888,0x8088,0x8888
};
static const Byte pairs[16] = {
    0x00,0x08,0x07,0x0f,0x80,0x88,0x87,0x8f,
    0x70,0x78,0x77,0x7f,0xf0,0xf8,0xf7,0xff
};

#if defined(__WATCOMC__) && !defined(REV_W16)
/* Our small model keeps near data in SS. While DS streams far
   frames, BP addresses the cached spans and SS:BX the palette. */
#define TIRE ((Word *)(bench_store+sizeof(bench_store)-1536))
#define METAL (TIRE+512)
/* The 16 useful entries sit 16 bytes apart. Index with the raw
   density plus a bias for the current amount of smoke. */
#define RAMP ((Byte *)TIRE-482)
static void make_palette(void)
{
    int i;
    for (i=0;i<=240;i+=16) {
        RAMP[i]=0;
        RAMP[240+i]=(Byte)i;
    }
    for (i=0;i<256;i++) {
#ifdef CGA_CAR
        if (native_cga) {
            static const Byte shade[16]={0,1,4,5,16,17,20,21,64,65,68,69,80,81,84,85};
            /* 00 black, 01 cyan, 10 and 11 white. */
            TIRE[i]=shade[i>>4]|((unsigned)shade[i&15]<<8);
            ((Byte *)METAL)[i]=(Byte)(i|((i&170)>>1));
            continue;
        }
#endif
        TIRE[2*i]=lugs[i>>4];
        TIRE[2*i+1]=lugs[i&15];
        METAL[i]=pairs[i>>4]|((unsigned)pairs[i&15]<<8);
    }
}
/* The same row layout is reused for all wheel angles. In DOS keep
   the offset, segment and length of each visible run in the gap
   between the hot jet and the lookup tables. A new view, a change
   of destination (clean plate vs display) or height invalidates it. */
/* The cold 96 x 40 vapor patch and a hot flare share scratch.
   A narrower jet must not let the vapor decoder overwrite the runs. */
#define TIP_BYTES (flare_bytes>VAPOR_BYTES ? flare_bytes : VAPOR_BYTES)
#define RUN_OFFSET (STRIDE*(END-TOP)+((TIP_BYTES+1)&~1))
#define RUNS ((Word *)(bench_store+RUN_OFFSET))
#if RUN_OFFSET < 8192+91*80+27*80 || RUN_OFFSET & 1
#error Wheel schedule must follow both scratch areas and start on an even byte
#endif
typedef char check_jet_and_spans_fit[(RUN_OFFSET+
        2*(sizeof(tread_runs)+sizeof(rim_runs))+4+482+1536<=sizeof(bench_store)) ? 1 : -1];
#ifdef CGA_CAR
typedef char check_cga_hot_slots[flare_count==7 ? 1 : -1];
#endif
static Word *hub_list;

static Word *schedule(Word *p,const Byte __far *src,unsigned size,int unit)
{
    while (size) {
        int y=*src++,x=*src++,n=*src++;
        Byte __far *dst;
        if (dyno && y>=141) break;
#ifdef CGA_CAR
        if (native_cga) {
            y-=rise;
            *p++=n;
            *p++=_FP_OFF(GA_ROW(y))+x*(unit/2);
            size-=3;
            continue;
        }
#endif
        dst=canvas(y-rise)+unit*x;
        *p++=n;
        *p++=_FP_OFF(dst);
        *p++=_FP_SEG(dst);
        size-=3;
    }
    *p++=0;
    return p;
}

static void wheel_runs(void)
{
    hub_list=schedule(RUNS,tread_runs,sizeof(tread_runs),4);
    schedule(hub_list,rim_runs,sizeof(rim_runs),2);
}

#ifdef CGA_CAR
static void rubber4(const Word *list,const Byte __far *data,const Word *pal);
#pragma aux rubber4 = \
    "push bp" "push ds" "push ss" "pop es" "mov bp,bx" "mov ds,dx" "mov dx,ax" "cld" \
    "span: mov cx,[bp]" "jcxz finish" "mov di,[bp+2]" "add bp,4" \
    "pix: lodsb" "xor ah,ah" "mov bx,ax" "shl bx,1" \
    "add bx,dx" "mov ax,ss:[bx]" "stosw" "loop pix" "jmp short span" \
    "finish: pop ds" "pop bp" \
    parm [bx] [dx si] [ax] modify exact [ax bx cx dx si di es]
/* The two opcode bytes below are XLAT with an SS override. */
static void metal4(const Word *list,const Byte __far *data,const Word *pal);
#pragma aux metal4 = \
    "push bp" "push ds" "push ss" "pop es" "mov bp,bx" "mov ds,dx" "mov bx,ax" "cld" \
    "span: mov cx,[bp]" "jcxz finish" "mov di,[bp+2]" "add bp,4" \
    "pix: lodsb" 0x36 0xd7 "stosb" "loop pix" "jmp short span" \
    "finish: pop ds" "pop bp" \
    parm [bx] [dx si] [ax] modify exact [ax bx cx si di es]

/* Above the cold tip the 16-color canvas is idle after conversion.
   Store one fast tread and one rim in each 8 KiB bank. Warm each
   exposure on demand, then the run lists can copy native ink. */
static unsigned ready;
typedef char fast_wheel_fits[(2*tread_bytes+rim_bytes<=18*160 &&
         rim_count==8 && tread_count==6) ? 1 : -1];
static void warm_tire(Byte __far *dst,const Byte __far *src,const Word *pal,unsigned n);
#pragma aux warm_tire = \
    "push ds" "mov ds,dx" "mov dx,ax" "cld" \
    "pix: lodsb" "xor ah,ah" "mov bx,ax" "shl bx,1" \
    "add bx,dx" "mov ax,ss:[bx]" "stosw" "loop pix" "pop ds" \
    parm [es di] [dx si] [ax] [cx] modify exact [ax bx dx si di]
static void warm_rim(Byte __far *dst,const Byte __far *src,const Word *pal,unsigned n);
#pragma aux warm_rim = \
    "push ds" "mov ds,dx" "cld" "pix: lodsb" 0x36 0xd7 "stosb" "loop pix" "pop ds" \
    parm [es di] [dx si] [bx] [cx] modify exact [ax cx si di]
static void use_tire(const Word *list,const Byte __far *data);
#pragma aux use_tire = \
    "push bp" "push ds" "push ss" "pop es" "mov bp,bx" "mov ds,dx" "cld" \
    "span: mov cx,[bp]" "jcxz finish" "mov di,[bp+2]" "add bp,4" \
    "rep movsw" "jmp short span" "finish: pop ds" "pop bp" \
    parm [bx] [dx si] modify exact [cx si di es]
static void use_rim(const Word *list,const Byte __far *data);
#pragma aux use_rim = \
    "push bp" "push ds" "push ss" "pop es" "mov bp,bx" "mov ds,dx" "cld" \
    "span: mov cx,[bp]" "jcxz finish" "mov di,[bp+2]" "add bp,4" \
    "shr cx,1" "rep movsw" "jnc span" "movsb" "jmp short span" \
    "finish: pop ds" "pop bp" \
    parm [bx] [dx si] modify exact [cx si di es]
#endif
static void rubber(const Word *list,const Byte __far *data,const Word *pal);
#pragma aux rubber = \
    "push bp" "push ds" "mov bp,bx" "mov ds,dx" "mov dx,ax" "cld" \
    "span: mov cx,[bp]" "jcxz finish" "les di,[bp+2]" "add bp,6" \
    "pix: lodsb" "xor ah,ah" "mov bx,ax" "shl bx,1" "shl bx,1" \
    "add bx,dx" "mov ax,ss:[bx]" "stosw" "mov ax,ss:[bx+2]" "stosw" \
    "loop pix" "jmp short span" "finish: pop ds" "pop bp" \
    parm [bx] [dx si] [ax] modify exact [ax bx cx dx si di es]
static void metal(const Word *list,const Byte __far *data,const Word *pal);
#pragma aux metal = \
    "push bp" "push ds" "mov bp,bx" "mov ds,dx" "mov dx,ax" "cld" \
    "span: mov cx,[bp]" "jcxz finish" "les di,[bp+2]" "add bp,6" \
    "pix: lodsb" "xor ah,ah" "mov bx,ax" "shl bx,1" \
    "add bx,dx" "mov ax,ss:[bx]" "stosw" \
    "loop pix" "jmp short span" "finish: pop ds" "pop bp" \
    parm [bx] [dx si] [ax] modify exact [ax bx cx dx si di es]
#endif

/* Follow the actual edge of the bumper. Each group of eight tire
   pixels has five rows which the body can hide under compression.
   Draw only exposed rubber after suspension moves, including on a
   stationary wheel when the brake releases. */
static void shoulder(int frame,int pose)
{
    int i,j,first=pose>0 ? pose : 0;
    const Byte __far *bits=lip_tread+40*frame+8*first;
    for (i=first;i<5;i++) {
        for (j=0;j<8;j++) {
            int y=lip_top[j]+i-rise;
            Byte v=*bits++;
#ifdef CGA_CAR
            if (native_cga) {
                *(Word *)(GA_ROW(y)+36+2*j)=TIRE[v];
            } else
#endif
            {
                Word __far *dst=(Word __far *)(canvas(y)+72+4*j);
                dst[0]=lugs[v>>4];
                dst[1]=lugs[v&15];
            }
        }
    }
    if (first<5) wheel_box(144,lip_top[7]+first,64,lip_top[0]+5-lip_top[7]-first);
}

/* Keep all sprite walks in the far data segment or locked Win16 bank. */
static void tread(int frame)
{
#if defined(__WATCOMC__) && !defined(REV_W16)
#ifdef CGA_CAR
    if (native_cga && frame>=3) {
        Byte __far *cache=surface+(frame-3)*8192U;
        unsigned bit=1U<<(frame-3);
        if (!(ready&bit)) {
            warm_tire(cache,tread_frames+frame*tread_bytes,TIRE,tread_bytes);
            ready|=bit;
        }
        use_tire(RUNS,cache);
    } else if (native_cga) rubber4(RUNS,tread_frames+frame*tread_bytes,TIRE);
    else
#endif
    rubber(RUNS,tread_frames+frame*tread_bytes,TIRE);
#else
    const Byte __far *p=tread_runs, __far *pixels;
    unsigned n=sizeof(tread_runs);
#ifdef REV_ART_STREAM
    pixels=art_get(A_TREAD_FRAMES0+frame,tread_bytes);
    if(!pixels)return;
#else
    pixels=tread_frames+frame*tread_bytes;
#endif
    while (n) {
        int y=*p++, x=*p++, w=*p++;
        Word __far *dst=(Word __far *)(canvas(y-rise)+4*x);
        if (dyno && y>=141) {
            pixels+=w;
            n-=3;
            continue;
        }
        while (w--) {
            Byte v=*pixels++;
            *dst++=lugs[v>>4];
            *dst++=lugs[v&15];
        }
        n-=3;
    }
#ifdef REV_ART_STREAM
    art_drop();
#endif
#endif
    /* Tread glimpses above the bumper and the near contact patch. */
    wheel_box(248,9,24,8);
    wheel_box(168,78,40,8);
    wheel_box(144,86,80,50);
    wheel_box(152,136,80,dyno ? 5 : 16);
    if (!dyno) {
        wheel_box(168,152,88,14);
    }
}

static void hub(int frame)
{
#if defined(__WATCOMC__) && !defined(REV_W16)
#ifdef CGA_CAR
    if (native_cga && frame>=4) {
        Byte __far *cache=surface+2*tread_bytes+(frame-4)*8192U;
        unsigned bit=1U<<frame;
        if (!(ready&bit)) {
            warm_rim(cache,rim_frames+frame*rim_bytes,METAL,rim_bytes);
            ready|=bit;
        }
        use_rim(hub_list,cache);
    } else if (native_cga) metal4(hub_list,rim_frames+frame*rim_bytes,METAL);
    else
#endif
    metal(hub_list,rim_frames+frame*rim_bytes,METAL);
#else
    const Byte __far *p=rim_runs, __far *pixels;
    unsigned n=sizeof(rim_runs);
#ifdef REV_ART_STREAM
    pixels=art_get(A_RIM_FRAMES0+frame,rim_bytes);
    if(!pixels)return;
#else
    pixels=rim_frames+frame*rim_bytes;
#endif
    while (n) {
        int y=*p++, x=*p++, w=*p++;
        Byte __far *dst=canvas(y-rise)+2*x;
        while (w--) {
            Byte v=*pixels++;
            *dst++=pairs[v>>4];
            *dst++=pairs[v&15];
        }
        n-=3;
    }
#ifdef REV_ART_STREAM
    art_drop();
#endif
#endif
    wheel_box(RIM_BOX);
}

static void jet_frame(int frame,int drop)
{
    const Byte __far *p=flare_runs;
    unsigned n=sizeof(flare_runs);
#ifdef REV_W16
    Byte work[flare_bytes],*pixels=work;
#else
    /* Jet scratch precedes the cached spans and palette. */
    Byte *pixels=bench_store+STRIDE*(END-TOP);
#endif
#ifdef REV_ART_STREAM
    {
        const Byte __far *encoded=art_get(A_FLARE_FRAMES,N_FLARE_FRAMES);
        if(!encoded)return;
        pipe_expand(pixels,encoded+flare_offset[frame],flare_bytes);
        art_drop();
    }
#else
    pipe_expand(pixels,flare_frames+flare_offset[frame],flare_bytes);
#endif
    while (n) {
        int y=*p++, x=*p++, w=*p++;
        transfer(canvas(y+drop)+x,pixels,w);
        pixels+=w;
        n-=3;
    }
    body_patch(75+drop,110,53);
}

/* One density byte picks four mask-and-ink pairs. On DOS the clean
   lines are adjacent and the display lines live 8192 bytes apart.
   Four output rows share one lookup and one screen-space threshold. */
#if defined(__WATCOMC__) && !defined(REV_W16)
static void paint(Word __far *dst,const Word *src,const Byte *levels,const Word *colors);
#pragma aux paint = \
    "push bp" "mov bp,bx" "mov cx,80" "cld" \
    "pix: mov bx,dx" "add bl,ds:[bp]" "adc bh,0" "inc bp" \
    "mov ax,[si+160]" "and ax,[bx+4]" "or ax,[bx+6]" "mov es:[di+8192],ax" \
    "mov ax,[si+320]" "and ax,[bx+8]" "or ax,[bx+10]" "mov es:[di+16384],ax" \
    "mov ax,[si+480]" "and ax,[bx+12]" "or ax,[bx+14]" "mov es:[di+24576],ax" \
    "lodsw" "and ax,[bx]" "or ax,[bx+2]" "stosw" "loop pix" "pop bp" \
    parm [es di] [si] [bx] [dx] modify exact [ax bx cx si di]

/* All 128 tiles are 4 x 3 cells. At full density expand a whole
   20-tile strip at once. ES walks the tile IDs, DS the tile bank,
   and SS holds the unpacked rows of 80 one-byte densities each. */
static void tile_strip(Byte *dst,const Byte __far *map,const Byte __far *tiles);
#pragma aux tile_strip = \
    "push bp" "push ds" "mov bp,ax" "mov ds,dx" "mov cx,20" \
    "tile: mov al,es:[di]" "inc di" "cbw" "shl ax,1" "shl ax,1" \
    "mov bx,ax" "shl ax,1" "add bx,ax" \
    "mov ax,[bx+si]" "mov [bp],ax" "mov ax,[bx+si+2]" "mov [bp+2],ax" \
    "mov ax,[bx+si+4]" "mov [bp+80],ax" "mov ax,[bx+si+6]" "mov [bp+82],ax" \
    "mov ax,[bx+si+8]" "mov [bp+160],ax" "mov ax,[bx+si+10]" "mov [bp+162],ax" \
    "add bp,4" "loop tile" "pop ds" "pop bp" \
    parm [ax] [es di] [dx si] modify exact [ax bx cx di]

/* Saturating subtract through SS:XLAT. The twelve density samples
   occupy three rows of four on the destination. */
static void ramp_tile(Byte *dst,const Byte __far *src,Byte *lut);
#pragma aux ramp_tile = \
    "push ds" "push ss" "pop es" "mov ds,dx" "mov cx,3" "cld" \
    "line: lodsb" 0x36 0xd7 "stosb" "lodsb" 0x36 0xd7 "stosb" \
    "lodsb" 0x36 0xd7 "stosb" "lodsb" 0x36 0xd7 "stosb" \
    "add di,76" "loop line" "pop ds" \
    parm [di] [dx si] [bx] modify exact [ax cx si di es]
#endif

/* The movie is a set of independently addressable tile maps. At low
   slip the visible area starts at the contact patch. With the wheel
   stopped, the remaining film plays through the fade. */
static void smoke(const Motor *m,unsigned clock)
{
    int band,x,y;
    int heat=m->smoke;
    int live=m->wheel-m->shaft>440;
    int frame=(clock>>3)%12;
    int fade=live ? ((240-heat)*5)>>3 : ((240-heat)*3)>>2;
    const Byte __far *map;
    Byte work[COLS*3],*block=work;
#ifdef CGA_CAR
    /* Generate the density map after the flare has been drawn.
       Its last 352 bytes can now reuse that scratch space. */
    if (native_cga) {
        block=CGA_DENSITY;
        ga_cloud(block,fog_tint[0]);
    }
#endif
#ifndef REV_W16
    if (clock&4) frame+=12;
#endif
    if (heat<96) fade+=(96-heat)*(live ? 15 : 10)/16;
    map=smoke_movie+180*frame;
    for (band=0;band<9;band++) {
#if defined(__WATCOMC__) && !defined(REV_W16)
        if (heat>=240) {
            tile_strip(block,map,smoke_tiles);
            map+=20;
        } else
#endif
        for (x=0;x<20;x++) {
            const Byte __far *src=smoke_tiles+12*(*map++);
            Byte *dst=block+4*x;
            int dim=fade;
            if (live && heat<240) {
                int r=14-x;
                if (r<0) r=-r;
                r=(r+(band<=7 ? 2*(7-band) : 2))*11-heat;
                if (r>0) dim+=r;
            }
#if defined(__WATCOMC__) && !defined(REV_W16)
            ramp_tile(dst,src,RAMP+(dim>=240 ? 0 : (240-dim)&240));
#else
            for (y=0;y<3;y++) {
                if (!dim) {
                    *(Word *)dst=*(const Word __far *)src;
                    *(Word *)(dst+2)=*(const Word __far *)(src+2);
                } else {
                    int i;
                    for (i=0;i<4;i++) dst[i]=src[i]>dim ? (Byte)((src[i]-dim)&240) : 0;
                }
                if (y<2) {
                    src+=4;
                    dst+=COLS;
                }
            }
#endif
        }
#ifdef CGA_CAR
        if (native_cga) { block+=COLS*3; continue; }
#endif
        for (y=0;y<3;y++) {
            int start=TOP+12*band+4*y;
            const Byte *levels=block+y*COLS;
#if defined(__WATCOMC__) && !defined(REV_W16)
            paint((Word __far *)(surface+row[start]),(const Word *)canvas(start),levels,fog_tint[0]);
#else
            int j;
            for (j=0;j<4;j++) {
                const Word __far *src=(const Word __far *)canvas(start+j);
                Word __far *dst=(Word __far *)(surface+row[start+j]);
                for (x=0;x<COLS;x++) {
                    const Word *t=fog_tint[levels[x]>>4]+j*2;
                    dst[x]=(src[x]&t[0])|t[1];
                }
            }
#endif
        }
    }
    pipe_damage(0,TOP,320,END-TOP);
}

/* A tire-pen line on the outside shoulder gives the eye a single
   reference per revolution. Lengthen the exposure with wheel speed.
   The shaft may be stationary throughout the sweep. */
static Byte saved[20][2];
static int pos,length;

#ifdef CGA_CAR
/* The yellow stripe grazes the edge of the wheel well. Its rectangular
   bounds include a few fender pixels. Restore only the touched pairs. */
static void trace_path(void)
{
    int i;
    for(i=0;i<256+19;i++) {
        Stroke *p=overlay.arc+i;
        int k=2*((i-19)&255),x=mark_arc[k],y=mark_arc[k+1];
        p->a=GA_ROW(y)+(x>>1);
        p->b=GA_ROW(y+1)+(x>>1);
        p->mask=x&1 ? 0x0f : 0xf0;
        p->ink=p->mask&0xaa;
    }
}

/* Step away from the tip on restore. Paint from the tail back to the
   tip, using the dim ink for samples 12..19. Adjacent samples overlap. */
static void strike(Stroke *tip,int n,int erase);
#pragma aux strike = \
    "push bp" "or dx,dx" "jnz restore_mark" \
    "mov ax,cx" "dec ax" "shl ax,1" "mov si,offset saved" "add si,ax" \
    "sub bx,ax" "sub bx,ax" "sub bx,ax" \
    "draw_mark: mov bp,[bx]" "mov di,[bx+2]" "mov dx,[bx+4]" \
    "cmp cx,12" "jbe light" "xor dh,dl" "light: not dl" \
    "mov al,[bp]" "mov ah,[di]" "mov [si],ax" \
    "and al,dl" "or al,dh" "mov [bp],al" \
    "and ah,dl" "or ah,dh" "mov [di],ah" \
    "add bx,6" "sub si,2" "loop draw_mark" "jmp short done" \
    "restore_mark: mov si,offset saved" "cld" \
    "next_mark: mov bp,[bx]" "mov di,[bx+2]" "mov dl,[bx+4]" "mov dh,dl" "not dh" \
    "lodsw" "and al,dl" "and ah,dl" "and [bp],dh" "or [bp],al" \
    "and [di],dh" "or [di],ah" "sub bx,6" "loop next_mark" "done: pop bp" \
    parm [bx] [cx] [dx] modify exact [ax bx cx dx si di]

#endif

static void paint_line(int erase)
{
    int count,x0=160,x1=0,y0=200,y1=0;
#ifdef CGA_CAR
    if (native_cga) {
        /* The arc's furthest sample from the middle is five pixel
           pairs horizontally and 17 scan lines vertically (panels.py). */
        int k=2*((pos-(length/2-1))&255);
        int x=mark_arc[k],y=mark_arc[k+1];
        strike(overlay.arc+19+pos,length,erase);
        if (length==4) pipe_damage(2*x-2,y-4,6,10);
        else pipe_damage(2*x-10,y-17,22,36);
        return;
    }
#endif
    for (count=0;count<length;count++) {
        int i=erase ? count : length-1-count;
        int k=2*((pos-i)&255);
        int x=mark_arc[k],y=mark_arc[k+1]-rise;
        {
            Byte __far *a=canvas(y)+x;
            Byte __far *b=canvas(y+1)+x;
            if (erase) {
                /* Neighboring samples may overlap. Unwind in reverse. */
                *a=saved[i][0];
                *b=saved[i][1];
            } else {
                saved[i][0]=*a;
                saved[i][1]=*b;
                *a=*b=(Byte)(i<3 ? 0xee : i<7 ? 0xe6 : i<12 ? 0x66 : 0x88);
            }
        }
        if (x<x0) x0=x;
        if (x>x1) x1=x;
        if (y<y0) y0=y;
        if (y>y1) y1=y;
    }
    pipe_damage(x0*2,y0,(x1-x0+1)*2,y1-y0+2);
}

/* The sprung panels follow both sides of the arch, down to the chrome
   and exhaust tip. Move the visible runs in safe row order. At each
   step in the silhouette, keep the five road rows the edge can cover.
   The two edges never cross one another, the pen mark or a tread run. */
static Byte apron[5][STRIDE];

static void edge(int y,int start,int end,int width,int old,int at)
{
    int i;
    if (width && old<=0 && at>0) {
        for (i=0;i<5;i++)
            transfer(apron[i]+end,car(y+i+1)+end,width);
    }
    transfer(car(y+at)+start,car(y+old)+start,
             start ? STRIDE-start : end+width);
    if (width)
        for (i=at;i<old;i++) {
            Byte __far *dst=car(y+i+1)+end;
            if (i<0) _fmemset(dst,0,width); /* inner wheel well */
            else transfer(dst,apron[i]+end,width);
        }
}

static void suspension(int old,int at,int dirty)
{
    int i;
    if (old!=at) {
        for (i=0;i<132;i++) {
            int y=at>old ? 131-i : i;
            int l=body_left[y+1],r=body_right[y];
            edge(y,0,l,body_left[y]-l,old,at);
            if (r<STRIDE) edge(y,r,r,body_right[y+1]-r,old,at);
        }
        /* Preserve the four-row stipple at the top of the moving panel. */
        if (at>0) {
            for (i=0;i<at;i++)
                transfer(car(i),car(at+((i+8-at)&3)),STRIDE);
        }
    }
    if (dirty) {
        /* Cover the union, including the lip exposed by a jump
           from full compression straight to full extension. */
        int top=(old<at ? old : at)-rise;
        int end=(old>at ? old : at)-rise;
        pipe_damage(0,0,320,49+end);
        pipe_damage(0,49+top,216,37+end-top);
        pipe_damage(0,86+top,144,51-top);
        pipe_damage(302,49+top,18,77-top);
    }
}

/* The face of the near drum is foreshortened. Step each rib down
   across the shaft, with a bright upper facet and a trailing shadow.
   The stand and the suspension are mutually exclusive, so the apron
   can save both scan lines without another copy of the roller bed. */
static void roller(int frame,int erase)
{
    int i;
    for (i=0;i<3;i++) {
        int part,y=roller_ribs[frame*3+i];
        if (!y) continue;
        for (part=0;part<3;part++) {
            int x=78+9*part;
            Byte __far *lip=surface+row[y+part-1]+x;
            Byte __far *shade=surface+row[y+part]+x;
            Byte *old=apron[i]+18*part;
            if (erase) {
                transfer(lip,old,9);
                transfer(shade,old+9,9);
            } else {
                int j;
                transfer(old,lip,9);
                transfer(old+9,shade,9);
                for (j=0;j<9;j++) {
                    lip[j]=(Byte)(y<153 ? 0x87 : (j&1) ? 0xf7 : 0x77);
                    shade[j]=(Byte)(y<153 ? 0x08 : 0x88);
                }
            }
        }
        pipe_damage(156,y-1,54,4);
    }
}

/* Small, translucent idle pulses. Restore the cold plate on the same
   pass so repeated puffs never accumulate into a solid cloud. */
static void vapor(int frame,int drop)
{
#ifdef REV_W16
    Word cold[40*24];
#else
    Word *cold=(Word *)(bench_store+STRIDE*(END-TOP));
#endif
    int top=76+drop,x,y;
    pipe_expand((Byte *)cold,vapor_bg,VAPOR_BYTES);
    for (y=0;y<40;y++) {
        const Byte __far *levels=vapor_levels+120*(frame<0 ? 0 : frame)+(y>>2)*12;
        Word __far *dst=(Word __far *)(canvas(top+y));
        const Word *base=cold+y*24;
        if (frame<0) transfer(dst,base,48);
        else for (x=0;x<24;x++) {
            int b=levels[x>>1];
            int level=(x&1) ? b&15 : b>>4;
            const Word *pair=fog_tint[level]+(y&3)*2;
            dst[x]=(base[x]&pair[0])|pair[1];
        }
    }
    body_patch(top,96,40);
}

/* Slow motion uses actual angle. At higher speeds sample the shutter
   bank in forward order so that a skipped frame cannot reverse motion. */
static int phase(const Motor *m,int repeats,int count,int previous,unsigned short *when,int fresh)
{
    int start=m->wheel>=750 ? count : 0;
    if (fresh || m->wheel<7344/(repeats*count) || (previous>=count)!=(start!=0)) {
        *when=m->ticks;
        return start+((unsigned)m->wheel_phase*(repeats*count)/256U)%count;
    }
    if ((unsigned short)(m->ticks-*when)<(start ? 2U : 3U)) return previous;
    *when=m->ticks;
    return previous+1==start+count ? start : previous+1;
}

#ifdef REV_W16
/* The cloud is blended into W16's single RAM surface. Rebuilding the
   layers there does not invalidate the unchanged rows on the display. */
static void restore(const Byte __far *r,int first,int lines)
{
    int i;
    for (i=0;i<4;i++)
        r=pipe_expand(surface+row[first+i],r,(lines/4)*STRIDE);
}
#endif

#ifdef REV_ART_STREAM
static void unpack_asset(unsigned id,unsigned size,int first,int lines)
{
    const Byte __far *data=art_get(id,size);
    if(data)pipe_unpack(data,first,lines);
    art_drop();
}
static void restore_asset(unsigned id,unsigned size,int first,int lines)
{
    const Byte __far *data=art_get(id,size);
    if(data)restore(data,first,lines);
    art_drop();
}
#define UNPACK(name,UPPER,first,lines) unpack_asset(A_##UPPER,N_##UPPER,first,lines)
#define RESTORE(name,UPPER,first,lines) restore_asset(A_##UPPER,N_##UPPER,first,lines)
#else
#define UNPACK(name,UPPER,first,lines) pipe_unpack(name,first,lines)
#define RESTORE(name,UPPER,first,lines) restore(name,first,lines)
#endif

void pipe_render(const Motor *m,int fresh,Byte __far *pixels,const unsigned *rows)
{
    static int tire,rim,jet,drum;
    static unsigned short tread_at,hub_at,drawn,drum_at;
    static int last,pose,pulse,lit;
#ifdef CGA_CAR
    int altitude=0;
#endif
    /* Sample absolute distance, including missed frames. One packed
       pair per 2048 shaft units up close. The back layer travels 3/4
       as fast. Keep the low 16 bits of distance in 1/64 pair steps
       for a cheap multiply on 8088 (256 pairs per texture). */
    static unsigned nearby,farther;
    unsigned travel=(unsigned)(m->road_phase>>5);
    unsigned near_at=(travel>>6)&255U,far_at=((travel*3U)>>8)&255U;
    int rolling=m->mass && m->shaft;
    int pave=0,dirty_road=0;
    int at=m->wheel_phase,streak=m->wheel>=750 ? 20 : 4;
    int fire=0,now=m->mass && m->smoke>=8;
    int next=m->mass ? (m->squat+176)/32-5 : 0;
    int gap=m->mass && m->lift==AERO_AIR ? m->clearance : 0;
    int stop=m->mass && m->brake;
#ifdef CGA_CAR
    int wipe=!now && cloudy && !fresh;
#endif
    int puff=now ? -1 : motor_puff(m);
    int t,r,force,shift,drop;
#if defined(__WATCOMC__) && !defined(REV_W16)
    int rebuild_spans=now!=cloudy || gap!=rise;
#endif
#ifdef CGA_CAR
    native_cga=ga_cga();
    if (native_cga) {
        altitude=gap;
        gap=0; /* The entire CGA car moves at scanout. */
        rebuild_spans=0;
    }
#endif
    if (dyno != (m->mass==0)) fresh=1;
    dyno=(m->mass==0);
    force=fresh;
    surface=pixels;
    row=rows;
    /* Never back up the simulation to catch up with old video frames. */
    if (!fresh && now && cloudy && lit==stop && pose==next && rise==gap &&
        m->lift!=AERO_AIR && (unsigned short)(m->ticks-drawn)<2U) return;
    if (fresh) {
        used=0;
        pave=rolling;
    } else {
        int step=(at-last)&255;
        pave=rolling && (cloudy || !used || nearby!=near_at || farther!=far_at);
        if (used && (pave || !rolling)) {
            road(-1,0);
            dirty_road=1;
        }
        if (pulse>=0 && (puff<0 || (!native_cga && pose!=next))) {
            vapor(-1,native_cga ? 0 : pose-rise);
            pulse=-1;
        }
        if (m->wheel>=570) {
            unsigned dt=(unsigned short)(m->ticks-drawn);
            step=dt>6 ? 55 : dt*9;
        } else if (!m->wheel) step=0;
        at=(pos+(step>55 ? 55 : step))&255;
        if (!native_cga && (cloudy || pos!=at || length!=streak)) {
            paint_line(1);
            length=0;
        }
    }
    drawn=m->ticks;
    last=m->wheel_phase;
    if (m->flame) fire=m->flame<=3 ? 1 : 2+(m->ticks/4)%(flare_count-2);
    t=phase(m,24,tread_count/2,tire,&tread_at,fresh);
    r=phase(m,6,rim_count/2,rim,&hub_at,fresh);
    if (fresh) {
#if defined(__WATCOMC__) && !defined(REV_W16)
        make_palette();
#endif
        cloudy=pose=rise=lit=0;
        pulse=-1;
        UNPACK(pipe_top,PIPE_TOP,0,TOP);
        UNPACK(pipe_bottom,PIPE_BOTTOM,TOP,END-TOP);
        UNPACK(pipe_bar,PIPE_BAR,END,200-END);
        if (dyno) UNPACK(roller_bed,ROLLER_BED,136,46);
    }
    shift=pose!=next;
#ifdef REV_W16
    /* W16 already has a RAM surface. Restore the lower band directly
       into it before the single GDI flush, saving another 17 KiB. */
    if (cloudy) {
        RESTORE(pipe_bottom,PIPE_BOTTOM,TOP,END-TOP);
        if (pose || rise) {
            RESTORE(pipe_top,PIPE_TOP,0,TOP);
            if ((rise && !gap) || (lit && !stop)) pipe_damage(0,0,320,TOP);
            lit=0;
        }
        if (!now) pipe_damage(0,TOP,320,END-TOP);
        pose=rise=0;
        force=1;
    }
#else
    if (!native_cga && now!=cloudy) shadow(now);
#endif
    cloudy=now;
    if (rise!=gap) fly(gap);
#if defined(__WATCOMC__) && !defined(REV_W16)
#ifdef CGA_CAR
    if (native_cga && fresh) {
        ready=0;
        ga_rows_init(bench_store);
        trace_path();
    }
#endif
    if (fresh || rebuild_spans) wheel_runs();
#endif
    if (!native_cga && (shift || pose!=next)) suspension(pose,next,shift);
    drop=native_cga ? 0 : next-rise;
    if (!native_cga && lit!=stop) {
        brake_light(next);
        lit=stop;
    }
    if (force || fire!=jet) {
        jet=fire;
#ifdef CGA_CAR
        if (!native_cga || !ga_jet(jet))
#endif
            jet_frame(jet,drop);
    }
    if (puff>=0 && puff!=pulse) vapor(pulse=puff,drop);
    if (dyno) {
        int frame=drum;
        if (fresh || m->wheel<51) {
            frame=((m->wheel_phase*9)>>3)&7;
            drum_at=m->ticks;
        } else if ((unsigned short)(m->ticks-drum_at)>=2U) {
            frame=(drum+1)&7;
            drum_at=m->ticks;
        }
        if (fresh || drum!=frame) {
            if (!fresh) roller(drum,1);
            roller(drum=frame,0);
        }
    }
#ifdef CGA_CAR
    if (native_cga) {
        /* Convert the stationary areas and project exhaust pixels
           at the old height. Move that result as one body. */
        ga_car(bench_store,pose);
        if (lit!=stop) {
            cga_stop(pose);
            lit=stop;
        }
        if (shift) {
            ga_body(pose,next,body_left,body_right);
            pipe_damage(0,0,320,FULL_ROWS);
        }
        if (wipe) pipe_damage(0,TOP,320,END-TOP);
    }
#endif
    if (pave) {
        nearby=near_at;
        farther=far_at;
        road(nearby,farther);
    }
    if (pave || dirty_road) pipe_damage(0,166,320,16);
    pose=next;
    if (force || shift || t!=tire) shoulder(t,pose);
    if (force || t!=tire) tread(tire=t);
    if (force || r!=rim) hub(rim=r);
    if (fresh || !length || pos!=at || length!=streak) {
        if (!fresh && length) paint_line(1);
        pos=at;
        length=streak;
        paint_line(0);
    }
    if (cloudy) smoke(m,m->ticks);
#ifdef CGA_CAR
    if (native_cga)
        ga_flight(altitude,foot_runs,sizeof(foot_runs),under_tire,
                  car_runs,sizeof(car_runs));
#endif
}
