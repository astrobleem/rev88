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
#define GEARBOX_MAX 6
#define CVT_MIN 24
#define CVT_MAX 138
/* Stock is deliberately zero for legacy saves and exact stock physics. */
enum { BOX_STOCK, BOX_MUSCLE, BOX_RALLY, BOX_SPORT, BOX_TOURING, BOX_AUTO, BOX_CVT };
#define DEMO_END 870U
#define MIX 1024
#define ENGINES 3
#define STOCK_KG 1400
#define FINAL_DRIVE_MIN 248   /* ratio in hundredths */
#define FINAL_DRIVE_STOCK 408
#define FINAL_DRIVE_MAX 552
#define FINAL_DRIVE_STEP 4
#define MAX_TIME 5999
#define SIXTY_MPH 3284  /* road-equivalent units, rounded up from 3283.06176 */
#define VEHICLE 2
#define BORE_MIN 60
#define BORE_MAX 120
#define STROKE_MIN 50
#define STROKE_MAX 120
#define REF_BORE(family) ((family) ? 86 : 105)
#define REF_STROKE(family) ((family) ? 86 : 95)
#define ROAD_MAX 19000
#define QUARTER_LINE 2954756UL /* 1320 feet in summed shaft units */
#define TRAP_LINE    2807018UL /* last 66 feet begin at 1254 feet */

/* Explicit engine layouts; zero preserves the legacy synthesizer. */
enum { CONFIG_LEGACY, CONFIG_INLINE, CONFIG_V_CROSS, CONFIG_V_FLAT,
       CONFIG_BOXER, CONFIG_V_TWIN, CONFIG_ROTARY };
#define MOTOR_CONFIG_MAX 6

/* Zero identifies a pre-traction record in the garage file codec. */
enum { LEGACY_GRIP, STREET, TRACTION };
enum { AERO_GROUND, AERO_LIFT, AERO_AIR };

typedef struct {
    int mix;        /* 0 both, 1 PSG, 2 speaker */
    int engine;     /* 0 pushrod, 1 turbo, 2 twin cam */
    int state;      /* OFF, CRANK or RUN */
    int rpm, redline, idle;
    int cylinders, torque, flywheel;  /* count, Nm, kg */
    int bore, stroke; /* mm. Zero pair selects the original family dimensions. */
    int size_nm, size_rpm; /* cached corrections at the current torque setting */
    int metric;      /* Display preference, independent of saved tunes */
    int card;        /* 0 native audio, 1 card alone, 2 layered */
    /* Both in 4.08-equivalent shaft RPM, i.e. normalized road or tire
       speed. Actual gearbox output RPM depends on final_drive. Only
       shaft measures road motion. */
    int shaft, wheel;
    int wheel_travel, wheel_phase;  /* Driven tire angle in 256 steps */
    int grip, spin, tc;  /* TC setting, actual slip and active torque cut */
    int lift;          /* transient aerodynamic contact state; not saved */
    int squat, heave; /* Signed body travel and rate, 32 units per display row */
    int air_ticks, clearance; /* Visual takeoff ramp and tire gap (0..8 rows) */
    int flame;      /* Remaining jet visibility in 60 Hz ticks */
    int smoke;      /* Residual tire smoke, 0..240. Outside the save format. */
    int gear;       /* 0 = neutral, 1..gearbox count */
    int gearbox_type;    /* selected transmission family */
    int mass, fraction;  /* kg, fractional shaft speed. Zero kg selects the bench. */
    int final_drive;    /* ratio in hundredths; reference 408 */
    int elapsed, finished, last, best;  /* 60 Hz ticks, -1 for void runs */
    unsigned long distance, trap_start; /* shaft sum, entry time in 1/256 ticks */
    int quarter, q_last, q_best; /* 60 Hz, negative voids a moving attempt */
    int trap, last_trap, best_trap; /* normalized road speed, zero until finish */
    int throttle;   /* 0..16 */
    int brake, clutch, muted;   /* booleans */
    int cvt_ratio;   /* live CVT reduction x64; not stored in garage */
    int auto_hold;   /* automatic shift dwell ticks, transient */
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
    int config;      /* explicit layout and firing geometry */
    unsigned long road_phase; /* Road-only shaft sum, 1024 units per F7 pixel */
    unsigned oval_travel; /* road-only, 6-metre units */
    unsigned char oval_pos; /* 64 samples around the dashboard oval */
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
int motor_config_valid(int config, int cylinders);
void motor_config_next(Motor *m);
const char *motor_config_label(const Motor *m);
int motor_bore(const Motor *m);
int motor_stroke(const Motor *m);
int motor_cc(const Motor *m, int count);
void motor_liters(int cc, char s[6]);
void motor_geometry(Motor *m);
int road_speed(int rpm, int metric);
int motor_speed(const Motor *m);
int wheel_speed(const Motor *m);
void motor_drive_text(int ratio, char s[5]);
const char *motor_gearbox_name(const Motor *m);
int motor_gear_count(const Motor *m);
int motor_gear_ratio(const Motor *m,int gear);
int motor_puff(const Motor *m);
void motor_grip(Motor *m,int grip);
int motor_pitch(const Motor *m);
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
void pipe_draw(const Motor *m);
void voice(const Motor *m);

#endif
