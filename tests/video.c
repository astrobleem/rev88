/* Open Watcom DOS regression test. Exercise every video mode available
   on the selected adapter. Restore DOS before reporting any failure. */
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
static int verify(const lt_gfx_surface *s,int option)
{
    int scaled=option==VGA60;
    unsigned height=scaled ? 480 : 200;
    unsigned group=scaled ? 4 : 8;
    unsigned plane, x, y;
    if (option==VGA) {
        const volatile unsigned char __far *p=MK_FP(0xa000,0);
        for (y=0;y<200;y++)
            for (x=0;x<320;x++)
                if (*p++!=lt_gfx_get(s,x,y)) return 0;
        return 1;
    }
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

static unsigned seed=97;
static int random_limit(unsigned limit)
{
    seed=seed*25173U+13849U;
    return (seed>>2)%limit;
}

static void scatter(lt_gfx_surface *s)
{
    int i;
    for (i=0;i<40;i++) {
        int x=random_limit(320),y=random_limit(200);
        int w=1+random_limit(320-x),h=1+random_limit(200-y);
        if (i%11==3) { x=0; w=320; }
        lt_gfx_rect(s,x,y,x+w,y+h,random_limit(16));
        ga_mark(x,y,w,h);
    }
}

/* Check every two-bit pixel against the original four-bit surface.
   Cover both CGA banks and all 256 possible source bytes. */
static int check_cga(void)
{
    static const unsigned char pen[16]={0,0,1,1,2,2,2,3,1,1,3,1,2,2,2,3};
    const volatile unsigned char __far *vram=MK_FP(0xb800,0);
    lt_gfx_surface s;
    int saved=bios_mode(),ok,x,y,pass;
    if (!ga_open(&s,CGA)) return 0;
    ok=bios_mode()==CGA;
    for (pass=0;pass<16 && ok;++pass) {
        if (!pass) {
            for (y=0;y<200;y++) for (x=0;x<320;x+=2) {
                unsigned char c=(unsigned char)((x>>1)+y*197);
                lt_gfx_put(&s,x,y,c>>4);
                lt_gfx_put(&s,x+1,y,c&15);
            }
            ga_mark(0,0,320,200);
        } else if (pass==1) {
            lt_gfx_rect(&s,5,3,300,17,2);
            ga_mark(5,3,295,14);
            lt_gfx_rect(&s,182,9,189,198,5);
            ga_mark(182,9,7,189);
            lt_gfx_rect(&s,130,8,270,162,15);
            ga_mark(130,8,140,154);
            lt_gfx_put(&s,319,199,14);
            ga_mark(319,199,1,1);
            lt_gfx_rect(&s,0,72,320,180,11);
            ga_mark(0,72,320,108);
        } else if (pass==2) {
            for (y=1;y<200;y+=2) {
                x=(y*13)%320;
                lt_gfx_put(&s,x,y,y&15);
                ga_mark(x,y,1,1);
            }
        } else if (pass==3) {
            lt_gfx_put(&s,0,0,7);
            ga_mark(0,0,1,1);
            lt_gfx_rect(&s,312,0,320,200,1);
            ga_mark(312,0,8,200);
        } else scatter(&s);
        ga_flush();
        for (y=0;y<200 && ok;y++) {
            unsigned addr=(y&1)*8192U+(y>>1)*80;
            for (x=0;x<320;x+=4) {
                int b=0,i;
                for (i=0;i<4;i++) b=(b<<2)|pen[lt_gfx_get(&s,x+i,y)];
                if (vram[addr++]!=b) { ok=0; break; }
            }
        }
    }
    ga_close();
    return ok && saved==bios_mode();
}

static int check(int option, int expected)
{
    lt_gfx_surface s;
    int saved=bios_mode(), ok, x, y;
    if (!ga_open(&s,option)) return 0;
    ok=bios_mode()==expected;
    if (ok) {
        for (y=0;y<200;y++)
            for (x=0;x<320;x++) lt_gfx_put(&s,x,y,(x+3*y)&15);
        ga_mark(0,0,320,200);
        ga_flush();
        ok=verify(&s,expected);
        if (ok) {
            lt_gfx_put(&s,0,0,15);
            ga_mark(0,0,1,1);
            lt_gfx_rect(&s,7,3,25,12,6);
            ga_mark(7,3,18,9);
            lt_gfx_rect(&s,37,79,317,177,14);
            ga_mark(37,79,280,98);
            lt_gfx_put(&s,319,199,0);
            ga_mark(319,199,1,1);
            scatter(&s);
            ga_flush();
            ok=verify(&s,expected);
        }
    }
    ga_close();
    return ok && saved==bios_mode();
}

int main(void)
{
    if (!check_cga()) {
        puts("CGA test failed.");
        return 1;
    }
    puts("CGA palette, interleaving, overlap, overflow and DOS restore passed.");
    if (ga_adapter()==CGA) return 0;
    if (ga_adapter()==EGA) {
        if (!check(0,EGA) || !check(EGA,EGA)) {
            puts("EGA test failed.");
            return 1;
        }
        puts("EGA planes, dirty updates and DOS restore passed.");
        return 0;
    }
    if (!check(0,0x12) || !check(VGA60,0x12) || !check(VGA,0x13) || !check(EGA,0x0d)) {
        puts("EGA/VGA test failed.");
        return 1;
    }
    puts("EGA/VGA modes, scaling, dirty updates and DOS restore passed.");
    return 0;
}
