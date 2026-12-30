/* The clock follows road motion at 60 Hz, independently of wheelspin,
   foreground drawing speed, BIOS time or audio output. */
#include "motor.h"

/* A completed time remains visible until the next attempt. */
void track_reset(Motor *m)
{
    if (m->finished) m->last=m->elapsed;
    m->finished=m->elapsed=0;
}

void track_edit(Motor *m)
{
    if (m->finished) m->last=m->elapsed;
    m->finished=m->best=0;
    m->elapsed=m->shaft ? -1 : 0;
}

void track_step(Motor *m, int before)
{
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
