#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lt_tick_dos.h"
#include "lt_keys_dos.h"
#include "builds.h"
#include "sb.h"
#include <bios.h>
#include <i86.h>
#ifdef PC_GRAPHICS
#include "pcgfx.h"
#endif

static Motor live;
static volatile unsigned frame;
static volatile int quit, request, pipe_view;
static int demo, native_quiet;

/* IRQ1 records short taps and suppresses typematic repeats. The Tandy
   1000's cursor keys differ from the PC keypad and the AT gray arrows. */
static int read_keys(void)
{
    ltkb_state k;
    static int repeat[14];
    int i, keys = 0;
    ltkb_poll(&k);
#define PRESS(x) LTKB_BIT(k.pressed, x)
#define HELD(x) (LTKB_BIT(k.held, x) || PRESS(x))
    if (!demo && (PRESS(0x3c) || PRESS(0x3d) || PRESS(0x3e))) {
        request = PRESS(0x3c) ? SAVE_BUILD : PRESS(0x3d) ? LOAD_BUILD : FACTORY;
        memset(repeat, 0, sizeof(repeat));
        return 0;
    }
    if (!demo && PRESS(0x41)) pipe_view^=1; /* F7 */
    if (PRESS(0x0f) || PRESS(0x2f)) pipe_view=0;
    /* Skip the repeat loop on ordinary pulls. Scans 02h..0Dh cover
       1 through =, and 2Ch..2Dh cover Z and X. A new press always
       restarts its delay even if the previous release was skipped. */
    if (((k.held[0] | k.pressed[0]) & 0xfc) ||
        ((k.held[1] | k.pressed[1]) & 0x3f) ||
        ((k.held[5] | k.pressed[5]) & 0x30)) {
        for (i = 0; i < 14; ++i) {
            int scan = i < 12 ? i + 2 : 0x2c + i - 12;
            if (!HELD(scan)) repeat[i] = 0;
            else if (PRESS(scan) || !repeat[i]) {
                pipe_view=0;
                motor_tune(&live, i);
                repeat[i] = PRESS(scan) ? 21 : 4;
            } else --repeat[i];
        }
    }
    if (card_type && PRESS(0x18)) live.card = (live.card+1)%3; /* O */
    if (PRESS(0x16)) live.metric ^= 1;  /* U */
    if (PRESS(0x0f)) live.page=(live.page+1)%3; /* Tab */
    if (PRESS(0x2f)) live.page=live.page==VEHICLE ? 0 : VEHICLE; /* V */
    if (PRESS(0x14)) motor_stage(&live); /* T */
    if (PRESS(0x22)) motor_grip(&live,live.grip==TRACTION ? STREET : TRACTION); /* G */
    if (PRESS(0x17)) motor_tune(&live,14); /* I */
    if (PRESS(0x23)) { motor_config_next(&live); pipe_view=0; } /* H */
    if (PRESS(0x21)) keys |= HOLD;
    if (PRESS(0x26)) keys |= HARD_SOFT;
    if (PRESS(0x30)) keys |= POPS;
    if (HELD(1)) quit = 1;
    if (HELD(0x11) || HELD(0x48) || HELD(0x29)) keys |= GAS;
    if (HELD(0x1f) || HELD(0x50) || HELD(0x4a)) keys |= BRAKE;
    if (HELD(0x39)) keys |= CLUTCH;
    if (PRESS(0x10) || PRESS(0x4b) || PRESS(0x2b)) keys |= SHIFT_DN;
    if (PRESS(0x12) || PRESS(0x4d) || PRESS(0x4e)) keys |= SHIFT_UP;
    if (PRESS(0x1c)) keys |= IGNITE;
    if (PRESS(0x2e)) keys |= SWAP;
    if (PRESS(0x32)) keys |= MUTE;
    if (PRESS(0x13)) keys |= RESET;
    if (PRESS(0x31)) keys |= NEUTRAL;
#ifndef PC_ONLY
    if (PRESS(0x19)) keys |= MIX;
#endif
    return keys;
}

static void tick(void *unused)
{
    int keys;
    (void)unused;
    if (request) return;
    keys = read_keys();
    if (request) return;
    if (demo) {
        if (live.ticks >= DEMO_END) quit = 1;
        keys = demo_keys(live.ticks) | (keys & (MIX | MUTE));
    }
    motor_step(&live, keys);
    if (card_type) card_play(&live);
    /* Silence native outputs once when switching to the card alone. */
    if (live.card==1) {
        if (!native_quiet) {
            int muted=live.muted;
            live.muted=1;
            voice(&live);
            live.muted=muted;
            native_quiet=1;
        }
    } else {
        voice(&live);
        native_quiet=0;
    }
    ++frame;
}

/* Keep the 8088 small-model code segment free for the simulation.
   These exit diagnostics only need unsigned decimal and 3-digit hex. */
static void report(const char *text, unsigned long value)
{
    char buf[12];
    fputs(text,stdout);
    fputs(ultoa(value,buf,10),stdout);
}

static void report_port(const char *text, unsigned port)
{
    static const char hex[]="0123456789ABCDEF";
    fputs(text,stdout);
    putchar(hex[(port>>8)&15]);
    putchar(hex[(port>>4)&15]);
    putchar(hex[port&15]);
    puts("h.");
}

int main(int argc, char **argv)
{
    Motor snapshot;
    unsigned last = 0, frames = 0;
    unsigned long late = 0;
    unsigned since = 0, port = 0;
    int notice = 0, pipe;
    int ok, i, option = 0, sound = 0, active = 0, metric = 0;
    int test=0, muted=0, layer=0, mix=0;
    for (i=1; i<argc; ++i) {
        if (stricmp(argv[i], "/demo") == 0) demo = 1;
        else if (!sound && card_option(argv[i],&sound,&port)) continue;
        else if (!stricmp(argv[i], "/kmh")) metric = 1;
        else if (!stricmp(argv[i], "/mute")) muted = 1;
        else if (!stricmp(argv[i], "/layer")) layer = 1;
        else if (!stricmp(argv[i], "/test")) test = 1;
#ifdef PC_GRAPHICS
        else if (!stricmp(argv[i], "/cga")) option = CGA;
        else if (!stricmp(argv[i], "/ega")) option = EGA;
        else if (!stricmp(argv[i], "/vga")) option = VGA;
        else if (!stricmp(argv[i], "/vga60")) option = VGA60;
#elif !defined(PC_ONLY)
        else if (stricmp(argv[i], "/twin") == 0) option = 1;
        else if (!stricmp(argv[i], "/psg")) mix=1;
        else if (!stricmp(argv[i], "/speaker")) mix=2;
#endif
        else {
#ifdef PC_GRAPHICS
            puts("REVGA [/CGA | /EGA | /VGA60 | /VGA] [/TEST] [/DEMO]");
            puts("  /VGA60  640x480 at 60 Hz (default on VGA)");
            puts("  /VGA    Original 320x200 at about 70 Hz");
#elif defined(PC_ONLY)
            puts("REVPC [/DEMO]  - color text and PC speaker");
#else
            puts("REV [/DEMO] [/TWIN]  - Tandy mode 9 and PSG at C0h");
            puts("/TWIN requires a second PSG enabled on PicoMEM at 2C0h.");
            puts("  /PSG or /SPEAKER selects a single native output.");
#endif
            puts("  /TEST   Show the panel briefly and return to DOS.");
            puts("  /MUTE   Start muted. M toggles sound.");
            puts("  /LAYER  Mix the selected card with native sound.");
            puts("  /KMH   Start in km/h. U switches units.");
            puts("  /SB386  PCM engine on a 386+ with Sound Blaster 2.0+.");
            puts("  /SB    Sound Blaster FM and digital effects via BLASTER.");
            puts("  Choose one sound card. O cycles the output while running.");
            puts("  /FM    AdLib-compatible FM only.");
            puts("  /MMB   Mindscape at 300h. Also /MMB:220, :2F0, :310, :320.");
            puts("  /CMS   Game Blaster at 220h. Also /CMS:210, :230, :240, :250.");
            puts("  /GUS   Gravis UltraSound GF1 via ULTRASND. Uses card RAM.");
            puts("Use /MMB and /CMS only at the actual device base. No detection.");
            return 1;
        }
    }
    if (!panel_open(option)) {
        puts("REV 88   Required video mode unavailable. Check the README.");
#ifdef PC_GRAPHICS
        puts("Try REVPC for 80x25 color text.");
#endif
        return 1;
    }
    motor_init(&live);
    live.metric=metric;
    live.mix=mix;
    live.muted=muted;
    /* A dark monitor must not require a blind keypress to get back to
       DOS. Leave the BIOS clock and keyboard in charge during the test. */
    if (test) {
        motor_measure(&live);
        panel_draw(&live);
        garage_notice("VIDEO TEST   ANY KEY TO EXIT");
        for (i=0;i<60;i++) {
            if (_bios_keybrd(_KEYBRD_READY)) {
                _bios_keybrd(_KEYBRD_READ);
                break;
            }
            delay(100);
        }
        panel_close();
        puts("Video test ended. If the screen was blank, try REVPC.");
        return 0;
    }
    card_open(sound,port);
    live.card=card_type ? (layer ? 2 : 1) : 0;
#ifndef PC_ONLY
    if (card_type && option) live.card=2;
#endif
    for (;;) {
        card_resume();
        native_quiet=1;
        active=card_type;
        motor_measure(&live);
        panel_draw(&live);
        pipe=0;
        if (ltkb_open(0) != LTKB_OK) {
            ok = 0;
            break;
        }
        if (lttk_open(LTTK_DIVISOR_60HZ, tick, 0) != LTTK_OK) {
            (void)ltkb_close();
            ok = 0;
            break;
        }
        lttk_run(1);
        while (!quit && !request && !lttk_faults()) {
            if (last != frame) {
                /* Hold updates only for the snapshot, never for drawing. */
                lttk_defer(1);
                snapshot = live;
                last = frame;
                pipe = pipe_view;
                lttk_defer(0);
                if (pipe) {
                    if (notice) garage_notice(NULL);
                    notice=0;
                    pipe_draw(&snapshot);
                } else {
                    motor_measure(&snapshot);
                    panel_draw(&snapshot);
                }
                ++frames;
                if (notice && (unsigned)(last-since) >= 120) {
                    garage_notice(NULL);
                    notice = 0;
                }
            }
        }
        lttk_run(0);
        late += lttk_late();
        ok = !lttk_faults();
        if (lttk_close() != LTTK_OK) ok = 0;
        if (ltkb_close() != LTKB_OK) ok = 0;
        active=card_type;
        if (!card_suspend()) ok = 0;
        if (!ok || quit || !request) break;

        /* Restore normal BIOS keyboard and timer services before any
           disk operations. No changes to live state from the IRQ here. */
        snapshot = live;
        snapshot.muted = 1;
        voice(&snapshot);
        if (notice) garage_notice(NULL);
        /* On a slow repaint the requested view can already have
           changed again. Reclaim the shared garage buffer according
           to the frame actually drawn before opening the menu. */
        pipe_view=0;
        if (pipe) {
            motor_measure(&live);
            panel_draw(&live);
        }
        garage(&live, request);
        request = 0;
        since = frame;
        notice = 1;
    }
    if (!card_suspend()) ok = 0;
    card_close();
    panel_close();
    if (sound) {
        if (sound==ULTRASOUND) puts(active ? "Gravis UltraSound GF1 active." :
            "GUS unavailable. Check ULTRASND and card RAM. Used native sound.");
        else if (active==MIND_SCAPE) report_port("Mindscape Music Board at ",port);
        else if (active==GAME_BLASTER) report_port("CMS / Game Blaster at ",port);
        else if (!active) puts("OPL not detected. Used native sound.");
        else if (active==FM_ONLY) puts("FM only. Digital effects inactive.");
        else if (active==SB386) {
            report("SB386 12500 Hz PCM   blocks ",card_samples());
            report("  underruns ",card_underruns());
            putchar('\n');
        }
        else if (demo) {
            report("Sound Blaster FM + 8-bit DSP   samples ",card_samples());
            putchar('\n');
        }
        else puts("Sound Blaster FM + 8-bit DSP active.");
    }
    if (demo) {
        report("REV 88   ticks ",frame);
        report("  frames ",frames);
        report("  late ",late);
        report("  restored ",ok);
        putchar('\n');
    }
    if (!ok) puts("REV 88   Timer, keyboard or audio service error.");
    return !ok;
}
