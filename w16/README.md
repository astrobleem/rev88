# REV/88 on ELKS

This is an 8086 Win16 NE application for real-mode ELKS with
[W16](https://github.com/astrobleem/elks-w16). Install W16 and its matching
Nano-X server, copy `revw16.exe` to a writable directory and run
`w16 revw16.exe` from there. W16 owns the display mode. See
[PLAY.TXT](PLAY.TXT) for the keys, save slots and a first run.

**PC speaker sound works automatically with the sound-enabled W16 runtime**
on an ELKS kernel providing the bounded `KIOCSNDSEQ` sequencer. No helper,
extra environment setting, or different launch command is required.
Older unmodified W16 v0.1.3 is silent; the game remains usable without
audio. Lean is the only runtime distributed with REV/88. See
[PLAY.TXT](PLAY.TXT) for the W16LEAN.TAR drop-in update.
The [optional earlier W16SFX broker branch](https://github.com/astrobleem/elks-w16/tree/rev88-26k-sfx)
and its native helper remain the advanced PSG/FM/26K route.

## Developer-only full-detail display experiment

The separate, non-distributed **W16P4** real-mode graphics experiment gives F7 the same
320×182 source resolution as DOS graphics. One EXE works on both hosts.
The graphics preview is silent. It leaves stock W16 installed.

1. For an onboard Tandy EX, SX or HX check the official
   [video RAM reservation](https://github.com/astrobleem/elks-w16#display-and-memory)
   before using graphics. The preview checks the BIOS and live 32 KiB
   reservation. A boot option by itself is insufficient.
2. Close other Nano-X sessions. As root, extract `W16P4.TAR` from `/`
   using `tar xf /path/W16P4.TAR` with the correct path. It installs
   `/bin/w16p4` and `/lib/w16p4/`. Keep this server and client together.
3. Change back to a writable game directory. Run `w16p4 revw16.exe`.
   Use `export MODE=EGA` for a 640×350 display or `export MODE=VGA`
   for 640×480 when overriding detection. Check the monitor first.
   Use ordinary `w16` for CGA. This preview targets IBM PC real mode.
   PCjr, PC-98 and 286 protected mode need their own host configurations.

For a source build use the matching elks-w16 graphics patch and follow
`docs/packed4.md` in that tree. The default preview uses the Small API
profile, the native file bank and a private socket. Other applications
may require the wider API set of the main W16 package.

## Try the bench

Press **F4**, **4** for the Blown Big Block, then **V** for CAR. **T**
stages at idle in first. Hold **S** and add **W** to spin the driven tire
against the front brakes. Compare TIRE with ROAD. Release **S** while
holding **W** to launch. Both clocks start on road motion. This
test needs simultaneous held keys because braking cancels the **F** latch.

**G** toggles traction control anywhere on the bench. Factory engines
start with TC off. Press **F7** to toggle the low rear three-quarter
view. [Bloodshot frames](../tools/PIPE.md) follow wheel motion. Watch
for idle puffs, exhaust flames and tire smoke. Grit moves with road
speed. **S** lights the stop lamp and unloads the rear at speed.
During LIFT the body rises on its suspension. During AIR the tires
leave the road. The suspension compresses again on landing. Very
short changes can fall between GDI repaints on slower systems. On CAR,
tap **1** until the weight reads DYNO. Press **T**, **F7** and hold **W**.
The tire and rollers turn together without a burnout. At high speeds
the animation slows the apparent rotation so you can see it. Use the
TIRE reading on CAR for the simulated speed.

## Build and check

On Linux, use Python 3.9+ and Open Watcom v2 with the 16-bit Windows
tools, including the resource compiler (wrc).
From the repo root run

```sh
export WATCOM=/path/to/watcom
sh w16/build.sh
sh w16/check.sh
```

Copy `build/w16/REVW16.EXE` as `revw16.exe`. The DOS build still uses
`python3 build.py`. The host checks use a C compiler and cmp.
They compare the two art layouts on 45 frames, exercise resource swaps
and rollback, simulate GDI at four display sizes and check sound and saves.
For an independent check with Wonderland's actual frame validator,
AdLib renderer and speaker mapping, point the tests at a checkout of
[Wonderland Pinball](https://github.com/astrobleem/wonderland-pinball/tree/main/windows).

```sh
WONDERLAND=/path/to/wonderland-pinball sh w16/check.sh
```

For the native 26K mapper, use an elks-w16 checkout at `6c35f22` on
`rev88-26k-sfx`. The following check calls the actual helper headers
with in-memory register sinks. It checks key-on counts, sustained FM,
noise activation and mixer restoration without accessing hardware.

```sh
W16SFX=/path/to/elks-w16 sh w16/check.sh
```

## How it works

* The engine, dyno, timing, presets and synthesis share portable C with DOS.
  The W16 window uses a 25 ms USER timer. Elapsed time drives the same
  60 Hz simulation, with a maximum catch-up of 15 steps after a stall.
  Long stalls can slow simulated time relative to a stopwatch.
* The original 320×200 packed panel stays in guest data. The display
  adapter queries GDI Escape 0x5744 with QUERYESCSUPPORT. On enhanced
  W16 it sends changed horizontal strips in groups of up to four source
  rows. The descriptor supplies the Win16 far pointer, pitch, extent and
  integer horizontal and vertical repeats. Nano-X handles clipping and
  native plane or bank writes. Scaling uses the actual screen dimensions.
  A rejected transfer forces a complete repaint with ordinary GDI.
* Stock W16 uses solid GDI rectangles and 16 recently drawn 16×8 tiles.
  The camera groups 2×2 pixels for a 160×91 image. The bottom instruments
  and main bench keep full resolution. The adapter tries to cache the upper
  88 camera rows in 7,040 bytes of global memory. It frees the block before
  garage I/O or exit. A failed allocation leaves the tile path in use.
* During F7 animation, completed strips or tiles give USER a chance to
  handle keys and timers. The adapter checks elapsed time after each band
  (60 ms budget) or stock tile group (80 ms). These are soft budgets.
  The next paint continues the same image while physics can advance.
  WM_PAINT, the bench and garage repaints run to completion.
* W16 shares the DOS wheel and suspension code. It uses 12 smoke maps
  and four hot exhaust frames. It rebuilds the clean picture under the
  haze in the one framebuffer. Leaving the garage redraws the bench
  from the engine state.
* [packart.py](packart.py) moves the dashboard sprites and tach patches
  into one Win16 RCDATA resource. A second holds the tire, hub and drum.
  The bench bank takes 13,606 bytes and the F7 bank takes 6,584 bytes.
  Only the active view's bank stays loaded. During animation, the guest
  loads one additional resource at a time for the background, rollers,
  tread, rim or exhaust. Keep the EXE available on disk. If a bank
  switch fails, the guest tries to reload the previous view and closes
  if neither bank is available.
* W16 uses its Win16 file API and the DOS .ENG codec. Existing builds get
  a verified backup during replacement because FAT lacks hard links.
  Version 1 and 2 builds load with TC off. When recalled, older vehicle
  results appear as LAST. DYNO records keep their BEST. The
  [shared save format](../README.md#save-and-load) supports nonstock
  final drives and engine layouts in version 4 and gearboxes in version 5.
  The 10-byte REV88.W16 stores units and mute separately on normal exit
  after a change. The DOS launcher configuration stays untouched.

## Reproduce the guest tests

Use Python 3.9+, mtools, qemu-system-i386 with a PC BIOS, the
[ELKS 0.9.2 FAT disk](https://github.com/ghaerr/elks/releases/download/v0.9.2/hd32-fat.img)
and [W16 v0.1.3](https://github.com/astrobleem/elks-w16/releases/download/v0.1.3/W16.TAR).
The script installs into a disposable image copy. It enables XMS, disables
unused disk probes, runs without a mouse or network, and batches key
presses and releases through QEMU's monitor. Use a fresh output directory
each time. Increase the waits on a slow host.

```sh
export ELKS_IMAGE=/path/to/hd32-fat.img
export W16_BUNDLE=/path/to/W16.TAR
W16_SAVE=1 W16_WAIT=12 python3 w16/smoke.py build/w16/REVW16.EXE build/qa-stock \
    f4 :6 4 :10 t :2 f7 :14 @pipe s-w:7200 @spin :11 @release f7 :10 \
    g u :1 f2 :7 1 :1 b b ret :6 @saved f3 :6 @load 1 :7 @bench

export W16_BUNDLE=/path/to/W16P4.TAR
W16_SAVE=1 W16_WAIT=8 python3 w16/smoke.py build/w16/REVW16.EXE build/qa-vga \
    f4 :2 4 :4 t :1 f7 :4 @pipe s-w:7200 @spin :5 @release f7 :5 \
    g u :1 f2 :4 1 :1 b b ret :5 @saved f3 :4 @load 1 :5 @bench
MODE=EGA W16_SAVE=1 W16_WAIT=8 python3 w16/smoke.py build/w16/REVW16.EXE build/qa-ega \
    f4 :2.5 4 :3 t :1 f7 :4 @pipe f7 :3 v :2 1 1 1 1 1 1 1 1 1 1 1 :4 @dyno \
    t f7 :4 @stand f :5 @roller e :5 @shift f :3 f7 :5 @back \
    g u :1 f2 :3 1 :1 b b ret :5 @saved f3 :3 @load 1 :5 @bench
```

The script checks for a clean exit and missing cold banks. W16_SAVE=1
also checks the slot 1 version, rolling sums, preference flags and
check byte, and copies both files back to the output directory. Inspect
the images for the named slot BB, metric units, the change of gear and
the absence of tire smoke on the rollers. W16_EXEC=1 releases the login
shell. See the conventional RAM test below to try a smaller memory map.

Use `W16_SAVE=6` for a customized bore or a completed quarter. This
checks the 53-byte record and its checksums. For the Twin Cam comparison
in the main README, leave enough time for 16 **simulated** seconds before
opening F2. Stock W16 can take substantially longer on a slow screen.

To compare the full-detail idle picture, run the following commands from
the repository root. The test reads the first frame of the portable
packed surface. It checks every physical repeat and color against the
QEMU screen, excluding the time-dependent puff and instruments.

```sh
cc -O2 -I. -DREV_W16 tests/film.c pipe.c motor.c track.c factory.c dyno.c -o build/filmsamp
(cd build && ./filmsamp sample)
python3 w16/checkshot.py build/PIPE.RAW build/qa-vga/pipe.ppm build/qa-ega/pipe.ppm
```

### F7 and garage check

The F7 preview ran on ELKS under QEMU. Stock W16 displayed the CGA
camera, acceleration and braking. The packed VGA run loaded FLIGHT 88,
reached LIFT and AIR, braked and returned to the bench. The guest exited
with status 0.

#### Earlier F7 measurements

The 86,376-byte executable ran on ELKS 0.9.2 under QEMU with a 486 CPU
and 4 MiB of RAM. Stock W16 v0.1.3 ran the grouped camera on VGA and CGA. W16P4
displayed full detail at 640×480 and 640×350. The static comparison
matched 260,608 VGA pixels and 190,080 EGA pixels. The road run showed
SPIN at 0 mph. The unloaded run showed moving rollers, exhaust and no
tire smoke. The guest saved and recalled a Blown Big Block, returned code 0
and freed all four segments (102,016 bytes). A single 14,696-byte art
resource was live during use, in addition to those segments.
In a separate run the guest mounted a 720 KiB FAT12 transfer disk, copied
the EXE, unpacked W16P4 with ELKS tar and ran F7. The installed files
matched the originals. A build saved with W16P4 also loaded on stock W16.
These are emulator results. Actual paint time depends on hardware,
available RAM and how much of the image moves.

### Original stock results (before the sound update)

QEMU 10.0.13 with an emulated 486, 4 MiB and a standard VGA adapter ran
the 51,574-byte EXE with W16's VGA (640x480), EGA (640x350) and CGA
(640x200 monochrome) server modes. Each run returned code 0 and W16
reported all four guest segments freed.

A separate launch, Esc, restart and recall kept km/h, mute and the
saved best. The DOS-format reader compiled on the host read the W16
slot back as DOT, 575 Nm, 10 PSI and 1400 kg. The strict W16 host
loader at `5eafbc3` also accepted the imports.

### Conventional RAM

On a tight system try `exec w16p4 revw16.exe` from a fresh login to free
the shell's RAM. This replaces the shell. Exiting the bench ends that
login session. Leave the EXE accessible throughout play. If the garage
shows DISK ERROR, check the working directory, disk space and the W16
log for an unavailable native file bank.

The optional test below uses GNU as and ld with i386 support. It boots
a temporary read-only floppy before the disposable ELKS PC hard disk.
[memtest.s](memtest.s) lowers the BIOS base-memory report and continues
booting the unmodified hard disk boot sector. The test reads the guest's
`meminfo -mf` and checks its actual upper address. It sets XMS off,
disables the message buffer and uses the minimal kernel settings listed
in that disk's boot file (`task=6 buf=8 cache=4 file=20 inode=24 heap=15000`).
These settings are for a disposable guest. Keep the test floppy separate
from real installations.

```sh
export W16_BUNDLE=/path/to/W16P4.TAR
for ram in 608 600
do
    W16_RAM_KB=$ram W16_EXEC=1 W16_SAVE=1 W16_WAIT=9 \
        python3 w16/smoke.py build/w16/REVW16.EXE "build/qa-$ram" \
        f4 :3 4 :4 t :1 f7 :5 @pipe s-w:7000 @spin :5 @release f7 :5 \
        g u :1 f2 :4 1 :1 b b ret :5 @saved f3 :4 @load 1 :5 @bench
done
```

Both caps passed the F7, pedal, garage, preference and exit checks with
the VGA server. The 600 KiB test leaves an additional 8 KiB margin.
A boot option alone did not enforce a 608 KiB ceiling on this PC image.
These checks cannot qualify a Tandy BIOS or its video RAM reservation.
Follow [W16 display and memory](https://github.com/astrobleem/elks-w16#display-and-memory)
before starting the onboard Tandy server.

## W16SFX audio adapter

The helper-free PC speaker endpoint in the updated W16 runtime uses the
existing kernel sequencer with short bounded events. The application
tries a temporarily unavailable installed route at most three additional
times automatically; a missing module/export is not polled. O retries
manually. The older advanced-chip adapter follows Wonderland's PINBALL.C, SFXWIRE.H, SFXPLAY.H and
SFXALT.H. The initial host patch was used as a protocol reference only.
The optional advanced W16 branch above includes the typed broker and helper
source; only these advanced routes require the separately guarded worker. In real mode,
install the matching helper at `/lib/w16/w16snd` and set `W16_SFX=tandy`,
`adlib`, `speaker` or `26k` for the appropriate idle device. On PC-98 use
the branch’s matched PC-98 Nano-X server and `W16_SFX=26k`. See its
build guide for the compact boot profile. No separate audio file is required: the game synthesizes engine sound in real time.

* [audio.c](audio.c) resolves `Acquire`, `Frame` and `Release` by name on
  an existing W16SFX module. No static SOUND or W16SFX import is required.
  If any export is missing, the route is busy or a write fails, the bench
  keeps running silently. O retries an absent connection. A failed write
  ends the lease; the bounded retry policy above can recover a temporary failure.
* [frame.c](frame.c) has no Windows calls. The Tandy route reads the
  libtandy register shadow. The PC speaker uses a single exhaust voice
  and borrows brief slices for whine. The two FM routes have their own
  three-tone arrangement. At idle, adjacent partials suggest a bank
  pitch below the wire format's 109 Hz tone floor.
* On the PC-98 26K, the three YM2203 FM voices carry the low bank,
  collector and compressor or intake. SSG noise covers the starter,
  shifts, pops, induction and valve. Cuts attenuate the operators while
  keeping them keyed. The AdLib helper has decaying effect patches,
  so the guest briefly rests one voice at a time in rotation to renew
  them while the other two sustain the note.
* Only one route is active. Twin PSG, simultaneous speaker mixing and
  Sound Blaster PCM remain DOS features. The guest never touches ports,
  interrupts or the hardware timer.
* A static packet in guest DGROUP holds eleven 16-bit words, 22 bytes
  total. The guest validates every packet, uses cue 1 for the running
  stream with six ticks, and cue 0 with all four voices attenuated for
  a one-tick mute. There is at most one active frame per 25 ms, with no
  queue or replay. The first frame and a restart after silence trigger
  a new attack. After a gap, the guest reattacks at 60 ms, or 200 ms
  for 26K. The latter leaves margin before the helper's 300 ms watchdog
  while avoiding costly patch reloads during short repaints.
* Mute, engine stop, focus loss, garage entry and shutdown send silence
  when active. Shutdown also releases the lease. Explicit silence can
  bypass the active-frame rate limit. The helper must independently
  silence the device on timeout or lost ownership.

### Earlier PC-98 result (before the sound update)

The combined faster renderer and 26K route were tested in DOSBox-X
PC-9801 real-mode ELKS, with 640×400×16 Nano-X and XMS off. Throttle,
redline, mute, resume and Esc all worked. Captured engine audio was
silent while muted and after exit. The helper received 848 frames with
zero write failures or watchdog expiries. W16 returned code 0.
Physical PC-98 testing is not claimed.

### Silent probe results

[tests/w16probe.c](../tests/w16probe.c) contains build commands for a
**test-only silent DLL**. Build it with SET_ROUTE 1, 2, 3 or 4 and run each
test in an isolated directory. Never install this DLL as a sound driver.

```sh
W16_PROBE=build/w16sfx.dll python3 w16/smoke.py build/w16/REVW16.EXE \
    build/qa-probe1 f :3 m :0.7 @mute m :1 e :3 e :3 @shift
```

With W16P4 and the F7 build, a 32-second run of the silent Tandy PSG
probe covered throttle, shifting, mute, resume and both camera transitions.
All 734 active packets passed validation. The guest sent silence, released
the broker and exited cleanly. There were 91 gaps of at least 60 ms between
active frames, with a longest gap of 120 ms. Test continuous sound with the
actual broker and helper before relying on it during camera repaints.

An earlier 53,580-byte EXE ran under stock W16 in QEMU VGA, recalled
the Big Block's best from a named slot and exited with code 0. Separate
runs with the probe lasted 12–15 seconds. Gaps measure consecutive
active packets, excluding deliberate silence.

| Emulated return from Acquire | Active | Register changes | Longest gap | Gaps >=60 ms | Invalid |
| --- | ---: | ---: | ---: | ---: | ---: |
| Tandy PSG | 439 | 410 | 60 ms | 1 | 0 |
| AdLib FM | 326 | 299 | 70 ms | 3 | 0 |
| PC speaker | 379 | 339 | 60 ms | 1 | 0 |
| PC-98 26K | 392 | 347 | 50 ms | 0 | 0 |

Each run ended with silence, a release and code 0. Speaker shifts
and hard cuts produce extra rests. The probe checks Win16 calls and
packet delivery up to the DLL boundary. It cannot measure native pipe
pressure, helper watchdog behavior, device timing or audible output.

The host tests also exercised all eight presets, three simulated minutes
per device, clock wrap, hard cuts, a 500 ms stall, mute, missing exports,
a busy device and a failed frame. The optional Wonderland check used
revision `bbfaf1b`. These are deterministic software checks.

### 26K listening check

A separate software render sent the Blown Big Block through the 26K
helper mapping at `6c35f22` into ymfm. The number of FM key-ons fell
from 36 to 3 in 13 seconds, one per channel. Initial setup took 115
register writes. No subsequent frame took 30 or more. Real PC-98
timing still needs hardware testing.

To repeat the input sequence, load preset 4 and run 780 motor ticks
numbered from zero. Hold GAS on ticks 78–99, 138–215 and 264–564.
Shift up on 252, 430 and 540, select neutral on 590 and switch off on
740. Sample the broker after each even tick at 30 frames per second.

### Qualification still needed on the development host

1. Use a matching W16SFX host and native helper. Verify silence and
   clean exit with the broker disabled first. Select the correct
   device with W16_SFX before starting the broker build. This variable
   cannot enable sound in stock W16.
2. Start at low volume. Check exclusive ownership, crank, idle and a
   three-minute sustained run on each available device. Confirm that
   repeated identical states renew the watchdog without restarting
   the note. Measure actual refresh gaps against helper expiry.
3. Try F4, 4, T, F, then E twice. Listen through hard and soft limiting,
   shifts, throttle lift and F7 redraws. Check for dropouts and stuck
   notes during a repaint. Confirm that a slow reader cannot block input
   or replay stale revs.
4. Check M, Enter, focus changes, F2, Esc, Alt+F4 and a second launch.
   Verify actual silence even if the mute arrives while the helper is
   busy. Exercise pipe failure, EOF and watchdog expiry separately.
   Confirm cleanup before testing O after a failed connection.
5. Record the machine, server, free conventional RAM, host/helper builds,
   device, longest active gap, drops and exit behavior. The physical
   Tandy and CompuADD remain untested for REV/88 under W16.
