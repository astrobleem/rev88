/* Wheel camera. All expensive sampling and lighting are done offline.
   At playback, the wheel, exhaust and body can be addressed independently,
   even when the video adapter drops repaints. */
#include <string.h>
#include "pipe.h"
#ifndef __WATCOMC__
#define _fmemcpy memcpy
#endif

typedef FilmByte Byte;
typedef unsigned short Word;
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
        if (capture) _fmemcpy(under,vis,STRIDE);
        else _fmemcpy(vis,under,STRIDE);
    }
    if (!capture) pipe_damage(0,TOP,320,END-TOP);
}
#endif

static Byte __far *canvas(int y)
{
#ifndef REV_W16
    if (cloudy && y>=TOP && y<END) return bench_store+STRIDE*(y-TOP);
#endif
    return surface+row[y];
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
/* DOS small model has SS=DS. While DS streams the far frame we can
   still index the near palette through BP. Keep the two tables in
   the unused end of the garage buffer, above the jet workspace. */
#define TIRE ((Word *)(bench_store+sizeof(bench_store)-1536))
#define METAL (TIRE+512)
static void make_palette(void)
{
    int i;
    for (i=0;i<256;i++) {
        TIRE[2*i]=lugs[i>>4];
        TIRE[2*i+1]=lugs[i&15];
        METAL[i]=pairs[i>>4]|((unsigned)pairs[i&15]<<8);
    }
}
static void rubber(Word __far *dst,const Byte __far *src,unsigned n,const Word *map);
#pragma aux rubber = \
    "push bp" "push ds" "mov bp,bx" "mov ds,dx" "cld" "xor ax,ax" \
    "pix: lodsb" "mov bx,ax" "shl bx,1" "shl bx,1" \
    "add bx,bp" "mov dx,ss:[bx]" "mov es:[di],dx" "mov dx,ss:[bx+2]" "mov es:[di+2],dx" \
    "add di,4" "loop pix" "pop ds" "pop bp" \
    parm [es di] [dx si] [cx] [bx] modify exact [ax bx cx dx si di]
static void metal(Byte __far *dst,const Byte __far *src,unsigned n,const Word *map);
#pragma aux metal = \
    "push bp" "push ds" "mov bp,bx" "mov ds,dx" "cld" "xor ax,ax" \
    "pix: lodsb" "mov bx,ax" "shl bx,1" "add bx,bp" "mov dx,ss:[bx]" "mov es:[di],dx" \
    "add di,2" "loop pix" "pop ds" "pop bp" \
    parm [es di] [dx si] [cx] [bx] modify exact [ax bx cx dx si di]
#endif

/* Keep all sprite walks in the far data segment or locked Win16 bank. */
static void tread(int frame)
{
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
        Word __far *dst=(Word __far *)(canvas(y)+4*x);
        if (dyno && y>=136) {
            pixels+=w;
            n-=3;
            continue;
        }
#if defined(__WATCOMC__) && !defined(REV_W16)
        rubber(dst,pixels,w,TIRE);
        pixels+=w;
#else
        while (w--) {
            Byte v=*pixels++;
            *dst++=lugs[v>>4];
            *dst++=lugs[v&15];
        }
#endif
        n-=3;
    }
#ifdef REV_ART_STREAM
    art_drop();
#endif
    pipe_damage(TREAD_BOX);
}

static void hub(int frame)
{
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
        Byte __far *dst=canvas(y)+2*x;
#if defined(__WATCOMC__) && !defined(REV_W16)
        metal(dst,pixels,w,METAL);
        pixels+=w;
#else
        while (w--) {
            Byte v=*pixels++;
            *dst++=pairs[v>>4];
            *dst++=pairs[v&15];
        }
#endif
        n-=3;
    }
#ifdef REV_ART_STREAM
    art_drop();
#endif
    pipe_damage(RIM_BOX);
}

static void jet_frame(int frame,int drop)
{
    const Byte __far *p=flare_runs;
    unsigned n=sizeof(flare_runs);
#ifdef REV_W16
    Byte work[flare_bytes],*pixels=work;
#else
    /* The garage buffer has over 5 KiB free above the clean plate. */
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
        _fmemcpy(canvas(y+drop)+x,pixels,w);
        pixels+=w;
        n-=3;
    }
    pipe_damage(0,75+drop,110,57);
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
    const Byte __far *map;
    Byte block[COLS*3];
#ifndef REV_W16
    if (clock&4) frame+=12;
#endif
    map=smoke_movie+180*frame;
    for (band=0;band<9;band++) {
        for (x=0;x<20;x++) {
            const Byte __far *src=smoke_tiles+12*(*map++);
            Byte *dst=block+4*x;
            int dim=0;
            if (heat<240) {
                int r=14-x;
                if (r<0) r=-r;
                if (live) {
                    int reach;
                    r+=band<=7 ? 2*(7-band) : 2;
                    reach=r*11-heat;
                    dim=((240-heat)*5)>>3;
                    if (reach>0) dim+=reach;
                } else dim=((240-heat)*3)>>2;
                if (heat<96) dim+=(96-heat)*(live ? 15 : 10)/16;
            }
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
        }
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

static void paint_line(int erase)
{
    int count,x0=160,x1=0,y0=200,y1=0;
    for (count=0;count<length;count++) {
        int i=erase ? count : length-1-count;
        int k=2*((pos-i)&255);
        int x=mark_arc[k],y=mark_arc[k+1];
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
    if (width && !old) {
        for (i=0;i<5;i++)
            _fmemcpy(apron[i]+end,canvas(y+i+1)+end,width);
    }
    _fmemcpy(canvas(y+at)+start,canvas(y+old)+start,
             start ? STRIDE-start : end+width);
    if (width)
        for (i=at;i<old;i++)
            _fmemcpy(canvas(y+i+1)+end,apron[i]+end,width);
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
        if (at) {
            for (i=0;i<at;i++)
                _fmemcpy(canvas(i),canvas(at+((i+8-at)&3)),STRIDE);
        }
    }
    if (dirty) {
        pipe_damage(0,0,320,49);
        pipe_damage(0,49,216,37);
        pipe_damage(0,86,144,51);
        pipe_damage(302,49,18,74);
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
                _fmemcpy(lip,old,9);
                _fmemcpy(shade,old+9,9);
            } else {
                int j;
                _fmemcpy(old,lip,9);
                _fmemcpy(old+9,shade,9);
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
    pipe_expand((Byte *)cold,vapor_bg,1920);
    for (y=0;y<40;y++) {
        const Byte __far *levels=vapor_levels+120*(frame<0 ? 0 : frame)+(y>>2)*12;
        Word __far *dst=(Word __far *)(canvas(top+y));
        const Word *base=cold+y*24;
        if (frame<0) _fmemcpy(dst,base,48);
        else for (x=0;x<24;x++) {
            int b=levels[x>>1];
            int level=(x&1) ? b&15 : b>>4;
            const Word *pair=fog_tint[level]+(y&3)*2;
            dst[x]=(base[x]&pair[0])|pair[1];
        }
    }
    pipe_damage(0,top,96,40);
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
    static int last,pose,pulse;
    int at=m->wheel_phase,streak=m->wheel>=750 ? 20 : 4;
    int fire=0,now=m->mass && m->smoke>=8;
    int next=m->mass ? (m->squat+16)>>5 : 0;
    int puff=now ? -1 : motor_puff(m);
    int t,r,force,shift;
    if (dyno != (m->mass==0)) fresh=1;
    dyno=(m->mass==0);
    force=fresh;
    surface=pixels;
    row=rows;
    /* Never back up the simulation to catch up with old video frames. */
    if (!fresh && now && cloudy && (unsigned short)(m->ticks-drawn)<2U) return;
    if (!fresh) {
        int step=(at-last)&255;
        if (pulse>=0 && (puff<0 || pose!=next)) {
            vapor(-1,pose);
            pulse=-1;
        }
        if (m->wheel>=570) {
            unsigned dt=(unsigned short)(m->ticks-drawn);
            step=dt>6 ? 55 : dt*9;
        } else if (!m->wheel) step=0;
        at=(pos+(step>55 ? 55 : step))&255;
        if (cloudy || pos!=at || length!=streak) {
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
        cloudy=pose=0;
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
        if (pose) RESTORE(pipe_top,PIPE_TOP,0,TOP);
        if (!now) pipe_damage(0,TOP,320,END-TOP);
        pose=0;
        force=1;
    }
#else
    if (now!=cloudy) shadow(now);
#endif
    cloudy=now;
    if (shift || pose!=next) {
        suspension(pose,next,shift);
        pose=next;
    }
    if (force || t!=tire) tread(tire=t);
    if (force || r!=rim) hub(rim=r);
    if (force || fire!=jet) jet_frame(jet=fire,pose);
    if (puff>=0 && puff!=pulse) vapor(pulse=puff,pose);
    if (fresh || !length) {
        pos=at;
        length=streak;
        paint_line(0);
    }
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
    } else if (cloudy) smoke(m,m->ticks);
}
