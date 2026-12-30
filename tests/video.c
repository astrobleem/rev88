/* Open Watcom DOS regression test. Run on a VGA emulator that supports
   both BIOS modes. Always get back to the DOS screen before reporting. */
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
static int verify(const lt_gfx_surface *s)
{
    unsigned plane, x, y;
    for (plane=0;plane<4;plane++) {
        const volatile unsigned char __far *p=MK_FP(0xa000,0);
        outpw(0x3ce,(plane<<8)|4);
        for (y=0;y<480;y++) {
            unsigned source_y=(5*y+2)/12;
            for (x=0;x<320;x+=4) {
                unsigned i, expected=0;
                for (i=0;i<4;i++) {
                    int color=lt_gfx_get(s,x+i,source_y);
                    expected=(expected<<2) | ((color & (1U<<plane)) ? 3 : 0);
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
    if (ok && !option) {
        for (y=0;y<200;y++)
            for (x=0;x<320;x++) lt_gfx_put(&s,x,y,(x+3*y)&15);
        ga_mark(0,0,320,200);
        ga_flush();
        ok=verify(&s);
        if (ok) {
            lt_gfx_put(&s,0,0,15);
            ga_mark(0,0,1,1);
            lt_gfx_rect(&s,7,3,25,12,6);
            ga_mark(7,3,18,9);
            lt_gfx_put(&s,319,199,0);
            ga_mark(319,199,1,1);
            ga_flush();
            ok=verify(&s);
        }
    }
    ga_close();
    return ok && saved==bios_mode();
}

int main(void)
{
    if (!check(0,0x12) || !check(VGA60,0x12) || !check(VGA,0x13)) {
        puts("VGA test failed.");
        return 1;
    }
    puts("VGA modes, scaling, dirty updates and DOS restore passed.");
    return 0;
}
