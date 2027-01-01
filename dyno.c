/* Small illustrative full-load model. No measured vehicle data.
   Pressure uses half-PSI units, torque uses Nm, power uses mechanical hp. */
#include "motor.h"

/* The torque knob rates the complete engine at its family's reference
   bore and stroke. Preserve the original curves of all existing tunes. */
int motor_bore(const Motor *m)
{
    return m->bore ? m->bore : REF_BORE(m->engine);
}

int motor_stroke(const Motor *m)
{
    return m->stroke ? m->stroke : REF_STROKE(m->engine);
}

/* pi/4000 = 71/90400 to within 0.002 cc over the full range.
   Multiply before rounding so the total is not a sum of rounded cc.
   120*120*120*12*71 fits a signed 32-bit long. */
static int swept(int bore, int stroke, int count)
{
    return (int)(((long)bore*bore*stroke*count*71+45200L)/90400L);
}

int motor_cc(const Motor *m, int count)
{
    if (m->config==CONFIG_ROTARY) return 654*count;
    return swept(motor_bore(m),motor_stroke(m),count);
}

/* Hundredths of a liter from the displayed total. Always five columns. */
void motor_liters(int cc, char s[6])
{
    int n=(cc+5)/10;
    s[0]=n>=1000 ? '1' : ' ';
    motor_drive_text(n%1000,s+1);
}

/* Only on edits and recall. The illustrative filling factor 2V/(V+V0)
   gives diminishing returns with fixed heads. A longer stroke moves
   peak filling down the rev range. Keep boosted torque * 16 signed. */
void motor_geometry(Motor *m)
{
    int bore=REF_BORE(m->engine), stroke=REF_STROKE(m->engine);
    int cc, total, rated;
    m->size_nm=m->size_rpm=0;
    if (m->bore==bore && m->stroke==stroke) m->bore=m->stroke=0;
    if (!m->bore || m->config==CONFIG_ROTARY) return;
    cc=motor_cc(m,1);
    total=cc+swept(bore,stroke,1);
    rated=(int)((2L*cc*m->torque+total/2)/total);
    m->size_nm=(rated>900 ? 900 : rated)-m->torque;
    m->size_rpm=(m->bore-bore)*10-(m->stroke-stroke)*30;
}

int motor_pressure(const Motor *m, int rpm)
{
    int target = m->psi * 2;
    if (!m->induction) return 0;
    if (m->induction == 2) return target;     /* belt-driven blower */
    if (rpm < 1400) return 0;
    if (rpm >= 3400) return target;
    return ((rpm - 1400) / 10) * target / 200;
}

int motor_curve(const Motor *m, int rpm, int boost)
{
    /* Peak filling moves up the rev range from pushrod to twin cam.
       Cylinder count nudges its location at the same base torque. */
    static const int centers[] = {3500,4600,5800};
    int center=centers[m->engine]+m->size_rpm;
    int d, efficiency, base, extra;
    /* Different breathing envelopes, not measurements of specific cars. */
    if (m->config==CONFIG_V_TWIN) center-=550;
    else if (m->config==CONFIG_ROTARY) center+=650;
    else if (m->config==CONFIG_V_FLAT) center+=300;
    else if (m->config==CONFIG_BOXER) center-=150;
    d=(rpm-center-(m->cylinders-6)*100)/100;
    efficiency=64-d*d/(d<0 ? 112 : 60);
    if (efficiency < 17) efficiency = 17;
    base = ((unsigned)(m->torque+m->size_nm) * efficiency + 32U) >> 6;
    /* Approximate charge efficiency and account for blower drag. */
    extra = (unsigned)base * boost / (m->induction == 2 ? 40 : 34);
    return base + extra;
}

int motor_power(int rpm, int nm)
{
    return (int)(((long)rpm * nm + 3560L) / 7121L);
}

/* Rebuild only when the curve changes, outside the timer. Samples run
   from 0 to redline at 100 rpm intervals. The first is a plot origin. */
int nm_curve[86], hp_curve[86];
unsigned curve_revision;
void motor_measure(Motor *m)
{
    static int engine=-1, config, cylinders, torque, induction, psi, redline, idle;
    static int peak_nm, peak_hp, size_nm, size_rpm;
    int n, rpm;
    if (engine != m->engine || config != m->config || cylinders != m->cylinders ||
        size_nm != m->size_nm || size_rpm != m->size_rpm ||
        torque != m->torque || induction != m->induction ||
        psi != m->psi || redline != m->redline || idle != m->idle) {
        engine=m->engine;
        config=m->config;
        cylinders=m->cylinders;
        size_nm=m->size_nm;
        size_rpm=m->size_rpm;
        torque=m->torque;
        induction=m->induction;
        psi=m->psi;
        redline=m->redline;
        idle=m->idle;
        peak_nm = peak_hp = 0;
        for (n=1; n<=85; ++n) {
            rpm = n*100;
            if (rpm < idle || rpm > redline) {
                nm_curve[n] = hp_curve[n] = 0;
                continue;
            }
            nm_curve[n] = motor_curve(m,rpm,motor_pressure(m,rpm));
            hp_curve[n] = motor_power(rpm,nm_curve[n]);
            if (nm_curve[n] > peak_nm) peak_nm = nm_curve[n];
            if (hp_curve[n] > peak_hp) peak_hp = hp_curve[n];
        }
        ++curve_revision;
    }
    m->peak_nm = peak_nm;
    m->peak_hp = peak_hp;
}
