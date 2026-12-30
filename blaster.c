#include "fm.h"

/* Accept only complete A, I and D tokens. A partial or unsupported
   configuration leaves music-card FM available without claiming DMA. */
int blaster_config(const char *s, unsigned *port, unsigned *irq, unsigned *dma)
{
    unsigned a=0,i=0,d=0;
    while (*s) {
        unsigned token,radix,value=0;
        if (*s==' ' || *s=='\t') { ++s; continue; }
        token=*s++ & 0xdf;
        if (token!='A' && token!='I' && token!='D') {
            while (*s && *s!=' ' && *s!='\t') ++s;
            continue;
        }
        radix=token=='A' ? 16 : 10;
        while (*s && *s!=' ' && *s!='\t') {
            if (*s<'0' || *s>'9' || value>0xff) return 0;
            value=value*radix+(*s++-'0');
        }
        if (token=='A') a=value;
        if (token=='I') i=value;
        if (token=='D') d=value;
    }
    if (a<0x210 || a>0x280 || (a&15) || (i!=5 && i!=7) ||
        (d!=1 && d!=3)) return 0;
    *port=a;
    *irq=i;
    *dma=d;
    return 1;
}
