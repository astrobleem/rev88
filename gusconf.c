#include "gus.h"

/* ULTRASND is hex base, playback DMA, record DMA, GF1 IRQ, MIDI IRQ.
   We only use the base. Accept shared channels and zero placeholders. */
int gus_config(const char *config,unsigned *base)
{
    unsigned i,v,port=0;
    if (!config || !base) return 0;
    for (i=0;i<5;i++) {
        while (*config==' ' || *config=='\t') ++config;
        if (*config<'0' || *config>'9') return 0;
        v=0;
        while (*config>='0' && *config<='9') {
            v=v*(i ? 10 : 16)+(*config++-'0');
            if (v>(i ? (i<3 ? 7 : 15) : 0x260)) return 0;
        }
        if (!i) port=v;
        while (*config==' ' || *config=='\t') ++config;
        if (*config++!=(i==4 ? '\0' : ',')) return 0;
    }
    if (port<0x210 || (port&15)) return 0;
    *base=port;
    return 1;
}
