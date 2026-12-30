/* SN76489 engine. Channel 2 clocks the noise generator, which can
   reproduce a pulse train well below the square-wave pitch floor.
   Avoid writing unchanged noise control bits: writes reset the LFSR. */
#include "synth.h"
#define OWNER 1U

static void level(lt_chip *c, unsigned ch, int att)
{
    if (att < 0) att = 0;
    if (att > 15) att = 15;
    lt_attenuate(c, OWNER, (lt_u8)ch, (lt_u8)att, 0);
}

static void tone(lt_chip *c, unsigned ch, unsigned hz, int att)
{
    unsigned p;
    if (hz < 110) hz = 110;
    /* 3579545 / 32 / Hz. Keep the division in the 16-bit fast path. */
    p = 55930U / hz;
    lt_tone(c, OWNER, (lt_u8)ch, (lt_u16)(p + p), 0);
    level(c, ch, att);
}

void exhaust(lt_chip *chip, const Motor *m)
{
    static const signed char lope[] = {0,-2,1,3,0,1,-1,0,-3,2,1,0,1,-1,2,-2};
    static const signed char uneven[] = {1,-3,2,1,0,-2,-1,2};
    unsigned t = m->ticks;
    int detune = lope[t & 15];
    int body, growl, pulse, upper, hollow, load, noise, mode, trem, air;
    int muffler, low;
    if (m->muted || m->mix == 2 || m->state == OFF) {
        level(chip, 0, 15);
        level(chip, 1, 15);
        level(chip, 2, 15);
        level(chip, 3, 15);
        return;
    }
    if (m->state == CRANK) {
        int tooth = t & 7;
        tone(chip, 0, 114 + tooth * 10, tooth > 5 ? 15 : 8);
        tone(chip, 1, 360 + tooth * 38, tooth > 4 ? 14 : 10);
        tone(chip, 2, 780 + tooth * 93, 15);
        lt_noise(chip, OWNER, 7, 0);
        level(chip, 3, tooth > 5 ? 11 : 4);
        return;
    }

    load = m->throttle >> 2;
    /* First tune to crank speed, then stack harmonics around a common
       subharmonic. The offbeats and the cross-plane idle work on all
       three presets, independently of their harmonic voicing. */
    body = motor_pitch(m);
    trem = 0;
    if (m->firing == 1) {
        body += uneven[t & 7];
        if ((t & 7) == 1 || (t & 7) == 5 || (t & 7) == 6) trem = 3;
    } else if (m->firing == 2) {
        body += detune * 2;
        if ((t & 3) == 0) trem = 3;
    }
    growl = 2 * body;
    pulse = body;
    upper = 3 * body + detune;
    if (m->engine == 2) {
        pulse = 2 * body;
        upper = 4 * body + detune;
    }
    mode = 3;                      /* periodic, rate from tone 2 */
    /* Attenuation steps are 2 dB. Baffles damp the upper partial and
       intake hiss more quickly than the low, periodic exhaust note. */
    muffler = 4 - m->exhaust;
    low = 6 - load + trem + muffler;
    noise = 1 + trem + muffler;
    hollow = 9 - load + 2 * muffler;
    air = 15;
    /* With both sources available the speaker holds the bottom end.
       Let the noise voice turn into intake roar as the engine loads up.
       Leave it in periodic mode for PSG-only bass. */
    if (m->mix == 0 && load >= 2 && m->rpm > m->idle + 250) {
        mode = 7;
        pulse = 17 + body / 3 + detune;
        noise = 7 - load + trem + 2 * muffler;
        if (m->engine == 2 || m->exhaust == 5) air = 12 + muffler;
    }
    /* Give the top voice to the compressor. The turbo follows spool
       pressure while the belt drive follows RPM even on overrun. */
    if (m->whine && (m->induction == 2 ||
                     (m->induction == 1 && m->boost))) {
        upper = m->induction == 2 ? track_hz(m,150+(m->rpm>>2))
                                  : track_hz(m,400+m->boost*18) + 2*body;
        hollow = 16 - m->whine - ((m->whine + 1) >> 1) - (m->boost >> 3);
    }
    if (m->shift || m->cut) {
        air = 15;
        low = 10 + trem;
        noise = 13;
        hollow = 15;
    }
    if (m->pop) {                  /* short white exhaust crack */
        mode = 7;
        pulse = 35 + m->pop * 40;
        noise = 7 - 2 * m->pop + muffler;
        air = 15;
    } else if (m->induction == 1 && m->bov && m->vent) {
        /* Falling noise bandwidth and level for a single discharge.
           A fluttering valve interrupts the hiss every four ticks. */
        mode = 7;
        air = 15;
        pulse = 60 + 8 * m->vent;
        noise = 1 + ((20 - m->vent) >> 1);
        if (m->bov == 2 && ((20 - m->vent) & 2)) {
            pulse >>= 1;
            noise += 7;
        }
    }
    low+=m->level;
    hollow+=m->level;
    air+=m->level;
    noise+=m->level;
    /* Fade in as each partial enters the chip's pitch range. */
    tone(chip, 0, growl, low +
         (growl < 125 ? (125 - growl) / 3 : 0));
    tone(chip, 1, upper, hollow +
         (upper < 120 ? (120 - upper) / 3 : 0));
    tone(chip, 2, pulse * 15U, air);
    lt_noise(chip, OWNER, (lt_u8)mode, 0);
    /* At very low RPM the noise channel may be the only audible one. */
    level(chip, 3, noise > 14 ? 14 : noise);
}

/* Second SN76489 at 2C0h only when explicitly enabled. The second bank
   gets its own exhaust pulses, cam chatter and gearbox whine. It never
   doubles the same register stream. */
void second_bank(lt_chip *chip, const Motor *m)
{
    static const signed char uneven[] = {0,3,-1,1,-2,0,-3,2};
    int pitch, rumble, load, volume, offset;
    if (m->muted || m->mix == 2 || m->state != RUN) {
        level(chip,0,15);
        level(chip,1,15);
        level(chip,2,15);
        level(chip,3,15);
        return;
    }
    offset = m->firing * uneven[(m->ticks >> 1) & 7];
    pitch = motor_pitch(m);
    rumble = 9 + (pitch >> 1) + offset;
    load = m->throttle >> 2;
    volume = 13 - load - m->exhaust;
    if (m->cut || m->shift) volume = 14;

    volume+=m->level;
    /* Independent bank and valvetrain, third oscillator clocks the LFSR. */
    tone(chip,0,pitch*2 + 5 + offset,volume + (pitch < 55 ? 5 : 0));
    tone(chip,1,track_hz(m,140 + m->shaft/7 + m->rpm/12),
         m->gear && !m->clutch ? 15 - m->whine + (m->shift ? 2 : 0) + m->level : 15);
    if (m->pop || m->vent) {
        tone(chip,2,900 + m->pop*100 + m->vent*125,15);
        lt_noise(chip,OWNER,7,0);
        level(chip,3,(m->pop ? 4 : m->bov ? 12 - m->vent/4 : 15)+m->level);
    } else {
        tone(chip,2,rumble*15,15);
        lt_noise(chip,OWNER,3,0);
        level(chip,3,volume);
    }
}
