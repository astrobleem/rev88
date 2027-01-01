/* The clock follows road motion at 60 Hz, independently of wheelspin,
   foreground drawing speed, BIOS time or audio output. */
#include "motor.h"

/* A completed time remains visible until the next attempt. */
void track_reset(Motor *m)
{
    if (m->finished) m->last=m->elapsed;
    m->finished=m->elapsed=0;
    m->road_phase=m->oval_travel=m->oval_pos=0;
}

void track_edit(Motor *m)
{
    if (m->finished) m->last=m->elapsed;
    m->finished=m->best=0;
    m->elapsed=m->shaft ? -1 : 0;
}

void track_step(Motor *m, int before)
{
    /* 122.4 shaft units/m/s * 60 ticks/s * 6 m = 44064.
       At the 19000 shaft cap the unsigned sum fits in 16 bits. */
    if (m->mass && m->shaft) {
        /* The visual shutter compresses high road speeds. Preserve
           sub-pixel travel at a crawl. No throttle or wheel input. */
        m->road_phase+=(unsigned)(m->shaft<256 ? (m->shaft+3)>>2 :
                                  64+((m->shaft-256)>>6));
        m->oval_travel+=(unsigned)m->shaft;
        if (m->oval_travel>=44064U) {
            m->oval_travel-=44064U;
            m->oval_pos=(m->oval_pos+1)&63;
        }
    }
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
    if (m->shaft>=SIXTY_MPH) {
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
