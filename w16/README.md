# REV/88 on ELKS

This is an 8086 Win16 NE application for real-mode ELKS with
[W16](https://github.com/astrobleem/elks-w16). Install W16 and its matching
Nano-X server, copy `revw16.exe` to a writable directory and run
`w16 revw16.exe` from there. W16 owns the display mode. See
[PLAY.TXT](PLAY.TXT) for the keys, save slots and a first run.

**The public W16 v0.1.3 release is silent.** Expect `NO AUDIO` unless the
[optional W16SFX broker branch](https://github.com/astrobleem/elks-w16/tree/rev88-26k-sfx)
and its native helper are available. No W16 source
changes are needed for the bench, timing, tuning or garage.

## Build and check

On Linux, use Python 3 and Open Watcom v2 with the 16-bit Windows tools.
From the repo root run

```sh
export WATCOM=/path/to/watcom
sh w16/build.sh
sh w16/check.sh
```

Copy `build/w16/REVW16.EXE` as `revw16.exe`. The DOS build still uses
`python3 build.py`. A host C compiler runs the storage and sound tests.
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

* The DOS motor, dyno, track, presets and synthesis stay in portable C.
  The W16 window uses a 25 ms USER timer. Elapsed time drives the same
  60 Hz simulation, with a maximum catch-up of 15 steps after a stall.
  Long stalls can slow simulated time relative to a stopwatch.
* The original 320x200 packed panel lives in memory. The display scales
  changed runs to GDI rectangles. A cache of 64 recent 16x8 tiles avoids
  most repeated drawing without a second framebuffer or the DIB overlay.
  Leaving a garage dialog redraws the panel from the engine state.
* W16 uses its Win16 file API and the DOS .ENG codec. Existing builds get
  a verified backup during replacement because FAT lacks hard links.
  The 10-byte REV88.W16 stores units and mute separately on normal exit
  after a change. The DOS launcher configuration stays untouched.

## Reproduce the guest tests

Use Python 3.9+, mtools, qemu-system-i386 with a PC BIOS, the
[ELKS 0.9.2 FAT disk](https://github.com/ghaerr/elks/releases/download/v0.9.2/hd32-fat.img)
and [W16 v0.1.3](https://github.com/astrobleem/elks-w16/releases/download/v0.1.3/W16.TAR).
The script uses a disposable image copy, enables XMS and disables the
mouse and network devices. Use a fresh output directory each time.

```sh
export ELKS_IMAGE=/path/to/hd32-fat.img
export W16_BUNDLE=/path/to/W16.TAR
for mode in VGA EGA CGA
do
    MODE=$mode python3 w16/smoke.py build/w16/REVW16.EXE build/qa-$mode \
        f4 :1.3 @factory 4 :1 a :1 t f :3.7 @run e :1 @shift m u \
        f2 :1 @garage 1 d o t ret :1.2 @saved f3 :1.3 @load 1 :1 @recall
done
```

Check the captures for the Big Block in second, the named slot DOT and
the recalled best time. The script checks for nonblank screens and an
exit code of zero after Alt+F4. Allow longer waits on slower hosts.

### Original stock results (before the sound update)

QEMU 10.0.13 with an emulated 486, 4 MiB and a standard VGA adapter ran
the 51,574-byte EXE with W16's VGA (640x480), EGA (640x350) and CGA
(640x200 monochrome) server modes. Each run returned code 0 and W16
reported all four guest segments freed. The Blown Big Block at 1400 kg
reached 60 MPH in 149 steps (2.48 s) with the throttle latched.

A separate launch, Esc, restart and recall kept km/h, mute and the
saved best. The DOS-format reader compiled on the host read the W16
slot back as DOT, 575 Nm, 10 PSI, 1400 kg and 149 ticks. The strict
W16 host loader at `5eafbc3` also accepted the imports. The four DOS
executables rebuilt byte for byte against the preceding DOS setup release.

### Conventional RAM

An additional QEMU test with XMS off and 8 KiB of disk buffers ran out
of RAM at load with the regular shell still resident. From a login shell,
`exec w16 revw16.exe` frees the shell's memory. This replaces the shell,
so exiting the bench ends that login session.

With `mem=608`, `xms=off`, `dmesg=0` and `buf=8` requested in the disposable
boot options, the exec launch reached the running dashboard, staged a
pull, opened F2 and returned to the login prompt with code 0 via Alt+F4.
Full repaints took several seconds in this configuration. This test used
the VGA server. It does not verify the Tandy BIOS or video RAM reservation.
See [W16 display and memory](https://github.com/astrobleem/elks-w16#display-and-memory)
before using the onboard Tandy server.

## Experimental W16SFX adapter

The interface follows Wonderland's PINBALL.C, SFXWIRE.H, SFXPLAY.H and
SFXALT.H. The initial host patch was used as a protocol reference only.
Neither it nor a native helper is part of this distribution. The optional
W16 branch above includes the typed broker and helper source. In real mode,
install the matching helper at `/lib/w16/w16snd` and set `W16_SFX=tandy`,
`adlib`, `speaker` or `26k` for the appropriate idle device. On PC-98 use
the branch’s matched PC-98 Nano-X server and `W16_SFX=26k`; see its
build guide for the compact boot profile. No audio is bundled with REV/88.

* [audio.c](audio.c) resolves `Acquire`, `Frame` and `Release` by name on
  an existing W16SFX module. No static SOUND or W16SFX import is required.
  If any export is missing, the route is busy or a write fails, the bench
  keeps running silently. O retries an absent connection. A failed write
  ends the lease without a retry loop.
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
redline, mute, resume and Esc all worked; actual captured engine audio
was silent while muted and after exit. The helper received 848 frames,
with zero write failures or watchdog expiries; W16 returned code 0.
Physical PC-98 testing is not claimed.

### Silent probe results

[tests/w16probe.c](../tests/w16probe.c) contains build commands for a
**test-only silent DLL**. Build it with SET_ROUTE 1, 2, 3 or 4 and run each
test in an isolated directory. Never install this DLL as a sound driver.

```sh
W16_PROBE=build/w16sfx.dll python3 w16/smoke.py build/w16/REVW16.EXE \
    build/qa-probe1 f :3 m :0.7 @mute m :1 e :3 e :3 @shift
```

The updated 53,580-byte EXE ran under stock W16 in QEMU VGA, recalled
the 1400 kg Big Block's 2.48 s best from a named slot, and exited with
code 0. Separate runs with the probe lasted 12–15 seconds. Gaps measure
consecutive active packets, excluding deliberate silence.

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
   shifts, throttle lift and Oval passes. Check for dropouts and stuck
   notes during a repaint. Confirm that a slow reader cannot block input
   or replay stale revs.
4. Check M, Enter, focus changes, F2, Esc, Alt+F4 and a second launch.
   Verify actual silence even if the mute arrives while the helper is
   busy. Exercise pipe failure, EOF and watchdog expiry separately.
   Confirm cleanup before testing O after a failed connection.
5. Record the machine, server, free conventional RAM, host/helper builds,
   device, longest active gap, drops and exit behavior. The physical
   Tandy and CompuADD remain untested for REV/88 under W16.
