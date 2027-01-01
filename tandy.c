/* Shared packed dashboard. On Tandy it lives directly in mode 9 VRAM. */
#include <string.h>
#include "builds.h"
#include "pipe.h"
#ifdef REV_W16
#include "w16/front.h"
#include "lt_gfx.h"
static struct { lt_gfx_surface screen; } app;
#else
#include "sb.h"
#include "lt_dos_app.h"
#ifdef REV_PC98
#include "pc98/pc98.h"
#else
#include "speaker.h"
#endif
#include "synth.h"
static lt_dos_app app = LT_DOS_APP_INITIALIZER;
#endif
/* REVGA uses four banks in a RAM segment based at offset zero.
   PC-98 and W16 supply their own addresses. REV_PANEL_REFERENCE
   keeps the ordinary painter for byte comparisons in tests/cga.sh. */
#if defined(__WATCOMC__) && defined(PC_GRAPHICS) && !defined(REV_PC98) && !defined(REV_PANEL_REFERENCE)
#define REV_FAST_PANEL
#endif
#ifdef REV_ART_BANKS
#include "panel.h"
#define SPRITE __far
#else
#include "dash.h"
#define SPRITE
#endif

typedef unsigned char Byte;
static Byte __far *video;
static unsigned row[200];
static int rebuild, showing_pipe;
#ifdef REV_W16
#define DIRTY(x,y,w,h) window_mark(x,y,w,h)
#define PRESENT() ((void)0) /* Flush once per W16 message, after all drawing. */
#elif defined(PC_GRAPHICS)
#include "pcgfx.h"
#define DIRTY(x,y,w,h) ga_mark(x,y,w,h)
#ifdef REV_PANEL_REFERENCE
#define PRESENT() do { if (!showing_pipe) ga_mark(0,0,320,200); ga_flush(); } while (0)
#else
#define PRESENT() ga_flush()
#endif
#ifdef REV_PC98
void voice(const Motor *m) { pc98_audio_frame(m,pc98_clock()); }
#else
void voice(const Motor *m) { speaker_play(m); }
#endif
#else
#define DIRTY(x,y,w,h) ((void)0)
#define PRESENT() ((void)0)
static int twin;
static lt_chip extra;
static lt_u16 extra_port = 0x2c0;
extern void lt_dos_emit(void *context, lt_u8 value);

void voice(const Motor *m)
{
    static int speaker = 1;
    if (m->mix == 1) {
        if (speaker) speaker_stop();
        speaker = 0;
    } else {
        speaker_play(m);
        speaker = 1;
    }
    /* With both PSGs and a card running, spread register writes over
       two IRQs. One bank still follows every tick. Silence both without
       waiting for their turn when muting, switching or shutting down. */
    if (twin && m->card==2 && !m->muted && m->mix!=2 && m->state!=OFF) {
        if (m->ticks&1) second_bank(&extra,m);
        else exhaust(&app.chip,m);
    } else {
        exhaust(&app.chip,m);
        if (twin) second_bank(&extra,m);
    }
    /* Keep PicoMEM mixing even while a soft limiter holds every pitch
       constant. Rewrite volume only, leaving both tone and noise alone. */
    if (twin && !(m->ticks&127) && !m->muted && m->mix!=2 && m->state!=OFF)
        lt_attenuate(&extra,1,0,extra.attenuation[0],1);
}

#endif

/* Forward byte order is essential here. Matches may reuse the bytes
   just written (e.g. a one-byte distance fills an entire solid run).
   Keeping each stream in one VRAM bank avoids a row test per byte. */
static void copy_run(Byte __far *dst,const Byte __far *src,unsigned n);
#pragma aux copy_run = "push ds" "mov ds,dx" "cld" "rep movsb" "pop ds" \
    parm [es di] [dx si] [cx] modify exact [si di cx]

const FilmByte __far *pipe_expand(FilmByte __far *dst,const FilmByte __far *r,unsigned left)
{
    while (left) {
        unsigned tag=*r++, count;
        if (tag&128) {
            unsigned distance=1+((tag&15)<<8)+*r++;
            count=3+((tag>>4)&7);
            if (count==10) count+=*r++;
            copy_run(dst,dst-distance,count);
        } else {
            count=tag+1;
            copy_run(dst,r,count);
            r+=count;
        }
        dst+=count;
        left-=count;
    }
    return r;
}

void pipe_unpack(const Byte __far *r,int first,int lines)
{
    int bank;
    for (bank=0;bank<4;bank++) {
        Byte __far *dst=video+row[first+bank];
        unsigned left=((lines+3-bank)/4)*160;
        r=pipe_expand(dst,r,left);
    }
    DIRTY(0,first,320,lines);
}

static void cockpit(void)
{
    pipe_unpack(engine_panel,0,58);
    pipe_unpack(instruments,58,142);
}

int panel_open(int option)
{
    unsigned y;
#ifdef REV_W16
    (void)option;
    lt_gfx_init(&app.screen,window_pixels());
    if (!app.screen.pixels) return 0;
#else
#ifndef PC_GRAPHICS
    unsigned b;
#endif
#ifdef PC_GRAPHICS
    if (!ga_open(&app.screen,option)) return 0;
    ga_mark(0,0,320,200);
#else
    if (lt_dos_app_init(&app) != LT_DOS_APP_OK) return 0;
    twin = option;
    if (twin) {
        lt_init(&extra, lt_dos_emit, &extra_port);
        if (!lt_claim(&extra,1,15)) {
            lt_dos_app_shutdown(&app);
            return 0;
        }
        for (b=0; b<4; ++b) lt_attenuate(&extra,1,(lt_u8)b,15,1);
    }
#endif
#endif
    video = app.screen.pixels;
#if !defined(REV_W16) && !defined(REV_PC98)
    speaker_stop();
#endif
    for (y=0; y<200; ++y) row[y]=(y & 3)*8192U+(y >> 2)*160;
    cockpit();
    return 1;
}

void panel_close(void)
{
#ifndef REV_W16
#ifdef REV_PC98
    pc98_audio_stop();
#else
    speaker_stop();
#endif
#ifdef PC_GRAPHICS
    ga_close();
#else
    if (twin) lt_stop(&extra,1,15);
    lt_dos_app_shutdown(&app);
#endif
#endif
}

#ifdef REV_FAST_PANEL
/* In the DOS graphics buffer each row starts one 8 KiB
   bank past the last. On wrap advance to the next group of four. */
static void sprite_rows(Byte __far *dst,const Byte *src,unsigned w,unsigned h);
#pragma aux sprite_rows = \
    "cld" "mov bx,2000h" "sub bx,ax" "cmp ax,4" "je rpm" \
    "next: mov cx,ax" "shr cx,1" "rep movsw" "jnc even" "movsb" \
    "even: add di,bx" "jns same" "add di,80a0h" "same: dec dx" "jnz next" "jmp short done" \
    "rpm: movsw" "movsw" "add di,bx" "jns again" "add di,80a0h" "again: dec dx" "jnz rpm" "done:" \
    parm [es di] [si] [ax] [dx] modify exact [si di bx cx dx]
static void blit(int x,int y,int bytes,int h,const Byte *sprite,int index)
{
    DIRTY(x,y,bytes*2,h);
    sprite_rows(video+row[y]+(x>>1),sprite+index*(bytes*h),bytes,h);
}

/* Five rows of a three-byte glyph. Four jumps between
   video banks always return to the same bank one bank row down. */
static void glyph(Byte __far *dst,const Byte *src,unsigned mask);
#pragma aux glyph = \
    "cld" "mov cx,4" \
    "next: lodsw" "and ax,dx" "stosw" "lodsb" "and al,dl" "stosb" \
    "add di,1ffdh" "jns same" "add di,80a0h" "same: loop next" \
    "lodsw" "and ax,dx" "stosw" "lodsb" "and al,dl" "stosb" \
    parm [es di] [si] [dx] modify exact [si di ax cx]
static void label(int x,int y,const char *s,int ink)
{
    Byte __far *p=video+row[y]+(x>>1);
    unsigned mask=ink*0x1111U;
    DIRTY(x,y,6*strlen(s),5);
    while (*s) {
        glyph(p,typeface+(*s++-32)*15,mask);
        p+=3;
    }
}
#else
#ifndef REV_ART_BANKS
/* Near sprites are already packed. Keep the usual byte tail for
   odd-width gear glyphs. REP doesn't disturb the carry from SHR. */
static void sprite_row(Byte __far *dst, const Byte *src, unsigned n);
#pragma aux sprite_row = "cld" "shr cx,1" "rep movsw" "jnc done" "movsb" "done:" \
    parm [es di] [si] [cx] modify exact [si di cx]
#endif

static void blit(int x, int y, int bytes, int h, const Byte SPRITE *sprite, int index)
{
    DIRTY(x,y,bytes*2,h);
    sprite += index * (bytes * h);
    x >>= 1;
    while (h--) {
        Byte __far *dst = video + row[y++] + x;
#ifdef REV_ART_BANKS
        copy_run(dst,sprite,bytes);
#else
        sprite_row(dst,sprite,bytes);
#endif
        sprite+=bytes;
    }
}

/* Packed 6x5 labels, x on a byte boundary. */
static void label(int x, int y, const char *s, int ink)
{
    /* The 8086 handles odd packed addresses. Apply two ink pairs
       at once before the last byte of each label row. */
    unsigned mask=ink*0x1111U;
    int r;
    DIRTY(x,y,6*strlen(s),5);
    while (*s) {
        const Byte *font=typeface+(*s++ - 32)*15;
        for (r=y;r<y+5;r++) {
            Byte __far *p=video+row[r]+(x>>1);
            *(unsigned __far *)p=*(const unsigned *)font&mask;
            p[2]=(Byte)(font[2]&mask);
            font+=3;
        }
        x+=6;
    }
}
#endif

static void number(int x, int y, int n, int digits, int ink)
{
    char buf[6];
    int i = digits;
    buf[i] = 0;
    do {
        buf[--i] = (char)('0'+n%10);
        n /= 10;
    } while (n && i);
    while (i) buf[--i] = ' ';
    label(x,y,buf,ink);
}

/* The narrow live readouts only repaint their changed suffix.
   A change of ink or background invalidates the whole field. */
static int live_number(int x,int y,int digits,int ink,int old,int n)
{
    static const unsigned place[]={1,10,100,1000};
    if (n!=old) {
        if (old>=0) {
            unsigned cut=place[digits-1];
            while (digits>1 && old/cut==n/cut) {
                --digits;
                x+=6;
                cut=place[digits-1];
            }
        }
        number(x,y,n,digits,ink);
    }
    return n;
}

static void dial(int slot, int value, int low, int high)
{
    int x=slot*64+32;
    /* Both the redline and idle scales are multiples of 50 rpm. */
    if (slot >= 2 && high >= 1000) {
        low /= 50;
        high /= 50;
        value /= 50;
    }
    if (slot & 1) {
        int y = 38 - (value-low)*22/(high-low);
        blit(x-16,12,16,30,track,0);
        lt_gfx_rect(&app.screen,x-11,y-3,x+11,y+4,8);
        lt_gfx_rect(&app.screen,x-10,y-3,x+10,y-1,7);
        lt_gfx_rect(&app.screen,x-9,y-3,x+9,y-2,15);
        lt_gfx_rect(&app.screen,x-10,y-1,x+10,y+2,0);
        lt_gfx_rect(&app.screen,x-10,y,x+10,y+1,14);
    } else {
        int i = 2 * ((value-low)*45/(high-low));
        int dx = points[i]-12, dy = points[i+1]-10;
        blit(x-14,14,14,27,knob,0);
        lt_gfx_line(&app.screen,x+dx/4,27+dy/4,x+dx,27+dy,14);
        lt_gfx_line(&app.screen,x+1+dx/4,27+dy/4,x+1+dx,27+dy,14);
    }
}

static void setting(int i, int value, int page, int redraw)
{
    static const char *const titles[] = {
        "CYLINDERS","TORQUE","IDLE RPM","REDLINE","FLYWHEEL",
        "FIRING","EXHAUST","TURBO LAG","BLOW OFF","WHINE"
    };
    static const char *const tags[] = {" EVEN  ","UNEVEN "," CROSS ","  OFF  "," HISS  ","FLUTTER"};
    static const int lo[] = {1,100,600,4000,4, 0,0,0,0,0};
    static const int hi[] = {12,700,1600,8500,24, 2,5,5,2,5};
    static int last[5] = {-1,-1,-1,-1,-1};
    int x = 64*i, k = 5*page+i;
    int id = value + 10000*page;
    if (!redraw && last[i] == id) return;
    if (redraw || last[i] < 0 || (last[i] >= 10000) != page) {
        int n = 0;
        while (titles[k][n]) ++n;
        label(x+2,5,"          ",0);
        label(x+((32-3*n)&~1),5,titles[k],15);
    }
    last[i] = id;
    dial(i,value,lo[k],hi[k]);
    label(x+12,46,"       ",0);
    if (k==5 || k==8) label(x+12,46,tags[value+(k==8 ? 3 : 0)],11);
    else if (k==1 || k==4 || k==0) {
        number(x+12,46,value,3,11);
        label(x+34,46,k==0 ? "CYL" : k==1 ? "NM" : "KG",11);
    } else if (page) {
        number(x+24,46,value,1,11);
        label(x+30,46,"/5",7);
    } else number(x+20,46,value,4,k==3 ? 12 : 11);
}

/* Share the 8x10 tach digits between the clocks. Repaint just the
   changed glyphs, even while both timers are advancing at 60 Hz. */
static void run_clock(int x,int ticks,int first,char *shown)
{
    char s[6];
    int i;
    if (ticks>0) track_time(ticks,s);
    else strcpy(s," 0.00");
    for (i=0;i<5;i++) {
        if (i==2 || (!first && s[i]==shown[i])) continue;
        shown[i]=s[i];
        blit(x+i*10-(i>2 ? 6 : 0),14,4,10,rpm_font,s[i]==' ' ? 11 : s[i]-'0');
    }
}

static void vehicle(const Motor *m, int redraw)
{
    static int mass,grip,road,tire,metric,ratio,box,bore,stroke,count;
    static int times[6],state,trap,pb;
    static char shown[10];
    static const char *const lights[]={"OFF","ERR","END","RUN","RDY"};
    int status=!m->mass ? 0 : m->quarter<0 ? 1 : m->trap ? 2 : m->quarter ? 3 : 4;
    int k,b=m->config==CONFIG_ROTARY ? 0 : motor_bore(m), t=motor_stroke(m);
    int v[6];
    char s[6];
    if (redraw || mass!=m->mass) {
        mass=m->mass;
        if (mass) {
            number(60,6,mass,4,15);
            label(88,6,"KG",11);
        } else label(60,6,"DYNO   ",14);
    }
    if (redraw || box!=m->gearbox_type) {
        box=m->gearbox_type;
        label(60,26,motor_gearbox_name(m),14);
    }
    if (redraw || ratio!=m->final_drive) {
        motor_drive_text(ratio=m->final_drive,s);
        label(60,16,s,15);
    }
    if (redraw || bore!=b || stroke!=t || count!=m->cylinders) {
        int cc=motor_cc(m,m->cylinders);
        bore=b;
        stroke=t;
        count=m->cylinders;
        if (bore) {
            number(66,36,bore,3,15);
            number(66,46,stroke,3,15);
            label(88,36,"MM",11);
            label(88,46,"MM",11);
        } else {
            label(66,36,"  N/A ",8);
            label(66,46,"  N/A ",8);
        }
        motor_liters(cc,s);
        label(140,16,s,14);
        for (k=0;k<5;k++) {
            blit(154-10*k,5,4,10,rpm_font,cc ? cc%10 : 11);
            cc/=10;
        }
        number(112,23,count,2,7);
        number(138,23,motor_cc(m,1),4,15);
    }
    if (redraw || grip!=m->grip) {
        grip=m->grip;
        label(150,31,grip==TRACTION ? "ON " : "OFF",grip==TRACTION ? 10 : 14);
    }
    if (redraw || state!=status) {
        state=status;
        label(192,17,lights[status],status==1 ? 12 : status==2 ? 10 : 11);
    }
    if (redraw || metric!=m->metric) {
        metric=m->metric;
        label(158,39,metric ? "KM/H" : "MPH ",7);
        label(158,47,metric ? "KM/H" : "MPH ",7);
        label(244,48,metric ? "KM/H" : "MPH ",7);
        trap=pb=-1;
    }
    road=live_number(136,39,3,15,redraw ? -1 : road,motor_speed(m));
    tire=live_number(136,47,3,14,redraw ? -1 : tire,wheel_speed(m));
    v[0]=m->elapsed; v[1]=m->quarter;
    v[2]=m->last; v[3]=m->q_last;
    v[4]=m->best; v[5]=m->q_best;
    for (k=0;k<6;k++) {
        if (!redraw && times[k]==v[k]) continue;
        times[k]=v[k];
        if (k<2) run_clock(214+54*k,v[k],redraw,shown+5*k);
        else {
            track_time(v[k],s);
            label((k&1) ? 274 : 220,k<4 ? 28 : 37,s,k<4 ? 15 : 14);
        }
    }
    k=m->trap ? m->trap : m->last_trap;
    if (trap!=k) {
        trap=k;
        if (trap) number(222,48,road_speed(trap,metric),3,15);
        else label(222,48,"---",8);
    }
    if (pb!=m->best_trap) {
        pb=m->best_trap;
        if (pb) number(292,48,road_speed(pb,metric),3,14);
        else label(292,48,"---",8);
    }
}

static void tune(const Motor *m)
{
    static int page=-1, timer=-2, done=-1, rotor=-1, quarter=-1;
    int redraw=rebuild || page!=m->page;
    int rotating=m->config==CONFIG_ROTARY, layout_change=rotor!=rotating;
    int finish=m->trap!=0;
    int ticks=finish ? m->quarter : m->elapsed;
    rotor=rotating;
    /* Keep the split in view until the quarter is complete. The CAR
       panel shows both, including a late 0-60 on a very slow tune. */
    if (rebuild || quarter!=finish) {
        label(232,179,finish ? "1/4 " : "0-60",11);
        quarter=finish;
        timer=-2;
    }
    if (rebuild || timer!=ticks || done!=(finish || m->finished)) {
        char s[6];
        timer=ticks;
        done=finish || m->finished;
        track_time(timer,s);
        label(268,179,timer<0 ? "RETRY" : s,done ? 14 : 15);
    }
    if (redraw) {
        if (m->page==VEHICLE) pipe_unpack(vehicle_panel,0,58);
        else if (page==VEHICLE && !rebuild) pipe_unpack(engine_panel,0,58);
        page = m->page;
        label(34,63,page==VEHICLE ? "CAR   " : page ? "SOUND " : "ENGINE",11);
    }
    if (page==VEHICLE) {
        vehicle(m,redraw);
        return;
    }
    setting(0,page ? m->firing : m->cylinders,page,redraw || layout_change);
    if (!page && rotating && (redraw || layout_change)) {
        label(2,5,"          ",0);
        label(14,5,"ROTORS",15);
        label(34,46,"ROT",11);
    }
    setting(1,page ? m->exhaust : m->torque,page,redraw);
    setting(2,page ? m->lag : m->idle,page,redraw);
    setting(3,page ? m->bov : m->redline,page,redraw);
    setting(4,page ? m->whine : m->flywheel,page,redraw);
}

static void gear(int n,int count)
{
    int i;
    DIRTY(276,108,32,14);
    blit(242,103,11,24,gear_font,n ? n : 10);
    for (i = 0; i <= GEARS; ++i) {
        int x = i ? 278 + 12*((i-1)/2) : 290;
        int y = !i ? 115 : (i & 1) ? 110 : 119;
        lt_gfx_rect(&app.screen,x-1,y-1,x+2,y+2,n == i ? 14 : i<=count ? 8 : 0);
    }
}

static void tach(int rpm, int line)
{
    static int last[4]={-1,-1,-1,-1};
    static unsigned pos;
    unsigned upto=zone_index[line/100-40];
    int i;
    if (rebuild) pos=0;
    if (pos != upto) DIRTY(94,64,134,96);
    while (pos < upto) {
        video[zones[pos].pos] = zones[pos].after;
        ++pos;
    }
    while (pos > upto) {
        --pos;
        video[zones[pos].pos] = zones[pos].before;
    }
    for (i = 0; i < 4; ++i) {
        int d = rpm%10;
        rpm /= 10;
        if (rebuild || last[i] != d) {
            blit(172-10*i,146,4,10,rpm_font,d);
            last[i] = d;
        }
    }
}

#ifdef REV_FAST_PANEL
/* Each word carries a 15-bit offset and the pixel parity. Wide
   needles use adjacent scan lines. Tall needles touch adjacent
   pixels on one row. Ink 0xc00e selects the two nibbles of 0xec,
   and zero erases them without changing neighboring pixels. */
static void trace_needle(Byte __far *dst, const Byte __far *src, int n,int wide,int color);
#pragma aux trace_needle = \
    "push bp" "push ds" "mov ds,dx" "mov dx,ax" "cld" \
    "or bx,bx" "jnz prep" "or dl,dl" "jz tall" "mov bl,0ech" "jmp short tall" \
    "prep: xor bp,bp" "or dx,dx" "jz wide" "mov dx,0e0c0h" "mov bp,0e0ch" \
    "wide: lodsw" "mov di,ax" "and di,7fffh" \
    "test ah,80h" "jz left" \
    "mov ax,bp" "mov bl,0f0h" "jmp short plot" \
    "left: mov ax,dx" "mov bl,0fh" \
    "plot: and es:[di],bl" "or es:[di],ah" "add di,2000h" "jns below" "add di,80a0h" \
    "below: and es:[di],bl" "or es:[di],al" "dec cx" "jnz wide" "jmp short done" \
    "tall: lodsw" "mov di,ax" "and di,7fffh" "test ah,80h" "jz both" \
    "and byte ptr es:[di],0f0h" "or es:[di],dl" "and byte ptr es:[di+1],0fh" "or es:[di+1],dh" "jmp short next" \
    "both: mov es:[di],bl" "next: loop tall" \
    "done: pop ds" "pop bp" \
    parm [es di] [dx si] [cx] [bx] [ax] modify exact [ax bx cx dx si di]
static void needle(int index,int erase)
{
    const Byte __far *p=hands+hand_at[index];
    int x=p[0],y=p[1],w=p[2]&127,h=p[3];
    int wide=p[2]<128;
    DIRTY(x,y,w,h);
    trace_needle(video,p+4,wide ? w : h,wide,erase ? 0 : 0xc00e);
}
#else
/* The face is black between the cap and the dial. Draw in the major
   axis with the bright edge on one side of the shaft. */
static void shaft(unsigned pos, int x, Byte c)
{
    if (x & 1) video[pos] = (Byte)((video[pos] & 0xf0) | c);
    else video[pos] = (Byte)((video[pos] & 0x0f) | (c << 4));
}

static void needle(int index, int erase)
{
    int dx = tips[index*2] - 160, dy = tips[index*2+1] - 119;
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    int sx = dx < 0 ? -1 : 1, sy = dy < 0 ? -1 : 1;
    int length = ax > ay ? ax : ay;
    int x = 160, y = 119, err = length/2, i;
    Byte c = erase ? 0 : 12, edge = erase ? 0 : 14;
#if defined(PC_GRAPHICS) || defined(REV_W16)
    /* The center cap never moves. The first visible pixel is more
       than a quarter of the way from the pivot to the tip. */
    int start=dx/4,top=dy/4;
    DIRTY(160+(dx<0 ? dx : start),119+(dy<0 ? dy : top),
          ax-ax/4+2,ay-ay/4+2);
#endif
    for (i = 0; i <= length; ++i) {
        if (i > (length>>2)) {
            unsigned o = row[y] + (x>>1);
            if (ax > ay) {
                unsigned p = row[y+1] + (x>>1);
                shaft(o,x,edge);
                shaft(p,x,c);
            } else if (x & 1) {
                shaft(o,x,edge);
                shaft(o+1,x+1,c);
            } else video[o] = (Byte)((edge << 4) + c);
        }
        if (ax > ay) {
            x += sx;
            err -= ay;
            if (err < 0) { err += ax; y += sy; }
        } else {
            y += sy;
            err -= ax;
            if (err < 0) { err += ay; x += sx; }
        }
    }
}
#endif

/* 0..8500 rpm left to right, both traces share one vertical scale.
   Cache the two curves in RAM. A moving marker restores just the
   previous byte column, independently of the foreground redraw rate. */
static Byte graph[33][43];
static void point(int x, int y, int c)
{
    Byte *a = &graph[32-y][x>>1];
    if (x&1) *a = (Byte)((*a&240) | c);
    else *a = (Byte)((*a&15) | (c<<4));
}

static void plot(const int *data, int max, int c)
{
    int x,y,prev=-1;
    for (x=0; x<86; ++x) {
        if (!data[x]) continue;
        y = max>2114 ? (int)((long)data[x]*31/max) : (int)((unsigned)data[x]*31U/max);
        if (prev<0) prev=y;
        do {
            point(x,prev,c);
            if (prev==y) break;
            prev += prev<y ? 1 : -1;
        } while (1);
    }
}

static void graph_draw(const Motor *m)
{
    static unsigned revision;
    static int last=-1;
    int x, y, j=m->rpm/100;
    if (rebuild || revision != curve_revision) {
        int peak = m->peak_nm>m->peak_hp ? m->peak_nm : m->peak_hp;
        for (y=0;y<33;++y)
            for (x=0;x<43;++x)
                graph[y][x] = (y%8 == 0 && x%2 == 0) ||
                              (!(y&1) && x%10 == 0) ? 0x80 : 0;
        DIRTY(2,101,86,33);
        plot(nm_curve,peak,14);
        plot(hp_curve,peak,11);
        for (y=0; y<33; ++y) {
            Byte __far *p = video + row[101+y] + 1;
            for (x=0;x<43;++x) *p++=graph[y][x];
        }
        number(58,83,m->peak_hp,4,11);
        number(58,92,m->peak_nm,4,14);
        revision=curve_revision;
        last=-1;
    }
    if (j != last) {
        if (last>=0) DIRTY(2+last,101,1,33);
        DIRTY(2+j,101,1,33);
        for (y=0;y<33;++y) {
            Byte __far *p = video + row[101+y] + 1;
            Byte b = graph[y][j>>1];
            if (last>=0) p[last>>1]=graph[y][last>>1];
            p[j>>1] = (j&1) ? (Byte)((b&240)|15) : (Byte)((b&15)|240);
        }
        last=j;
    }
}

static void bar(int x, int y, int value, int color)
{
    int i,j;
    if (value>16) value=16;
#ifdef PC_GRAPHICS
    if (ga_cga()) color=15;
#endif
    DIRTY(x,y,64,4);
    for (j=0; j<4; ++j) {
        unsigned __far *p=(unsigned __far *)(video+row[y+j]+(x>>1));
        unsigned on=color*0x1011U,off=0x8088U;
#ifdef PC_GRAPHICS
        if (color==15 && j<3) off=0;
#endif
        for (i=0;i<value;i++) *p++=on;
        for (;i<16;i++) *p++=off;
    }
}

static void speed(const Motor *m)
{
    static int last=-1, metric=-1;
    int n = motor_speed(m);
    if (rebuild || metric != m->metric) {
        metric = m->metric;
        label(58,139,metric ? "KM/H" : "MPH ",11);
    }
    if (rebuild || last != n) {
        int i, before = rebuild ? -1 : last;
        last = n;
        for (i=0;i<3;++i) {
            int digit = i && !n ? 11 : n%10;
            if (before<0 || (i && !before ? 11 : before%10) != digit)
                blit(42-10*i,136,4,10,rpm_font,digit);
            n /= 10;
            if (before>0) before /= 10;
        }
    }
}

static void switches(const Motor *m)
{
    static const char *const intake[] = {"NATURAL  ","TURBO    ","SUPERCHG "};
#if !defined(PC_GRAPHICS) && !defined(REV_W16)
    static const char *const sounds[] = {"PSG + PC ","PSG      ","SPEAKER  ","MUTED    "};
#endif
    static int engine=-1,ind=-1,boost=-1,psi=-1,cut=-1,soft=-1;
    static int pops=-1,hold=-1;
#ifdef REV_W16
    static const char *shown;
    const char *output=m->muted ? "MUTED" : window_output();
#else
    static int mix=-1;
#ifdef PC_GRAPHICS
#ifdef REV_PC98
    int output = m->muted ? 3 : pc98_audio_ok()?2:1;
#else
    int output = m->muted ? 3 : 2;
#endif
#else
    int output = m->muted ? 3 : m->mix;
#endif
    if (!m->muted && m->card) output=4 + m->card + 3*(card_type + m->mix*CARD_COUNT);
#endif
    if (rebuild) {
        engine=ind=boost=psi=cut=soft=pops=hold=-1;
        label(308,63,"H",11);
    }
    {
        int layout=m->engine+4*m->config+
                   (m->config==CONFIG_V_FLAT && m->cylinders==8 ? 32 : 0);
        if (engine!=layout) { engine=layout; label(254,63,motor_config_label(m),15); }
    }
    if (ind != m->induction) label(254,74,intake[ind=m->induction],11);
    if (psi != m->psi) number(280,84,psi=m->psi,2,15);
    if (boost != m->boost) {
        boost=m->boost;
        number(260,84,(boost+1)/2,2,11);
        bar(242,92,boost*2/5,11);
    }
    if (soft!=m->soft) {
        soft=m->soft;
        label(254,133,soft ? "SOFT HOLD" : "HARD CUT ",soft ? 11 : 12);
        cut=-1;
    }
    if (cut!=m->cut_ticks) {
        cut=m->cut_ticks;
        number(260,144,(cut*1000+30)/60,3,soft ? 8 : 14);
        label(280,144,"MS",soft ? 8 : 7);
    }
    if (pops!=m->pops) {
        pops=m->pops;
        label(62,160,"POPS",pops ? 14 : 8);
    }
    if (hold!=m->hold) {
        hold=m->hold;
        label(18,160,"HOLD",hold ? 10 : 8);
    }
#ifdef REV_W16
    if (rebuild || shown!=output) {
        label(240,160,"O",15);
        label(254,160,"         ",0);
        label(254,160,output,m->muted ? 12 : 11);
        shown=output;
    }
#else
    if (rebuild || mix!=output) {
#ifdef PC_GRAPHICS
#ifdef REV_PC98
        const char *s = m->muted ? "MUTED    " : pc98_audio_name();
#else
        const char *s = m->muted ? "MUTED    " : "SPEAKER  ";
#endif
        lt_gfx_rect(&app.screen,238,159,249,166,0);
        DIRTY(238,159,11,7);
#else
        const char *s = sounds[m->muted ? 3 : m->mix];
        if (twin && output<2) s = output ? "TWIN PSG " : "TWIN + PC";
#endif
        if (card_type) {
            lt_gfx_rect(&app.screen,238,159,248,166,3);
            DIRTY(238,159,10,7);
            label(240,160,"O",15);
            if (output>3) {
                static const char *const names[]={
                    "         ","FM ONLY  ","SB FM+PCM","MMB 2X AY","CMS 12 CH","GUS GF1  ","SB386 PCM"
                };
                if (m->card==1) s=names[card_type];
                else {
                    static const char *const tag[]={"","FM","SB","MMB","CMS","GUS","386"};
                    static char blend[10];
                    const char *suffix="+PC";
#ifndef PC_GRAPHICS
                    if (m->mix==0) suffix=twin ? "+2P+PC" : "+P+PC";
                    if (m->mix==1) suffix=twin ? "+2PSG" : "+PSG";
#endif
                    strcpy(blend,tag[card_type]);
                    strcat(blend,suffix);
                    memset(blend+strlen(blend),' ',9-strlen(blend));
                    blend[9]=0;
                    s=blend;
                }
            }
        }
        label(254,160,s,output==3 ? 12 : 11);
        mix = output;
    }
#endif
}

/* Mini road-position instrument in the unused tach bezel corner.
   A static 24x10 outline and two dirty 2x2 footprints, no art bank. */
static void oval_inset(const Motor *m)
{
    static const Byte route[64]={
        229,230,230,231,232,232,233,234,234,235,236,237,237,238,239,239,
        240,241,241,242,242,243,212,213,182,150,118,86,53,52,19,18,
        18,17,17,16,15,15,14,13,13,12,11,10,10,9,8,8,
        7,6,6,5,5,4,35,34,65,97,129,161,194,195,228,229
    };
    static int old=-1,ox,oy;
    static Byte under[2];
    int i,x,y,c;
    c=route[m->oval_pos];
    x=92+(c&31); y=61+(c>>5);
    x&=~1;
    if (!rebuild && x==ox && y==oy && old==m->mass) return;
    if (rebuild || old<0) {
        for (i=0;i<64;i++) {
            c=route[i];
            lt_gfx_put(&app.screen,92+(c&31),61+(c>>5),7);
        }
        DIRTY(92,61,24,10);
    } else if (old>0) {
        video[row[oy]+(ox>>1)]=under[0];
        video[row[oy+1]+(ox>>1)]=under[1];
        DIRTY(ox,oy,2,2);
    }
    if (m->mass) {
        under[0]=video[row[y]+(x>>1)];
        under[1]=video[row[y+1]+(x>>1)];
        lt_gfx_rect(&app.screen,x,y,x+2,y+2,14);
        DIRTY(x,y,2,2);
    }
    ox=x;oy=y;old=m->mass;
}

void panel_draw(const Motor *m)
{
    static const char *const lights[] = {" OFF ","CRANK"," RUN ","SHIFT","LIMIT","BRAKE","CLTCH","SPIN ","TC ON","LIFT "," AIR "};
    static const int colors[] = {12,14,10,14,12,12,11,12,11,14,12};
    static int oldgear=-1,oldcount=-1,gas=-1,lamp=-1,angle=-1,hp=-1,nm=-1;
    int a=(m->rpm+25)/50;
    int status = m->lift==AERO_AIR ? 10 : m->lift==AERO_LIFT ? 9 : m->spin ? 7 : m->tc ? 8 : m->limiting ? 4 : m->brake ? 5 : m->clutch ? 6 :
                 m->shift || (m->gearbox_type<BOX_AUTO && m->rpm >= m->redline-500) ? 3 : m->state;
    if (showing_pipe) {
        cockpit();
        showing_pipe=0;
        rebuild=1;
    }
    if (rebuild) oldcount=oldgear=gas=lamp=angle=hp=nm=-1;
    if (angle != a) {
        if (angle>=0) needle(angle,1);
        needle(angle=a,0);
    }
    tach(m->rpm,m->redline);
    if (lamp!=status) {
        lamp=status;
        label(146,134,lights[lamp],colors[lamp]);
    }
    if (oldgear!=m->gear || oldcount!=motor_gear_count(m))
        gear(oldgear=m->gear,oldcount=motor_gear_count(m));
    if (gas!=m->throttle) bar(14,148,gas=m->throttle,10);
    hp=live_number(28,83,4,11,hp,m->hp);
    nm=live_number(28,92,4,14,nm,m->nm);
    switches(m);
    graph_draw(m);
    speed(m);
    tune(m);
    oval_inset(m);
    rebuild=0;
    PRESENT();
}

/* Back up only the covered section, so the dirty gauges, sprites and
   plot can resume without a repaint or reinitializing either chip. */
void garage_panel(int show)
{
#ifdef REV_W16
    if (!show) {
        cockpit();
        rebuild=1;
        return;
    }
#else

    int y;
    for (y=0; y<152; ++y) {
        Byte __far *p = video + row[24+y] + 5;
        if (show) _fmemcpy(bench_store+y*150,p,150);
        else _fmemcpy(p,bench_store+y*150,150);
    }
#endif
    DIRTY(10,24,300,152);
    if (show) {
        lt_gfx_rect(&app.screen,10,24,310,176,0);
        lt_gfx_rect(&app.screen,10,24,310,25,3);
        lt_gfx_rect(&app.screen,10,175,310,176,3);
        lt_gfx_rect(&app.screen,10,25,11,175,3);
        lt_gfx_rect(&app.screen,309,25,310,175,3);
        lt_gfx_rect(&app.screen,12,26,308,27,11);
        lt_gfx_rect(&app.screen,12,173,308,174,11);
    } else PRESENT();
}

void garage_text(int col, int line, const char *s, int color)
{
    int y = 30 + line*8 + (line >= 3 ? 3 : 0) + (line >= 11 ? 3 : 0);
    label(16+6*col,y,s,color);
}

void garage_notice(const char *s)
{
    static Byte keys[7][160];
    static int visible;
    int y;
    if (s) {
        for (y=0; y<7; ++y) _fmemcpy(keys[y],video+row[189+y],160);
        lt_gfx_rect(&app.screen,0,189,320,196,0);
        label((160 - 3*strlen(s)) & ~1,190,s,10);
        visible = 1;
    } else if (visible) {
        for (y=0; y<7; ++y) _fmemcpy(video+row[189+y],keys[y],160);
        visible = 0;
    }
    DIRTY(0,189,320,7);
    PRESENT();
}

void pipe_damage(int x,int y,int width,int height)
{
#ifdef PC_GRAPHICS
    ga_mark(x,y,width,height);
#elif defined(REV_W16)
    window_mark(x,y,width,height);
#else
    (void)x; (void)y; (void)width; (void)height;
#endif
}

void pipe_draw(const Motor *m)
{
    static int gear,rpm,speed,metric,light,ink;
    int color=m->rpm>=m->redline-250 ? 12 : 15;
    int fresh=!showing_pipe;
    int road=motor_speed(m);
    int state=!m->mass ? 4 : m->lift==AERO_AIR ? 6 : m->lift==AERO_LIFT ? 5 : m->spin ? 1 : m->tc ? 2 : m->grip==TRACTION ? 3 : 0;
    pipe_render(m,fresh,video,row);
    showing_pipe=1;
    if (fresh || light!=state) {
        static const char *const tags[]={"      "," SPIN ","TC CUT","TC ON "," DYNO "," LIFT "," AIR  "};
        light=state;
        label(214,189,tags[state],state==6 ? 12 : state==1 || state==5 ? 14 : 11);
    }
    if (fresh || gear!=m->gear) {
        gear=m->gear;
        if (gear) number(38,189,gear,1,14);
        else label(38,189,"N",14);
    }
    rpm=live_number(66,189,4,color,fresh || ink!=color ? -1 : rpm,m->rpm);
    ink=color;
    speed=live_number(140,189,3,15,fresh ? -1 : speed,road);
    if (fresh || metric!=m->metric) {
        metric=m->metric;
        label(164,189,metric ? "KM/H" : "MPH ",7);
    }
    PRESENT();
}
