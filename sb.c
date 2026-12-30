/* Real-mode PC sound hardware. Only the selected driver touches ports.
   FM is independent of the DSP. Short single-cycle 8-bit DMA samples
   supplement the sustained operators when the BLASTER settings permit. */
#include <conio.h>
#include <dos.h>
#include <stdlib.h>
#include <string.h>
#include "fm.h"
#include "sb.h"
#include "effects.h"
#include "duo.h"
#include "gus.h"

#define OPL 0x388
typedef void (__interrupt __far *Vector)(void);
static Vector previous;
static unsigned base, irq, dma, irq_bit, old_mask;
static unsigned allocation, page, start;
static volatile unsigned char busy;
static volatile unsigned completed;
static int attached;
volatile int card_type;

static unsigned enter(void);
#pragma aux enter = "pushf" "pop ax" "cli" value [ax]
static void leave(unsigned flags);
#pragma aux leave = "push ax" "popf" parm [ax]

static void delay_reads(unsigned port, unsigned n);
#pragma aux delay_reads = "again: in al,dx" "loop again" parm [dx] [cx] modify exact [al cx]

/* Six inlined reads avoid per-read loop overhead in the audio IRQ. */
static void opl_pause(unsigned port);
#pragma aux opl_pause = "in al,dx" "in al,dx" "in al,dx" "in al,dx" "in al,dx" "in al,dx" parm [dx] modify exact [al]

/* The original YM3812 needs at least 3.3 us after an address and 23 us
   after data. The status reads also work on fast ISA hosts. */
static void opl(unsigned reg, unsigned value)
{
    outp(OPL,reg);
    opl_pause(OPL);
    outp(OPL+1,value);
    /* 36 reads without a counted loop in the 60 Hz callback. */
    opl_pause(OPL);
    opl_pause(OPL);
    opl_pause(OPL);
    opl_pause(OPL);
    opl_pause(OPL);
    opl_pause(OPL);
}

static int detect_fm(void)
{
    unsigned a,b;
    opl(4,0x60);
    opl(4,0x80);
    a=inp(OPL);
    opl(2,0xff);
    opl(4,0x21);
    delay_reads(OPL,150);
    b=inp(OPL);
    opl(4,0x60);
    opl(4,0x80);
    return !(a&0xe0) && (b&0xe0)==0xc0;
}

static int reset_dsp(void)
{
    unsigned n;
    outp(base+6,1);
    delay_reads(base+14,12);
    outp(base+6,0);
    for (n=0;n<2000;n++)
        if ((inp(base+14)&128) && inp(base+10)==0xaa) return 1;
    return 0;
}

static int command(unsigned v)
{
    unsigned n;
    for (n=0;n<128;n++) {
        if (!(inp(base+12)&128)) {
            outp(base+12,v);
            return 1;
        }
    }
    return 0;
}

static void __interrupt __far finished(void)
{
    inp(base+14);
    ++completed;
    busy=0;
    outp(0x20,0x20);
}

/* Allocate enough paragraphs to guarantee that the whole sample bank
   fits between two adjacent physical 64 KiB DMA boundaries. */
static int samples(void)
{
    unsigned seg, paras=(sizeof(pcm)+15)/16;
    /* On failure DOS returns the largest available block size. */
    if (_dos_allocmem(2*paras,&seg)) return 0;
    allocation=seg;
    if ((seg&4095U)+paras>4096U) seg+=paras;
    _fmemcpy(MK_FP(seg,0),pcm,sizeof(pcm));
    start=seg<<4;
    page=seg>>12;
    return 1;
}

static void write_port(unsigned port,unsigned value)
{
    outp(port,value);
}

void card_open(int requested,unsigned port)
{
    const char *config;
    if (requested==MIND_SCAPE || requested==GAME_BLASTER) {
        int cms=requested==GAME_BLASTER;
        /* Write-only PSGs. The caller selects a supported base. */
        duo_open(cms,port ? port : (cms ? 0x220 : 0x300),write_port);
        card_type=requested;
        return;
    }
    if (requested==ULTRASOUND) {
        if (gus_config(getenv("ULTRASND"),&port) && gus_open(port,pcm,offsets))
            card_type=ULTRASOUND;
        return;
    }
    if ((requested!=FM_ONLY && requested!=SOUND_BLASTER) || !detect_fm()) return;
    fm_init(opl);
    card_type=FM_ONLY;
    if (requested!=SOUND_BLASTER) return;
    config=getenv("BLASTER");
    if (!config || !blaster_config(config,&base,&irq,&dma)) return;
    if (!reset_dsp() || !samples()) return;
    irq_bit=1U<<irq;
}

void card_resume(void)
{
    unsigned flags;
    if (!allocation || !reset_dsp()) return;
    if (!command(0xd1) || !command(0x40) || !command(131)) {
        reset_dsp();
        return;
    }
    /* 1,000,000 / (256 - 131) = 8000 Hz mono. */
    flags=enter();
    previous=_dos_getvect(8+irq);
    old_mask=inp(0x21)&irq_bit;
    _dos_setvect(8+irq,finished);
    busy=0;
    attached=1;
    card_type=SOUND_BLASTER;
    outp(0x21,inp(0x21)&~irq_bit);
    leave(flags);
}

static void stop_sample(void)
{
    if (busy) {
        command(0xd0);
        outp(0x0a,4+dma);
        busy=0;
    }
}

static void fire(int event)
{
    unsigned addr=start+offsets[event];
    unsigned length=offsets[event+1]-offsets[event]-1;
    unsigned flags;
    /* Let a short one-shot finish. A new gear change takes priority. */
    if (busy && event!=FX_SHIFT) return;
    stop_sample();
    flags=enter();
    outp(0x0a,4+dma);             /* mask before changing the flip-flop */
    outp(0x0c,0);
    outp(0x0b,0x48+dma);          /* single, read memory, increment */
    outp(dma<<1,addr&255);
    outp(dma<<1,addr>>8);
    outp(dma==1 ? 0x83 : 0x82,page);
    outp((dma<<1)+1,length&255);
    outp((dma<<1)+1,length>>8);
    busy=1;
    outp(0x0a,dma);
    leave(flags);
    if (!command(0x14) || !command(length&255) || !command(length>>8)) {
        stop_sample();
        card_type=FM_ONLY;
    }
}

void card_play(const Motor *m)
{
    int event;
    if (!card_type) return;
    if (card_type==ULTRASOUND) {
        gus_play(m);
        return;
    }
    if (card_type==MIND_SCAPE || card_type==GAME_BLASTER) {
        duo_play(m);
        return;
    }
    if (!m->card || m->muted || m->state==OFF) {
        fm_silence();
        stop_sample();
        return;
    }
    fm_play(m);
    if (card_type==SOUND_BLASTER) {
        event=effect(m);
        if (event) fire(event);
    }
}

/* Release the sound IRQ before any garage or DOS disk activity. */
int card_suspend(void)
{
    unsigned flags;
    int ok;
    if (!card_type) return 1;
    if (card_type==ULTRASOUND) {
        gus_quiet();
        return 1;
    }
    if (card_type==MIND_SCAPE || card_type==GAME_BLASTER) {
        duo_quiet();
        return 1;
    }
    fm_silence();
    if (!attached) return 1;
    stop_sample();
    outp(0x0a,4+dma);
    command(0xd3);
    reset_dsp();
    flags=enter();
    ok=(_dos_getvect(irq+8)==finished);
    if (ok) {
        outp(0x21,(inp(0x21)&~irq_bit)|old_mask);
        _dos_setvect(8+irq,previous);
    }
    attached=0;
    card_type=FM_ONLY;
    leave(flags);
    return ok;
}

unsigned card_samples(void) { return completed; }

void card_close(void)
{
    if (allocation) _dos_freemem(allocation);
    if (card_type==ULTRASOUND) gus_close();
    else if (card_type==MIND_SCAPE || card_type==GAME_BLASTER) duo_close();
    else if (card_type) {
        fm_silence();
        opl(1,0);
    }
    card_type=NO_CARD;
    allocation=0;
}
