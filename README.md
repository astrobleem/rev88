# REV/88

A real-mode DOS engine bench for the Tandy 1000 and color PCs. See
[the DOS quick start](README.TXT) for key bindings and the dyno legend.
Each executable includes its own instruments and eight factory builds.
The simulation uses integer arithmetic and synthesized engine sounds.

## Save and load

Press **F4** and a number to start a factory build. Try **4** for the
supercharged eight or **5** for the turbo five. **F2** opens eight
personal slots. Press a digit, type a name and press Enter. Occupied
slots ask for Y to replace. **F3** and a digit recall a saved build.
Esc cancels. The list shows the redline and estimated peak hp and Nm
beside the engine on the bench.

Both programs read the same REV88-1.ENG through REV88-8.ENG files from
the current DOS directory. Start there with write access. Each 41-byte
file stores the version, a 16-character name, 17 settings and two check
bytes. Move a tune by copying its file to any free slot. A save uses a
verified temporary file and keeps the previous build as a backup during
replacement. See README.TXT for disk error recovery.

Loading restarts in neutral. Your tune includes both pages, the base
curve, limiter, pops and Tandy mix. REVPC preserves that mix for the
next Tandy session. The mute switch and /TWIN stay local. The timer and
keyboard hooks are removed while browsing, typing or accessing disk.

## Build

Use Python 3 and an Open Watcom v2 environment with the 16-bit DOS
compiler, headers and libraries available. Put wcl, wcc and wlink on PATH
and set WATCOM and INCLUDE for your installation. Run from this directory.

```sh
python3 build.py
```

This creates build/REV.EXE and build/REVPC.EXE. The build regenerates
the packed artwork from tools/dash.py with Python's standard library.
The flags include -bt=dos -0 -ms -ecc -os -s. All interrupt-reachable
code uses the same 8086 small-model ABI without runtime stack probes.

## Try it in DOSBox

Set machine=tandy in the dosbox section and tandy=on and pcspeaker=true
in the speaker section. Start with core=normal and cycles=1000 under cpu.
Mount only the output directory as a drive. From this source directory
with a Tandy-configured DOSBox installation, for example, use

```sh
dosbox -c "mount c build" -c "c:" -c "rev"
```

For a standard VGA or CGA machine use REVPC. The 360 KiB image is a
non-bootable FAT12 data disk. Start DOS first. Do not use the Tandy
executable or its port writes on arbitrary PCs. The programs assume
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
| Measurements | Estimated live and peak mechanical hp and Nm on both builds, full-load plot and RPM cursor on Tandy |

The reference also exposes bank angle, separate header, collector, pipe,
muffler and valve settings, detailed pop and crack timing, mass, final
drive, traction control, listening position and room effects. Those
individual controls, the large car catalog, gamepad, recording, tunnel,
flyby and oval modes are omitted. Firing patterns shape a chip effect.
There is no cylinder-by-cylinder pressure simulation or acoustic pipe model.

## How it works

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
  tests/test.c motor.c dyno.c synth.c libtandy/src/lt_chip.c \
  libtandy/src/lt_keys.c -o build/test
./build/test
cc -std=c89 -pedantic -Wall -Wextra -Werror -I. -Ilibtandy/include \
  tests/saves.c builds.c factory.c motor.c dyno.c synth.c \
  libtandy/src/lt_chip.c -o build/saves
./build/saves
```

Both tests also run as Watcom DOS executables. The save test creates
a new SAVETEST directory and refuses to reuse an existing one. It checks
malformed files, slot conflicts and round trips of all eight factory
builds, comparing both PSG command streams under identical inputs.

The engine test captures the two
logical PSG streams in memory and checks tuning limits, boost response,
shifts, power, muting, key decoding and over 40,000 randomized steps.
REV /DEMO, REV /TWIN /DEMO and REVPC /DEMO exercise the native paths and
print update and restoration diagnostics at exit. DOSBox 0.74-3 completed
all three at 500 cycles with no late timer callbacks. That setting is
not calibrated 8088 performance. The emulator does not reproduce PicoMEM's
second PSG. The physical machine, level balance and second audio output
remain unverified.
