/* Translate dirty parts of the packed Tandy drawing surface into native
   CGA, EGA and VGA video memory. No per-pixel BIOS calls or PSG writes. */
#include <conio.h>
#include <dos.h>
#include <string.h>
#include "pcgfx.h"
#include "libtandy/adapters/lt_dos_app_platform.h"

typedef unsigned char Byte;
typedef struct {
    Byte left, end;    /* 8-pixel groups, half-open */
    Byte top, bottom;
} Box;
#define MAX_BOXES 80
static Box boxes[MAX_BOXES];
static unsigned count;
/* Most recent full-width box. Replaced whenever a full band subsumes it. */
static Box *stripe;
static lt_dos_video_state prior;
static int mode;
static unsigned segment;
static Byte __far *canvas;
static Byte __far *vram;
static unsigned scan[201];      /* mode 12h source row boundaries */
static union {
    unsigned vga[256];
    Byte cga[512];
    Byte ega[4][256];
} map;

/* High contrast with distinct cyan HP, magenta torque and white cursor.
   The darker gray of the original maps to cyan for the bezels. */
static void palette(void)
{
    static const Byte cga[16] = {0,0,1,1,2,2,2,3,1,1,3,1,2,2,2,3};
    static const Byte rgb[16][3] = {
        {0,0,0},{4,10,21},{1,35,12},{1,31,34},
        {39,5,7},{36,6,30},{42,21,7},{40,46,49},
        {14,19,23},{18,30,62},{21,62,29},{9,61,61},
        {63,15,12},{62,22,49},{63,53,9},{63,63,61}
    };
    int v, plane;
    if (mode==VGA60) {
        /* Planar VGA defaults can route colors 6 and 8..15 to other
           DAC entries. Make the attribute palette one-to-one first. */
        union REGS r;
        for (v=0;v<16;v++) {
            memset(&r,0,sizeof(r));
            r.x.ax=0x1000;
            r.h.bl=r.h.bh=(Byte)v;
            int86(0x10,&r,&r);
        }
        for (v=0;v<=200;v++) scan[v]=(v*12+2)/5;
    }
    if (mode==VGA || mode==VGA60) {
        outp(0x3c8,0);
        for (v=0;v<16;v++) {
            outp(0x3c9,rgb[v][0]);
            outp(0x3c9,rgb[v][1]);
            outp(0x3c9,rgb[v][2]);
        }
    }
    if (mode==VGA) {
        for (v=0;v<256;v++) map.vga[v]=(v>>4) | ((v&15)<<8);
    } else if (mode==CGA) {
        union REGS r;
        memset(&r,0,sizeof(r));
        r.x.ax=0x0b00;
        r.x.bx=0x0101;
        int86(0x10,&r,&r);
        for (v=0;v<256;v++) {
            int pair=cga[v>>4]*4+cga[v&15];
            map.cga[v]=(Byte)(pair<<4);
            map.cga[256+v]=(Byte)pair;
        }
    } else {
        for (plane=0;plane<4;plane++)
            for (v=0;v<256;v++) {
                int a=(v>>(4+plane))&1, b=(v>>plane)&1;
                /* Two source pixels become four plane bits in 640x480. */
                map.ega[plane][v]=(Byte)(mode==VGA60 ? a*12+b*3 : a*2+b);
            }
    }
}

int ga_open(lt_gfx_surface *screen, int requested)
{
    int best;
    if (!ltdp_video_snapshot(&prior) || prior.mode==7) return 0;
    best=ga_adapter();
    /* Detect the adapter only. A BIOS success cannot confirm monitor sync. */
    mode=requested ? requested : (best==VGA ? VGA60 : best);
    if (mode>best || _dos_allocmem(0x800,&segment)) return 0;
    count=0;
    stripe=NULL;
    canvas=(Byte __far *)MK_FP(segment,0);
    if (!ltdp_video_set_mode((Byte)mode)) {
        ga_close();
        return 0;
    }
    vram=(Byte __far *)MK_FP(mode==CGA ? 0xb800 : 0xa000,0);
    lt_gfx_init(screen,canvas);
    palette();
    return 1;
}

int ga_cga(void) { return mode==CGA; }

void ga_close(void)
{
    ltdp_video_restore(&prior);
    _dos_freemem(segment);
}

/* Coalesce adjacent edits. A large redraw subsumes any outstanding work. */
void ga_mark(int x, int y, int width, int height)
{
    int a=x>>3, b=(x+width+7)>>3;
    Box *r;
    if (width<=0 || height<=0) return;
    if (count) {
        int bottom=y+height;
        /* Keep a cheap test for a whole panel or takeoff repaint.
           The first frame may contain dozens of smaller sprite marks. */
        if (stripe && stripe->top<=y && stripe->bottom>=bottom) return;
        if (a==0 && b==40) {
            unsigned i=0;
            /* Smoke, road and suspension can subsume older wheel edits.
               Keep both uncovered tails when a band falls in the middle. */
            while (i<count) {
                r=&boxes[i];
                if (r->top>=y && r->bottom<=bottom) {
                    *r=boxes[--count];
                    continue;
                }
                if (r->top<y && r->bottom>y && r->bottom<=bottom)
                    r->bottom=(Byte)y;
                else if (r->top>=y && r->top<bottom && r->bottom>bottom)
                    r->top=(Byte)bottom;
                ++i;
            }
        } else {
            r=&boxes[count-1];
            if (r->left<=b && r->end>=a) {
                /* The old and new tach needles usually differ by only
                   a row or two. Send the union once if it saves work. */
                if (r->top<=y && r->bottom>=bottom &&
                    r->left<=a && r->end>=b) return;
                if (r->top<bottom && r->bottom>y) {
                    int l=a<r->left ? a : r->left;
                    int e=b>r->end ? b : r->end;
                    int t=y<r->top ? y : r->top;
                    int d=bottom>r->bottom ? bottom : r->bottom;
                    if ((e-l)*(d-t)<=(b-a)*height+(r->end-r->left)*(r->bottom-r->top)) {
                        r->left=(Byte)l; r->end=(Byte)e;
                        r->top=(Byte)t; r->bottom=(Byte)d;
                        return;
                    }
                }
            }
        }
    }
    if (count==MAX_BOXES || (width==320 && height==200)) {
        count=0;
        a=0; b=40; y=0; height=200;
    }
    r=&boxes[count++];
    if (a==0 && b==40) stripe=r;
    r->top=(Byte)y; r->bottom=(Byte)(y+height);
    r->left=(Byte)a; r->end=(Byte)b;
}

/* CGA uses two bytes per eight pixels. Stream a word at a time
   from the Tandy banks, looking up high and low nibbles separately.
   DOS small model keeps the near palette in SS while DS walks the
   packed surface. No video reads, shifts or per-pixel multiplies. */
static void cga_box(Byte __far *dst,const Byte __far *src,unsigned n,unsigned height);
#pragma aux cga_box = \
    "push bp" "push ds" "mov bp,ax" "mov ds,dx" "xor bx,bx" "cld" \
    "line: push cx" "push si" "push di" \
    "pix: lodsw" "mov bl,al" "mov dl,ss:[bx+map]" "mov bl,ah" "or dl,ss:[bx+map+256]" \
    "lodsw" "mov bl,al" "mov dh,ss:[bx+map]" "mov bl,ah" "or dh,ss:[bx+map+256]" \
    "mov ax,dx" "stosw" "loop pix" \
    "pop di" "pop si" "pop cx" "add si,2000h" "jns same" "add si,80a0h" \
    "same: add di,2000h" "cmp di,4000h" "jb next" "add di,0c050h" \
    "next: dec bp" "jnz line" "pop ds" "pop bp" \
    parm [es di] [dx si] [cx] [ax] modify exact [ax bx dx si di]

/* F7's garage cache doubles as a CGA plate in the same two banks
   as the actual board. Convert only changes to the background. The
   tire and metal paints write native colors directly over that plate.
   The HUD is drawn afterwards, in the normal four-bit surface. */
#define POS(y) (((y)&1)*8192U+((y)>>1)*80)
#define SOURCE(y) (canvas+((y)&3)*8192U+((y)>>2)*160)
#define SEAM 128
#define FEET 168
static Byte *car;
static const Byte *cloud;
static Byte tint[256];
static unsigned gap;
static int last_gap;
/* The floor is only needed in flight. A 256-entry lookup can
   combine two adjacent fog samples on the ground in the same RAM. */
static union {
    Byte air[2][(FEET-SEAM)/2][80];
    unsigned mix[256][8];  /* At most 16 densities in either byte. */
} scratch;
static int masks_ready;
#define PAVEMENT(y) (scratch.air[(y)&1][((y)-SEAM)>>1])
static Byte top_rows[GA_TRAVEL][80],lip[GA_TRAVEL][80];
static unsigned hot;
static int flash;

Byte *ga_rows[GA_TRAVEL+GA_HUD];
void ga_rows_init(Byte *store)
{
    int y;
    hot=flash=last_gap=0;
    for (y=-GA_TRAVEL;y<0;y++) GA_ROW(y)=top_rows[y+GA_TRAVEL];
    for (;y<GA_HUD;y++) GA_ROW(y)=store+POS(y);
}

/* Cold metal and puffs stay at rest on the 16-color surface.
   Reproject the tip without dragging the wheel or the road. */
static Box pipe_tip;
void ga_patch(int y,int width,int height)
{
    Box *r=&pipe_tip;
    int end=(width+7)>>3;
    if (!r->end || y<r->top) r->top=(Byte)y;
    if (y+height>r->bottom) r->bottom=(Byte)(y+height);
    if (end>r->end) r->end=(Byte)end;
}
static void patch(Byte __far *base,Box *r,int pose)
{
    int y=r->top;
    if (r->end) {
        cga_box(base+POS(y+pose),SOURCE(y),r->end,r->bottom-y);
        ga_mark(0,y+pose,r->end*8,r->bottom-y);
        r->end=r->bottom=0;
    }
}
/* After the first conversion only the tip, drum and
   HUD change on the 4-bit canvas. Keep hot jets there in native
   color, each 28 bytes wide by 53 rows. Never cache cold
   metal, since vapor needs the 4-bit background between flashes. */
int ga_jet(int jet)
{
    flash=jet;
    return (hot & (1U<<jet))!=0;
}

static void hot_tip(int pose)
{
    /* Six 28-byte patches. Leave bytes 0..55 at the cold tip and
       76..107 around the drum ribs unmodified. The fast tire and
       rim exposures occupy the otherwise idle rows above row 72. */
    static const Byte col[6]={56,84,112,0,28,108};
    int i,at=flash<=3 ? 72 : 128,x=col[flash-1];
    int y=75+pose;
    unsigned mask=1U<<flash;
    if (hot & mask) {
        for (i=0;i<53;i++) _fmemcpy(GA_ROW(y+i),SOURCE(at+i)+x,28);
        ga_mark(0,y,112,53);
    } else {
        for (i=0;i<53;i++) _fmemcpy(SOURCE(at+i)+x,GA_ROW(y+i),28);
        hot|=mask;
    }
    flash=0;
}

void ga_car(Byte *store,int pose)
{
    unsigned i;
    /* cga_box uses the destination offset for bank wrap. Keep the
       offset relative to the beginning of the plate, not DGROUP. */
    Byte __far *base=MK_FP(_FP_SEG(store)+(_FP_OFF(store)>>4),_FP_OFF(store)&15);
    car=store;
    for (i=0;i<count;i++) {
        const Box *r=&boxes[i];
        unsigned y=r->top,stop=r->bottom;
        if (stop>GA_HUD) stop=GA_HUD;
        if (y<stop) cga_box(base+POS(y)+r->left*2,SOURCE(y)+r->left*4,
                            r->end-r->left,stop-y);
    }
    patch(base,&pipe_tip,pose);
    if (flash) hot_tip(pose);
}

/* Fog masks are all preserve/replace nibbles. Compress these and
   the replacement ink with the same two palette lookups. */
void ga_cloud(const Byte *levels,const unsigned short *colors)
{
    if (!tint[0]) {
        int i,j;
        for (i=0;i<16;i++) for (j=0;j<8;j++) {
            unsigned c=*colors++;
            tint[16*i+j]=map.cga[c&255]|map.cga[256+(c>>8)];
        }
    }
    cloud=levels;
}
/* Each incoming pair stores densities in the high nibble of
   consecutive bytes. Each combination names four 16-bit preserve
   masks interleaved with their 16-bit replacement inks. Adjacent
   density pairs then cover eight pixels across both CGA banks. */
static void twin_masks(void);
#pragma aux twin_masks = \
    "mov di,offset scratch" "mov bx,offset tint" "mov cx,16" "cld" \
    "outer: mov dx,16" "mov si,offset tint" \
    "inner: mov al,[si]"   "mov ah,[bx]"   "mov [di],ax" \
    "mov al,[si+1]" "mov ah,[bx+1]" "mov [di+2],ax" \
    "mov al,[si+2]" "mov ah,[bx+2]" "mov [di+4],ax" \
    "mov al,[si+3]" "mov ah,[bx+3]" "mov [di+6],ax" \
    "mov al,[si+4]" "mov ah,[bx+4]" "mov [di+8],ax" \
    "mov al,[si+5]" "mov ah,[bx+5]" "mov [di+10],ax" \
    "mov al,[si+6]" "mov ah,[bx+6]" "mov [di+12],ax" \
    "mov al,[si+7]" "mov ah,[bx+7]" "mov [di+14],ax" \
    "add di,16" "add si,16" "dec dx" "jnz inner" "add bx,16" "loop outer" \
    modify exact [ax bx cx dx si di]

/* BP reads two densities per iteration. CH counts pairs, CL is
   the shift from the high nibble to one of the 256 mask blocks.
   The first clear pair can start a long run, especially at the
   edge of a fading cloud. Copy four spans without any mask work.
   Advance SI and DI only on the last span, then return to bank 0. */
static void mist(Byte __far *dst,const Byte *src,const Byte *levels);
#pragma aux mist = \
    "push bp" "mov bp,bx" "mov dx,offset scratch" "mov ch,40" "mov cl,4" "cld" \
    "pix: mov bx,[bp]" "add bp,2" "or bx,bx" "jz clear" "shr bh,cl" "add bx,dx" \
    "mov ax,[si+8192]" "and ax,word ptr [bx+4]" "or ax,word ptr [bx+6]" "mov es:[di+8192],ax" \
    "mov ax,[si+80]" "and ax,word ptr [bx+8]" "or ax,word ptr [bx+10]" "mov es:[di+80],ax" \
    "mov ax,[si+8272]" "and ax,word ptr [bx+12]" "or ax,word ptr [bx+14]" "mov es:[di+8272],ax" \
    "lodsw" "and ax,word ptr [bx]" "or ax,word ptr [bx+2]" "stosw" "dec ch" "jnz pix" "jmp done" \
    "clear: cmp ch,2" "jb single" "cmp word ptr [bp],0" "jne single" \
    "push cx" "mov cl,2" "add bp,2" "sub ch,2" "jz copy_clear" \
    "scan_more: cmp word ptr [bp],0" "jne copy_clear" "inc cl" "add bp,2" "dec ch" "jnz scan_more" \
    "copy_clear: xor ch,ch" "mov ax,cx" "rep movsw" "sub si,ax" "sub si,ax" \
    "sub di,ax" "sub di,ax" "mov cx,ax" "add si,80" "add di,80" "rep movsw" \
    "sub si,ax" "sub si,ax" "sub di,ax" "sub di,ax" "mov cx,ax" "add si,8192" "add di,8192" "rep movsw" \
    "sub si,ax" "sub si,ax" "sub di,ax" "sub di,ax" "mov cx,ax" "sub si,80" "sub di,80" "rep movsw" \
    "sub si,8192" "sub di,8192" "pop cx" "sub ch,al" "jz done" "jmp pix" \
    "single: mov ax,[si+8192]" "mov es:[di+8192],ax" "mov ax,[si+80]" "mov es:[di+80],ax" \
    "mov ax,[si+8272]" "mov es:[di+8272],ax" "movsw" "dec ch" "jz done" "jmp pix" "done: pop bp" \
    parm [es di] [si] [bx] modify exact [ax bx cx dx si di]

/* Batch each bank separately. Odd air gaps swap the even and odd
   source banks, and moving data within one bank is always linear. */
static void bank(Byte __far *dst,const Byte *src,unsigned words,unsigned rows);
#pragma aux bank = \
    "cld" "mov bx,80" "sub bx,ax" "sub bx,ax" "jnz rows" \
    "mul cx" "mov cx,ax" "rep movsw" "jmp short done" \
    "rows: mov dx,cx" "line: mov cx,ax" "rep movsw" "add di,bx" "add si,bx" \
    "dec dx" "jnz line" "done:" \
    parm [es di] [si] [ax] [cx] modify exact [ax bx cx dx si di]

static void blast(unsigned y,unsigned end,unsigned x,unsigned n,unsigned air)
{
    unsigned i;
    for (i=0;i<2 && y<end;i++,y++)
        bank(vram+POS(y)+x,GA_ROW(y+air)+x,n,(end-y+1)>>1);
}

/* In flight the main CGA plate stays in axle coordinates. The upper
   rows can then come straight from their displaced source address.
   Below the sill, compose the exposed road and the two moving tires in
   a small strip. One split nibble handles odd two-pixel boundaries. */
static void edge_run(Byte *dst,const Byte *src,int x,int end);
#pragma aux edge_run = \
    "sub cx,bx" "shr bx,1" "lea si,[bx+si]" "lea di,[bx+di]" \
    "cld" "jnc aligned" "lodsb" "xor al,[di]" "and al,0fh" "xor [di],al" \
    "inc di" "dec cx" "aligned: push ds" "pop es" \
    "shr cx,1" "sbb ah,ah" "shr cx,1" "rep movsw" "jnc tail" "movsb" \
    "tail: or ah,ah" "jz done" "lodsb" "xor al,[di]" "and al,0f0h" "xor [di],al" "done:" \
    parm [di] [si] [bx] [cx] modify exact [ax bx cx di si es]
static void __watcall cut(Byte *dst,const Byte *src,int x,int end)
{
    edge_run(dst,src,x,end);
}

/* The same arch as the 16-color plate. Each two-pixel pair
   occupies a nibble. Keep the other half of a shared byte untouched. */
static void reveal(int y,int a,int b,int old,int at)
{
    int i;
    static const Byte black[80]={0};
    if (old<=0 && at>0)
        for (i=0;i<GA_TRAVEL;i++) cut(lip[i],GA_ROW(y+i+1),a,b);
    for (i=at;i<old;i++)
        cut(GA_ROW(y+i+1),i<0 ? black : lip[i],a,b);
}
void ga_body(int old,int at,const Byte __far *left,const Byte __far *right)
{
    int i;
    for (i=0;i<132;i++) {
        int y=at>old ? 131-i : i;
        int r=right[y],l=left[y];
        int next_l=left[y+1],next_r=right[y+1];
        Byte *dst=GA_ROW(y+at);
        const Byte *src=GA_ROW(y+old);
        if (at>old) {
            if (l>next_l) reveal(y,next_l,l,old,at);
            if (r<next_r) reveal(y,r,next_r,old,at);
        }
        cut(dst,src,0,l);
        if (r<160) cut(dst,src,r,160);
        if (at<old) {
            if (l>next_l) reveal(y,next_l,l,old,at);
            if (r<next_r) reveal(y,r,next_r,old,at);
        }
    }
    for(i=0;i<at;i++)
        memcpy(GA_ROW(i),GA_ROW(at+((i+8-at)&3)),80);
}

void ga_flight(int altitude,const Byte *runs,unsigned len,
               const Byte *floor,const Byte *spans,unsigned n)
{
    int y,first=spans[0];
    if (altitude!=last_gap) ga_mark(0,0,320,FEET);
    gap=altitude;
    if (!altitude) { last_gap=0; return; }
    masks_ready=0; /* Reclaim the fog table for the strip under the car. */
    /* Except at the two edges the asphalt is static. Decode it once,
       then only as a newly uncovered part of the wheel silhouette.
       The lowest moving chips may start at pair 48 (end 52) or 134. */
    if (!last_gap) {
        for(y=first;y<FEET;y++)
            memcpy(PAVEMENT(y),GA_ROW(y),80);
    } else {
        for(y=166;y<FEET;y++) {
            memcpy(PAVEMENT(y),GA_ROW(y),27);
            memcpy(PAVEMENT(y)+67,GA_ROW(y)+67,13);
        }
    }
    for(y=SEAM;y+altitude<first;y++)
        memcpy(PAVEMENT(y),GA_ROW(y+altitude),80);
    while (n) {
        int x,w;
        y=*spans++; x=*spans++; w=*spans++;
        cut(PAVEMENT(y-altitude),GA_ROW(y),x,x+w);
        n-=3;
    }
    if (last_gap<altitude) {
        while (len) {
            int foot=*runs++,x=*runs++,end=x+*runs++;
            for (y=last_gap;y<altitude;y++) {
                const Byte *src=floor+160*y;
                Byte *dst=PAVEMENT(foot-y);
                int k;
                for(k=x;k<end;k++) {
                    if (k&1) dst[k>>1]=(dst[k>>1]&240)|map.cga[256+src[k]];
                    else dst[k>>1]=(dst[k>>1]&15)|map.cga[src[k]];
                }
            }
            len-=3;
        }
    }
    last_gap=altitude;
}

static void band(const Box *r,unsigned first,unsigned end,unsigned planes)
{
    unsigned plane,y;
    for (plane=0;plane<planes;plane++) {
        Byte *bits=map.ega[plane];
        if (planes==4) outpw(0x3c4,2 | (0x100U<<plane));
        for (y=first;y<end;y++) {
            const Byte __far *s=canvas+((y&3)*8192U+(y>>2)*160+r->left*4);
            unsigned n=r->end-r->left;
            if (mode==VGA) {
                unsigned __far *d=(unsigned __far *)vram+y*160+r->left*4;
                n*=4;
                do *d++=map.vga[*s++]; while (--n);
            } else if (mode==VGA60) {
                /* One aligned word per eight original pixels.
                   Expand once, writing two or three full scanlines.
                   Each 80-byte row stays in the same 64K plane. */
                unsigned __far *d=(unsigned __far *)vram+scan[y]*40+r->left;
                int third=scan[y+1]-scan[y]==3;
                do {
                    unsigned hi=(bits[s[2]]<<4)|bits[s[3]];
                    unsigned w=(hi<<8)|(bits[s[0]]<<4)|bits[s[1]];
                    d[0]=d[40]=w;
                    if (third) d[80]=w;
                    ++d;
                    s+=4;
                } while (--n);
            } else {
                Byte __far *d=vram+y*40+r->left;
                do {
                    *d++=(Byte)((bits[s[0]]<<6)|(bits[s[1]]<<4)|
                                (bits[s[2]]<<2)|bits[s[3]]);
                    s+=4;
                } while (--n);
            }
        }
    }
}

static void serve(unsigned y,unsigned stop,unsigned x,unsigned n)
{
    while (y<stop) {
        unsigned off=(y&1)*8192U+(y>>1)*80+x;
        unsigned end=stop;
        if (y<SEAM) {
            if (end>SEAM) end=SEAM;
            blast(y,end,x,n,gap);
        } else if (y<FEET) {
            if (end>FEET) end=FEET;
            bank(vram+off,PAVEMENT(y)+x,n,(end-y+1)>>1);
            if (end>y+1)
                bank(vram+POS(y+1)+x,PAVEMENT(y+1)+x,n,(end-y)>>1);
        } else blast(y,end,x,n,0);
        y=end;
    }
}

void ga_flush(void)
{
    unsigned i,planes;
    if (cloud && !gap) {
        if (!masks_ready) {
            twin_masks();
            masks_ready=1;
        }
        for (i=0;i<27;i++)
            mist(vram+2880+i*160,car+2880+i*160,cloud+i*80);
    }
    if (gap && cloud) {
        unsigned x,y;
        for(y=72;y<180;y++) {
            unsigned off=(y&1)*8192U+(y>>1)*80;
            const Byte *src=y<SEAM ? GA_ROW(y+gap) :
                            y<FEET ? PAVEMENT(y) : GA_ROW(y);
            const Byte *levels=cloud+((y-72)>>2)*80;
            Byte __far *dst=vram+off;
            for (x=0;x<80;x++) {
                unsigned c=levels[x]+2*(y&3);
                *dst++=(*src++&tint[c])|tint[c+1];
            }
        }
    }
    planes=(mode==EGA || mode==VGA60) ? 4 : 1;
    for (i=0;i<count;i++) {
        Box *r=&boxes[i];
        unsigned y=r->top,stop;
        if (mode==CGA) {
            unsigned bottom=r->bottom;
            if (car && gap && y<FEET) {
                if (y<gap) y=gap;
                y-=gap;
                if (bottom<FEET) bottom=bottom>gap ? bottom-gap : 0;
            }
            while (y<bottom) {
                unsigned off=(y&1)*8192U+(y>>1)*80+r->left*2;
                stop=bottom;
                if (car && y<GA_HUD) {
                    if (cloud) {
                        if (y<72 && stop>72) stop=72;
                        else if (y>=72 && y<180) { y=180; continue; }
                    }
                    if (stop>GA_HUD) stop=GA_HUD;
                    if (gap) serve(y,stop,r->left*2,r->end-r->left);
                    else blast(y,stop,r->left*2,r->end-r->left,0);
                } else cga_box(vram+off,canvas+(y&3)*8192U+(y>>2)*160+r->left*4,
                               r->end-r->left,stop-y);
                y=stop;
            }
            continue;
        }
        /* Keep the four color planes close together on a live screen.
           A scan during a smoke update can see at most one short band
           in mixed colors, even when the redraw spans several refreshes. */
        while (y<r->bottom) {
            stop=r->bottom;
            if (planes==4 && stop>y+4) stop=y+4;
            band(r,y,stop,planes);
            y=stop;
        }
    }
    if (planes==4) outpw(0x3c4,0x0f02);
    count=0;
    stripe=NULL;
    gap=0; car=NULL; cloud=NULL;
}
