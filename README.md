# REV/88

A real-mode DOS engine bench for the Tandy 1000 and color PCs. See
[the DOS quick start](README.TXT) for key bindings and the dyno legend.
Each executable includes its own instruments and eight factory builds.
The simulation uses integer arithmetic and synthesized engine sounds.

## Choose a dashboard

| DOS command | Display | Default sound |
| --- | --- | --- |
| `REV` | Tandy 1000 mode 9 | PSG at C0h and PC speaker |
| `REVGA` | Color CGA, EGA or VGA, automatically selected | PC speaker |
| `REVPC` | 80x25 color text | PC speaker |

Try `REVGA /SB`, press **F4** then **4** for the Blown Big Block, tap
**F** to latch the throttle and **E** to shift up. **U** switches the
speedometer between MPH and km/h. Add `/KMH` to start in metric.
Use `REVGA /CGA`, `/EGA` or `/VGA` to select a supported mode explicitly.
Only run `REV` on a compatible Tandy. Only add `/TWIN` with a working
second PSG at 2C0h.

## Sound cards

Add `/FM` for AdLib-compatible FM at 388h or `/SB` for FM plus Sound
Blaster digital effects. These options work with all three executables.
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
alone. `REV /TWIN /SB` starts layered. On a Tandy, **P** still switches
the native part between PSG plus speaker, PSG alone and speaker alone.
**M** mutes everything.

## Save and load

Press **F4** and a number to start a factory build. Try **4** for the
supercharged eight or **5** for the turbo five. **F2** opens eight
personal slots. Press a digit, type a name and press Enter. Occupied
slots ask for Y to replace. **F3** and a digit recall a saved build.
Esc cancels. The list shows the redline and estimated peak hp and Nm
beside the engine on the bench.

All programs read the same REV88-1.ENG through REV88-8.ENG files from
the current DOS directory. Start there with write access. Each 41-byte
file stores the version, a 16-character name, 17 settings and two check
bytes. Move a tune by copying its file to any free slot. A save uses a
verified temporary file and keeps the previous build as a backup during
replacement. See README.TXT for disk error recovery.

Loading restarts in neutral. Your tune includes both pages, the base
curve, limiter, pops and Tandy mix. The PC programs preserve the mix for
the next Tandy session. Units, card routing, mute and /TWIN stay local.
The keyboard, timer and sound card IRQ hooks are removed for the garage.

## Build

Use Python 3 and an Open Watcom v2 environment with the 16-bit DOS
compiler, headers and libraries available. Put wcl, wcc and wlink on PATH
and set WATCOM and INCLUDE for your installation. Run from this directory.

```sh
python3 build.py
```

This creates build/REV.EXE, build/REVGA.EXE and build/REVPC.EXE.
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
dosbox -c "mount c build" -c "c:" -c "rev"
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
| Measurements | Roller speed, estimated live and peak mechanical hp and Nm, full-load plot and RPM cursor in graphics modes |

The reference also exposes bank angle, separate header, collector, pipe,
muffler and valve settings, detailed pop and crack timing, mass, final
drive, traction control, listening position and room effects. Those
individual controls, the large car catalog, gamepad, recording, tunnel,
flyby and oval modes are omitted. Firing patterns shape a chip effect.
There is no cylinder-by-cylinder pressure simulation or acoustic pipe model.

## What determines acceleration?

Every build turns the same dyno roller. At 60 Hz the simulation scales
the torque available at the current RPM and boost by throttle, then
multiplies by the selected gear ratio and applies a fixed inertia and
losses. Lower gears pull harder. Each additional cylinder moves the
center of the torque curve up by 100 RPM and changes the firing sound.
The flywheel setting controls free-rev inertia with the clutch open or
in neutral. There is no separate engine or vehicle weight.

The speedometer converts gearbox output RPM using a 4.08 final drive
and a 2.00 m tire circumference. At 3,400 shaft RPM it reads 100 km/h
or 62 MPH. The roller coasts through shifts, in neutral and with the
clutch disengaged. Revs alone cannot start it moving.

For example, after two seconds at idle, press gas and shift into first
on the same tick. The Blown Big Block reaches 60 MPH in about 0.77 s,
the Turbo Six in 1.35 s and the Twin Cam Four in 2.70 s. These times
use the first tick at or above 3,284 shaft RPM, before display rounding.
They measure roller spin-up. The bench omits road traction and air drag.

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
* pcgfx.c converts changed areas of a 32 KiB packed dashboard into
  interleaved CGA mode 04h, planar EGA mode 0Dh or VGA mode 13h with
  a custom palette. Cyan traces hp, yellow traces torque (magenta
  on CGA) and the white cursor follows RPM.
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
  tests/test.c motor.c dyno.c synth.c libtandy/src/lt_chip.c \
  libtandy/src/lt_keys.c -o build/test
./build/test
cc -std=c89 -pedantic -Wall -Wextra -Werror -I. -Ilibtandy/include \
  tests/saves.c builds.c factory.c motor.c dyno.c synth.c \
  libtandy/src/lt_chip.c -o build/saves
./build/saves
cc -std=c89 -pedantic -Wall -Wextra -Werror -I. \
  tests/audio.c fm.c motor.c factory.c dyno.c -o build/audio
./build/audio
```

All three tests also run as Watcom DOS executables. The save test creates
a new SAVETEST directory and refuses to reuse an existing one. It checks
malformed files, slot conflicts and round trips of all eight factory
builds, comparing both PSG command streams under identical inputs.

The engine test checks speed conversion, roller inertia, tuning limits,
boost, shifts, power, muting, key decoding and over 40,000 randomized
steps. The audio test checks OPL register writes, layered output,
effect triggers and BLASTER parsing across all eight factory builds.

Add `/DEMO` to print timer and restoration diagnostics on exit. With a
working DSP the demo also prints the count of completed digital effects.
Check for `restored 1` and a nonzero sample count. For a fallback check,
clear BLASTER with `SET BLASTER=` in a temporary DOSBox session and run
`REVGA /SB /DEMO` again. Expect FM only with a working OPL.

DOSBox 0.74-3 exercises the graphics adapters, speaker, original PSG,
FM and digital playback. Emulator cycle counts are not calibrated 8088
performance. DOSBox does not reproduce PicoMEM's second PSG. Physical
machine compatibility and output levels still need hardware testing.
