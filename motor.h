#ifndef MOTOR_H
#define MOTOR_H

/* Integer drivetrain, one step per 1/60 second. All fields fit 16-bit int. */
#define GAS       1
#define BRAKE     2
#define CLUTCH    4
#define SHIFT_UP  8
#define SHIFT_DN 16
#define IGNITE   32
#define SWAP     64
#define MUTE    128
#define RESET   256
#define NEUTRAL 512
#define HARD_SOFT 2048
#define POPS 4096
#define HOLD 8192

#define OFF 0
#define CRANK 1
#define RUN 2
#define GEARS 6
#define DEMO_END 870U
#define MIX 1024
#define ENGINES 3
#define STOCK_KG 1400
#define MAX_TIME 5999
#define VEHICLE 2

typedef struct {
    int mix;        /* 0 both, 1 PSG, 2 speaker */
    int engine;     /* 0 pushrod, 1 turbo, 2 twin cam */
    int state;      /* OFF, CRANK or RUN */
    int rpm, redline, idle;
    int cylinders, torque, flywheel;  /* count, Nm, kg */
    int metric;      /* Display preference, independent of saved tunes */
    int card;        /* 0 native audio, 1 card alone, 2 layered */
    int shaft;      /* roller RPM at gearbox output */
    int gear;       /* 0 = neutral, 1..6 */
    int mass, fraction;  /* kg, fractional shaft speed. Zero kg selects the bench. */
    int elapsed, finished, last, best;  /* 60 Hz ticks, -1 for void runs */
    int oval, mic, lap, position, travel, pitch_scale, level;
    int throttle;   /* 0..16 */
    int brake, clutch, muted;   /* booleans */
    int shift, cut, pop;        /* frames remaining */
    int soft, pops, hold, limiting;
    int cut_ticks;  /* hard ignition cut length in ticks */
    int induction;  /* 0 natural, 1 turbo, 2 supercharger */
    int psi, boost; /* requested PSI, actual pressure in half PSI */
    int hp, nm, peak_hp, peak_nm;
    int page, firing, exhaust, lag, bov, whine;
    int vent, spool;
    int starter, coast;
    unsigned short ticks;
    int cycle;       /* four-stroke crank phase, 0..7199 tenths of a degree */
} Motor;

void motor_init(Motor *m);
void motor_preset(Motor *m, int engine);
extern int nm_curve[86], hp_curve[86];
extern unsigned curve_revision;
void motor_measure(Motor *m);
int motor_curve(const Motor *m, int rpm, int boost);
int motor_power(int rpm, int nm);
int motor_pressure(const Motor *m, int rpm);
void motor_tune(Motor *m, int key);
int motor_speed(const Motor *m);
int motor_pitch(const Motor *m);
int track_hz(const Motor *m, int hz);
void track_step(Motor *m, int before);
void track_reset(Motor *m);
void track_edit(Motor *m);
void track_time(int ticks, char *s);
void motor_stage(Motor *m);
void motor_step(Motor *m, int keys);
int demo_keys(unsigned t);

int panel_open(int option);
void panel_close(void);
void panel_draw(const Motor *m);
void voice(const Motor *m);

#endif
