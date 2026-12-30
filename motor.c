#include "motor.h"

/* Gear reduction, scaled by 64. */
static const int ratios[] = {0, 110, 74, 54, 43, 35, 30};
static const int idle[] = {800, 900, 1150};
static const int limit[] = {6200, 7000, 8500};
static const int cylinders[] = {8, 6, 4};
static const int torque[] = {400, 350, 250};
static const int flywheel[] = {12, 8, 5};

static int chase(int n, int target, int up, int down)
{
    if (n < target - up) return n + up;
    if (n > target + down) return n - down;
    return target;
}

void motor_preset(Motor *m, int engine)
{
    m->engine = engine;
    m->idle = idle[engine];
    m->redline = limit[engine];
    m->cylinders = cylinders[engine];
    m->torque = torque[engine];
    m->flywheel = flywheel[engine];
    m->soft = 0;
    m->pops = 1;
    m->cut_ticks = 4;
    m->psi = engine == 1 ? 12 : 8;
    m->induction = engine == 1 ? 1 : 0;
    m->firing = engine == 0 ? 2 : engine == 1 ? 0 : 1;
    m->exhaust = engine == 1 ? 3 : 4;
    m->lag = 2;
    m->bov = 2;
    m->whine = engine == 0 ? 3 : 4;
    m->page = 0;
    m->mass = STOCK_KG;
    m->best = 0;
}

static void start(Motor *m)
{
    track_reset(m);
    m->fraction = 0;
    m->state = CRANK;
    m->cycle = 0;
    m->starter = 29;
    m->gear = m->shaft = m->rpm = m->throttle = 0;
    m->brake = m->clutch = m->shift = m->cut = 0;
    m->boost = m->coast = m->pop = m->limiting = m->hold = 0;
    m->hp = m->nm = m->peak_nm = m->peak_hp = 0;
    m->vent = m->spool = 0;
}

void motor_init(Motor *m)
{
    m->oval = m->last = m->finished = 0;
    m->mic = 1;
    m->metric = 0;
    m->card = 0;
    m->ticks = 0;
    m->muted = m->mix = 0;
    motor_preset(m, 0);
    start(m);
}

static int adjust(int value, int delta, int min, int max)
{
    value += delta;
    if (value > max) return max;
    if (value < min) return min;
    return value;
}

void motor_stage(Motor *m)
{
    start(m);
    m->state=RUN;
    m->starter=0;
    m->rpm=m->idle;
    m->gear=1;
}

void motor_tune(Motor *m, int key)
{
    int dir = (key & 1) ? 1 : -1;
    int *setting, value;
    if (key == 14) {
        setting=&m->induction;
        value=(m->induction + 1) % 3;
        m->boost=m->vent=m->spool=0;
    } else if (key >= 12) {
        setting=&m->cut_ticks;
        value=adjust(*setting,dir,2,9);
    } else if (key >= 10) {
        setting=&m->psi;
        value=adjust(*setting,dir,0,20);
    } else if (m->page==VEHICLE) {
        if (key>1) return;
        setting=&m->mass;
        value=adjust(*setting,dir*100,0,3000);
        if (value<500) value=dir<0 ? 0 : 500;
    } else if (m->page) {
        switch (key / 2) {
        case 0: m->firing = adjust(m->firing,dir,0,2); return;
        case 1: m->exhaust = adjust(m->exhaust,dir,0,5); return;
        case 2: setting=&m->lag; value=adjust(*setting,dir,0,5); break;
        case 3: m->bov = adjust(m->bov,dir,0,2); return;
        default: m->whine = adjust(m->whine,dir,0,5); return;
        }
    } else switch (key / 2) {
    case 0: setting=&m->cylinders; value=adjust(*setting,dir,1,12); break;
    case 1: setting=&m->torque; value=adjust(*setting,dir*25,100,700); break;
    case 2: setting=&m->idle; value=adjust(*setting,dir*50,600,1600); break;
    case 3: setting=&m->redline; value=adjust(*setting,dir*100,4000,8500); break;
    default: setting=&m->flywheel; value=adjust(*setting,dir,4,24); break;
    }
    if (*setting!=value) {
        *setting=value;
        m->fraction=0;
        track_edit(m);
    }
}

/* The roller follows gearbox output even with the clutch open. A 2 m
   tire and 4.08:1 final drive give 34 shaft rpm per km/h, or about
   54.718 per mph. Only the foreground display calls this function. */
int motor_speed(const Motor *m)
{
    if (m->metric) return (m->shaft + 17) / 34;
    return (int)(((long)m->shaft * 1000 + 27359L) / 54718L);
}

/* Four-stroke pulse rate = rpm * cylinders / 120. The pushrod and
   turbo double up pulses for a lower note. Lift the bottom for the PIT. */
int motor_pitch(const Motor *m)
{
    int rate = (m->rpm / 12) * m->cylinders;
    int hz=m->engine==2 ? rate/10 : rate/20;
    /* Lift the sub-bass progressively. Above 128 Hz the firing
       harmonics follow the shaft exactly, even during boost changes. */
    if (hz<128) hz+=16-(hz>>3);
    return track_hz(m,hz);
}

/* Two small products instead of a long multiply in the timer. */
static int coupled(int shaft, int gear)
{
    int k = ratios[gear];
    return (shaft >> 6) * k + (((shaft & 63) * k) >> 6);
}

static void gearbox(Motor *m, int keys)
{
    int gear = m->gear;
    if (keys & NEUTRAL) gear = 0;
    else if (keys & SHIFT_UP) {
        if (gear < GEARS) ++gear;
    } else if ((keys & SHIFT_DN) && gear > 0) --gear;
    if (gear == m->gear) return;
    /* Reject downshifts that would mechanically over-rev the motor. */
    if (gear && gear < m->gear &&
        coupled(m->shaft, gear) > m->redline + 120) return;
    m->shift = gear ? 8 : 0;
    m->cut = 0;
    m->pop = gear && m->pops && m->rpm > 3400 ? 3 : 0;
    if (m->induction == 1 && m->boost > 6) m->vent = 20;
    m->gear = gear;
}

static void induction(Motor *m)
{
    int target = (motor_pressure(m,m->rpm) * m->throttle) >> 4;
    if (m->vent) --m->vent;
    if (m->induction != 1 || !m->lag) {
        m->boost = target;
    } else if (m->shift || target < m->boost) {
        m->boost = chase(m->boost,m->shift ? 0 : target,1,3);
        m->spool = 0;
    } else if (++m->spool >= m->lag) {
        m->boost = chase(m->boost,target,1,1);
        m->spool = 0;
    }
}

void motor_step(Motor *m, int keys)
{
    int gas, engaged, drive, accel, target, load, rpm, full, before;
    ++m->ticks;
    if (keys & MUTE) m->muted = !m->muted;
    if (keys & MIX) m->mix = (m->mix + 1) % 3;
    if (keys & (SWAP | RESET)) {
        motor_preset(m, (keys & SWAP) ? (m->engine + 1) % ENGINES : m->engine);
        start(m);
    } else if (keys & IGNITE) {
        int restart = m->state == OFF;
        start(m);
        if (!restart) m->state = OFF;
    }
    if (keys & HARD_SOFT) { m->soft ^= 1; m->cut = 0; track_edit(m); }
    if (keys & POPS) { m->pops ^= 1; m->pop = 0; }
    if (m->state == OFF) return;
    /* At 60 Hz the previous RPM is exactly the crank travel in
       tenths of a degree. Sound samples this even on dropped repaints. */
    m->cycle+=m->rpm;
    while (m->cycle>=7200) m->cycle-=7200;
    if (keys & HOLD) m->hold ^= 1;
    if (keys & BRAKE) m->hold = 0;
    if (m->shift) --m->shift;
    if (m->pop) --m->pop;
    if (m->cut) --m->cut;
    gearbox(m,keys);
    m->clutch = (keys & CLUTCH) != 0;
    m->brake = (keys & BRAKE) != 0;
    gas = ((keys & GAS) || m->hold) && !m->brake;
    m->throttle = chase(m->throttle, gas ? 16 : 0, 4, 3);
    if (m->state == CRANK) {
        m->rpm = 210 + ((29 - m->starter) << 3) + ((m->ticks & 4) ? 65 : 0);
        if (!--m->starter) {
            m->state = RUN;
            m->rpm = m->idle + 540;
        }
        return;
    }
    if (m->throttle == 13 && !gas) {
        if (m->rpm > 3000) m->coast = 18;
        if (m->induction == 1 && m->boost > 6) m->vent = 20;
    }
    if (gas) m->coast = 0;
    if (m->coast) {
        if (m->pops && (m->coast == 16 || (m->coast == 7 && m->engine != 2)))
            m->pop = 3;
        --m->coast;
    }
    induction(m);
    engaged = m->gear && !m->clutch && !m->shift;
    drive = m->cut || (m->shift && !m->clutch) ? 0 : m->throttle;
    full = motor_curve(m,m->rpm,m->boost);
    load = (full * drive) >> 4;
    rpm = m->rpm;
    before=m->shaft;
    if (m->mass) {
        /* Tractive force in newtons, including final drive and losses.
           122.4 shaft RPM per m/s at 60 Hz gives approximately 2 RPM
           per tick per m/s^2. Retain the division remainder so even a
           heavy car coasts and accelerates smoothly on an 8088. */
        int v=m->shaft/122, divisor=m->mass/2;
        int force=engaged ? 11*coupled(load,m->gear) : 0;
        force-=m->mass/8 + v*v/3;
        if (engaged && !drive) force-=180;
        force+=m->fraction;
        accel=force/divisor;
        m->fraction=force-accel*divisor;
        if (m->brake) accel-=22;
    } else {
        /* Original unloaded roller. */
        accel = -2;
        if (engaged) {
            accel += ((load / 8) * ratios[m->gear]) >> 7;
            if (!drive) accel -= 8;
            if (m->cut) accel -= 20;
        }
        if (m->brake) accel -= 130;
    }
    m->shaft = adjust(m->shaft,accel,0,19000);
    if (engaged) {
        target = coupled(m->shaft,m->gear);
        if (target > m->redline) {
            m->shaft = (int)((long)m->redline * 64 / ratios[m->gear]);
            target = m->redline;
        }
        if (target < m->idle + drive * 75) target = m->idle + drive * 75;
        rpm = chase(rpm,target,270,245);
    } else if (m->cut) {
        rpm -= 115;
    } else if (m->shift && !m->clutch) {
        rpm = chase(rpm,coupled(m->shaft,m->gear),270,154);
    } else {
        int force = load * 4 + drive * 40;
        int loss = 216 + (rpm >> 7) * 6 + (drive ? 0 : 312);
        if (m->brake) loss += 1150;
        rpm += (force-loss) / m->flywheel;
    }
    if (!m->shaft && m->fraction<0) m->fraction=0;
    track_step(m,before);
    if (rpm <= m->idle + 32 && !drive) {
        target = m->idle + ((m->ticks & 16) ? 21 : -18);
        rpm = chase(m->rpm, target, 45, 60);
    }
    if (rpm < m->idle - 18) rpm = m->idle - 18;
    m->limiting = m->cut || (rpm >= m->redline && drive);
    if (rpm >= m->redline) {
        rpm = m->redline;
        if (!m->soft && !m->cut && drive) {
            m->cut = m->cut_ticks;
            if (m->pops) m->pop = 2;
        }
    }
    m->rpm = rpm;
    m->nm = m->cut ? 0 : (motor_curve(m,rpm,m->boost) * drive) >> 4;
    m->hp = motor_power(rpm,m->nm);
}

/* The same key masks as the live controls. Also used by the host tests. */
int demo_keys(unsigned t)
{
    int k = 0;
    if ((t >= 65 && t < 90) || (t >= 121 && t < 196) ||
        (t >= 232 && t < 615) || (t >= 730 && t < 790)) k |= GAS;
    if (t == 225 || t == 350 || t == 470) k |= SHIFT_UP;
    if (t == 673) k |= SHIFT_DN;
    if (t >= 615 && t < 714) k |= BRAKE;
    if (t >= 718 && t < 798) k |= CLUTCH;
    return k;
}
