#include "motor.h"

/* Gear reduction, scaled by 64. */
static const unsigned char ratios[][GEARS+1] = {
    {0, 110, 74, 54, 43, 35, 30}, /* classic stock */
    {0, 138, 92, 68, 54, 0, 0},  /* muscle wide-ratio four */
    {0, 126, 98, 77, 61, 47, 0}, /* rally close-ratio five */
    {0, 132, 99, 78, 64, 53, 44}, /* sport close-ratio six */
    {0, 111, 73, 53, 40, 30, 24}, /* touring long-ratio six */
    {0, 132, 89, 59, 43, 33, 24}, /* six-speed automatic */
    {0, CVT_MAX, 0, 0, 0, 0, 0} /* continuously variable drive */
};
static const unsigned char gear_counts[] = {6,4,5,6,6,6,1};
static const unsigned char shift_ticks[] = {8,12,4,5,9,6,3};
static const char *const gear_names[] = {"6STK ","4WIDE","5RLY ","6SPRT","6TOUR","6AUTO","CVT  "};

const char *motor_gearbox_name(const Motor *m)
{
    return gear_names[m->gearbox_type];
}

int motor_gear_count(const Motor *m)
{
    return gear_counts[m->gearbox_type];
}

int motor_gear_ratio(const Motor *m,int gear)
{
    if (gear==1 && m->gearbox_type==BOX_CVT) return m->cvt_ratio;
    return ratios[m->gearbox_type][gear];
}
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
    m->config = CONFIG_LEGACY;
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
    m->final_drive = FINAL_DRIVE_STOCK;
    m->gearbox_type = BOX_STOCK;
    m->bore=m->stroke=m->size_nm=m->size_rpm=0;
    m->best=m->q_best=m->best_trap=0;
}

static void start(Motor *m)
{
    track_reset(m);
    m->wheel=m->wheel_phase=m->wheel_travel=m->tc=m->spin=m->smoke=m->flame=0;
    m->squat=m->heave=m->lift=m->air_ticks=m->clearance=0;
    m->fraction = 0;
    m->state = CRANK;
    m->cycle = 0;
    m->starter = 29;
    m->gear = m->shaft = m->rpm = m->throttle = 0;
    m->brake = m->clutch = m->shift = m->cut = m->auto_hold = 0;
    m->cvt_ratio=CVT_MAX;
    m->boost = m->coast = m->pop = m->limiting = m->hold = 0;
    m->hp = m->nm = m->peak_nm = m->peak_hp = 0;
    m->vent = m->spool = 0;
}

void motor_init(Motor *m)
{
    m->last = m->finished = 0;
    m->quarter=m->trap=m->q_last=m->last_trap=0;
    m->metric = 0;
    m->card = 0;
    m->grip=STREET;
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

int motor_config_valid(int config, int cylinders)
{
    if (cylinders<1 || cylinders>12 || config<0 || config>MOTOR_CONFIG_MAX)
        return 0;
    if (config==CONFIG_V_CROSS) return cylinders==8;
    if (config==CONFIG_V_FLAT || config==CONFIG_BOXER)
        return cylinders>=4 && !(cylinders&1);
    if (config==CONFIG_V_TWIN || config==CONFIG_ROTARY) return cylinders==2;
    return 1;
}

void motor_config_next(Motor *m)
{
    if (++m->config>MOTOR_CONFIG_MAX) m->config=CONFIG_LEGACY;
    if (!motor_config_valid(m->config,m->cylinders)) {
        if (m->config==CONFIG_V_CROSS) m->cylinders=8;
        else if (m->config>=CONFIG_V_TWIN) m->cylinders=2;
        else m->cylinders=6;
    }
    motor_geometry(m);
    m->fraction=0;
    track_edit(m);
}

const char *motor_config_label(const Motor *m)
{
    static const char *const base[]={"PUSHROD ","INLINE  ","TWIN CAM"};
    static const char *const layout[]={"","INLINE  ","CROSS V8","EVEN-V  ",
                                     "BOXER   ","45 VTWIN","2-ROTOR "};
    if (!m->config) return base[m->engine];
    if (m->config==CONFIG_V_FLAT && m->cylinders==8) return "FLAT V8 ";
    return layout[m->config];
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
        if (key<2) {
            setting=&m->mass;
            value=adjust(*setting,dir*100,0,3000);
            if (value<500) value=dir<0 ? 0 : 500;
        } else if (key<4) {
            setting=&m->final_drive;
            value=adjust(*setting,dir*FINAL_DRIVE_STEP,FINAL_DRIVE_MIN,FINAL_DRIVE_MAX);
        } else if (key<6) {
            setting=&m->gearbox_type;
            value=adjust(*setting,dir,BOX_STOCK,GEARBOX_MAX);
            /* A gearbox swap is a bench edit. Uncouple to preserve
               actual road motion and prevent a dangerous over-rev. */
            if (*setting!=value) {
                m->gear=0;
                m->shift=m->cut=m->auto_hold=0;
                m->cvt_ratio=CVT_MAX;
            }
        } else {
            int bore=motor_bore(m), stroke=motor_stroke(m);
            if (m->config==CONFIG_ROTARY) return;
            if (key<8) {
                value=adjust(bore,dir,BORE_MIN,BORE_MAX);
                if (value==bore) return;
                m->bore=value;
                m->stroke=stroke;
            } else {
                value=adjust(stroke,dir,STROKE_MIN,STROKE_MAX);
                if (value==stroke) return;
                m->stroke=value;
                m->bore=bore;
            }
            motor_geometry(m);
            m->fraction=0;
            track_edit(m);
            return;
        }
    } else if (m->page) {
        switch (key / 2) {
        case 0: m->firing = adjust(m->firing,dir,0,2); return;
        case 1: m->exhaust = adjust(m->exhaust,dir,0,5); return;
        case 2: setting=&m->lag; value=adjust(*setting,dir,0,5); break;
        case 3: m->bov = adjust(m->bov,dir,0,2); return;
        default: m->whine = adjust(m->whine,dir,0,5); return;
        }
    } else switch (key / 2) {
    case 0:
        setting=&m->cylinders;
        if (m->config==CONFIG_V_FLAT || m->config==CONFIG_BOXER)
            value=adjust(*setting,dir*2,4,12);
        else value=adjust(*setting,dir,1,12);
        if (!motor_config_valid(m->config,value)) return;
        break;
    case 1: setting=&m->torque; value=adjust(*setting,dir*25,100,700); break;
    case 2: setting=&m->idle; value=adjust(*setting,dir*50,600,1600); break;
    case 3: setting=&m->redline; value=adjust(*setting,dir*100,4000,8500); break;
    default: setting=&m->flywheel; value=adjust(*setting,dir,4,24); break;
    }
    if (*setting!=value) {
        *setting=value;
        if (setting==&m->torque) motor_geometry(m);
        if (!m->mass) {
            /* A hot road tire can go straight onto the rollers. */
            m->wheel=m->shaft;
            m->tc=m->spin=m->smoke=m->squat=m->heave=m->lift=m->air_ticks=m->clearance=0;
        }
        m->fraction=0;
        track_edit(m);
    }
}

/* A 2 m tire gives 34 reference-RPM per km/h, or about 54.718
   per mph. Keeping road/wheel state normalized to the original 4.08
   axle prevents a tune from instantaneously changing vehicle velocity.
   Only the foreground display calls speed(). */
int road_speed(int rpm,int metric)
{
    if (metric) return (rpm+17)/34;
    return (int)(((long)rpm*1000+27359L)/54718L);
}

int motor_speed(const Motor *m) { return road_speed(m->shaft,m->metric); }
int wheel_speed(const Motor *m) { return road_speed(m->wheel,m->metric); }

void motor_drive_text(int ratio,char s[5])
{
    s[0]=(char)('0'+ratio/100);
    s[1]='.';
    s[2]=(char)('0'+ratio/10%10);
    s[3]=(char)('0'+ratio%10);
    s[4]=0;
}

void motor_grip(Motor *m,int grip)
{
    if (m->grip==grip) return;
    m->grip=grip;
    if (m->lift!=AERO_AIR) m->wheel=m->shaft;
    m->tc=m->spin=m->fraction=0;
    track_edit(m);
}

/* Four-stroke pulse rate = rpm * cylinders / 120. The pushrod and
   turbo double up pulses for a lower note. Lift the bottom for the PIT. */
int motor_pitch(const Motor *m)
{
    int rate = (m->rpm / 12) * m->cylinders;
    int hz;
    if (!m->config) hz=m->engine==2 ? rate/10 : rate/20;
    else if (m->config==CONFIG_ROTARY) hz=rate/5; /* two rotors, each one firing per shaft revolution */
    else if (m->config==CONFIG_INLINE) hz=rate/10;
    else hz=rate/20; /* distinct bank or pair-cycle fundamental */
    /* Lift the sub-bass progressively. Above 128 Hz the firing
       harmonics follow the shaft exactly, even during boost changes. */
    if (hz<128) hz+=16-(hz>>3);
    return hz;
}

/* Keep the original two-product hot path exactly at stock gearing.
   Else scale the gearbox reduction by actual/reference axle ratio.
   At high road speeds, first gear can imply more than 32767 rpm;
   saturation keeps the real-mode over-rev test and cap safe. */
static int coupled(const Motor *m,int shaft,int gear)
{
    int k=motor_gear_ratio(m,gear);
    long rpm;
    if (m->final_drive==FINAL_DRIVE_STOCK) {
        /* All stock ratios fit signed arithmetic at the 19000 cap.
           Shorter optional ratios can exceed 32767 on a downshift. */
        unsigned scaled=(unsigned)(shaft >> 6)*k+(((shaft&63)*k)>>6);
        return scaled>32767U ? 32767 : (int)scaled;
    }
    rpm=(long)shaft*k*m->final_drive/(64L*FINAL_DRIVE_STOCK);
    return rpm>32767L ? 32767 : (int)rpm;
}

static int axle_limit(const Motor *m)
{
    int k=motor_gear_ratio(m,m->gear);
    if (m->final_drive==FINAL_DRIVE_STOCK)
        return (int)((long)m->redline*64/k);
    return (int)((long)m->redline*64*FINAL_DRIVE_STOCK /
                 ((long)k*m->final_drive));
}

static void gearbox(Motor *m, int keys)
{
    int gear = m->gear;
    if (keys & NEUTRAL) gear = 0;
    else if (keys & SHIFT_UP) {
        if (gear < motor_gear_count(m)) ++gear;
    } else if ((keys & SHIFT_DN) && gear > 0) --gear;
    if (gear == m->gear) return;
    /* Reject downshifts that would mechanically over-rev the motor. */
    if (gear && gear < m->gear &&
        coupled(m,m->wheel,gear) > m->redline + 120) return;
    m->shift = gear ? shift_ticks[m->gearbox_type] : 0;
    m->cut = 0;
    m->pop = gear && m->gearbox_type!=BOX_CVT && m->pops && m->rpm > 3400 ? 3 : 0;
    if (m->induction == 1 && m->boost > 6) m->vent = 20;
    m->gear = gear;
    if (m->gearbox_type==BOX_AUTO) m->auto_hold=24;
}

/* D is entered with an upshift from neutral. The real ratios then
   change automatically: light-load early shifts, full-throttle
   kickdown, a dwell after every shift and an over-rev guard. */
static void automatic(Motor *m,int keys)
{
    int band,up,down,predicted;
    if (m->auto_hold) --m->auto_hold;
    if (!m->gear || m->shift || m->auto_hold || m->clutch ||
        (keys & (SHIFT_UP|SHIFT_DN|NEUTRAL))) return;
    band=(m->redline-m->idle)/8;
    up=m->idle+band*(m->throttle>=12 ? 7 : 4);
    down=m->idle+band*(m->throttle>=12 ? 4 : 1);
    if (m->gear<motor_gear_count(m) && m->rpm>=up) {
        /* Don't shift just because the unloaded engine has flared. */
        if (coupled(m,m->shaft,m->gear)>=up-350)
            gearbox(m,SHIFT_UP);
    } else if (m->gear>1 && m->rpm<down) {
        predicted=coupled(m,m->wheel,m->gear-1);
        if (predicted<up-band || m->wheel<32)
            gearbox(m,SHIFT_DN);
    }
}

/* Continuously variable reduction: track a pedal-dependent target
   RPM with hysteresis and a bounded mechanical sweep. At a stop the
   pulleys return to high reduction. No stepped shift interruption. */
static void variable_drive(Motor *m)
{
    int target,actual;
    if (!m->gear || m->clutch || m->shift) return;
    target=m->idle+(m->redline-m->idle)/20*(2+m->throttle);
    actual=coupled(m,m->wheel,m->gear);
    if (actual>target+160)
        m->cvt_ratio=adjust(m->cvt_ratio,-2,CVT_MIN,CVT_MAX);
    else if (actual<target-160)
        m->cvt_ratio=adjust(m->cvt_ratio,1,CVT_MIN,CVT_MAX);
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

/* The axle can transmit about 0.61 g before breakaway on street
   tires. A front line lock unloads the rears. Once sliding, the lower
   sliding force accelerates the car and excess torque spins the wheels.
   64 is half the effective rotating mass reflected at the road. */
/* Generic road-car body: pressure grows with squared airspeed.
   Below 64 m/s leave the original drivetrain unchanged. In stable
   attitude the body develops modest lift. When the pressure can
   support the mass at an exposed underbody angle, model a sudden
   nose-up instability (no full pitch/flight simulation). The higher
   lift coefficient then persists until pressure has dropped by 1/16.
   Without that change of attitude, reducing grip smoothly to zero
   makes it impossible to ever reach takeoff under engine power.
   v*v fits signed int16 throughout the original road-speed range. */
static int road_load(Motor *m,int v)
{
    int pressure=v>64 ? (v*v-4096)/10 : 0;
    if (pressure>=m->mass ||
        (m->lift==AERO_AIR && pressure>m->mass-m->mass/16)) {
        /* Ease up from contact, then approach the same hysteresis
           boundary the drivetrain will cross on landing. At most two
           speed bins matter (244 shaft units). No height feeds back
           into grip, acceleration, gearing or the clock. */
        int left=m->shaft-v*122;
        int limit=m->mass-m->mass/16;
        int t;
        if ((v-1)*(v-1)>=4096+(limit+1)*10) left+=122;
        if (m->air_ticks<15) ++m->air_ticks;
        t=m->air_ticks;
        if (left<10*t) t=left/10;
        m->clearance=1+t*(30-t)/32;
        m->lift=AERO_AIR;
        return 0;
    }
    if (m->air_ticks) {
        /* The wheels stop falling first. Give the sprung body a short
           compression impulse, then let the same damper settle it. */
        m->heave=46;
        m->air_ticks=m->clearance=0;
    }
    m->lift=pressure>=m->mass/2 ||
        (m->lift!=AERO_GROUND && pressure>=m->mass/3) ?
        AERO_LIFT : AERO_GROUND;
    return m->mass-pressure/5;
}

static int tire_force(Motor *m,int force,int locked,int normal)
{
    int peak=normal*(locked ? 4 : 6);
    int sliding=peak-normal;
    if (m->grip==TRACTION) {
        if (force<=peak) return force;
        m->tc=1;
        return peak;
    }
    if (force>peak || m->wheel>m->shaft) {
        int delta=(force-sliding)/64;
        if (m->brake && !locked) delta-=140;
        m->wheel=adjust(m->wheel,delta,0,ROAD_MAX);
        if (m->wheel>m->shaft) return sliding;
    }
    m->wheel=0; /* recouple to road speed after integrating the car */
    return force;
}

/* A visible puff groups several exhaust pulses. Use the idle setting,
   not the small fluctuations in actual RPM, to keep the cadence steady. */
int motor_puff(const Motor *m)
{
    if (m->state!=RUN || m->throttle || m->flame || m->rpm>m->idle+96)
        return -1;
    return (m->ticks/(m->idle>=1000 ? 2U : 3U))&7;
}

/* Damped rear suspension, sampled at the same 60 Hz as the drivetrain.
   Tire force per unit mass sets settled travel. Against the front brakes
   the back still loads up, then relaxes as TC cuts power. A hard cut
   briefly unloads the axle. This visual response never drives the clock. */
static void spring(Motor *m,int force,int locked,int normal)
{
    int goal=0,load;
    /* At rest both pedals still load the axle against the line lock.
       With road contact the rear rises under braking. Ease off over
       the last ~3 mph so stopping doesn't prop the car up. */
    if (!normal) goal=-112;
    else if (m->brake && m->shaft) {
        goal=m->shaft<168 ? -(m->shaft*2/3) : -112;
        if (m->lift==AERO_LIFT) goal-=16;
    } else if (force && (!m->brake || (locked && !m->tc))) {
        goal=force/(1+(m->mass>>5));
        if (m->cut && m->spin) goal-=goal/3;
        if (goal>140) goal=140;
    }
    if (m->lift==AERO_LIFT && !m->brake) {
        /* Up to a fifth of static weight has come off the tires.
           Extension dominates the smaller remaining drive squat. */
        goal=goal/4-32-(m->mass-normal)*10/(1+(m->mass>>5));
    }
    if (!goal && !m->heave && !m->squat) return;
    load=goal-m->squat-3*m->heave;
    m->heave+=(load+(load<0 ? -5 : 5))/10;
    if (!m->heave && load>-5 && load<5) m->squat=goal;
    else m->squat+=m->heave;
    if (m->squat< -160 || m->squat>160) {
        m->squat=m->squat<0 ? -160 : 160;
        m->heave=-(m->heave/4);
    }
}

void motor_step(Motor *m, int keys)
{
    int gas, locked, engaged, drive, accel, target, load, rpm, full, before;
    int normal=0;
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
    /* At rest, holding both pedals lets the front brakes hold the
       vehicle against the engine. Braking alone always drops the latch. */
    locked = m->mass && !m->shaft && m->brake && (keys & GAS);
    gas = ((keys & GAS) || m->hold) && (!m->brake || locked);
    m->throttle = chase(m->throttle, gas ? 16 : 0, 4, 3);
    if (m->state == CRANK) {
        m->rpm = 210 + ((29 - m->starter) << 3) + ((m->ticks & 4) ? 65 : 0);
        if (!--m->starter) {
            m->state = RUN;
            m->rpm = m->idle + 540;
        }
        return;
    }
    if (m->gearbox_type==BOX_AUTO) automatic(m,keys);
    else if (m->gearbox_type==BOX_CVT) variable_drive(m);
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
    m->tc=0;
    if (m->mass) {
        /* Tractive force in newtons includes actual gearing and losses.
           122.4 normalized RPM per m/s at 60 Hz gives approximately 2
           units/tick per m/s^2. Integrate road speed, not physical shaft
           RPM, so changing the axle cannot change inertia or drag. */
        int v=m->shaft/122, divisor=m->mass/2;
        int geared=engaged ? coupled(m,load,m->gear) : 0;
        /* Bound newtons before the existing slip/grip clamp: maximum
           boost and short final drive may exceed a 16-bit signed int. */
        int force=geared>32767/11 ? 32767 : 11*geared;
        normal=road_load(m,v);
        if (!normal) {
            /* Free wheel accelerates under engine torque or slows on
               the brake, but cannot accelerate the vehicle. */
            int delta=force/64;
            if (m->brake) delta-=140;
            else if (!drive) delta-=2;
            m->wheel=adjust(m->wheel,delta,0,ROAD_MAX);
            force=0;
        } else {
            /* A landing or downhill overspeed must not snap road speed
               to the redline in one tick. Unload an over-revving gear. */
            if (normal<m->mass && engaged &&
                coupled(m,m->shaft,m->gear)>m->redline+120) {
                engaged=0;
                force=0;
            }
            force=tire_force(m,force,locked,normal);
        }
        spring(m,force,locked,normal);
        if (m->tc) {
            /* Convert axle force back to engine torque for the dial. */
            if (m->final_drive==FINAL_DRIVE_STOCK)
                load=2*(int)((unsigned)(force/22)*64U/motor_gear_ratio(m,m->gear));
            else load=2*(int)((long)(force/22)*64*FINAL_DRIVE_STOCK /
                              ((long)motor_gear_ratio(m,m->gear)*m->final_drive));
        }
        force-=normal/8 + v*v/3;
        if (normal && engaged && !drive) force-=180;
        force+=m->fraction;
        accel=force/divisor;
        m->fraction=force-accel*divisor;
        if (m->brake) {
            if (normal==m->mass) accel-=22;
            else accel-=(int)((unsigned)normal*11U/(unsigned)divisor);
        }
    } else {
        /* Original unloaded roller. No road contact or load transfer. */
        m->smoke=m->squat=m->heave=m->lift=m->air_ticks=m->clearance=0;
        accel = -2;
        if (engaged) {
            if (m->final_drive==FINAL_DRIVE_STOCK) {
                /* (1958 / 8) * 138 = 33672 on 4WIDE and CVT. Keep the
                   product unsigned until the shift brings it below 264. */
                unsigned drive8=(unsigned)load / 8U;
                accel += (int)((drive8 * motor_gear_ratio(m,m->gear)) >> 7);
            } else accel+=(int)((long)(load/8)*motor_gear_ratio(m,m->gear)*m->final_drive /
                              (128L*FINAL_DRIVE_STOCK));
            if (!drive) accel -= 8;
            if (m->cut) accel -= 20;
        }
        if (m->brake) accel -= 130;
    }
    if (locked) m->fraction=m->shaft=0;
    else m->shaft=adjust(m->shaft,accel,0,ROAD_MAX);
    if (m->lift!=AERO_AIR && (m->grip==TRACTION || !m->mass || m->wheel<m->shaft))
        m->wheel=m->shaft;
    if (engaged) {
        target = coupled(m,m->wheel,m->gear);
        if (target > m->redline) {
            m->wheel = axle_limit(m);
            if (m->lift!=AERO_AIR && normal==m->mass && m->shaft>m->wheel) m->shaft=m->wheel;
            target = m->redline;
        }
        if (target < m->idle + drive * 75) target = m->idle + drive * 75;
        rpm = chase(rpm,target,270,245);
    } else if (m->cut) {
        rpm -= 115;
    } else if (m->shift && !m->clutch) {
        rpm = chase(rpm,coupled(m,m->wheel,m->gear),270,154);
    } else {
        int force = load * 4 + drive * 40;
        int loss = 216 + (rpm >> 7) * 6 + (drive ? 0 : 312);
        if (m->brake) loss += 1150;
        rpm += (force-loss) / m->flywheel;
    }
    if (!m->shaft && m->fraction<0) m->fraction=0;
    /* One wheel revolution is 60 ticks * 60 seconds * the 4.08
       reference ratio. Normalized wheel units already encode its true
       angular speed; a tune never changes visual tire angle directly. */
    {
        unsigned rev=m->wheel_travel+(unsigned)m->wheel;
        while (rev>=14688) rev-=14688;
        m->wheel_travel=rev;
        m->wheel_phase=rev*4U/229;
        if (m->wheel_phase>255) m->wheel_phase=255;
    }
    /* Light the existing indicator around 2 mph of slip. Use a lower
       release threshold (1 mph) to prevent chatter near breakaway. */
    m->spin=m->lift!=AERO_AIR && m->wheel-m->shaft >= (m->spin ? 55 : 110);
    /* Slip heats the contact patch. Ignore chirps under about 8 mph.
       Build up over a sustained slide and let the cloud disperse after
       the tire hooks up. Airflow clears it faster as road speed rises. */
    if (m->smoke || m->spin) {
        int slip=m->wheel-m->shaft;
        int target=m->lift!=AERO_AIR && slip>440 ? (slip-440)>>3 : 0;
        if (target>240) target=240;
        m->smoke=chase(m->smoke,target,1+(target>>6),3+(m->shaft>>9));
    }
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
    /* Latch the short pulse on the physics clock. A slow display may
       not sample the exact tick when the limiter or a pop fires. */
    if (m->limiting) m->flame=9;
    else if (m->pop) m->flame=5;
    else if (m->flame) --m->flame;
    m->rpm = rpm;
    m->nm = m->cut ? 0 : (motor_curve(m,rpm,m->boost) * drive) >> 4;
    if (m->tc && m->nm>load) m->nm=load;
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
