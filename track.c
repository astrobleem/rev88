/* The clock and track advance from 60 Hz gearbox samples. No drawing,
   BIOS time or audio feedback enters a measured run. */
#include "motor.h"

/* One revolution per minute at the shaft is 1/122.4 m/s. A tick adds
   1/7344 m per RPM. Each of the 256 track positions covers 1.5 m. */
static void oval_step(Motor *m)
{
    /* Samples every 3 m on half the symmetric oval. With the listener
       9 m outside the middle of the front straight, radial is 64 times
       the direction cosine toward the outside, and loss is roughly
       7 log10(distance / 9). Straights 120 m, semicircles 72 m. */
    static const signed char radial[] = {
         0,20,36,45,51,55,57,59,60,61,61,62,62,62,63,63,
        63,63,63,63,63,64,64,62,60,57,53,49,45,40,34,29,
        23,17,11,5,-2,-8,-14,-20,-26,-32,-37,-42,-47,-46,-45,-44,
        -42,-41,-39,-37,-35,-33,-31,-28,-26,-23,-20,-17,-14,-10,-7,-3,0
    };
    static const unsigned char loss[] = {
        0,0,1,1,2,2,2,3,3,4,4,4,4,5,5,5,5,5,5,6,6,6,6,6,6,6,
        7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,7,
        6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,6,5,5
    };
    int delta, index, away;
    m->travel += m->shaft;
    while (m->travel >= 11016) {
        m->travel -= 11016;
        if (++m->position == 256) {
            m->position = 0;
            if (m->lap < 999) ++m->lap;
        }
    }
    if (!m->mic) return;
    delta=m->position-40;
    if (delta>128) delta-=256;
    index=((delta<0 ? -delta : delta)+1)/2;
    away=((m->shaft/122)*radial[index])/64;
    if (delta<0) away=-away;
    m->level=loss[index];
    m->pitch_scale=43904U/(343+away);    /* 128 * c / (c + radial speed) */
}

/* Split the product to keep the Doppler calculation in 16-bit registers. */
int track_hz(const Motor *m, int hz)
{
    int scale=m->pitch_scale;
    if (scale==128) return hz;
    return (hz>>7)*scale + (((hz&127)*scale)>>7);
}

/* A completed time remains visible until the next attempt. */
void track_reset(Motor *m)
{
    if (m->finished) m->last=m->elapsed;
    m->finished=m->elapsed=0;
    m->position=m->travel=0;
    m->lap=1;
    m->level=0;
    m->pitch_scale=128;
}

void track_edit(Motor *m)
{
    if (m->finished) m->last=m->elapsed;
    m->finished=m->best=0;
    m->elapsed=m->shaft ? -1 : 0;
}

void track_step(Motor *m, int before)
{
    m->level=0;
    m->pitch_scale=128;
    if (m->oval) oval_step(m);
    if (!m->shaft) {
        if (!m->finished) m->elapsed=0;
        return;
    }
    if (!before) {
        if (m->finished) m->last=m->elapsed;
        m->finished=m->elapsed=0;
    }
    if (m->finished || m->elapsed<0) return;
    if (m->elapsed == MAX_TIME) {
        m->elapsed=-1;
        return;
    }
    ++m->elapsed;
    /* 60 mph is 3283.06176 shaft RPM. Don't use rounded road speed. */
    if (m->shaft>=3284) {
        m->finished=1;
        if (!m->best || m->elapsed<m->best) m->best=m->elapsed;
    }
}

/* Five fixed columns, in hundredths rounded from the original tick count. */
void track_time(int ticks, char *s)
{
    int seconds;
    if (ticks<=0) {
        s[0]=s[1]=s[3]=s[4]='-';
    } else {
        seconds=ticks/60;
        ticks=((ticks%60)*100+30)/60;
        s[0]=seconds>=10 ? (char)('0'+seconds/10) : ' ';
        s[1]=(char)('0'+seconds%10);
        s[3]=(char)('0'+ticks/10);
        s[4]=(char)('0'+ticks%10);
    }
    s[2]='.';
    s[5]=0;
}
