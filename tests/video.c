/* Open Watcom DOS regression test. Run on a VGA emulator that supports
   EGA and VGA modes. Always get back to the DOS screen before reporting. */
#include <conio.h>
#include <dos.h>
#include <stdio.h>
#include "pcgfx.h"

static int bios_mode(void)
{
    union REGS r;
    r.h.ah=15;
    int86(0x10,&r,&r);
    return r.h.al & 127;
}

/* Read all four planes independently of the renderer. Invert the scaling
   at each physical pixel to catch gaps, overlaps and row drift. */
static int verify(const lt_gfx_surface *s,int scaled)
{
    unsigned height=scaled ? 480 : 200;
    unsigned group=scaled ? 4 : 8;
    unsigned plane, x, y;
    for (plane=0;plane<4;plane++) {
        const volatile unsigned char __far *p=MK_FP(0xa000,0);
        outpw(0x3ce,(plane<<8)|4);
        for (y=0;y<height;y++) {
            unsigned source_y=scaled ? (5*y+2)/12 : y;
            for (x=0;x<320;x+=group) {
                unsigned i, expected=0;
                for (i=0;i<group;i++) {
                    int color=lt_gfx_get(s,x+i,source_y);
                    expected=(expected<<(scaled ? 2 : 1)) |
                             ((color & (1U<<plane)) ? (scaled ? 3 : 1) : 0);
                }
                if (*p++!=expected) return 0;
            }
        }
    }
    outpw(0x3ce,4);
    return 1;
}

static int check(int option, int expected)
{
    lt_gfx_surface s;
    int saved=bios_mode(), ok, x, y;
    if (!ga_open(&s,option)) return 0;
    ok=bios_mode()==expected;
    if (ok && (!option || option==EGA)) {
        for (y=0;y<200;y++)
            for (x=0;x<320;x++) lt_gfx_put(&s,x,y,(x+3*y)&15);
        ga_mark(0,0,320,200);
        ga_flush();
        ok=verify(&s,expected==VGA60);
        if (ok) {
            lt_gfx_put(&s,0,0,15);
            ga_mark(0,0,1,1);
            lt_gfx_rect(&s,7,3,25,12,6);
            ga_mark(7,3,18,9);
            lt_gfx_rect(&s,37,79,317,177,14);
            ga_mark(37,79,280,98);
            lt_gfx_put(&s,319,199,0);
            ga_mark(319,199,1,1);
            ga_flush();
            ok=verify(&s,expected==VGA60);
        }
    }
    ga_close();
    return ok && saved==bios_mode();
}

int main(void)
{
    if (!check(0,0x12) || !check(VGA60,0x12) || !check(VGA,0x13) || !check(EGA,0x0d)) {
        puts("EGA/VGA test failed.");
        return 1;
    }
    puts("EGA/VGA modes, scaling, dirty updates and DOS restore passed.");
    return 0;
}
