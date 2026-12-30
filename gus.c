/* Gravis UltraSound Classic. Exclusive use of the GF1 and the bottom
   12 KiB of sample RAM. PIO upload before the timer starts, no DMA,
   hardware timers, MIDI, IRQ routing or patch library. */
#include "gus.h"
#include "fm.h"
#include "timbre.h"
#include "gusbank.h"

#ifdef GUS_TEST
/* Exercise the same register sequence on a host without ISA ports. */
unsigned gus_in(unsigned port);
void gus_out(unsigned port,unsigned value);
#define inp gus_in
#define outp gus_out
#else
#include <conio.h>
#endif

#define VOICES 14
#define SELECT (port+0x102)
#define INDEX  (port+0x103)
#define LO     (port+0x104)
#define HI     (port+0x105)
#define RAM    (port+0x107)

static unsigned port;
static const unsigned *fx;
static unsigned live;
static unsigned short refreshed;
static int bank;
static unsigned rates[10], volumes[10], pans[10];

static void byte_reg(unsigned reg,unsigned val)
{
    outp(INDEX,reg);
    outp(HI,val);
}

/* Explicit byte pair also works on an 8-bit bus. */
static void word_reg(unsigned reg,unsigned val)
{
    outp(INDEX,reg);
    outp(LO,val&255);
    outp(HI,val>>8);
}

static void wait_card(unsigned n)
{
    while (n--) (void)inp(RAM);
}

/* The GF1 voice engine may update these control registers concurrently.
   Repeat writes after a settling delay, including the stop command. */
static void control(unsigned reg,unsigned val)
{
    byte_reg(reg,val);
    wait_card(8);
    byte_reg(reg,val);
}

static void address(unsigned reg,unsigned pos)
{
    /* Signed byte samples. The 20-bit byte pointer has 9 fractional bits. */
    word_reg(reg,pos>>7);
    word_reg(reg+1,(pos<<9)&65535U);
}

static void stop(unsigned ch)
{
    outp(SELECT,ch);
    word_reg(9,0);
    control(0,3);
}

void gus_quiet(void)
{
    unsigned i;
    if (!port || !live) return;
    for (i=0;i<VOICES;i++) if (live&(1U<<i)) stop(i);
    live=0;
    bank=-1;
}

void gus_close(void)
{
    if (!port) return;
    gus_quiet();
    byte_reg(0x4c,1);            /* DAC, IRQ and synthesis disabled */
    port=0;
}

/* The high DRAM byte stays zero for this entire bank. */
static void poke(unsigned addr,unsigned value)
{
    word_reg(0x43,addr);
    outp(RAM,value);
}

static unsigned peek(unsigned addr)
{
    word_reg(0x43,addr);
    return inp(RAM);
}

int gus_open(unsigned base,const unsigned char GUS_FAR *pcm,const unsigned *offsets)
{
    unsigned i,old0,old1,last;
    int found;
    if (port || base<0x210 || base>0x260 || (base&15)) return 0;
    port=base;
    byte_reg(0x4c,0);
    wait_card(1024);
    byte_reg(0x4c,1);
    wait_card(1024);
    byte_reg(0x44,0);
    last=sizeof(loops)+offsets[FX_FLUTTER+1]-1;
    old0=peek(0);
    old1=peek(last);
    poke(0,0x5a);
    poke(last,0xa5);
    found=peek(0)==0x5a && peek(last)==0xa5;
    poke(0,old0);
    poke(last,old1);
    if (!found) {
        port=0;
        return 0;
    }
    fx=offsets;
    bank=-1;
    byte_reg(0x41,0);
    byte_reg(0x45,0);
    byte_reg(0x49,0);
    byte_reg(0x0e,0xc0+VOICES-1); /* 14 voices, 44100 Hz */
    wait_card(1024);
    for (i=0;i<32;i++) {
        stop(i);
        control(13,3);
        if (i<10) {
            address(2,loop_start[i]);
            address(4,loop_start[i+1]-1);
        }
    }
    for (i=0;i<sizeof(loops);i++) poke(i,(unsigned char)loops[i]);
    for (i=0;i<fx[FX_FLUTTER+1];i++) poke(sizeof(loops)+i,pcm[i]^128);
    byte_reg(0x4c,3);            /* DAC enabled, master IRQ stays off */
    wait_card(1024);
    byte_reg(0x4c,3);
    outp(port,1);                /* line out only, IRQ/DMA latches off */
    return 1;
}

/* 256 GF1 volume steps per octave. One loss unit is about 1.5 dB. */
static unsigned gain(int loss)
{
    return (63U-(unsigned)loss)<<10;
}

static void sustain(unsigned ch,unsigned rate,int loss,unsigned pan)
{
    unsigned volume=rate ? gain(loss) : 0;
    unsigned bit=1U<<ch;
    if (!(live&bit)) {
        if (!rate) return;
        outp(SELECT,ch);
        address(10,loop_start[ch]);
        word_reg(1,rate);
        byte_reg(12,pan);
        word_reg(9,volume);
        control(0,8);
        live|=bit;
    } else {
        if (volumes[ch]==volume && (!volume ||
            (rates[ch]==rate && pans[ch]==pan))) return;
        outp(SELECT,ch);
        if (rate && rates[ch]!=rate) word_reg(1,rate);
        if (pans[ch]!=pan) byte_reg(12,pan);
        if (volumes[ch]!=volume) word_reg(9,volume);
    }
    rates[ch]=rate;
    pans[ch]=pan;
    volumes[ch]=volume;
}

static void one_shot(int event,int pan,int trim)
{
    /* Keep pop, shift and valve on separate voices, so a boosted shift
       can have a clunk, a crack and a vent without cutting any short. */
    unsigned ch=event>=FX_HISS ? 13 : 9+event;
    unsigned start=sizeof(loops)+fx[event];
    stop(ch);
    address(2,start);
    address(4,sizeof(loops)+fx[event+1]-1);
    address(10,start);
    word_reg(1,186);             /* round(8000 * 512 / 44100) * 2 */
    byte_reg(12,pan);
    word_reg(9,gain(trim+(event==FX_POP ? 3 : 1)));
    control(0,0);
    live|=1U<<ch;
}

/* Trackside mic at position 40. Sweep through center quickly on the
   near straight and drift back on the far straight. */
static int track_pan(const Motor *m)
{
    int d=m->position-40;
    if (!m->oval || !m->mic) return 7;
    if (d>128) d-=256;
    if (d<-64 || d>64) return 7+(d<0 ? -128-d : 128-d)/16;
    return 7+(d<-12 ? -4 : d>12 ? 4 : d/3);
}

void gus_play(const Motor *m)
{
    int pan,trim,p,boost,pulse,loss,cut,load,bark,pattern;
    if (!port) return;
    if (!m->card || m->muted || m->state==OFF) {
        gus_quiet();
        return;
    }
    pan=track_pan(m);
    trim=m->level+(m->card==2 ? 3 : 0);
    if (m->state==CRANK) {
        if (m->starter==28) {
            gus_quiet();
            one_shot(FX_CRANK,pan,trim);
        }
        return;
    }
    if (m->shift==8) one_shot(FX_SHIFT,pan,trim);
    if (m->pop==3 || (m->pop==2 && m->cut==m->cut_ticks))
        one_shot(FX_POP,pan,trim);
    if (m->vent==19 && m->induction==1 && m->bov)
        one_shot(m->bov==1 ? FX_HISS : FX_FLUTTER,pan,trim);

    pattern=2*m->firing;
    /* Keep PicoMEM 2's mixer awake during long, steady holds. Merely
       selecting a voice does not change its pitch, level or position. */
    if (bank!=pattern) refreshed=m->ticks;
    else if ((unsigned short)(m->ticks-refreshed)>=120) {
        outp(SELECT,pattern);
        refreshed=m->ticks;
    }
    if (bank!=pattern) {
        if (bank>=0) {
            sustain(bank,0,0,pan);
            sustain(bank+1,0,0,pan);
        }
        bank=pattern;
    }
    p=motor_pitch(m);
    boost=compressor_hz(m);
    pulse=exhaust_pulse(m);
    load=m->throttle>>2;
    bark=5-m->exhaust;
    cut=m->cut ? 15 : m->shift ? 9 : 0;
    loss=trim+11+bark+cut-load;
    /* Loops use 86 samples per firing interval, 44100/512 ~= 86.
       One matched pair is active at a time. */
    sustain(pattern,p*2,loss+pulse,pan-3);
    sustain(pattern+1,p*2,loss-pulse/2,pan+4);
    sustain(6,128+p,trim+17-load*2+cut,pan);
    sustain(7,182+p,trim+19+bark-load*2+cut,pan+1);
    sustain(8,((boost+2)>>2)*2,trim+24-2*m->whine-(m->boost>>3)+cut/3,pan-1);
    sustain(9,m->gear && !m->clutch ? track_hz(m,88+m->shaft/6+m->rpm/24)&~1 : 0,
            trim+22-m->gear+cut/2,pan+2);
}
