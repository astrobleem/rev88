/* Query BIOS capabilities without setting a video mode. */
#include <dos.h>
#include <string.h>
#include "pcgfx.h"

int ga_adapter(void)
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
