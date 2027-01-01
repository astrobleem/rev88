/* REVPC: 80x25 color text dash and one PC speaker. No Tandy hardware. */
#include <dos.h>
#include <string.h>
#include "speaker.h"
#include "builds.h"
#include "sb.h"

void voice(const Motor *m)
{
    speaker_play(m);
}

/* BIOS mode 03h, page zero. All coordinates are zero-based. */
#define VIDEO ((unsigned __far *)MK_FP(0xb800, 0))
#define CELL(x,y) VIDEO[(y) * 80 + (x)]
#define INK(c) ((unsigned)(c) << 8)
enum { GREY = 8, AQUA = 11, RED = 12, GOLD = 14, WHITE = 15 };

static void label(int x, int y, int color, const char *s)
{
    unsigned __far *p = &CELL(x, y);
    while (*s) *p++ = INK(color) | (unsigned char)*s++;
}

static void rule(int x, int y, int len, int color)
{
    while (len--) CELL(x++, y) = INK(color) | 196;
}

static void key(int x, int y, const char *name, const char *action)
{
    label(x, y, 0x30, name);
    label(x + strlen(name) + 1, y, 7, action);
}

static void surround(void)
{
    label(3, 1, 3, "\xb0\xb1\xb2");
    label(6, 1, WHITE, " REV");
    label(10, 1, AQUA, "/88");
    rule(15, 1, 4, GREY);
    label(29, 1, 0x30, " H ");
    label(32, 1, 0x30, " TAB ");
    rule(3, 7, 9, 3);
    rule(14, 7, 35, 3);
    rule(51, 7, 26, 3);
    label(4, 7, AQUA, " GEAR ");
    label(12, 7, 0x30, " U ");
    label(29, 7, AQUA, " RPM ");
    label(55, 7, 0x30, " Z ");
    label(58, 7, AQUA, " - CUT MS + ");
    label(70, 7, 0x30, " X ");
    label(3, 15, 0x30, " I ");
    label(15, 15, 7, "BOOST");
    label(21, 15, 0x30, " - ");
    label(25, 15, 0x30, " = ");
    label(31, 15, WHITE, ".");
    label(33, 15, GREY, "/");
    label(36, 15, 7, "psi");
    label(41, 15, AQUA, "HP");
    label(49, 15, 7, "PEAK");
    label(60, 15, AQUA, "Nm");
    label(68, 15, 7, "PEAK");
    label(3, 16, 7, "GAS");
    label(44, 16, 0x30, " L ");
    label(54, 16, 0x30, " F ");
    label(66, 16, 0x30, " B ");
    key(3,  21, " W ", "GAS");
    key(3,  23, " S ", "BRAKE");
    key(13, 21, " E ", "UP");
    key(13, 23, " Q ", "DOWN");
    key(23, 21, " SPACE ", "CLUTCH");
    key(23, 23, " N ", "NEUTRAL");
    key(38, 21, " ENTER ", "IGN");
    key(38, 23, " M ", "MUTE");
    key(50, 21, " C ", "BASE");
    key(50, 23, " R ", "RESET");
    key(60, 21, " F2 ", "SAVE");
    key(60, 23, " F3 ", "LOAD");
    key(69, 21, " F4 ", "STOCK");
    key(60, 22, " F7 ", "PIPE");
    key(69, 23, " ESC ", "QUIT");
    key(3,14," T ","STAGE");
    key(15,14," V ","CAR");
    label(27,14,AQUA,"0-60 MPH");
    label(46,14,7,"LAST");
    label(61,14,GOLD,"BEST");
}

static void faders(void)
{
    int x;
    for (x = 0; x < 5; ++x) {
        int left = 3 + 15 * x;
        CELL(left, 19) = INK(0x30) | ('1' + 2 * x);
        CELL(left + 1, 19) = INK(WHITE) | '-';
        CELL(left + 11, 19) = INK(WHITE) | '+';
        CELL(left + 12, 19) = INK(0x30) | (x == 4 ? '0' : '2' + 2 * x);
    }
}

/* '#' = solid, '^' = top half, '_' = bottom half of a CP437 cell. */
static const char glyph[][6][9] = {
    { "_######_", "##    ##", "##    ##", "##    ##", "##    ##", "^######^" },
    { "   _##  ", "  ^###  ", "    ##  ", "    ##  ", "    ##  ", "  ######" },
    { "^######_", "      ##", " _____##", "##^^^^^ ", "##      ", "########" },
    { "^######_", "      ##", "  ____##", "  ^^^^##", "      ##", "_######^" },
    { "##    ##", "##    ##", "##____##", " ^^^^^##", "      ##", "      ##" },
    { "########", "##      ", "##_____ ", " ^^^^^##", "      ##", "_######^" },
    { "_######^", "##      ", "##_____ ", "##^^^^##", "##    ##", "^######^" },
    { "########", "      ##", "     _##", "    _##^", "   _##^ ", "  _##^  " },
    { "_######_", "##    ##", "##____##", "##^^^^##", "##    ##", "^######^" },
    { "_######_", "##    ##", "##____##", " ^^^^^##", "      ##", "_######^" },
    { "##    ##", "###   ##", "####  ##", "##  ####", "##   ###", "##    ##" }
};

static unsigned digits[8];

static void digit(int pos, int n, int color)
{
    static const int left[] = {3, 14, 23, 32, 41, 51, 60, 69};
    unsigned stamp = INK(color) | n;
    int x, y;
    if (digits[pos] == stamp) return;
    digits[pos] = stamp;
    for (y = 0; y < 6; ++y) {
        unsigned __far *p = &CELL(left[pos], 8 + y);
        for (x = 0; x < 8; ++x) {
            char c = glyph[n][y][x];
            unsigned block = c == '#' ? 219 : c == '^' ? 223 :
                             c == '_' ? 220 : 32;
            if (color == GREY && c != ' ') block = 176;
            *p++ = INK(color) | block;
        }
    }
}

static void number(int last, int length, int n, int color)
{
    int i;
    for (i = 0; i < length; ++i) {
        /* Give unlit leading zeroes a faint outline. */
        digit(last - i, n % 10, (i && !n) ? GREY : color);
        n /= 10;
    }
}

static int last_engine, last_level, last_gas, last_lamps, last_cut;
static int last_page, last_limit, last_induction, last_boost, last_psi;
static int setting[5], output[4];

/* Rewrite a whole numeric field on change so a throttle lift doesn't
 * leave extra digits from the previous pull on the display. */
static void field(int x, int y, int width, int n, int color)
{
    int i;
    for (i = width - 1; i >= 0; --i) {
        int c = (!n && i < width - 1) ? ' ' : '0' + n % 10;
        CELL(x + i, y) = INK(color) | c;
        n /= 10;
    }
}

static void power(int i, int x, int value)
{
    if (output[i] == value) return;
    field(x, 15, 4, value, (i & 1) ? GOLD : WHITE);
    output[i] = value;
}

static void dyno(const Motor *m)
{
    static const char *const induction[] = {"N/A   ", "TURBO ", "BLOWER"};
    if (last_induction != m->induction) {
        label(7, 15, AQUA, induction[m->induction]);
        last_induction = m->induction;
    }
    if (last_boost != m->boost) {
        field(29, 15, 2, m->boost / 2, WHITE);
        CELL(32, 15) = INK(WHITE) | ((m->boost & 1) ? '5' : '0');
        last_boost = m->boost;
    }
    if (last_psi != m->psi) {
        field(34, 15, 2, m->psi, GOLD);
        last_psi = m->psi;
    }
    power(0, 44, m->hp);
    power(1, 54, m->peak_hp);
    power(2, 63, m->nm);
    power(3, 73, m->peak_nm);
}

/* Five number-row faders on each page. The longest span is 4500 x 8,
 * so use unsigned arithmetic for the position on a 16-bit compiler. */
static void fader(int i, int n)
{
    static const int low[] = {1, 100, 600, 4000, 4, 0, 0, 0, 0, 0};
    static const int span[] = {11, 600, 1000, 4500, 20, 2, 5, 5, 2, 5};
    static const char *const title[] = {
        "CYLINDERS    ", "TORQUE     Nm", "IDLE      rpm",
        "REDLINE      ", "FLYWHEEL   kg", "FIRE         ",
        "EXHAUST    /5", "LAG        /5", "BOV          ", "WHINE      /5"
    };
    static const char *const firing[] = {"EVEN", "UNEVEN", "CROSS"};
    static const char *const valve[] = {"OFF", "HISS", "FLUTTER"};
    static const int end[] = {12, 10, 9, 12, 10, 0, 10, 10, 0, 10};
    int x, j, slot = i >= 5 ? i - 5 : i;
    unsigned p;
    if (setting[slot] == n) return;
    x = 3 + 15 * slot;
    setting[slot] = n;
    p = ((n - low[i]) * 8U + span[i] / 2) / span[i];
    rule(x + 2, 19, 9, 3);
    CELL(x + 2 + p, 19) = INK(GOLD) | 219;
    label(x, 18, 7, title[i]);
    if (i == 5) label(x + 7, 18, WHITE, firing[n]);
    else if (i == 8) label(x + 6, 18, WHITE, valve[n]);
    else {
        j = x + end[i];
        do {
            CELL(j--, 18) = INK(i == 3 ? RED : WHITE) | ('0' + n % 10);
            n /= 10;
        } while (n);
    }
}

static void times(const Motor *m)
{
    static int run=-2, last=-1, best=-1, done=-1;
    char s[6];
    if (last_page<0 || run!=m->elapsed || done!=m->finished) {
        done=m->finished;
        track_time(run=m->elapsed,s);
        label(36,14,done ? 10 : WHITE,run<0 ? "RETRY" : s);
    }
    if (last_page<0 || last!=m->last) {
        track_time(last=m->last,s);
        label(51,14,WHITE,s);
    }
    if (last_page<0 || best!=m->best) {
        track_time(best=m->best,s);
        label(66,14,GOLD,s);
    }
}

/* Compact CAR panel between the two timing rows. */
static void vehicle(const Motor *m, int redraw, int speed)
{
    static int mass,grip,road,tire,metric,ratio,box,bore,stroke,count;
    int b=m->config==CONFIG_ROTARY ? 0 : motor_bore(m), t=motor_stroke(m);
    int wheel=m->wheel==m->shaft ? speed : wheel_speed(m);
    char value[6];
    if (redraw) {
        key(3,18,"1/2","KG");
        key(16,18,"3/4","FD");
        key(29,18,"5/6","BOX");
        key(45,18,"G","TC");
        label(54,18,AQUA,"ROAD");
        label(64,18,AQUA,"TIRE");
        key(3,19,"7/8","BORE");
        key(20,19,"9/0","STROKE");
        label(42,19,GREY,"X");
        label(49,19,7,"CC");
        label(54,19,GREY,"=");
        label(62,19,AQUA,"CC");
        label(66,19,GREY,"/");
        label(74,19,GOLD,"L");
    }
    if (redraw || mass!=m->mass) {
        mass=m->mass;
        if (mass) field(10,18,4,mass,WHITE);
        else label(10,18,GOLD,"DYNO");
    }
    if (redraw || box!=m->gearbox_type) {
        box=m->gearbox_type;
        label(37,18,GOLD,motor_gearbox_name(m));
    }
    if (redraw || ratio!=m->final_drive) {
        motor_drive_text(ratio=m->final_drive,value);
        label(23,18,WHITE,value);
    }
    if (redraw || grip!=m->grip) {
        grip=m->grip;
        label(50,18,grip==TRACTION ? 10 : GOLD,grip==TRACTION ? "ON " : "OFF");
    }
    if (redraw || metric!=m->metric) {
        metric=m->metric;
        label(73,18,7,metric ? "KM/H" : "MPH ");
    }
    if (redraw || road!=speed) field(59,18,3,road=speed,WHITE);
    if (redraw || tire!=wheel) field(69,18,3,tire=wheel,GOLD);
    if (redraw || bore!=b || stroke!=t || count!=m->cylinders) {
        int cc=motor_cc(m,m->cylinders);
        bore=b; stroke=t; count=m->cylinders;
        if (bore) {
            label(15,19,7,"MM");
            label(34,19,7,"MM");
            field(12,19,3,bore,WHITE);
            field(31,19,3,stroke,WHITE);
        } else {
            label(12,19,GREY,"N/A  ");
            label(31,19,GREY,"N/A  ");
        }
        field(39,19,2,count,WHITE);
        field(44,19,4,motor_cc(m,1),WHITE);
        field(56,19,5,cc,GOLD);
        motor_liters(cc,value);
        label(68,19,GOLD,value);
    }
}

static void quarter_times(const Motor *m)
{
    static int run,last,best,trap,pb,done,stand,metric;
    int redraw=last_page<0;
    int velocity=m->trap ? m->trap : m->last_trap;
    char value[6];
    if (redraw) {
        label(3,20,AQUA,"1/4 MI");
        label(18,20,7,"LAST");
        label(30,20,GOLD,"BEST");
        label(42,20,AQUA,"TRAP");
        label(58,20,GOLD,"PB");
    }
    if (redraw || metric!=m->metric) {
        metric=m->metric;
        label(51,20,7,metric ? "KM/H" : "MPH ");
        label(65,20,7,metric ? "KM/H" : "MPH ");
        trap=pb=-1;
    }
    if (redraw || run!=m->quarter || done!=m->trap || stand!=!m->mass) {
        done=m->trap; stand=!m->mass;
        track_time(run=m->quarter,value);
        label(10,20,m->trap ? 10 : WHITE,!m->mass ? " OFF " : run<0 ? "RETRY" : value);
    }
    if (redraw || last!=m->q_last) {
        track_time(last=m->q_last,value);
        label(23,20,WHITE,value);
    }
    if (redraw || best!=m->q_best) {
        track_time(best=m->q_best,value);
        label(35,20,GOLD,value);
    }
    if (trap!=velocity) {
        trap=velocity;
        if (trap) field(47,20,3,road_speed(trap,metric),WHITE);
        else label(47,20,GREY,"---");
    }
    if (pb!=m->best_trap) {
        pb=m->best_trap;
        if (pb) field(61,20,3,road_speed(pb,metric),GOLD);
        else label(61,20,GREY,"---");
    }
}

static void controls(const Motor *m, int speed)
{
    int redraw=last_page!=m->page;
    static int rotor=-1;
    int rotating=m->config==CONFIG_ROTARY;
    if (rotor!=rotating) { rotor=rotating; setting[0]=-1; }
    times(m);
    quarter_times(m);
    if (redraw) {
        int y;
        if (last_page==VEHICLE || m->page==VEHICLE) {
            for (y=18;y<=19;y++) {
                int x;
                for (x=3;x<77;x++) CELL(x,y)=INK(7)|32;
            }
        }
        if (m->page!=VEHICLE) faders();
        memset(setting, 0xff, sizeof(setting));
        label(38,1,m->page==0 ? AQUA : GREY,"ENG");
        label(42,1,m->page==1 ? AQUA : GREY,"SOUND");
        label(48,1,m->page==VEHICLE ? AQUA : GREY,"CAR");
        last_page = m->page;
    }
    if (m->page==VEHICLE) vehicle(m,redraw,speed);
    else if (m->page) {
        fader(5, m->firing);
        fader(6, m->exhaust);
        fader(7, m->lag);
        fader(8, m->bov);
        fader(9, m->whine);
    } else {
        int changed=setting[0]!=m->cylinders;
        fader(0, m->cylinders);
        if (rotating && changed) label(3,18,7,"ROTORS   ");
        fader(1, m->torque);
        fader(2, m->idle);
        fader(3, m->redline);
        fader(4, m->flywheel);
    }
}

/* Each column represents 125 rpm. Update only the changed interval. */
static void tach(int limit, int level)
{
    int i, end, color, block;
    if (level > 72) level = 72;
    if (last_limit != limit) {
        for (i = 0; i <= 72; i += 8)
            CELL(4 + i, 3) = INK(i >= limit ? RED : 7) | ('0' + i / 8);
        last_limit = limit;
        last_level = -1;
    }
    i = level < last_level ? level : last_level;
    end = level > last_level ? level : last_level;
    if (last_level < 0) { i = 0; end = 72; }
    for (; i < end; ++i) {
        color = i >= limit ? RED : i >= limit - 8 ? GOLD : AQUA;
        if (i >= level) {
            color = i >= limit ? 4 : GREY;
            block = 176;
        } else block = 219;
        if ((i & 3) == 3) block = i < level ? 177 : 32;
        CELL(4 + i, 4) = CELL(4 + i, 5) = INK(color) | block;
    }
    last_level = level;
}

static int at_pipe;

static void clear_screen(void)
{
    int i;
    for (i=0; i<80*25; ++i) VIDEO[i]=INK(7)|32;
}

/* Rebuild the dash from the live motor instead of keeping a screen copy. */
static void dashboard(void)
{
    at_pipe=0;
    last_engine = last_gas = last_lamps = last_cut = -1;
    memset(digits, 0, sizeof(digits));
    last_page = last_limit = last_induction = last_boost = last_psi = -1;
    memset(output, 0xff, sizeof(output));
    surround();
}

/* Single text-row oval, with half blocks selecting the near/far lane. */
static void oval_inset(const Motor *m,int redraw)
{
    static int old=-1,oldmark,oldmass;
    int half=m->oval_pos>=32, pos=m->oval_pos&31;
    int x=23+(half ? 31-pos : pos)*15/31;
    if (!redraw && old==x && oldmark==half && oldmass==m->mass) return;
    if (redraw) {
        label(17,22,7,"ROAD");
        CELL(22,22)=INK(GREY)|186;
        rule(23,22,16,GREY);
        CELL(39,22)=INK(GREY)|186;
    } else if (oldmass) CELL(old,22)=INK(GREY)|196;
    if (m->mass) CELL(x,22)=INK(GOLD)|(half ? 223 : 220);
    old=x;oldmark=half;oldmass=m->mass;
}

void panel_draw(const Motor *m)
{
    static const char *const lamps[] = { "  OFF    ", "  CRANK  ", "  RUN    ",
                                         "  SHIFT  ", "  LIMIT  ", "  SPIN   ", " TC CUT  ", "  LIFT   ", "   AIR   " };
    static const int lamp_ink[] = {0x70, 0x60, 0x20, 0x30, 0x4f, 0x60, 0x4f, 0x60, 0x4f};
    int i, status = m->lift==AERO_AIR ? 8 : m->lift==AERO_LIFT ? 7 : m->tc ? 6 : m->spin ? 5 : m->limiting ? 4 :
                    m->shift ? 3 : m->state;
    static int velocity = -1, metric = -1;
    int speed = motor_speed(m);
    int oval_redraw=at_pipe || last_engine<0;
    int flags = status | (m->brake << 4) | (m->clutch << 5) | (m->muted << 6)
              | (m->soft << 7) | (m->hold << 8) | (m->pops << 9);
    static int audio=-1;
    int route=m->muted ? 3 : m->card;
    int color = m->rpm >= m->redline - 250 ? RED : AQUA;
    if (at_pipe) {
        clear_screen();
        dashboard();
        velocity=audio=-1;
    }
    if (velocity != speed || metric != m->metric) {
        velocity = speed;
        metric = m->metric;
        label(15,7,AQUA,metric ? "     KM/H " : "     MPH  ");
        field(16,7,3,speed,GOLD);
    }
    {
        int layout=m->engine+4*m->config+
                   (m->config==CONFIG_V_FLAT && m->cylinders==8 ? 32 : 0);
        if (layout!=last_engine) {
            label(20,1,GOLD,motor_config_label(m));
            last_engine=layout;
        }
    }
    controls(m,speed);
    oval_inset(m,oval_redraw);
    dyno(m);
    tach((m->redline + 62) / 125, m->rpm / 125);
    digit(0, m->gear ? m->gear : 10, GOLD);
    number(4, 4, m->rpm, color);
    if (last_cut != m->cut_ticks) {
        number(7, 3, (m->cut_ticks * 1000 + 30) / 60, WHITE);
        last_cut = m->cut_ticks;
    }
    if (last_gas != m->throttle) {
        for (i = 0; i < 16; ++i)
            CELL(8 + i, 16) = i < m->throttle ? INK(AQUA) | 219 : INK(GREY) | 176;
        last_gas = m->throttle;
    }
    if (audio != route+card_type*4) {
        static const char *const only[]={
            " SPEAKER"," FM ONLY","  SB+PCM","MMB 2XAY","CMS 12CH"," GUS GF1"
        };
        static const char *const layered[]={
            " SPEAKER"," FM + PC"," SB + PC","MMB + PC","CMS + PC","GUS + PC"
        };
        const char *s = " SPEAKER";
        if (route==3) s="   MUTED";
        else if (route==1) s=only[card_type];
        else if (route==2) s=layered[card_type];
        if (card_type) label(66,1,0x30," O ");
        label(69,1,route ? GOLD : 7,s);
        audio=route+card_type*4;
    }
    if (last_lamps != flags) {
        label(56, 1, lamp_ink[status], lamps[status]);

        label(26, 16, m->brake ? 0x4f : GREY, " BRAKE ");
        label(34, 16, m->clutch ? 0x30 : GREY, " CLUTCH ");
        label(47, 16, m->soft ? AQUA : GOLD, m->soft ? " SOFT" : " HARD");
        label(57, 16, m->hold ? GOLD : 7, m->hold ? "HOLD ON " : "HOLD OFF");
        label(69, 16, m->pops ? GOLD : 7, m->pops ? "POPS ON " : "POPS OFF");
        last_lamps = flags;
    }
}

static void span(int x,int y,int n,int color,int block)
{
    unsigned __far *p=&CELL(x,y);
    while (n--) *p++=INK(color)|block;
}

/* Rear shoulder of the tire. The compressed rows wrap around the top
   and bottom. Clip against the pipe, which is closer to the camera. */
static void tread(int phase,int drop,int dyno,int lift)
{
    static const char lug[][21]={
        "#### ### __ ### ####",
        "###  _## ## ##_  ###",
        "___  ### ^^ ###  ___",
        "###  ### __ ###  ###",
        "#### ^## ## ##^ ####",
        "^^^^ ___ ^^ ___ ^^^^"
    };
    static const unsigned char arc[]={0,0,0,1,1,2,3,5,7,10};
    static const unsigned char step[]={0,1,2,3,4,5,6,8,10,13};
    static unsigned pattern[6][20];
    int x,y,h,left,clip,row;
    if (!pattern[0][0]) {
        for (y=0; y<6; ++y)
            for (x=0; x<20; ++x) {
                int c=lug[y][x];
                pattern[y][x]=INK(GREY)|(c=='#' ? 219 : c=='_' ? 220 :
                                         c=='^' ? 223 : 32);
            }
    }
    for (y=2; y<=(dyno ? 17 : 20); ++y) {
        h=y>11 ? y-11 : 11-y;
        left=32+arc[h];
        clip=y-lift<=11+drop ? 43-left : 0;
        row=(phase+18+(y<11 ? -step[h] : step[h]))%6;
        _fmemcpy(&CELL(left+clip,y-lift),pattern[row]+clip,2*(20-clip));
    }
}

/* Compressed sidewall and a deep, polished rim seen past the tread. */
static void wheel_face(int lift)
{
    static const int side[]={12,12,12,11,11,10,9,7,5,2};
    static const int rim[]={7,7,7,6,6,5,3};
    int y,h,r;
    for (y=2; y<=20; ++y) {
        h=y>11 ? y-11 : 11-y;
        r=side[h];
        span(64-r,y-lift,2*r+1,GREY,177);
        span(65-r,y-lift,2*r-1,GREY,176);
        if (h>6) continue;
        r=rim[h];
        span(66-r,y-lift,2*r+1,y<12 ? WHITE : 7,219);
        if (h==6) continue;
        span(68-r,y-lift,2*r-2,GREY,219);
        if (h==5) continue;
        span(70-r,y-lift,2*r-5,7,219);
    }
    for (y=10; y<=12; ++y) {
        span(65,y-lift,5,y==10 ? WHITE : 7,219);
        CELL(69,y-lift)=INK(GREY)|219;
    }
    CELL(67,11-lift)=INK(0x70)|9;
}

/* A marked nut makes rotation visible even when the tread aliases. */
static void lugs(int phase,int clear,int lift)
{
    static const signed char arc[]={
        4,4,3,3,2,1,0,-1,-2,-3,-3,-4,-4,-4,-3,-3,-2,-1,
        0,1,2,3,3,4,4,4,3,3,2,1
    };
    int i;
    for (i=0; i<8; ++i) {
        int x=67+arc[phase+6],y=11-lift-arc[phase];
        CELL(x,y)=clear ? INK(7)|219 : INK(i ? 0x70 : 0x74)|9;
        phase+=3;
        if (phase>=24) phase-=24;
    }
}

/* The flared tip overlaps the near tread. Two nested ellipses leave
   the bore dark with a narrow highlight on the rolled steel lip. */
static void exhaust_tip(int drop)
{
    static const int lip[]={3,6,7,8,8,8,7,6,3};
    int x,y,r;
    for (x=22; x<43; ++x) {
        int top=7-(x-22)/8;
        for (y=top; y<=11; ++y)
            CELL(x,y+drop)=INK(y==top ? WHITE : y<=8 ? 7 : GREY)|219;
        if (x<32) CELL(x,12+drop)=INK(GREY)|219;
    }
    for (y=0; y<9; ++y) {
        r=lip[y];
        span(22-r,y+7+drop,2*r+1,y<5 ? WHITE : 7,219);
        if (y && y<8) {
            span(23-r,y+7+drop,2*r-1,GREY,219);
            span(25-r,y+7+drop,2*r-4,7,32);
        }
    }
}

/* Cache just the small patch under the flame. Restore the lip on the
   first quiet frame. Phases 8..15 belong to the idle exhaust. */
static void flare(int phase,int fresh,int drop)
{
    static const int lengths[]={8,16,10,19,13,21,11,15};
    static unsigned under[7][24];
    int x,y,n,base;
    for (y=0; y<7; ++y) {
        unsigned __far *p=&CELL(0,9+y+drop);
        if (fresh) _fmemcpy(under[y],p,sizeof(under[y]));
        else _fmemcpy(p,under[y],sizeof(under[y]));
        if (phase<0) continue;
        if (phase>=8) {
            int t;
            for (t=phase-8;t<22;t+=8) {
                int center=22-t,h=y-3+(t*t>>7);
                int size=2+(t>>2)-2*(h<0 ? -h : h);
                for (x=center-size;x<=center+size;x++)
                    if (x>=0 && x<24 && ((x+y+t)&3))
                        p[x]=INK(t>12 ? GREY : 7)|(t<7 ? 177 : 176);
            }
            continue;
        }
        base=23-(y<5 ? 0 : (y-4)*5);
        n=lengths[(phase+y)&7];
        if (y==3 || y==4) n=16+(n&7);
        else if (!y || y==6) n/=3;
        for (x=0; x<n && x<=base; ++x) {
            int c=x*3>=n*2 || !y || y==6 ? RED : y==1 || y==5 || x*3>n ? GOLD : WHITE;
            if (x<4 && y>=1 && y<=4) c=x<2 ? 9 : AQUA;
            p[base-x]=INK(c)|(x+2>=n ? 177 : y==0 ? 220 : y==6 ? 223 : 219);
        }
    }
}

/* Save only the rows reached by a billow. At full slip, overlapping
   patches of shade characters roll away from the contact point. */
static void tire_smoke(int density,unsigned phase)
{
    static unsigned clean[6][80];
    static const unsigned char roll[16]={0,1,3,4,5,5,4,3,1,1,2,3,3,2,1,0};
    int x,y;
    for (y=0;y<6;y++) {
        unsigned __far *p=&CELL(0,y+16);
        if (!density) {
            _fmemcpy(p,clean[y],160);
            continue;
        }
        _fmemcpy(clean[y],p,160);
        for (x=0;x<80;x++) {
            int radius=(x<54 ? 54-x : 2*(x-54));
            int v=density-13-(radius>>2)+roll[((x>>1)+phase+y)&15]
                  +roll[((x>>2)+phase)&15]+(y<5 ? y*2 : 4);
            if (v>0) p[x]=INK(v<4 ? GREY : v>15 ? WHITE : 7)|(176+(v>6)+(v>11));
        }
    }
}

static void rollers(int angle)
{
    int i;
    for (i=0;i<4;i++) {
        int band=(angle+i)&3;
        span(28,i+18,31,band==0 ? WHITE : band==2 ? GREY : 7,219);
        CELL(28,i+18)=CELL(58,i+18)=INK(GOLD)|219;
    }
}

static void tail_light(int drop,int on)
{
    int i;
    for (i=0;i<36;i++) {
        int y=(i<17 ? 3 : i<22 ? 2 : 1)+drop;
        CELL(i,y)=on ? INK(0x4f)|220 : INK(0x4c)|220;
    }
}

/* Eight groups of aggregate share the moving foreground strip.
   Keep each one in the visible row below the smoke and the drums. */
static void pavement(int at,int erase)
{
    static const unsigned char chip[]={2,7,21,24,33,49,52,69};
    int i;
    for (i=0;i<8;i++) {
        int x=(chip[i]+80-at)%80;
        CELL(x,21)=erase ? INK(7)|32 : INK(GREY)|(i%3 ? 250 : 196);
    }
}

static void pipe_frame(int drop,int dyno,int lift)
{
    int x,y;
    clear_screen();
    for (x=0;x<80;x++) {
        CELL(x,0)=INK(RED)|219;
        CELL(x,1)=INK(4)|219;
        if (x<43) {
            int line=x<17 ? 3 : x<22 ? 2 : x<36 ? 1 : 2;
            int end=x<17 ? 5 : x<34 ? 4 : 5;
            int h=end+drop;
            for (y=1;y<=h;y++) CELL(x,y)=INK(4)|219;
            if (x<36) {
                for (y=line+1+drop;y<h;y++) CELL(x,y)=INK(GREY)|176;
            }
            CELL(x,h)=INK(0x47)|220;
            CELL(x,h+1)=INK(GREY)|223;
        }
        if (x<34 || x>73) CELL(x,20)=INK(GREY)|176;
    }
    label(24,2+drop,RED,"//");
    label(26,2+drop,WHITE,"88");
    wheel_face(lift);
    exhaust_tip(drop);
    if (dyno) {
        span(3,19,25,WHITE,220);
        label(3,20,0x60," // // // // // // // // ");
        span(3,21,25,1,219);
        for (y=18;y<22;y++) {
            span(59,y,6,7,219);
            span(65,y,14,y==18 ? 9 : 1,219);
        }
        span(60,19,4,GREY,219);
        span(60,20,4,1,219);
    }
    rule(3,22,74,3);
    label(3,23,7,"GEAR");
    label(21,23,7,"RPM");
    key(65,23," F7 ","BACK");
}

void pipe_draw(const Motor *m)
{
    static int rotation,nuts,fire,gear,rpm,speed,metric,light;
    static int drop,dyno,haze,roller,height,stop,paving;
    static unsigned short track;
    static unsigned fraction;
    int fresh=!at_pipe || dyno!=(m->mass==0);
    int state=!m->mass ? 4 : m->lift==AERO_AIR ? 6 : m->lift==AERO_LIFT ? 5 : m->spin ? 1 : m->tc ? 2 : m->grip==TRACTION ? 3 : 0;
    int phase=(m->wheel_phase*21)>>6;
    int angle=(m->wheel_phase*3)>>5;
    int puff=motor_puff(m);
    int jet=m->flame ? (int)((m->ticks>>1)&7) : puff>=0 ? 8+puff : -1;
    int road=motor_speed(m);
    int lift=m->mass && m->lift==AERO_AIR && m->clearance;
    int brake=m->mass && m->brake;
    int squat=0;
    if (m->mass) {
        if (m->squat>=(drop>0 ? 48 : 76)) squat=1;
        if (lift || m->squat<=(drop<0 ? -40 : -62)) squat=-1;
    }
    /* A suspension repaint clears the text screen. Keep the road
       scrolling through the repaint, even across a phase wrap. */
    if (fresh) paving=-1;
    if (fresh || squat!=drop || lift!=height) {
        fresh=at_pipe=1;
        pipe_frame(drop=squat,dyno=!m->mass,height=lift);
    } else if (haze) tire_smoke(0,0);
    if (fresh || stop!=brake) tail_light(drop,stop=brake);
    if (fresh || (m->wheel && rotation!=phase)) tread(rotation=phase,drop,dyno,lift);
    if (fresh || (m->wheel && nuts!=angle)) {
        if (!fresh) lugs(nuts,1,lift);
        lugs(nuts=angle,0,lift);
    }
    if (!dyno && m->shaft) {
        unsigned delta=(unsigned short)(m->road_phase-track);
        if (paving<0) {
            paving=m->road_phase>>10;
            fraction=m->road_phase&1023;
            pavement(paving,0);
        } else {
            fraction+=delta>2048 ? 2048 : delta;
            if (fraction>=1024) {
                if (!fresh) pavement(paving,1);
                paving=(paving+(fraction>>10))%80;
                fraction&=1023;
                pavement(paving,0);
            } else if (fresh) pavement(paving,0);
        }
    } else {
        if (!fresh && paving>=0) pavement(paving,1);
        paving=-1;
    }
    track=m->road_phase;
    if (fresh || jet!=fire) flare(fire=jet,fresh,drop);
    haze=dyno ? 0 : m->smoke>>4;
    if (haze) tire_smoke(haze,m->ticks>>2);
    if (dyno) {
        int bar=m->wheel_phase*9/16;
        if (fresh || roller!=bar) rollers(roller=bar);
    }
    if (fresh || light!=state) {
        static const char *const tags[]={"      "," SPIN ","TC CUT","TC ON "," DYNO "," LIFT "," AIR  "};
        light=state;
        label(49,23,state==1 || state==5 || state==6 ? GOLD : AQUA,tags[state]);
    }
    if (fresh || gear!=m->gear) {
        gear=m->gear;
        CELL(8,23)=INK(GOLD)|(gear ? '0'+gear : 'N');
    }
    if (fresh || rpm!=m->rpm)
        field(16,23,4,rpm=m->rpm,m->rpm>=m->redline-250 ? RED : AQUA);
    if (fresh || speed!=road) field(31,23,3,speed=road,WHITE);
    if (fresh || metric!=m->metric) {
        metric=m->metric;
        label(35,23,7,metric ? "KM/H" : "MPH ");
    }
}

static unsigned char mode, page;
static unsigned cursor, position;

void panel_close(void)
{
    union REGS r;
    speaker_stop();
    memset(&r, 0, sizeof(r));
    r.x.ax = mode;
    int86(0x10, &r, &r);
    r.x.ax = 0x0500 | page;
    int86(0x10, &r, &r);
    r.h.ah = 1;
    r.x.cx = cursor;
    int86(0x10, &r, &r);
    r.h.ah = 2;
    r.h.bh = page;
    r.x.dx = position;
    int86(0x10, &r, &r);
}

int panel_open(int twin)
{
    union REGS r;
    (void)twin;
    memset(&r, 0, sizeof(r));
    r.h.ah = 15;
    int86(0x10, &r, &r);
    mode = r.h.al & 127;
    if (mode == 7) return 0;
    page = r.h.bh;
    r.h.ah = 3;
    int86(0x10, &r, &r);
    cursor = r.x.cx;
    position = r.x.dx;
    r.x.ax = 3;
    int86(0x10, &r, &r);
    r.h.ah = 15;
    int86(0x10, &r, &r);
    if (r.h.al != 3) {
        panel_close();
        return 0;
    }
    r.h.ah = 1;
    r.x.cx = 0x2000;
    int86(0x10, &r, &r);
    speaker_stop();
    dashboard();
    return 1;
}

/* Keep the layer under the garage intact, including cached readouts. */
void garage_panel(int show)
{
    static unsigned saved[19][52];
    int y, x;
    for (y=0; y<19; ++y) {
        unsigned __far *p = &CELL(14,y+3);
        if (!show) {
            _fmemcpy(p,saved[y],sizeof(saved[y]));
            continue;
        }
        _fmemcpy(saved[y],p,sizeof(saved[y]));
        for (x=1; x<51; ++x)
            p[x] = y == 0 || y == 18 ? INK(3) | 205 : INK(7) | ' ';
        p[0] = INK(AQUA) | (y == 0 ? 201 : y == 18 ? 200 : 186);
        p[51] = INK(AQUA) | (y == 0 ? 187 : y == 18 ? 188 : 186);
    }
}

void garage_text(int col, int line, const char *s, int color)
{
    label(16+col,4+line,color,s);
}

void garage_notice(const char *s)
{
    if (s) label(40-strlen(s)/2,22,10,s);
    else label(24,22,7,"                                ");
}
