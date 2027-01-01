/* The clock follows road motion at 60 Hz, independently of wheelspin,
   foreground drawing speed, BIOS time or audio output. */
#include "motor.h"

/* Each timer can finish first. A slow car can cover the quarter
   without reaching 60 mph. A completed run survives braking. */
static void restart_quarter(Motor *m)
{
    if (m->trap) {
        m->q_last=m->quarter;
        m->last_trap=m->trap;
    }
    m->distance=m->trap_start=0;
    m->quarter=m->trap=0;
}

void track_reset(Motor *m)
{
    if (m->finished) m->last=m->elapsed;
    m->finished=m->elapsed=0;
    restart_quarter(m);
    m->road_phase=m->oval_travel=m->oval_pos=0;
}

void track_edit(Motor *m)
{
    if (m->finished) m->last=m->elapsed;
    restart_quarter(m);
    m->finished=m->best=m->q_best=m->best_trap=0;
    m->quarter=m->elapsed=m->shaft ? -1 : 0;
}

/* Crossing time in 1/256 ticks. At most two long divides per line,
   never per tick. Distance is integrated from the same end-of-tick
   shaft samples as the dashboard oval, at 122.4 * 60 units per metre. */
static unsigned long crossing(const Motor *m,unsigned long line)
{
    return ((unsigned long)m->quarter<<8) -
           (((m->distance-line)<<8)+(unsigned)m->shaft/2)/(unsigned)m->shaft;
}

static void quarter_step(Motor *m)
{
    if (!m->mass || m->trap || m->quarter<0) return;
    if (m->quarter==MAX_TIME) {
        m->quarter=-1;
        return;
    }
    ++m->quarter;
    m->distance+=(unsigned)m->shaft;
    if (m->distance<TRAP_LINE) return;
    if (!m->trap_start) m->trap_start=crossing(m,TRAP_LINE);
    if (m->distance>=QUARTER_LINE) {
        /* Speed through the final 66 feet. The two fractional
           crossings remove the bias of rounding each to a full tick. */
        unsigned long dt=crossing(m,QUARTER_LINE)-m->trap_start;
        int v=(int)((((QUARTER_LINE-TRAP_LINE)<<8)+dt/2)/dt);
        m->trap=v>ROAD_MAX ? ROAD_MAX : v;
        if (!m->q_best || m->quarter<m->q_best) {
            m->q_best=m->quarter;
            m->best_trap=m->trap;
        }
    }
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
        if (!m->trap && m->quarter) restart_quarter(m);
        if (!m->finished) m->elapsed=0;
        return;
    }
    if (!before) {
        if (m->finished) m->last=m->elapsed;
        m->finished=m->elapsed=0;
        restart_quarter(m);
    }
    quarter_step(m);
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
