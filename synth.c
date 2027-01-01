/* SN76489 engine. Channel 2 clocks the noise generator, which can
   reproduce a pulse train well below the square-wave pitch floor.
   Avoid writing unchanged noise control bits: writes reset the LFSR. */
#include "synth.h"
#include "timbre.h"
#define OWNER 1U

static void level(lt_chip *c, unsigned ch, int att)
{
    if (att < 0) att = 0;
    if (att > 15) att = 15;
    lt_attenuate(c, OWNER, (lt_u8)ch, (lt_u8)att, 0);
}

static void tone(lt_chip *c, unsigned ch, int hz, int att)
{
    lt_tone(c, OWNER, (lt_u8)ch, tone_period(hz), 0);
    level(c, ch, att);
}

static void quiet(lt_chip *chip)
{
    unsigned i;
    for (i=0;i<4;i++) level(chip,i,15);
}

void exhaust(lt_chip *chip, const Motor *m)
{
    int body, growl, pulse, upper, load, noise, mode, trem;
    int muffler, low, high, blower;
    if (m->muted || m->mix == 2 || m->state == OFF) {
        quiet(chip);
        return;
    }
    if (m->state == CRANK) {
        int tooth=m->cycle%3600;
        int drag=tooth<1250 ? 0 : 5;
        tone(chip,0,110+m->rpm/9,7+drag);
        tone(chip,1,240+m->rpm/2+tooth/30,10+drag);
        tone(chip,2,640+m->rpm*2,15);
        lt_noise(chip,OWNER,7,0);
        level(chip,3,4+drag);
        return;
    }

    body=motor_pitch(m);
    trem=exhaust_pulse(m);
    load=m->throttle>>2;
    muffler=5-m->exhaust;
    growl=2*body-trem;
    upper=(m->engine==2 ? 4 : 3)*body+m->firing+trem;
    if (m->config) upper=collector_hz(m,body,upper)+trem;

    /* Tone 2 stays silent. Its divider drives a pulse every 15 shifts.
       Let the low pulse carry idle while the first two tones are below
       their pitch floor. Bring them in progressively as the revs rise. */
    mode=3;
    pulse=body;
    low=6-load+trem+muffler;
    high=10-load+2*muffler-trem;
    noise=2+trem+muffler-(load>>1);
    if (m->mix==0 && load>=2 && m->rpm>m->idle+250) {
        /* The PIT carries bass, leaving noise free for induction roar. */
        mode=7;
        pulse=20+body/3;
        noise=9-load+2*muffler;
    }
    blower=compressor_hz(m);
    if (blower) {
        upper=blower;
        high=17-m->whine-(m->boost>>3)-(load>>1);
    }
    if (m->shift || m->cut) {
        low+=m->cut ? 11 : 8;
        high=15;
        noise=13;
    }
    if (m->pop) {
        mode=7;
        pulse=27+12*m->pop*m->pop;
        noise=8-2*m->pop+muffler;
    } else if (m->induction==1 && m->bov && m->vent) {
        mode=7;
        pulse=40+10*m->vent;
        noise=2+valve_loss(m);
    } else if (m->shift>=7) {
        mode=7;
        pulse=40+28*(m->shift-7);
        noise=5+3*(8-m->shift);
    }
    tone(chip,0,growl,low+(growl<132 ? (132-growl)/3 : 0));
    tone(chip,1,upper,high+(upper<128 ? (128-upper)/3 : 0));
    tone(chip,2,pulse*15,15);
    lt_noise(chip,OWNER,(lt_u8)mode,0);
    /* At very low RPM the noise channel may be the only audible one. */
    level(chip,3,noise>14 ? 14 : noise);
}

/* Optional second SN76489. Give the other bank its own compression
   pattern, a lower cam pulse and a separate transmission voice. */
void second_bank(lt_chip *chip, const Motor *m)
{
    int p, cam, load, volume, offset, intake, gear, lift;
    if (m->muted || m->mix==2 || m->state==OFF) {
        quiet(chip);
        return;
    }
    if (m->state==CRANK) {
        int gap=m->cycle%3600<1250 ? 5 : 0;
        tone(chip,0,180+m->rpm/3,8+gap);
        tone(chip,1,530+m->rpm,12+gap);
        tone(chip,2,690+m->rpm,15);
        lt_noise(chip,OWNER,3,0);
        level(chip,3,5+gap);
        return;
    }
    p=motor_pitch(m);
    load=m->throttle>>2;
    offset=m->firing-exhaust_pulse(m);
    lift=m->cut ? 9 : m->shift ? 6 : 0;
    volume=10-load-m->exhaust+lift;
    cam=7+(p>>1)+offset;
    /* Fill the space between the bank and its second harmonic under
       load. Do not pin the tone to the 110 Hz floor at low RPM. */
    intake=90+p+(p>>1)+offset;
    if (m->config) intake=90+collector_hz(m,p,intake)+offset;
    tone(chip,0,intake,volume+2-offset/2);
    gear=m->gear && !m->clutch ? 13-m->whine+lift : 15;
    tone(chip,1,120+m->wheel/6+m->rpm/16,gear);
    if (m->pop || (m->induction==1 && m->vent && m->bov)) {
        int crack=m->pop ? 8-m->pop : 7+valve_loss(m);
        tone(chip,2,850+m->pop*140+m->vent*105,15);
        lt_noise(chip,OWNER,7,0);
        level(chip,3,crack);
    } else {
        tone(chip,2,cam*15,15);
        lt_noise(chip,OWNER,3,0);
        level(chip,3,volume-offset/2);
    }
}
