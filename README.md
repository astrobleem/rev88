# REV/88

**Build it. Rev it. Put it on the rollers.**

REV/88 is an interactive engine simulator and virtual dyno for real-mode DOS
and ELKS with W16.
Built for 8088-class PCs, it lets you tune an engine, hear what changes, run
0–60 mph tests and take the result around an oval. No modern PC required.

<p align="center">
  <img src="docs/screenshots/oval.png" alt="REV/88 VGA dashboard showing a supercharged engine, 1.78-second 0–60 time, 1000 kg vehicle and oval track" width="640"><br>
  <sub>Actual DOS capture in QEMU: VGA 640×480, Blown Big Block, oval and trackside mic.</sub>
</p>

[Quick start](#quick-start) · [ELKS with W16](#elks-with-w16) · [Hardware and sound](#hardware-and-sound) ·
[Try a timed run](#try-a-timed-run) · [Controls](#controls) ·
[Build from source](#build-from-source)

## What you can do

- **Build your own engine.** Change cylinder count, torque, idle, flywheel,
  redline, exhaust tone and firing pattern, then watch the live dyno respond.
- **Add boost.** Choose natural aspiration, turbocharging or a belt-driven
  supercharger. Tune boost, lag, limiter behavior and shift timing.
- **Drive it.** Six forward gears, neutral, clutch, throttle, braking and
  an adjustable 500–3,000 kg vehicle model, or an unloaded dyno roller.
- **Compare runs.** The 0–60 clock reports hundredths of a second from
  simulation ticks. Compare your last run with the best for your current tune.
- **Listen from the trackside.** Take laps around the 384 m oval, switch
  between on-board and stationary trackside audio, and hear the simulated
  pitch change as your car passes.
- **Keep your favorites.** Eight factory engines and eight personal garage
  slots, including saved vehicle weight and best time.

<p align="center">
  <img src="docs/screenshots/engine.png" alt="REV/88 engine tuning screen with tachometer, live horsepower and torque, cylinder and boost controls" width="640"><br>
  <sub>Engine panel, actual 640×480 VGA output in QEMU. Cyan is horsepower; yellow is torque.</sub>
</p>

## Quick start

Build the four DOS executables using the [instructions below](#build-from-source).
Keep them together in the same writable DOS directory, then type:

```dos
REV88
```

Choose the video mode and sound output that match your computer. Use **Tab**
to switch columns and **↑/↓** to choose an option. **T** tests video silently
and returns to setup, **Enter** saves your choices and starts, and **R**
runs once without saving. **O** adds native sound to a card. On Tandy,
**P** selects the native PSG mix. **I** changes the Mindscape or CMS
base port. Check the hardware and addresses before confirming with **Y**.

<p align="center">
  <img src="docs/screenshots/setup.png" alt="REV/88 hardware setup menu showing video and sound options" width="640"><br>
  <sub>DOS setup with Mindscape, Twin PSG and the PC speaker selected on Tandy.</sub>
</p>

Or bypass setup and start a dashboard directly:

| DOS command | What it starts |
| :--- | :--- |
| `REV` | Tandy 1000 graphics, native PSG + PC speaker |
| `REV /TWIN` | Tandy with an installed second PSG at 2C0h |
| `REVGA` | CGA, EGA or VGA graphics, PC speaker |
| `REVGA /SB` | PC graphics, Sound Blaster FM engine and digital effects |
| `REV /MMB /TWIN` | Mindscape at 300h plus both Tandy PSGs and speaker |
| `REVGA /CMS` | PC graphics, CMS / Game Blaster at 220h |
| `REVGA /GUS` | PC graphics, Gravis UltraSound via ULTRASND |
| `REVPC` | Color text dashboard, PC speaker |

Start in neutral. Hold **W** to rev, tap **F** to latch full throttle, **I**
to cycle induction and **=** to increase boost. Shift with **E/Q**, cancel
the throttle with **S**, and press **Esc** to return to DOS.

For a portable reference, see the [DOS quick start](README.TXT).

## ELKS with W16

Build the graphical Win16 edition with `sh w16/build.sh` using Open Watcom v2.
Copy `build/w16/REVW16.EXE` to a writable ELKS directory as `revw16.exe`.
With [W16](https://github.com/astrobleem/elks-w16) installed, run
`w16 revw16.exe` from that directory.

The bench shares the DOS engine model, tuning controls, 0–60 timer, Oval
and garage format. **Stock W16 v0.1.3 runs silently.** Experimental audio
requires the optional [W16SFX development branch](https://github.com/astrobleem/elks-w16/tree/rev88-26k-sfx)
and its native helper. It supports Tandy PSG, AdLib FM, PC speaker and
PC-98 26/K FM; the PC-98 dashboard was verified with the 640×400 Nano-X
server in a real-mode ELKS emulator. Set `W16_SFX=26k` on PC-98.
See the [ELKS build and testing guide](w16/README.md) and
[W16 key reference](w16/PLAY.TXT).

## Hardware and sound

REV/88 uses 16-bit real-mode DOS and integer arithmetic. The build targets
the 8086/8088 instruction set; no protected-mode host or floating-point
coprocessor is required.

| Display hardware | Mode | Executable |
| :--- | :--- | :--- |
| Color text | 80×25 | REVPC |
| CGA | 320×200, 4 colors | REVGA |
| EGA | 320×200, 16 colors | REVGA |
| VGA | 640×480 at ~60 Hz (default), or 320×200 at ~70 Hz | REVGA |
| Tandy 1000 | 320×200, 16 colors (mode 9) | REV |

All three dashboards share the engine, garage, vehicle and timing controls.
Graphics modes have the detailed instruments and live dyno plot.

<p align="center">
  <img src="docs/screenshots/tandy.png" alt="REV/88 oval and 0–60 timing on the 320×200 Tandy 1000 dashboard" width="640"><br>
  <sub>Actual Tandy 1000 mode 9 gameplay captured in DOSBox-X, enlarged 2× without filtering.</sub>
</p>

| Sound hardware | How to select |
| :--- | :--- |
| PC speaker | Default on color PCs |
| Tandy SN76489 PSG + speaker | Default with `REV` |
| Twin PSG | `REV /TWIN` (requires a second chip) |
| AdLib-compatible OPL2 FM | `/FM` |
| Sound Blaster FM + 8-bit PCM effects | `/SB` with matching DOS BLASTER settings |
| Mindscape Music Board (two AY-3-8910s) | `/MMB` at 300h or e.g. `/MMB:310` |
| Creative Music System / Game Blaster (two SAA1099s) | `/CMS` at 220h or e.g. `/CMS:240` |
| Gravis UltraSound Classic (GF1) | `/GUS` with matching DOS ULTRASND settings |
| Layered card + native sound | `/LAYER` or **O** while running |

Engine audio is synthesized in real time, with original mechanical effects
for the starter, shift clunk, exhaust pops, hiss and flutter. Press **M** to
mute. Use dedicated card resources. **Mindscape and CMS write directly to
the selected ports.** Check the [hardware notes](#hardware-notes) first.
Only choose Tandy or Twin PSG on compatible hardware. These ISA card
options are for DOS. ELKS uses the separate W16SFX routes listed above.

### Hear the engine change

* Press **F4**, **4** for the Blown Big Block. At idle, switch to the
  SOUND panel with **Tab**. Press **1** twice to go from cross-plane to
  even firing, then **2** twice to bring back the uneven idle. **3/4**
  change the exhaust, and **9/0** adjust the blower.
* Try **F4**, **2** for the Turbo Six. Build boost with **W**, then release
  it. Use **7/8** on SOUND to compare a single hiss with flutter. On a Sound
  Blaster the linkage click and gear knock have priority during a shift,
  followed by the valve release when there's boost to vent.
* Try **L** at full throttle to compare a smooth hold with the hard cut.
  **Z/X** change cut length and **B** toggles the exhaust crack.

The DOS and W16 builds share pitch, crank phase and valve timing. Sound
changes leave the power curves, measured runs and saved tune format intact.

## Try a timed run

The same engine, same gearing, different weight:

| Blown Big Block | 0–60 mph |
| :--- | ---: |
| 1,400 kg | **2.48 s** |
| 1,000 kg | **1.78 s** |
| 2,000 kg | 3.55 s |

These are simulated times from the included vehicle test; the first two
were also reproduced in the DOS dashboard.

1. **F4**, then **4** selects the Blown Big Block. Press **V** for the car panel.
2. Press **T** to stage at idle in first gear, then **F** for full throttle.
3. Press **T** again. Hit **1** four times to drop from 1,400 to 1,000 kg
   and **F** to run again. **2** adds weight back.
4. Press **F2** to save a tune and its best time; **F3** recalls it.

For the oval, press **A**, accelerate and shift with **E/Q**. Press **K**
to toggle the trackside mic. **T** sends the car back to the starting line.
The mic is simulated; REV/88 never accesses a recording input.

## Controls

| Key | Action |
| :--- | :--- |
| W / F / S | Throttle / full-throttle latch / brake |
| Q / E / N | Shift down / shift up / neutral |
| Space | Hold to disengage the clutch |
| Enter | Ignition |
| I / - / = | Induction / reduce boost / increase boost |
| L / Z / X | Limiter mode / adjust limiter cut timing |
| B / C / R | Exhaust pops / base engine / reset tune |
| Tab / V | Cycle engine, sound and car panels / car panel |
| 1 / 2 (car panel) | Reduce / increase vehicle weight |
| T / A / K | Stage / toggle oval / toggle trackside mic |
| U / O / P / M | Units / sound layering / Tandy native mix / mute |
| F2 / F3 / F4 | Save / load / factory builds |
| Esc | Quit |

The on-screen controls change with the current panel. **1–0** adjust
engine or sound parameters when those panels are selected.

## Build from source

Use Python 3 and an Open Watcom v2 environment with the 16-bit DOS
compiler, headers and libraries. Put `wcl`, `wcc` and `wlink` on PATH
and set WATCOM and INCLUDE for your installation. From the source directory:

```sh
python3 build.py
```

Copy `REV88.EXE`, `REV.EXE`, `REVGA.EXE` and `REVPC.EXE` from
`build/` to a DOS directory. The build regenerates the original packed
artwork and five mechanical effects with standard Python.

To try it in DOSBox, mount only the build directory:

```sh
dosbox -c "mount c build" -c "c:" -c "rev88"
```

Set the emulated machine to suit the display you want to try. For example,
`machine=tandy` with Tandy audio enabled, or `machine=vgaonly` for VGA.
Emulator performance depends on its configuration; DOSBox does not emulate
PicoMEM's second PSG.

## Technical reference

The tuning model intentionally keeps its scope manageable for the 8088.
Open the sections for hardware details, save formats and how the engine works.

### Hardware notes

<details>
<summary>Hardware notes: setup, VGA timing and sound cards</summary>

### Start with REV88

Keep the four updated EXEs together and type `REV88` at a DOS color
text prompt. The setup menu opens every time, with your last choices
highlighted. First run defaults to 80×25 color text and PC speaker.

| In setup | Action |
| --- | --- |
| **Tab** or **← / →** | Switch between video and sound |
| **↑ / ↓** or **W / S** | Select an option |
| **U** | Choose startup units |
| **P** | Cycle the native Tandy mix, including Twin PSG |
| **O** | Toggle the selected card's native sound layer |
| **I** | Cycle Mindscape or CMS base ports |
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
The launcher reads the old version 1 layout, including FM+NATIVE and
SB+NATIVE. Saving a change writes version 2 with separate LAYER, MMB
and CMS fields. The GUS base always follows the current ULTRASND value.
Missing or invalid settings fall back to text and PC speaker. Saves
verify a temporary file before replacing the old settings. If a disk
error leaves `REV88.TMP` or `REV88.OLD`, back up the files and move
them aside before saving again. The latter contains the previous
settings during replacement.

### VGA monitor compatibility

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

### Sound cards

Select **one** optional card per launch with any DOS dashboard.

**AdLib and Sound Blaster.** Add `/FM` for AdLib-compatible FM at 388h or
`/SB` for FM plus digital effects. Sound Blaster PCM requires a matching DOS
`BLASTER` environment variable, for example `SET BLASTER=A220 I7 D1 T6`
on a card using that address, IRQ and 8-bit DMA channel. Supported bases
are 210h through 280h in steps of 10h, IRQ 5 or 7 and DMA 1 or 3.
Use dedicated resources. Check for hard disk and printer conflicts on
XT-class systems. Use `/FM` if unsure.

Without valid settings or a responding DSP, `/SB` keeps FM alone.
Without an OPL the bench uses the default hardware for the executable.

**Mindscape and CMS.** Use the already configured base address. Neither
driver probes the bus. Only use ports assigned to the intended device.
Check for conflicts with disk controllers, network adapters and other
audio devices before starting.

| Card | Default | Other accepted bases (hex) |
| --- | --- | --- |
| Mindscape | `/MMB:300` | 220, 2F0, 310, 320 |
| CMS / Game Blaster | `/CMS:220` | 210, 230, 240, 250 |

On [PicoMEM](https://github.com/FreddyVRetro/ISA-PicoMEM/tree/main/drivers),
enable the desired emulation with the matching firmware and PMINIT first.
For example, with the Mindscape device at 300h and an extra Tandy PSG
at 2C0h, `REV /MMB /TWIN` adds both to the EX's PSG and speaker. Start
with `REV /MMB` to check Mindscape alone. Simultaneous device support
depends on the board and firmware. REV/88 never reconfigures PicoMEM.

**Gravis UltraSound.** Use a dedicated, initialized GF1 or compatible
emulation. PicoMEM's GUS mode requires PicoMEM 2. Exit other GF1 users,
including resident emulation software. `/GUS` resets the GF1 and writes
12,002 bytes at the start of its sample RAM. Exit silences the card. Reinitialize
the card before returning to software that needs its previous settings. No external patches, audio IRQ or DMA are needed.
Use the card's normal five-field `ULTRASND` setting. For example,
`SET ULTRASND=240,3,3,5,5` specifies a base of 240h. Accepted bases
are 210h–260h in steps of 10h. Check both the base and **base + 100h**
ranges. A GUS at 220h uses 320h too, a common XT disk controller address.
Invalid settings or a failed GF1 RAM check select native audio.

**O** cycles card alone, card layered with the native mix, and native
alone. Add `/LAYER` to any card switch to start layered. `REV /TWIN` with
a card starts layered automatically. On a Tandy, **P** switches the native mix
between PSG plus speaker, PSG alone (`/PSG`) and speaker alone
(`/SPEAKER`). **M** mutes everything. Use `/MUTE` to start muted.
All three dashboards support `/TEST` for a silent video check.

</details>

<details>
<summary>Timing, oval and garage details</summary>

### Compare two launches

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

### Oval

**A** toggles the oval and shows the car panel. **V** switches between
car and engine, and **Tab** cycles engine, sound and car. Use the same
throttle, clutch, shifter and brake. Try **L** for a smooth limiter and
run the Blown Big Block up to fourth. **K** switches between a stationary
trackside mic and the regular on-board sound. **M** still mutes all audio.

A 384 m lap has two 120 m straights and two 72 m bends. A tiny car and
lap counter follow actual gearbox distance. **T** returns to the line.
The simulated mic sits 9 m outside the middle of the front straight.
The engine, compressor and gearbox pitches shift with radial velocity.
The PSG, GUS and FM voices fade with distance. On CMS and GUS the
car also pans across the stereo field as it passes. On-board mode keeps
the two banks separated. The PC speaker has pitch control only. The
short Sound Blaster digital effects stay at their original rate and
level. No microphone input is accessed.

### Save and load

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

</details>

<details>
<summary>Engine and vehicle model, performance data and implementation</summary>

### What to tune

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

### What determines acceleration?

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

### How it works

* setup.c draws the text menu and runs the selected EXE from the
  launcher's directory. choices.c maps validated settings to a fixed
  set of arguments. The launcher and dashboards share the BIOS adapter
  check in adapter.c, supported port lists in cards.c and the environment
  parsers in blaster.c and gusconf.c.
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
* timbre.c maps the crank position to a pulse envelope, tracks belt and
  turbine speed, and rounds the PSG dividers. The four-stroke phase
  advances in tenths of a degree. At 60 Hz, each step advances by exactly
  the previous RPM in those units. Higher revs use shallow variations so
  the update clock does not impose a deep artificial beat.
* fm.c drives five OPL2 voices for combustion, harmonics, compressor,
  gearbox and exhaust. sb.c adds 8 kHz mono, 8-bit single-cycle DMA for
  the starter, shift clunk, exhaust pop, blow-off hiss and flutter.
  The sample bank fits inside one physical 64 KiB DMA page.
* duo.c drives both chips of a Mindscape or CMS board. Mindscape uses
  a 2,386,363 Hz AY clock and two noise generators. CMS adds independent
  left/right levels, eight tones and four noise channels. The secondary
  bank carries the compressor and a staggered cam pulse.
* gus.c uploads signed samples before starting the timer. GF1 hardware
  handles loop playback at changing rates in 14-voice mode. Six slots
  hold three alternative pairs of exhaust loops. Four more handle intake,
  exhaust noise, blower and gearbox. Independent starter, shift, pop
  and valve channels allow the effects to overlap.
* PicoMEM can gate a device after several seconds without I/O. At steady
  RPM the PSG drivers periodically repeat a volume and the GUS driver
  selects a voice without restarting playback.
* speaker.c uses PIT channel 2 for the low pulse. The single-channel PC
  version time-shares some effects. synth.c drives the native SN76489
  through libtandy. Tone 2 clocks the noise generator. With /TWIN a
  second independent chip gets a cam pulse, a separate intake tone, gear
  whine and exhaust noise. With both PSGs and a card playing, the
  banks alternate updates to keep the interrupt short. Mute silences
  both immediately. The switch is explicit and never probes ports.
* The vendored subset of [libtandy](https://github.com/astrobleem/libtandy)
  is pinned in libtandy/README. The [SignalDeck twin notes](https://github.com/astrobleem/signaldeck/tree/main/demo/arenaex)
  describe the EX and PicoMEM combination at C0h and 2C0h.
  [Radio Shack Rave](https://github.com/astrobleem/radio-shack-rave)
  documents the additional PIT bass voice on a stock Tandy.

</details>

<details>
<summary>Build details, DOSBox configuration and regression checks</summary>

### Build

Use Python 3 and an Open Watcom v2 environment with the 16-bit DOS
compiler, headers and libraries available. Put wcl, wcc and wlink on PATH
and set WATCOM and INCLUDE for your installation. Run from this directory.

```sh
python3 build.py
```

This creates REV88.EXE, REV.EXE, REVGA.EXE and REVPC.EXE in `build/`.
The build regenerates the packed artwork, five mechanical effects and
ten GF1 loops with tools/dash.py, tools/effects.py and tools/gus.py
using standard Python.
The flags include -bt=dos -0 -ms -ecc -os -s. All interrupt-reachable
code uses the same 8086 small-model ABI without runtime stack probes.

### Try it in DOSBox

Set machine=tandy in the dosbox section and tandy=on and pcspeaker=true
in the speaker section. Start with core=normal and cycles=1000 under cpu.
Mount only the output directory as a drive. From this source directory
with a Tandy-configured DOSBox installation, for example, use

```sh
dosbox -c "mount c build" -c "c:" -c "rev88"
```

For the graphics port set `machine=cga`, `ega` or `vgaonly` and run
`REVGA /SB /DEMO` with a Sound Blaster selected in DOSBox. Try 2000
cycles for smoother EGA updates.

For GUS in DOSBox 0.74-3, try `machine=vgaonly`, `gus=true` and
`gusbase=240` in the appropriate sections. Confirm `ULTRASND` with
`SET`, then run `REVGA /GUS /DEMO`. The CGA and Tandy machine profiles
in our tests left ULTRASND unset. To try the CGA renderer with GUS,
use `REVGA /CGA /GUS` on an emulated VGA machine. For Game Blaster on
0.74-3, set `sbtype=gb`, `sbbase=220`, `oplmode=cms` and `oplrate=27965`
under `[sblaster]`. With a 44100 Hz mixer, 27965 gave the intended CMS
pitch on this version. Mindscape requires a different emulator or hardware.

The 360 KiB image is a non-bootable
FAT12 data disk. Start DOS first. The programs assume
exclusive use of the real-mode keyboard, timer, video and audio hardware.
Esc is the exit key. Ctrl-Break is unavailable while IRQ1 is installed.
The speaker gate is silenced on exit. A prior program's tones and arbitrary
PIT configurations cannot be recovered. Some original CGA cards may show
snow during direct color text updates.

### Check the build

```sh
mkdir -p build
cc -std=c89 -pedantic -Wall -Wextra -Werror -I. -Ilibtandy/include \
  tests/test.c motor.c track.c dyno.c timbre.c synth.c libtandy/src/lt_chip.c \
  libtandy/src/lt_keys.c -o build/test
./build/test
cc -std=c89 -pedantic -Wall -Wextra -Werror -I. -Ilibtandy/include \
  tests/saves.c builds.c factory.c motor.c track.c dyno.c timbre.c synth.c \
  libtandy/src/lt_chip.c -o build/saves
./build/saves
cc -std=c89 -pedantic -Wall -Wextra -Werror -I. \
  tests/audio.c timbre.c fm.c blaster.c motor.c track.c factory.c dyno.c -o build/audio
./build/audio
cc -std=c89 -pedantic -Wall -Wextra -Werror -I. \
  tests/vehicle.c motor.c track.c factory.c dyno.c -o build/vehicle
./build/vehicle
cc -std=c89 -pedantic -Wall -Wextra -Werror -I. \
  tests/settings.c choices.c cards.c -o build/settings
./build/settings
cc -std=c89 -pedantic -Wall -Wextra -Werror -I. \
  tests/duotest.c duo.c timbre.c motor.c factory.c track.c dyno.c -o build/duotest
./build/duotest
python3 tools/effects.py
python3 tools/gus.py
cc -std=c89 -pedantic -Wall -Wextra -Werror -I. -Ibuild -DGUS_TEST \
  tests/gustest.c gus.c gusconf.c timbre.c motor.c factory.c track.c dyno.c -o build/gustest
./build/gustest
```

Run `python3 tests/effects.py` to check the five synthesized PCM clips,
their attack and decay, the timing of the turbo flutter and the 7,200-byte
bank size. See [W16 audio tests](w16/README.md#build-and-check) for the
optional native helper checks.

All seven C tests also run as Watcom DOS executables. The setup test uses
a fresh CFGTEST directory and checks all 21,000 combinations for normal
launches and video tests, file replacement, malformed settings and
conflicting files. The save test creates
a new SAVETEST directory and refuses to reuse an existing one. It checks
old and new formats, malformed files, slot conflicts and round trips of all eight factory
builds, comparing both PSG command streams under identical inputs.

The engine test checks speed conversion, roller inertia, tuning limits,
boost, shifts, power, muting, key decoding and over 40,000 randomized
steps. The audio test checks OPL register writes, layered output,
effect triggers and BLASTER parsing across all eight factory builds.
The dual-chip and GF1 tests use port sinks to check register layouts,
pan, sustained holds through tick wrap, mute and release. The GF1 test
also checks ULTRASND parsing, missing RAM, loop boundaries, sample
conversion and simultaneous effects.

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

</details>
