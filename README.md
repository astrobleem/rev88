# REV/88

A real-mode DOS engine bench for the Tandy 1000 and color PCs. See
[the DOS quick start](README.TXT) for key bindings and the dyno legend.
Each dashboard includes its own instruments and eight factory builds.
The simulation uses integer arithmetic and synthesized engine sounds.

## Start with REV88

Keep the four updated EXEs together and type `REV88` at a DOS color
text prompt. The setup menu opens every time, with your last choices
highlighted. First run defaults to 80×25 color text and PC speaker.

| In setup | Action |
| --- | --- |
| **Tab** or **← / →** | Switch between video and sound |
| **↑ / ↓** or **W / S** | Select an option |
| **U** | Choose startup units |
| **P** | Cycle the native Tandy mix, including Twin PSG |
| **T** | Test video silently and return after about six seconds or any key |
| **Enter** | Save the choices and start |
| **R** | Run once without saving, including from a write-protected disk |
| **Esc** | Quit without saving |

The menu shows the exact command it will run. Unsupported EGA and VGA
modes are dimmed and blocked. Check the monitor's supported timings
before testing. If the picture goes black during a test, wait for the
menu and choose color text. Tandy requires **Y** to confirm compatible
hardware. Twin PSG requires a second chip at 2C0h. For Sound Blaster
the menu reads the DOS `BLASTER` variable and shows the configured
base, IRQ and DMA or a fallback warning. No optional card is probed
during setup or a video test.

`REV88.CFG` lives in the current DOS directory alongside the garage.
It stores only startup choices. Changes during a run leave it alone.
Missing or invalid settings fall back to text and PC speaker. Saves
verify a temporary file before replacing the old settings. If a disk
error leaves `REV88.TMP` or `REV88.OLD`, back up the files and move
them aside before saving again. The latter contains the previous
settings during replacement.

## Direct start

These three dashboards can still run standalone. Their commands bypass
the launcher and ignore `REV88.CFG`.

| DOS command | Display | Default sound |
| --- | --- | --- |
| `REV` | Tandy 1000 mode 9 | PSG at C0h and PC speaker |
| `REVGA` | Color CGA, EGA or VGA, automatically selected | PC speaker |
| `REVPC` | 80x25 color text | PC speaker |

Try `REVGA /SB`, press **F4** then **4** for the Blown Big Block, tap
**F** to latch the throttle and **E** to shift up. **U** switches the
speedometer between MPH and km/h. Add `/KMH` to start in metric.
Only run `REV` on a compatible Tandy. Only add `/TWIN` with a working
second PSG at 2C0h.

## VGA monitor compatibility

On a VGA card, `REVGA` now defaults to standard BIOS mode 12h,
**640×480 at approximately 60 Hz**. Run `REVGA /VGA60 /TEST` for a
silent check. The dashboard appears for a few seconds and then restores
the DOS display automatically. Press any key to end the test early.
If the picture looks good, run `REVGA /VGA60` or `REVGA /VGA60 /SB`.

Use `REVGA /VGA` for the original, faster 320×200 mode 13h. VGA cards
usually scan it as 400 lines at about 70 Hz. `/CGA` and `/EGA` still
select their original modes and can produce the same 70 Hz timing on
a VGA card. REVGA can detect the adapter but cannot tell whether a
monitor or converter accepts the signal. Check the supported timings
before trying a mode. If normal DOS color text works, `REVPC` offers
the same engine, timing, audio and garage controls in text mode.

## Sound cards

Add `/FM` for AdLib-compatible FM at 388h or `/SB` for FM plus Sound
Blaster digital effects. These options work with all three dashboards.
Digital sound requires an initialized card with a matching DOS
`BLASTER` environment variable, for example `SET BLASTER=A220 I7 D1 T6`
on a card using that address, IRQ and 8-bit DMA channel. Supported bases
are 210h through 280h in steps of 10h, IRQ 5 or 7 and DMA 1 or 3.
Use dedicated resources. Check for hard disk and printer conflicts on
XT-class systems. Use `/FM` if unsure.

Without valid settings or a responding DSP, `/SB` keeps FM alone.
Without an OPL the bench uses the default hardware for the executable.
The unmodified commands in the table skip sound card probing.

**O** cycles card alone, card layered with the native mix, and native
alone. Add `/LAYER` to `/SB` or `/FM` to start layered. `REV /TWIN /SB`
starts layered automatically. On a Tandy, **P** switches the native mix
between PSG plus speaker, PSG alone (`/PSG`) and speaker alone
(`/SPEAKER`). **M** mutes everything. Use `/MUTE` to start muted.
All three dashboards support `/TEST` for a silent video check.

## Compare two launches

1. Press **F4**, **4** for the Blown Big Block, then **V** for the car panel.
2. Press **T** to stage at idle in first gear and **F** for full throttle.
   The timer starts on first movement. Shift with **E** if needed.
3. Press **T** to stage again. The previous finish moves to LAST. Tap **1**
   four times to remove 400 kg, then **F** to launch again. **2** adds
   weight. The range is 500–3,000 kg in 100 kg steps. One step below
   500 selects the original unloaded DYNO roller.
4. Use **F2** to save the weight and personal best with the tune.
   **F3** shows each saved build's best and recalls it.

The timer runs on every page. **U** changes the speed display only. The
finish is always 60 mph, or 96.56 km/h. Braking to rest rearms timing,
as does staging. The clock counts through shifts and coasting. It uses
the first moving tick through the first tick at or above 3,284 shaft RPM.
Results are rounded to hundredths from 60 Hz ticks. At 99.98 s the clock
reaches its limit. RETRY means the attempt cannot set a record.

A performance edit resets BEST for the new tune and voids a moving
attempt. LAST retains the most recent finish for comparison. Sound
edits, units and the trackside mic have no effect on the time. Save
manually after a personal best to keep it on disk.

## Oval

**A** toggles the oval and shows the car panel. **V** switches between
car and engine, and **Tab** cycles engine, sound and car. Use the same
throttle, clutch, shifter and brake. Try **L** for a smooth limiter and
run the Blown Big Block up to fourth. **K** switches between a stationary
trackside mic and the regular on-board sound. **M** still mutes all audio.

A 384 m lap has two 120 m straights and two 72 m bends. A tiny car and
lap counter follow actual gearbox distance. **T** returns to the line.
The simulated mic sits 9 m outside the middle of the front straight.
The engine, compressor and gearbox pitches shift with radial velocity.
The PSG and FM voices also fade with distance. The PC speaker has pitch control only. The
short Sound Blaster digital effects stay at their original rate and
level. No microphone input is accessed.

## Save and load

Press **F4** and a number to start a factory build. Try **4** for the
supercharged eight or **5** for the turbo five. **F2** opens eight
personal slots. Press a digit, type a name and press Enter. Occupied
slots ask for Y to replace. **F3** and a digit recall a saved build.
Esc cancels. The list compares induction, weight, estimated peak hp
and Nm, and personal bests with the current engine.

All dashboards use REV88-1.ENG through REV88-8.ENG in the current DOS
directory. Start there with write access. Move a tune by copying its file
to any free slot. A save uses a verified temporary file and keeps the
previous build as a backup during replacement. See README.TXT for disk
error recovery.

The original 41-byte files load at 1,400 kg with no record. They keep
that format until a custom weight or best time is saved. Version 2 is
44 bytes. Before the two check bytes it adds mass in 100 kg steps (zero
for DYNO) and the best tick count as a little-endian word. Older releases
cannot read version 2. Make a copy before updating a shared disk.

Loading restarts in neutral. The engine, boost, limiter, pops, sound
settings, weight, best time and Tandy mix travel with the build. Units,
card routing, mute, Oval, mic and /TWIN stay local. The keyboard, timer and
sound card IRQ hooks are removed for the garage.

## Build

Use Python 3 and an Open Watcom v2 environment with the 16-bit DOS
compiler, headers and libraries available. Put wcl, wcc and wlink on PATH
and set WATCOM and INCLUDE for your installation. Run from this directory.

```sh
python3 build.py
```

This creates REV88.EXE, REV.EXE, REVGA.EXE and REVPC.EXE in `build/`.
The build regenerates the packed artwork and five original mechanical
effects with tools/dash.py and tools/effects.py using standard Python.
The flags include -bt=dos -0 -ms -ecc -os -s. All interrupt-reachable
code uses the same 8086 small-model ABI without runtime stack probes.

## Try it in DOSBox

Set machine=tandy in the dosbox section and tandy=on and pcspeaker=true
in the speaker section. Start with core=normal and cycles=1000 under cpu.
Mount only the output directory as a drive. From this source directory
with a Tandy-configured DOSBox installation, for example, use

```sh
dosbox -c "mount c build" -c "c:" -c "rev88"
```

For the graphics port set `machine=cga`, `ega` or `vgaonly` and run
`REVGA /SB /DEMO` with a Sound Blaster selected in DOSBox. Try 2000
cycles for smoother EGA updates. The 360 KiB image is a non-bootable
FAT12 data disk. Start DOS first. The programs assume
exclusive use of the real-mode keyboard, timer, video and audio hardware.
Esc is the exit key. Ctrl-Break is unavailable while IRQ1 is installed.
The speaker gate is silenced on exit. A prior program's tones and arbitrary
PIT configurations cannot be recovered. Some original CGA cards may show
snow during direct color text updates.

## What to tune

The [reference](https://keir.is/revving) inspired the interaction. The
graphics, motor and synthesis in this project are original. This is the
practical subset in the DOS build.

| Reference area | REV/88 treatment |
| --- | --- |
| Engine internals | Three base curves, live cylinder count, torque, idle, flywheel mass and redline |
| Firing pattern and exhaust | Three pulse patterns, one exhaust control for tone and noise, switchable pops |
| Forced induction | Natural, turbo or belt blower, adjustable boost, turbo lag, whine, hiss or flutter |
| Transmission | Six fixed ratios, automatic clutch slip, manual clutch override, neutral, throttle latch and roller brake |
| Limiter | Timed ignition cuts with adjustable duration or smooth RPM hold |
| Vehicle | Adjustable mass, timed 0–60 runs, saved best times and Oval with a switchable trackside mic |
| Measurements | Speed, estimated live and peak mechanical hp and Nm, full-load plot and RPM cursor in graphics modes |

The reference also exposes bank angle, separate header, collector, pipe,
muffler and valve settings, detailed pop and crack timing, final drive,
traction control, listening position and room effects. Those
individual controls, the large car catalog, gamepad, recording, tunnel,
and one-shot flyby modes are omitted. Firing patterns shape a chip effect.
There is no cylinder-by-cylinder pressure simulation or acoustic pipe model.

## What determines acceleration?

Vehicle mode starts at 1,400 kg. At 60 Hz the simulation multiplies
available torque by throttle and gearing. An approximate wheel force of
11 times geared torque in Nm includes the final drive, tire radius and
drivetrain losses. Rolling resistance, speed-squared air drag and engine
braking oppose that force. Dividing the net force by vehicle mass gives
acceleration. Fractional shaft RPM carries forward between ticks. There
is no traction limit, so high-power lightweight builds can be very fast.

Each additional cylinder shifts the center of the torque curve by 100 RPM.
The flywheel setting controls free-rev inertia. The speedometer assumes
a 4.08 final drive and 2.00 m tire circumference. At 3,400 shaft RPM it
reads 100 km/h or 62 MPH. Selecting DYNO restores the original roller.

These simulated 0–60 mph times use **T**, then full throttle with
upshifts 100 RPM below redline. The vehicle test repeats the comparison
across all eight factory builds.

| Build | 1,000 kg | 1,400 kg | 2,000 kg |
| --- | ---: | ---: | ---: |
| Blown Big Block | 1.78 s | 2.48 s | 3.55 s |
| Turbo Six | 3.13 s | 4.38 s | 6.30 s |
| Rally Five | 3.33 s | 4.60 s | 6.55 s |
| Grand Tourer V12 | 3.43 s | 4.83 s | 6.95 s |
| Pushrod Eight | 3.83 s | 5.40 s | 7.78 s |
| Boosted Triple | 5.43 s | 7.65 s | 11.07 s |
| Twin Cam Four | 6.68 s | 9.43 s | 13.72 s |
| Sunday Single | 19.82 s | 28.78 s | 43.70 s |

## How it works

* setup.c draws the text menu and runs the selected EXE from the
  launcher's directory. choices.c maps validated settings to a fixed
  set of arguments. The launcher and dashboards share the BIOS adapter
  check in adapter.c and the BLASTER parser in blaster.c.
* track.c measures each run and integrates distance for the oval.
  A lookup table maps track position to direction and distance so the
  8088 can approximate Doppler shift without floating point.
* motor.c runs at 60 Hz on libtandy's IRQ0 service. A roller retains
  angular speed through shifts. The clutch, rev cut and gear ratio
  determine how strongly it couples to the engine. Flywheel mass controls
  free-rev inertia. IRQ1 records held keys and separate press events.
* dyno.c uses simplified torque curves and a pressure correction. The
  horsepower estimate is torque in Nm times RPM divided by 7121. The peak
  scan samples from idle through the redline every 100 rpm, at steady
  full throttle. The plot is recomputed in the foreground only when its
  inputs change. The engine continues ticking while the graph redraws.
* tandy.c uses a single 32 KiB mode 9 aperture. Packed glyphs, small
  reversible redline patches and a cached plot keep drawing incremental.
  The front end takes a short snapshot with the update callback deferred.
  Drawing and the peak scan happen with updates enabled.
* pcgfx.c converts changed areas of a 32 KiB packed dashboard into
  interleaved CGA mode 04h, planar EGA mode 0Dh, planar VGA mode 12h
  or packed VGA mode 13h. Mode 12h doubles each pixel horizontally and
  maps every five source lines to twelve scanlines to fill a 4:3 screen.
  Both VGA modes share a custom palette. Cyan traces hp, yellow traces
  torque (magenta on CGA) and the white cursor follows RPM.
* fm.c drives five OPL2 voices for combustion, harmonics, compressor,
  gearbox and exhaust. sb.c adds 8 kHz mono, 8-bit single-cycle DMA for
  the starter, shift clunk, exhaust pop, blow-off hiss and flutter.
  The sample bank fits inside one physical 64 KiB DMA page.
* speaker.c uses PIT channel 2 for the low pulse. The single-channel PC
  version time-shares some effects. synth.c drives the native SN76489
  through libtandy. Tone 2 clocks the noise generator. With /TWIN a
  second independent chip gets a bank pulse, a detuned partial, gear
  whine and exhaust noise. The switch is explicit and never probes ports.
* The vendored subset of [libtandy](https://github.com/astrobleem/libtandy)
  is pinned in libtandy/README. The [SignalDeck twin notes](https://github.com/astrobleem/signaldeck/tree/main/demo/arenaex)
  describe the EX and PicoMEM combination at C0h and 2C0h.
  [Radio Shack Rave](https://github.com/astrobleem/radio-shack-rave)
  documents the additional PIT bass voice on a stock Tandy.

## Check the build

```sh
mkdir -p build
cc -std=c89 -pedantic -Wall -Wextra -Werror -I. -Ilibtandy/include \
  tests/test.c motor.c track.c dyno.c synth.c libtandy/src/lt_chip.c \
  libtandy/src/lt_keys.c -o build/test
./build/test
cc -std=c89 -pedantic -Wall -Wextra -Werror -I. -Ilibtandy/include \
  tests/saves.c builds.c factory.c motor.c track.c dyno.c synth.c \
  libtandy/src/lt_chip.c -o build/saves
./build/saves
cc -std=c89 -pedantic -Wall -Wextra -Werror -I. \
  tests/audio.c fm.c blaster.c motor.c track.c factory.c dyno.c -o build/audio
./build/audio
cc -std=c89 -pedantic -Wall -Wextra -Werror -I. \
  tests/vehicle.c motor.c track.c factory.c dyno.c -o build/vehicle
./build/vehicle
cc -std=c89 -pedantic -Wall -Wextra -Werror -I. \
  tests/settings.c choices.c -o build/settings
./build/settings
```

All five tests also run as Watcom DOS executables. The setup test uses
a fresh CFGTEST directory and checks all 360 combinations for normal
launches and video tests, file replacement, malformed settings and
conflicting files. The save test creates
a new SAVETEST directory and refuses to reuse an existing one. It checks
old and new formats, malformed files, slot conflicts and round trips of all eight factory
builds, comparing both PSG command streams under identical inputs.

The engine test checks speed conversion, roller inertia, tuning limits,
boost, shifts, power, muting, key decoding and over 40,000 randomized
steps. The audio test checks OPL register writes, layered output,
effect triggers and BLASTER parsing across all eight factory builds.

For the DOS-only VGA regression test, build from the project root in
the same Watcom environment, then run `VIDEO.EXE` in VGA DOSBox.

```sh
cd build
wcl -q -bt=dos -0 -ms -ecc -os -s -w4 -wx -i=.. -i=../libtandy/include \
  -k4096 -fe=VIDEO.EXE ../tests/video.c ../pcgfx.c ../adapter.c \
  ../libtandy/src/lt_gfx.c \
  ../libtandy/adapters/lt_dos_app_dos.c ../libtandy/adapters/lt_dos.c
cd ..
```

It checks the automatic and explicit modes, reads all four planes
after full and partial updates, and checks that DOS regains its mode.

Add `/DEMO` to print timer and restoration diagnostics on exit. With a
working DSP the demo also prints the count of completed digital effects.
Check for `restored 1` and a nonzero sample count. For a fallback check,
clear BLASTER with `SET BLASTER=` in a temporary DOSBox session and run
`REVGA /SB /DEMO` again. Expect FM only with a working OPL.

DOSBox 0.74-3 exercises the graphics adapters, speaker, original PSG,
FM and digital playback. Emulator cycle counts are not calibrated 8088
performance. DOSBox does not reproduce PicoMEM's second PSG. Physical
machine compatibility and output levels still need hardware testing.
