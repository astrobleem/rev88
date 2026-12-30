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
static void field(int x, int width, int n, int color)
{
    int i;
    for (i = width - 1; i >= 0; --i) {
        int c = (!n && i < width - 1) ? ' ' : '0' + n % 10;
        CELL(x + i, 15) = INK(color) | c;
        n /= 10;
    }
}

static void power(int i, int x, int value)
{
    if (output[i] == value) return;
    field(x, 4, value, (i & 1) ? GOLD : WHITE);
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
        field(29, 2, m->boost / 2, WHITE);
        CELL(32, 15) = INK(WHITE) | ((m->boost & 1) ? '5' : '0');
        last_boost = m->boost;
    }
    if (last_psi != m->psi) {
        field(34, 2, m->psi, GOLD);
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
    if (run!=m->elapsed || done!=m->finished) {
        done=m->finished;
        track_time(run=m->elapsed,s);
        label(36,14,done ? 10 : WHITE,run<0 ? "RETRY" : s);
    }
    if (last!=m->last) {
        track_time(last=m->last,s);
        label(51,14,WHITE,s);
    }
    if (best!=m->best) {
        track_time(best=m->best,s);
        label(66,14,GOLD,s);
    }
}

/* A one-cell car on a CP437 stadium. Keep the rest of the track static. */
static void vehicle(const Motor *m, int redraw)
{
    static int mass, oval, mic, lap, oldx, oldy;
    static unsigned under;
    int x,y,n,side;
    if (redraw) {
        label(3,18,AQUA,"WEIGHT");
        key(3,19,"1","-");
        key(25,19,"2","+");
        rule(44,17,30,3);
        rule(44,20,30,3);
        for (y=18;y<=19;y++) CELL(43,y)=CELL(74,y)=INK(3)|179;
        CELL(43,17)=INK(AQUA)|218;
        CELL(43,20)=INK(AQUA)|192;
        CELL(74,17)=INK(AQUA)|191;
        CELL(74,20)=INK(AQUA)|217;
        key(47,18," A ","OVAL");
        key(61,18," K ","MIC");
        label(31,18,7,"LAP");
        oldx=-1;
    }
    if (redraw || mass!=m->mass) {
        char value[8]="0000 KG";
        mass=m->mass;
        value[0]=(char)('0'+mass/1000);
        if (value[0]=='0') value[0]=' ';
        value[1]=(char)('0'+mass/100%10);
        label(16,18,GOLD,mass ? value : "   DYNO");
        rule(7,19,17,3);
        CELL(7+(mass ? (mass/100-4)*16/26 : 0),19)=INK(GOLD)|219;
    }
    if (redraw || oval!=m->oval || mic!=m->mic) {
        oval=m->oval;
        mic=m->mic;
        label(56,18,oval ? 10 : 7,oval ? "ON " : "OFF");
        label(69,18,mic ? GOLD : 7,mic ? "ON " : "OFF");
    }
    if (redraw || lap!=m->lap) {
        lap=m->lap;
        n=lap;
        for (x=36;x>=34;x--) {
            CELL(x,19)=INK(WHITE)|(n ? '0'+n%10 : ' ');
            n/=10;
        }
    }
    side=m->position>=128;
    n=m->position&127;
    if (n<80) {
        x=47+n*24/80;
        y=20;
    } else {
        int step=(n-80)*10/48;
        x=step<4 ? 71+step : step>=6 ? 80-step : 74;
        y=step<4 ? 20 : step>=6 ? 17 : 23-step;
    }
    if (side) { x=117-x; y=37-y; }
    if (oldx!=x || oldy!=y) {
        if (oldx>=0) CELL(oldx,oldy)=under;
        oldx=x;
        oldy=y;
        under=CELL(x,y);
        CELL(x,y)=INK(GOLD)|219;
    }
}

static void controls(const Motor *m)
{
    int redraw=last_page!=m->page;
    times(m);
    if (redraw) {
        int y;
        if (last_page==VEHICLE || m->page==VEHICLE) {
            for (y=17;y<=20;y++) {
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
    if (m->page==VEHICLE) vehicle(m,redraw);
    else if (m->page) {
        fader(5, m->firing);
        fader(6, m->exhaust);
        fader(7, m->lag);
        fader(8, m->bov);
        fader(9, m->whine);
    } else {
        fader(0, m->cylinders);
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

void panel_draw(const Motor *m)
{
    static const char *const names[] = { "PUSHROD ", "INLINE  ", "TWIN CAM" };
    static const char *const lamps[] = { "  OFF    ", "  CRANK  ", "  RUN    ",
                                         "  SHIFT  ", "  LIMIT  " };
    static const int lamp_ink[] = {0x70, 0x60, 0x20, 0x30, 0x4f};
    int i, status = m->limiting ? 4 : m->shift ? 3 : m->state;
    static int velocity = -1, metric = -1;
    int speed = motor_speed(m);
    int flags = status | (m->brake << 3) | (m->clutch << 4) | (m->muted << 5)
              | (m->soft << 6) | (m->hold << 7) | (m->pops << 8);
    static int audio=-1;
    int route=m->muted ? 3 : m->card;
    int color = m->rpm >= m->redline - 250 ? RED : AQUA;
    if (velocity != speed || metric != m->metric) {
        int i;
        velocity = speed;
        metric = m->metric;
        label(15,7,AQUA,metric ? "     KM/H " : "     MPH  ");
        for (i=18;i>=16;--i) {
            CELL(i,7)=INK(GOLD) | ('0'+speed%10);
            speed/=10;
            if (!speed) break;
        }
    }
    if (m->engine != last_engine) {
        label(21, 1, GOLD, names[m->engine]);
        last_engine = m->engine;
    }
    controls(m);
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
    last_engine = last_gas = last_lamps = last_cut = -1;
    memset(digits, 0, sizeof(digits));
    last_page = last_limit = last_induction = last_boost = last_psi = -1;
    memset(output, 0xff, sizeof(output));
    surround();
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
