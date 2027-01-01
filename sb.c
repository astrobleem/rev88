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
#include "mix386.h"
#include "timbre.h"

#define OPL 0x388
typedef void (__interrupt __far *Vector)(void);
static Vector previous;
static unsigned base, irq, dma, irq_bit, old_mask;
static unsigned allocation, page, start;
static volatile unsigned char busy;
static volatile unsigned completed;
static int attached, enhanced;
static unsigned char __far *stream;
static unsigned writer,origin,observed,stalled,underruns;
static unsigned char scratch[PCM_BLOCK];
static int streaming;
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

/* 8086/186 FLAGS high bits read as ones. Real-mode 286 cannot
   set them. Restore FLAGS before leaving the 8086-safe entry. */
static unsigned cpu386(void);
#pragma aux cpu386 = \
    "pushf" "cli" "pushf" "pop ax" "and ax,0fffh" "push ax" "popf" \
    "pushf" "pop dx" "or ax,7000h" "push ax" "popf" "pushf" "pop ax" \
    "xor ax,dx" "and ax,7000h" "popf" value [ax] modify exact [ax dx]

static int dsp_read(void)
{
    unsigned n;
    for (n=0;n<2000;n++)
        if (inp(base+14)&128) return inp(base+10);
    return -1;
}

static int dsp2(void)
{
    int version;
    if (!command(0xe1)) return 0;
    version=dsp_read();
    return version>=2 && version<255 && dsp_read()>=0;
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
    unsigned seg, paras=((enhanced ? PCM_BYTES : sizeof(pcm))+15)/16;
    /* On failure DOS returns the largest available block size. */
    if (_dos_allocmem(2*paras,&seg)) return 0;
    allocation=seg;
    if ((seg&4095U)+paras>4096U) seg+=paras;
    stream=MK_FP(seg,0);
    if (!enhanced) _fmemcpy(stream,pcm,sizeof(pcm));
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
    int pcm_requested;
    enhanced=0;
    completed=underruns=0;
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
    pcm_requested=requested==SB386 && cpu386();
    if (requested==SB386) requested=SOUND_BLASTER;
    if ((requested!=FM_ONLY && requested!=SOUND_BLASTER) || !detect_fm()) return;
    fm_init(opl);
    card_type=FM_ONLY;
    if (requested!=SOUND_BLASTER) return;
    config=getenv("BLASTER");
    if (!config || !blaster_config(config,&base,&irq,&dma)) return;
    if (!reset_dsp()) return;
    enhanced=pcm_requested && dsp2();
    if (!samples()) return;
    irq_bit=1U<<irq;
}

void card_resume(void)
{
    unsigned flags;
    if (!allocation || !reset_dsp()) return;
    if (enhanced) {
        mix_reset();
        _fmemset(stream,128,PCM_BYTES);
        streaming=0;
    }
    /* Time constants 176 and 131 give exactly 12500 and 8000 Hz. */
    if (!command(0xd1) || !command(0x40) || !command(enhanced ? 176 : 131)) {
        reset_dsp();
        return;
    }
    flags=enter();
    previous=_dos_getvect(8+irq);
    old_mask=inp(0x21)&irq_bit;
    _dos_setvect(8+irq,finished);
    busy=0;
    attached=1;
    card_type=enhanced ? SB386 : SOUND_BLASTER;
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

/* 8237 read, address increment, single transfers. Bit 4 enables
   auto-initialize. Length is always the byte count minus one. */
static void program_dma(unsigned addr,unsigned length,unsigned mode)
{
    unsigned flags=enter();
    outp(0x0a,4+dma);             /* mask before changing the flip-flop */
    outp(0x0c,0);
    outp(0x0b,mode+dma);          /* single, read memory, increment */
    outp(dma<<1,addr&255);
    outp(dma<<1,addr>>8);
    outp(dma==1 ? 0x83 : 0x82,page);
    outp((dma<<1)+1,length&255);
    outp((dma<<1)+1,length>>8);
    busy=!enhanced;
    outp(0x0a,dma);
    leave(flags);
}

static void fire(int event)
{
    unsigned addr=start+offsets[event];
    unsigned length=offsets[event+1]-offsets[event]-1;
    /* Let a short one-shot finish. A new gear change takes priority. */
    if (busy && event!=FX_SHIFT) return;
    stop_sample();
    program_dma(addr,length,0x48);
    if (!command(0x14) || !command(length&255) || !command(length>>8)) {
        stop_sample();
        card_type=FM_ONLY;
    }
}

/* Keep one complete block between the DMA reader and a copy. CLI
   prevents preemption during the copy, but does not stop the 8237.
   Subtract before masking so a lapped writer cannot look like a future
   block. All counters wrap together at 16 bits. */
#define PCM_MIN_LEAD 2U
#define PCM_QUEUE 5U
#define PCM_BUDGET 2U

/* Advance past every unsafe target once, including the block guarding
   the reader. The producer never queues a full lap ahead. */
static int skip_missed(unsigned read)
{
    unsigned lead=writer-read;
    if (lead>=PCM_MIN_LEAD && lead<PCM_BLOCKS) return 0;
    underruns+=(unsigned)(read+PCM_MIN_LEAD-writer);
    writer=read+PCM_MIN_LEAD;
    return 1;
}

/* The IRQ only acknowledges completion and advances the counter.
   Never chase a moving playback position for more than two renders. */
static void fill_stream(void)
{
    unsigned budget=PCM_BUDGET;
    while (budget--) {
        unsigned flags,read=completed-origin;
        skip_missed(read);
        if ((unsigned)(writer-read)>=PCM_QUEUE) break;
        mix_block(scratch,pcm,offsets);
        /* Playback may have caught either render. Only the live
           counter check and short copy run with interrupts masked. */
        flags=enter();
        if (!skip_missed(completed-origin)) {
            _fmemcpy(stream+(writer&(PCM_BLOCKS-1))*PCM_BLOCK,scratch,PCM_BLOCK);
            ++writer;
        }
        leave(flags);
    }
}

static void stream_tick(const Motor *m)
{
    unsigned read=completed;
    mix_controls(m,compressor_hz(m));
    if (!streaming) {
        /* Restart DMA at zero after each garage visit. Blocks 0 to 2
           are startup silence, so priming also takes just two renders. */
        origin=read;
        observed=0;
        writer=PCM_QUEUE-PCM_BUDGET;
        stalled=0;
    } else {
        read-=origin;
        if (observed==read) {
            if (++stalled>=4) goto fail;
        } else {
            observed=read;
            stalled=0;
        }
    }
    fill_stream();
    if (streaming) return;
    program_dma(start,PCM_BYTES-1,0x58);
    if (command(0x48) && command(PCM_BLOCK-1) && command(0) && command(0x1c)) {
        streaming=1;
        return;
    }
fail:
    command(0xd0);
    outp(0x0a,4+dma);
    command(0xd3);
    card_type=FM_ONLY;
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
    if (card_type==SB386) {
        stream_tick(m);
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
    if (enhanced) command(0xd0);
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

unsigned card_underruns(void) { return underruns; }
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
