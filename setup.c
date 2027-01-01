/* REV88.EXE. Stay in DOS text until the user tests or starts a dashboard. */
#include <bios.h>
#include <dos.h>
#include <io.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "setup.h"
#include "pcgfx.h"
#include "fm.h"
#include "gus.h"

enum { DIM=8, GREY=7, GREEN=10, CYAN=11, RED=12, GOLD=14, WHITE=15 };
static unsigned __far *screen;
static unsigned original[2000], image[2000];
static int oldmode, oldpage, shape, cursor, adapter;
static char directory[_MAX_PATH];

static int __far disk_error(unsigned device, unsigned code, unsigned __far *header)
{
    (void)device;
    (void)code;
    (void)header;
    return _HARDERR_FAIL;
}

static void bios(unsigned ax, unsigned bx, unsigned cx, unsigned dx)
{
    union REGS r;
    r.x.ax=ax; r.x.bx=bx; r.x.cx=cx; r.x.dx=dx;
    int86(0x10,&r,&r);
}

static int open_text(void)
{
    union REGS r;
    r.h.ah=15;
    int86(0x10,&r,&r);
    oldmode=r.h.al&127;
    if (oldmode>3) return 0;
    oldpage=r.h.bh;
    r.h.ah=3;
    int86(0x10,&r,&r);
    shape=r.x.cx;
    cursor=r.x.dx;
    if (oldmode<2) bios(3,0,0,0);   /* 40-column DOS prompt */
    screen=MK_FP(0xb800,*(unsigned __far *)MK_FP(0x40,0x4e));
    _fmemcpy(original,screen,sizeof(original));
    bios(0x100,0,0x2000,0);
    return 1;
}

static void close_text(void)
{
    if (oldmode<2) bios(oldmode,0,0,0);
    else _fmemcpy(screen,original,sizeof(original));
    bios(0x500+oldpage,0,0,0);
    bios(0x100,0,shape,0);
    bios(0x200,oldpage<<8,0,cursor);
}

static void put(int x,int y,int ink,const char *s)
{
    while (*s && x<80) {
        image[80*y+x++]=((unsigned)ink<<8)|(unsigned char)*s++;
    }
}

static void bar(int x,int y,int length,int ink,int c)
{
    while (length--) image[80*y+x++]=((unsigned)ink<<8)|c;
}

/* CP437 box rules and keycaps use the same colors as the dash. */
static void box(int x,const char *title,int active)
{
    int y, ink=active ? CYAN : DIM;
    bar(x,4,35,ink,196);
    bar(x,14,35,ink,196);
    bar(x,4,1,ink,218);
    bar(x+34,4,1,ink,191);
    bar(x,14,1,ink,192);
    bar(x+34,14,1,ink,217);
    for (y=5;y<14;y++) {
        bar(x,y,1,ink,179);
        bar(x+34,y,1,ink,179);
    }
    put(x+3,4,active ? WHITE : GREY,title);
}

static void choice(int x,int y,int active,int selected,int usable,const char *name)
{
    int ink=selected ? (active ? 0x30 : GOLD) : usable ? GREY : DIM;
    if (selected) {
        bar(x+2,y,31,ink,32);
        bar(x+3,y,1,ink,active ? 16 : 4);
    }
    put(x+5,y,ink,name);
}

static void key(int x,int y,const char *k,const char *action)
{
    put(x,y,0x30,k);
    put(x+strlen(k)+1,y,WHITE,action);
}

static int supported(int video)
{
    if (video==VID_60 || video==VID_70) return adapter==VGA;
    return video!=VID_EGA || adapter>=EGA;
}

static void draw(const Settings *s,int focus,const char *message,int warning)
{
    static const char *const video[] = {
        "Color text     80x25", "VGA   640x480     60 Hz",
        "VGA   320x200     70 Hz", "EGA   320x200     16 colors",
        "CGA   320x200      4 colors", "Tandy 1000     320x200"
    };
    static const char *const native[] = {
        "PSG + speaker","PSG","PC speaker","Twin PSG + speaker","Twin PSG"
    };
    static const char *const sound[] = {
        NULL,"AdLib FM","Sound Blaster","Mindscape Music Board",
        "CMS / Game Blaster","Gravis UltraSound","Sound Blaster 386 PCM","Start muted"
    };
    static const char *const tips[] = {
        "80-column color text. Same engine, garage and timing controls.",
        "VGA mode 12h. Use T to check 60 Hz before starting.",
        "VGA mode 13h. Use only if your monitor accepts 70 Hz.",
        "EGA graphics. A VGA card may still output 70 Hz.",
        "CGA graphics. A VGA card may still output 70 Hz.",
        "Tandy 1000 only. Twin PSG requires hardware at 2C0h."
    };
    const char *args[ARG_COUNT], *env=getenv("BLASTER");
    int tandy=s->video==VID_TANDY, i, x;
    const char *base=tandy ? native[s->mix] : "PC speaker";
    char info[76];
    unsigned port, irq, dma;
    for (i=0;i<2000;i++) image[i]=0x0720;
    put(4,1,CYAN,"\260\261\262");
    put(8,1,WHITE,"REV");
    put(11,1,CYAN,"/88");
    put(17,1,GREY,"HARDWARE SETUP");
    for (i=0;i<26;i++) {
        int ink=i<16 ? 3 : i<20 ? CYAN : i<23 ? GOLD : RED;
        bar(50+i,1,1,ink,(i&3)==3 ? 176 : 219);
    }
    box(4," VIDEO MODE ",!focus);
    box(41," SOUND OUTPUT ",focus);
    for (i=0;i<VIDEO_COUNT;i++)
        choice(4,6+i,!focus,s->video==i,supported(i),video[i]);
    for (i=0;i<AUDIO_COUNT;i++) {
        choice(41,6+i,focus,s->audio==i,1,i ? sound[i] : base);
        if (s->layer && i==s->audio && i>0 && i<CARD_COUNT)
            put(71,6+i,focus ? 0x30 : GOLD,"+");
    }
    put(9,12,DIM,tandy ? "Mode 9" : "T tests video only");
    put(5,15,tandy || !supported(s->video) ? GOLD : GREY,
        supported(s->video) ? tips[s->video] : "Video adapter does not support this mode. Pick another.");
    if (s->audio==SOUND_BLASTER || s->audio==SB386) {
        if (env && blaster_config(env,&port,&irq,&dma)) {
            sprintf(info,"BLASTER  %03Xh   IRQ %u   DMA %u     %s",port,irq,dma,
                    s->audio==SB386 ? "386+ and SB 2.0+ for PCM engine" : "FM + digital effects");
            put(5,16,CYAN,info);
        } else put(5,16,GOLD,"BLASTER missing or unsupported. FM fallback only.");
    } else if (s->audio==MIND_SCAPE || s->audio==GAME_BLASTER) {
        int cms=s->audio==GAME_BLASTER;
        sprintf(info,"%s at %sh. Check the address before starting.",
                cms ? "Dual SAA1099" : "Dual AY-3-8910",
                cms ? cms_ports[s->cms] : mmb_ports[s->mmb]);
        put(5,16,CYAN,info);
        key(47,17," I ","Change port");
    } else if (s->audio==ULTRASOUND) {
        if (gus_config(getenv("ULTRASND"),&port)) {
            sprintf(info,"ULTRASND  %03Xh + %03Xh   GF1 sample RAM   No DMA or IRQ needed",
                    port,port+0x100);
            put(5,16,CYAN,info);
        } else put(5,16,GOLD,"ULTRASND missing or invalid. Will use native sound.");
    } else if (s->audio==FM_ONLY)
        put(5,16,CYAN,"OPL at 388h. No digital effects or DMA.");
    else put(5,16,CYAN,s->audio==AUD_MUTE ? "M turns sound on in the bench." :
             tandy ? "P changes the Tandy mix. No optional sound card probe." :
                     "PC speaker. No optional sound card probe.");
    if (s->audio>AUD_NATIVE && s->audio<CARD_COUNT) {
        key(5,17," O ","Layer");
        put(16,17,s->layer ? GREEN : GREY,s->layer ? "ON" : "OFF");
        put(21,17,s->layer ? WHITE : DIM,base);
    }
    bar(4,18,72,DIM,196);
    put(5,19,GREEN,">");
    setup_args(s,0,args);
    for (i=0,x=7;args[i];i++) {
        put(x,19,WHITE,args[i]);
        x+=strlen(args[i])+1;
    }
    if (message) put(5,20,warning ? GOLD : GREY,message);
    key(4,22," TAB ","Column");
    key(18,22," \030\031 ","Select");
    key(31,22," U ",s->metric ? "km/h" : "MPH");
    if (tandy) key(42,22," P ","Tandy mix");
    key(59,22," T ","Test video");
    key(4,23," ENTER ","Save and start");
    key(31,23," R ","Run once");
    key(59,23," ESC ","Quit");
    _fmemcpy(screen,image,sizeof(image));
}

static int read_key(void)
{
    int k=_bios_keybrd(_KEYBRD_READ);
    int c=k&255;
    if (!c || c==224) return 256+((k>>8)&255);
    if (c>='a' && c<='z') c-='a'-'A';
    return c;
}

int main(int argc,char **argv)
{
    Settings s, saved;
    int state, focus=0, warn=0;
    const char *message=NULL;
    char *base;
    (void)argc;
    /* Resolve the child beside the launcher, never by searching PATH.
       The working directory holds both the garage and REV88.CFG. */
    base=strrchr(argv[0],'\\');
    if (!base) base=strrchr(argv[0],':');
    if (base) {
        if (base-argv[0]+1+sizeof("REVGA.EXE")>sizeof(directory)) {
            puts("Path too long. Move the REV files closer to the drive root.");
            return 1;
        }
        memcpy(directory,argv[0],base-argv[0]+1);
    }
    _harderr(disk_error);
    if (!open_text()) {
        puts("Start REV88 from a DOS color text prompt.");
        return 1;
    }
    adapter=ga_adapter();
    state=setup_load(&s);
    saved=s;
    if (state==CONFIG_OK) message="Loaded REV88.CFG";
    if (state==CONFIG_NEW) message="First run. Enter remembers these choices in REV88.CFG.";
    if (state==CONFIG_BAD || state==CONFIG_IO) {
        warn=1;
        message="Cannot read REV88.CFG. Using text and speaker defaults.";
    }
    for (;;) {
        int k, direction;
        draw(&s,focus,message,warn);
        k=read_key();
        message=NULL;
        warn=0;
        if (k==27) break;
        if (k==9 || k==256+75 || k==256+77) focus=!focus;
        else if (k==256+72 || k==256+80 || k=='W' || k=='S') {
            direction=(k==256+72 || k=='W') ? -1 : 1;
            if (focus) s.audio=(s.audio+AUDIO_COUNT+direction)%AUDIO_COUNT;
            else s.video=(s.video+VIDEO_COUNT+direction)%VIDEO_COUNT;
        } else if (k=='P' && s.video==VID_TANDY) s.mix=(s.mix+1)%MIX_COUNT;
        else if (k=='U') s.metric=!s.metric;
        else if (k=='O' && s.audio>AUD_NATIVE && s.audio<CARD_COUNT)
            s.layer=!s.layer;
        else if (k=='I' && s.audio==MIND_SCAPE) s.mmb=(s.mmb+1)%PORT_COUNT;
        else if (k=='I' && s.audio==GAME_BLASTER) s.cms=(s.cms+1)%PORT_COUNT;
        else if (k==13 || k=='R' || k=='T') {
            const char *args[ARG_COUNT];
            char path[_MAX_PATH];
            int result;
            warn=1;
            if (!supported(s.video)) {
                message="Unsupported video mode. Try color text.";
                continue;
            }
            setup_args(&s,k=='T',args);
            strcpy(path,directory);
            strcat(path,args[0]);
            if (access(path,0)) {
                message="Dashboard EXE missing. Keep the REV files together.";
                continue;
            }
            if (s.video==VID_TANDY || (k!='T' && (s.audio==MIND_SCAPE ||
                s.audio==GAME_BLASTER || s.audio==ULTRASOUND))) {
                const char *note="Tandy hardware required. Y to continue, any other key to cancel.";
                if (k!='T' && s.audio>=MIND_SCAPE && s.audio<=ULTRASOUND)
                    note=s.video==VID_TANDY ?
                        "Confirm Tandy and sound hardware at these ports. Y to start." :
                        "Confirm dedicated sound hardware at the shown ports. Y to start.";
                draw(&s,focus,note,1);
                if (read_key()!='Y') continue;
            }
            if (k==13 && (state!=CONFIG_OK || !setup_same(&s,&saved))) {
                if (setup_save(&s)!=CONFIG_OK) {
                    message="Cannot save REV88.CFG. Check the disk or press R to run once.";
                    continue;
                }
                saved=s;
                state=CONFIG_OK;
            }
            close_text();
            result=spawnv(P_WAIT,path,args);
            if (!result && k!='T') return 0;
            if (!open_text()) return 1;
            if (result<0) message="Cannot start dashboard. Check free DOS memory and EXE files.";
            else if (result) message="Dashboard could not start. Try another mode.";
            else {
                warn=0;
                message="Test ended. Enter to use this mode or select another.";
            }
        }
    }
    close_text();
    return 0;
}
