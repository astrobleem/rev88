#include <stdio.h>
#include <string.h>
#include "lt_tick_dos.h"
#include "lt_keys_dos.h"
#include "builds.h"

static Motor live;
static volatile unsigned frame;
static volatile int quit, request;
static int demo;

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
    /* Repeat tuning controls at a fixed rate, independently of BIOS
       typematic. Taps take one step. The five pairs run from 1 to 0. */
    for (i = 0; i < 14; ++i) {
        int scan = i < 12 ? i + 2 : 0x2c + i - 12;
        if (!HELD(scan)) repeat[i] = 0;
        else if (PRESS(scan) || !repeat[i]) {
            motor_tune(&live, i);
            repeat[i] = PRESS(scan) ? 21 : 4;
        } else --repeat[i];
    }
    if (PRESS(0x0f)) live.page ^= 1;     /* Tab */
    if (PRESS(0x17)) motor_tune(&live,14); /* I */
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
    voice(&live);
    ++frame;
}

int main(int argc, char **argv)
{
    Motor snapshot;
    unsigned last = 0, frames = 0;
    unsigned long late = 0;
    unsigned since = 0;
    int notice = 0;
    int ok, i, twin = 0;
    for (i=1; i<argc; ++i) {
        if (stricmp(argv[i], "/demo") == 0) demo = 1;
#ifndef PC_ONLY
        else if (stricmp(argv[i], "/twin") == 0) twin = 1;
#endif
        else {
#ifdef PC_ONLY
            puts("REVPC [/DEMO]  - color text and PC speaker");
#else
            puts("REV [/DEMO] [/TWIN]  - Tandy mode 9 and PSG at C0h");
            puts("/TWIN requires a second PSG enabled on PicoMEM at 2C0h.");
#endif
            return 1;
        }
    }
    if (!panel_open(twin)) {
        puts("REV 88   Required video mode unavailable. Check the README.");
        return 1;
    }
    motor_init(&live);
    motor_measure(&live);
    panel_draw(&live);
    for (;;) {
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
                lttk_defer(0);
                motor_measure(&snapshot);
                panel_draw(&snapshot);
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
        if (!ok || quit || !request) break;

        /* Restore normal BIOS keyboard and timer services before any
           disk operations. No changes to live state from the IRQ here. */
        snapshot = live;
        snapshot.muted = 1;
        voice(&snapshot);
        if (notice) garage_notice(NULL);
        garage(&live, request);
        request = 0;
        since = frame;
        notice = 1;
    }
    panel_close();
    if (demo)
        printf("REV 88   ticks %u  frames %u  late %lu  restored %d\n",
               frame, frames, late, ok);
    if (!ok) puts("REV 88   Timer or keyboard service error.");
    return !ok;
}
