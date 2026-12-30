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
static lt_dos_video_state prior;
static int mode;
static unsigned segment;
static Byte __far *canvas;
static Byte __far *vram;
static unsigned scan[201];      /* mode 12h source row boundaries */
static union {
    unsigned vga[256];
    Byte cga[256];
    Byte ega[4][256];
} map;

static int adapter(void)
{
    union REGS r;
    memset(&r,0,sizeof(r));
    r.x.ax = 0x1a00;             /* Display combination code */
    int86(0x10,&r,&r);
    if (r.h.al==0x1a && (r.h.bl==7 || r.h.bl==8)) return VGA;
    r.x.ax=0x1200;
    r.h.bl=0x10;                 /* EGA memory configuration */
    int86(0x10,&r,&r);
    return r.h.bl<=3 ? EGA : CGA;
}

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
        for (v=0;v<256;v++) map.cga[v]=(Byte)(cga[v>>4]*4+cga[v&15]);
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
    best=adapter();
    /* Detect the adapter only. A BIOS success cannot confirm monitor sync. */
    mode=requested ? requested : (best==VGA ? VGA60 : best);
    if (mode>best || _dos_allocmem(0x800,&segment)) return 0;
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
        r=&boxes[count-1];
        if (r->top<=y && r->bottom>=y+height &&
            r->left<=b && r->end>=a) {
            if (a<r->left) r->left=(Byte)a;
            if (b>r->end) r->end=(Byte)b;
            return;
        }
    }
    if (count==MAX_BOXES || (width==320 && height==200)) {
        count=0;
        a=0; b=40; y=0; height=200;
    }
    r=&boxes[count++];
    r->top=(Byte)y; r->bottom=(Byte)(y+height);
    r->left=(Byte)a; r->end=(Byte)b;
}

void ga_flush(void)
{
    unsigned i,plane,planes;
    if (!count) return;
    planes=(mode==EGA || mode==VGA60) ? 4 : 1;
    for (plane=0;plane<planes;plane++) {
        Byte *bits=map.ega[plane];
        if (planes==4) outpw(0x3c4,2 | (0x100U<<plane));
        for (i=0;i<count;i++) {
            const Box *r=&boxes[i];
            unsigned y;
            for (y=r->top;y<r->bottom;y++) {
                const Byte __far *s=canvas+((y&3)*8192U+(y>>2)*160+r->left*4);
                unsigned n=r->end-r->left;
                if (mode==VGA) {
                    unsigned __far *d=(unsigned __far *)vram+y*160+r->left*4;
                    n*=4;
                    do *d++=map.vga[*s++]; while (--n);
                } else if (mode==CGA) {
                    Byte __far *d=vram+(y&1)*8192U+(y>>1)*80+r->left*2;
                    n*=2;
                    do {
                        *d++=(Byte)((map.cga[s[0]]<<4)|map.cga[s[1]]);
                        s+=2;
                    } while (--n);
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
    if (planes==4) outpw(0x3c4,0x0f02);
    count=0;
}
