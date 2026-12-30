/* PC speaker, PIT channel 2. Exclusive use until speaker_stop(). */
#include <conio.h>
#include "speaker.h"
#include "timbre.h"

static unsigned period;

void speaker_stop(void)
{
    /* Preserve keyboard, parity and other system control bits. */
    outp(0x61, inp(0x61) & 0xfc);
    period = 0;
}

void speaker_play(const Motor *m)
{
    unsigned count;
#ifdef PC_ONLY
    int hz=speaker_hz(m,1);
#else
    int hz=speaker_hz(m,m->mix==2);
#endif
    if (!hz) {
        if (period) speaker_stop();
        return;
    }
    if (hz < 19) hz = 19;
    count = (unsigned)(1193182UL / (unsigned)hz);
    if (count == period) return;
    /* Set mode only on attack. Reloading the count alone keeps phase
     * continuous on pitch changes. Channel 0 belongs to libtandy. */
    if (!period) outp(0x43, 0xb6);
    outp(0x42, count & 255);
    outp(0x42, count >> 8);
    if (!period) outp(0x61, inp(0x61) | 3);
    period = count;
}
