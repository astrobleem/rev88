/* PC speaker, PIT channel 2. Exclusive use until speaker_stop(). */
#include <conio.h>
#include "speaker.h"

static unsigned period;

void speaker_stop(void)
{
    /* Preserve keyboard, parity and other system control bits. */
    outp(0x61, inp(0x61) & 0xfc);
    period = 0;
}

/* One PIT channel, no volume register. In speaker-only mode add rasp
 * with pitch jitter, then borrow brief slices of the note for whine. */
static int solo(const Motor *m, int hz)
{
    static const signed char rasp[] = {1,-3,2,0,-1,1,-2,3,0,2,-1,0,2,-3,1,-2};
    int grit = rasp[m->ticks & 15];
    if (m->induction == 1 && m->bov && m->vent) {
        if (m->bov == 2 && ((20 - m->vent) & 2)) return hz;
        return track_hz(m,180 + 22 * m->vent + 46 * grit);
    }
    if (!hz) return 0;
    if (((m->ticks * 5U) & 15U) < (unsigned)m->whine) {
        if (m->induction == 1 && m->boost)
            return track_hz(m,340+12*m->boost) + (hz>>1);
        if (m->induction == 2) return track_hz(m,180+(m->rpm>>3));
    }
    return hz + (grit * m->exhaust) / 3;
}

void speaker_play(const Motor *m)
{
    unsigned count, t = m->ticks;
    int hz = 0;
    if (m->muted || m->state == OFF) {
        hz = 0;
    } else if (m->state == CRANK) {
        /* Slow compression strokes. */
        hz = 45 + (t & 7) * 9 + m->rpm / 24;
    } else if (m->pop) {
        hz = 45 + 16 * (m->pop & 3);
    } else if (!m->cut) {
        if (!m->shift) {
            hz = motor_pitch(m);
            if (m->firing == 1) {
                int phase = t & 7;
                hz += (phase == 1 || phase == 5 || phase == 6) ? -3 : 2;
            } else if (m->firing == 2) hz += (t & 3) ? 2 : -2;
            if (m->rpm < 1650 && !m->throttle && (t & 7) == 0) hz = 0;
        }
#ifndef PC_ONLY
        if (m->mix == 2)
#endif
            hz = solo(m, hz);
    }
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
