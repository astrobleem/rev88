# REV/88

**60 mph at the tires. 0 mph on the road.**

REV/88 turns an 8088-class PC into an engine tuning bench. Pick one of sixteen
engines, wind it up in neutral, then put it in gear and find out how much of
that torque actually reaches the road. Run it in DOS or in W16 on ELKS.

<p align="center">
  <img width="48%" src="docs/screenshots/tires.png" alt="CAR panel at 5,600 rpm. The tires are doing 60 mph, road speed is zero and both timers read 0.00.">
  <img width="48%" src="docs/screenshots/wheelspin.png" alt="F7 during the same burnout. Smoke rolls off the rear tire and a flame shoots from the tailpipe below the 88 badge."><br>
  <sub>Blown Big Block, brakes held. Press <strong>F7</strong> to go from the gauges to the exhaust. Both views were captured in Tandy 1000 mode 9 in DOSBox.</sub>
</p>

## What's new in v1.4.0

F7 has a refreshed rear-view cutaway, with clearer grille, tailpipe and
wheel-tread artwork across DOS graphics and Win16. Engine physics, garage
files and both PC-98 sound profiles are unchanged.

On a 386 or newer with a compatible Sound Blaster, the optional
[386 PCM mode](#sound-blaster-386-pcm) generates continuous digital engine
sound with overlapping effects. Older CPUs and DSPs keep the normal sound
path. F7 pavement travels in proportion to actual road distance and remains
still during a stationary burnout or dyno run.

## Other recent improvements

Set bore and stroke, see displacement in cc and liters, and time a
[standing quarter mile](#try-a-quarter-mile) with trap speed and best runs.
On CAR, 7/8 adjusts bore and 9/0 adjusts stroke. Older garage files still
load; saves containing new dimensions or a quarter-mile record use v6.

Adjustable final drive, selectable transmissions (manual, automatic and CVT),
engine configurations, dashboard oval and high-speed LIFT/AIR. The F7
camera adds moving pavement, brake lights, suspension travel and visible
takeoff and landing. DOS CGA rendering is faster, and native PC-98 26K sound
has been corrected. [Camera details](tools/PIPE.md).

The v1.4.0 release is emulator-qualified; new physical hardware verification
is still pending.

## Download and play

[**Play REV/88 in your browser**](https://astrobleem.github.io/rev88/) - choose IBM XT (CGA and speaker), Tandy 1000 (16-color TGA and PSG), or 386 + Sound Blaster (VGA with enhanced PCM). All three have mobile touch controls.

[**REV/88 v1.4.0 release**](https://github.com/astrobleem/rev88/releases/tag/v1.4.0) · [**DOS ZIP**](https://github.com/astrobleem/rev88/releases/download/v1.4.0/REV88-DOS.zip) · [**ELKS/W16 ZIP**](https://github.com/astrobleem/rev88/releases/download/v1.4.0/REV88-ELKS.zip) · [**Native PC-98 ZIP**](https://github.com/astrobleem/rev88/releases/download/v1.4.0/REV88-PC98.zip)

[**IBM bootable 360K floppy**](https://github.com/astrobleem/rev88/releases/download/v1.4.0/REVIBM.IMG) · [**Tandy bootable 360K floppy**](https://github.com/astrobleem/rev88/releases/download/v1.4.0/REVTANDY.IMG) - starts REV/88 from FreeDOS. [Gotek setup](https://astrobleem.github.io/rev88/#floppy).

[720K DOS data disk](https://github.com/astrobleem/rev88/releases/download/v1.4.0/REV88-DOS-720K.img) · [720K ELKS data disk](https://github.com/astrobleem/rev88/releases/download/v1.4.0/REV88-ELKS-720K.img) · [Instruction manual](https://github.com/astrobleem/rev88/releases/download/v1.4.0/REV88-v1.4.0-Manual.pdf) · [Printable big-box artwork](https://github.com/astrobleem/rev88/releases/download/v1.4.0/REV88-v1.4.0-Big-Box.zip)

PC-98 owners: try `REV98 /26K` for the standard sound or `REV98GR /26K`
for the gritty sound. We welcome feedback on both. See [PC-98 instructions](pc98/PLAY98.TXT).

## Trailer build source

[**Download game source for the trailer build (ZIP)**](https://github.com/astrobleem/rev88/archive/60cfb82ea0e0bed35da3c34e9b21a2eef8213d58.zip)
· [DOS build instructions](https://github.com/astrobleem/rev88/blob/60cfb82ea0e0bed35da3c34e9b21a2eef8213d58/README.md#build-from-source)
· [ELKS build instructions](https://github.com/astrobleem/rev88/blob/60cfb82ea0e0bed35da3c34e9b21a2eef8213d58/w16/README.md#build-and-check)

The ZIP points to the exact [wheelspin and audio revision](https://github.com/astrobleem/rev88/pull/5)
shown in the trailer. Its **F7** camera replaces the oval. To build the game
for DOS, run `python3 build.py` with Open Watcom v2 configured for 16-bit DOS.
Copy the four EXEs from `build/` into one writable DOS directory and run
`REV88`. Start with color text and PC speaker if you're unsure of the hardware.

### Get 60 mph while standing still

1. Start in mph. Press **F4**, then **4** for the Blown Big Block. On the **ENGINE** panel,
   tap **7** twice for a 5,600 rpm redline. Press **L** for **SOFT HOLD**.
2. Press **V** for **CAR** and **T** to stage in first. Leave traction
   control off. Hold **S** first, then hold **W** too.
3. Check **TIRES** and **ROAD**. Press **F7** to see the smoke. Release **S**
   while holding **W** to launch. The 0–60 clock starts when the car moves.
4. Let go of **W**. Press **T**, then **G** to try traction control. To see
   the rollers, return with **F7**. On **CAR**, tap **1** until the weight reads **DYNO**.
   Press **T**, then **F7**, and hold **W**. The wheel spins without tire smoke.

[Full controls](https://github.com/astrobleem/rev88/blob/60cfb82ea0e0bed35da3c34e9b21a2eef8213d58/README.TXT)
· [ELKS keys and sound](https://github.com/astrobleem/rev88/blob/60cfb82ea0e0bed35da3c34e9b21a2eef8213d58/w16/PLAY.TXT)
· [How the wheel, smoke and exhaust work](https://github.com/astrobleem/rev88/blob/60cfb82ea0e0bed35da3c34e9b21a2eef8213d58/tools/PIPE.md)

---

## Guide for the source in this checkout

REV/88 is a virtual engine bench for 8088-class PCs running DOS or ELKS
with W16. Tune an engine, listen to it hit the limiter, shift through six
gears and measure both 0–60 mph and the standing quarter mile.

[Quick start](#quick-start) · [ELKS with W16](#elks-with-w16) · [Hardware and sound](#hardware-and-sound) ·
[Try a timed run](#try-a-timed-run) · [Controls](#controls) ·
[Build from source](#build-from-source)

## What you can do

- **Build your own engine.** Change cylinder count, bore and stroke.
  Watch the displacement, torque and power change. Tune idle, flywheel,
  redline, exhaust tone and firing pattern.
- **Add boost.** Choose natural aspiration, turbocharging or a belt-driven
  supercharger. Tune boost, lag, limiter behavior and shift timing.
- **Test under load.** Set vehicle weight from 500 to 3,000 kg or try
  the unloaded dyno roller. Compare tire speed with road speed and toggle
  traction control with **G**.
- **Compare runs.** See both elapsed times, the trap speed and your best
  results for the current tune. Press **V** to open CAR.
- **Watch the wheel and tailpipe.** Press **F7** for a low rear three-quarter
  view. The rear squats on launch and rises under braking. Look for
  moving grit, a tire gap during AIR, idle puffs and limiter flames.
  Press **F7** again to return to the same controls.
- **Keep your favorites.** Sixteen factory engines and eight personal garage
  slots, including weight, engine dimensions and both best times.

<p align="center">
  <img src="docs/screenshots/engine.png" alt="Twin Cam Four accelerating in first gear. The ENGINE panel shows the tuning controls, tachometer and live power curves." width="640"><br>
  <sub>Twin Cam Four on the throttle. Cyan traces horsepower and yellow traces torque. VGA at 640 × 480 with Sound Blaster 386 PCM.</sub>
</p>

## Quick start

Download the [DOS ZIP](https://github.com/astrobleem/rev88/releases/download/v1.4.0/REV88-DOS.zip) and extract all four executables into the same writable DOS directory. Developers can instead use the [source build instructions below](#build-from-source). Run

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
  <img src="docs/screenshots/setup.png" alt="REV/88 DOS setup with 640 × 480 VGA at 60 Hz and Sound Blaster 386 PCM selected." width="640"><br>
  <sub>Setup shows the command for your choices. Here it’s <code>REVGA.EXE /VGA60 /SB386</code>.</sub>
</p>

You can also start any dashboard directly.

| DOS command | What it starts |
| :--- | :--- |
| `REV` | Tandy 1000 graphics, native PSG + PC speaker |
| `REV /TWIN` | Tandy with an installed second PSG at 2C0h |
| `REVGA` | CGA, EGA or VGA graphics, PC speaker |
| `REVGA /SB` | PC graphics, Sound Blaster FM engine and digital effects |
| `REVGA /VGA60 /SB386` | 386+ and Sound Blaster 2.0+, continuous digital engine |
| `REV /MMB /TWIN` | Mindscape at 300h plus both Tandy PSGs and speaker |
| `REVGA /CMS` | PC graphics, CMS / Game Blaster at 220h |
| `REVGA /GUS` | PC graphics, Gravis UltraSound via ULTRASND |
| `REVPC` | Color text dashboard, PC speaker |

Start in neutral. Hold **W** to rev, tap **F** to latch full throttle, **I**
to cycle induction and **=** to increase boost. Shift with **E/Q**, cancel
the throttle with **S**, and press **Esc** to return to DOS.

For a portable reference, see the [DOS quick start](README.TXT).

## ELKS with W16

Download the [ELKS/W16 ZIP](https://github.com/astrobleem/rev88/releases/download/v1.4.0/REV88-ELKS.zip) and extract `REVW16.EXE` to a writable ELKS directory as `revw16.exe`. Developers can instead build with `sh w16/build.sh` using Open Watcom v2.
With [W16](https://github.com/astrobleem/elks-w16) installed, run
`w16 revw16.exe` from that directory. On a memory-constrained system, run
`exec w16 revw16.exe` to release the waiting shell (you will return to login
when the game closes). The compact launch was tested in a 608K/no-XMS VGA
emulator configuration; the garage may be unavailable at that memory level.
Save/load was verified on the roomier native ELKS/XMS configuration.
Physical Tandy qualification remains pending.

The bench shares the DOS engine model, tuning controls, both timers,
F7 camera and garage format. **Lean is the only W16 runtime distributed
with REV/88.** Use the matching Nano-X server, then follow the
[W16 key and setup guide](w16/PLAY.TXT). With the
[sound-enabled Lean W16 update](https://github.com/astrobleem/rev88/releases/download/v1.4.0/W16LEAN.TAR),
PC speaker audio starts automatically on ELKS kernels supporting the
bounded sound sequencer. No separate audio helper is needed for PC speaker.
Older W16 builds may remain silent unless configured for audio.
Advanced Tandy PSG, AdLib FM and PC-98 26/K FM still use the optional
[W16SFX development branch](https://github.com/astrobleem/elks-w16/tree/rev88-26k-sfx)
and its native helper. The PC-98 dashboard was verified with the 640×400 Nano-X
server in a real-mode ELKS emulator. Set `W16_SFX=26k` on PC-98.
See the [ELKS build and testing guide](w16/README.md) and
[W16 key reference](w16/PLAY.TXT).

## Hardware and sound

REV/88 uses 16-bit real-mode DOS and integer arithmetic. An 8086 or
8088 can run all three dashboards. Only the optional `/SB386` mixer
requires a 386 or later. No DOS extender or math coprocessor is needed.

| Display hardware | Mode | Executable |
| :--- | :--- | :--- |
| Color text | 80×25 | REVPC |
| CGA | 320×200, 4 colors | REVGA |
| EGA | 320×200, 16 colors | REVGA |
| VGA | 640×480 at ~60 Hz (default), or 320×200 at ~70 Hz | REVGA |
| Tandy 1000 | 320×200, 16 colors (mode 9) | REV |

All three dashboards share the engine, garage, vehicle and timing controls.
Graphics modes have the detailed instruments and live dyno plot. DOS
graphics and ELKS use pre-rendered frames for the F7 cutaway. The 80×25
text dashboard animates it with character art.

| Sound hardware | How to select |
| :--- | :--- |
| PC speaker | Default on color PCs |
| Tandy SN76489 PSG + speaker | Default with `REV` |
| Twin PSG | `REV /TWIN` (requires a second chip) |
| AdLib-compatible OPL2 FM | `/FM` |
| Sound Blaster FM + 8-bit PCM effects | `/SB` with matching DOS BLASTER settings |
| [Sound Blaster 386 PCM](#sound-blaster-386-pcm) | `/SB386` with 386+, DSP 2.0+, OPL and matching BLASTER settings |
| Mindscape Music Board (two AY-3-8910s) | `/MMB` at 300h or e.g. `/MMB:310` |
| Creative Music System / Game Blaster (two SAA1099s) | `/CMS` at 220h or e.g. `/CMS:240` |
| Gravis UltraSound Classic (GF1) | `/GUS` with matching DOS ULTRASND settings |
| Layered card + native sound | `/LAYER` or **O** while running |

Engine audio is synthesized in real time, with original mechanical effects
for the starter, shift clunk, exhaust pops, hiss and flutter. Press **M** to
mute. Use dedicated card resources. **Mindscape and CMS write directly to
the selected ports.** Check the [hardware notes](#hardware-notes) first.
Only choose Tandy or Twin PSG on compatible hardware. These ISA card
options are for DOS. ELKS provides direct PC speaker audio with the updated
W16 runtime, and the optional advanced W16SFX routes listed above.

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

1. Press **F4**, then **3** for the Twin Cam Four. Press **V** for CAR.
2. Press **T** to stage at idle in first gear, then **F** for full throttle.
   The 1,400 kg build reaches 60 mph in **9.43 s** without a shift.
3. Press **T** again. Tap **1** four times to drop to 1,000 kg and **F**
   to run again. The simulated time drops to **6.68 s**. **2** adds weight.
4. Press **F2** to save a tune and its best time. **F3** recalls it.

### Try a quarter mile

Start at the ENGINE panel. Choose **F4**, **3** for the Twin Cam Four.
Press **V** for CAR, tap **6** five times for 6AUTO and **G** for TC ON.
Leave the weight at 1,400 kg and the final drive at 4.08.

1. Press **T**, then **F**. Let it shift itself. The 0–60 split freezes
   first. The 1/4 MI clock keeps running until the car crosses 1,320 ft.
2. Press **T** to keep those times under LAST. Tap **8** four times and
   **0** six times to make the same four-cylinder engine 90 × 92 mm.
3. Press **F** again. Compare the results, then press **F2** to save.

| Bore × stroke | Displacement | Peak hp / Nm | 0–60 mph | Quarter mile | Trap |
| --- | --- | --- | --- | --- | --- |
| 86 × 86 mm | 1,998 cc / 2.00 L | 243 / 250 | 7.70 s | 15.90 s | 100 mph |
| 90 × 92 mm | 2,341 cc / 2.34 L | 259 / 270 | 7.03 s | 15.32 s | 102 mph |

<p align="center">
  <img width="48%" src="docs/screenshots/quarter-stock.png" alt="Stock 2.00 L Twin Cam Four. The quarter mile takes 15.90 seconds at 100 mph.">
  <img width="48%" src="docs/screenshots/quarter-tuned.png" alt="The same car at 2.34 L finishes in 15.32 seconds at 102 mph. LAST still shows the stock run."><br>
  <sub>Same car, same gearing. Going from 2.00 L to 2.34 L cuts 0.58 seconds off the quarter mile. Compare <strong>END</strong> with <strong>LAST</strong> on the right.</sub>
</p>

The table shows simulation results from `tests/quarter.c`. The graphical footer
shows the split until the car completes the quarter. CAR shows both clocks.
On the text dashboard both times are visible on every tuning page.

### Try wheelspin

Load the Blown Big Block with **F4**, **4**. On CAR, compare **ROAD**
with **TIRE**. Press **T** to stage. Hold **S** first, then hold **W** as well.
The front brakes hold the car still while the driven tire spins. Press
**F7** to watch the tire and exhaust. Release **S** while holding **W**
to launch. The clock starts when the car moves. Use both keys for this
test because braking cancels the **F** throttle latch.

Press **G** on any bench panel or in the cutaway to toggle traction
control. Factory builds start with TC off. With TC on, the engine cuts
torque at the grip limit. Stage again and try the same pull. A low-torque
build like the Sunday Single may keep its grip even with TC off.

The little yellow tire mark follows the wheel. The rear squats under
power, eases back as torque falls and settles as the tire grips.
Sustained slip above about 8 mph builds smoke at the contact patch.
The cloud disperses after you lift or switch TC on. In neutral you can
rev the engine, hear a pop and see a flame with the wheel at rest.

Watch the pavement below the tire. Doubling road speed doubles the
distance the flecks travel, even across skipped redraws. The foreground
moves about 48, 96 and 192 pixels per second at 30, 60 and 120 mph.
A stationary burnout leaves it still. Hit **S** at speed.
The stop lamp brightens, the rear rises and then settles as you stop.

**LIFT** means air pressure is taking weight off the tires. The rear
suspension extends while the tire stays on the road. In **AIR** both
tires clear the ground. The driven wheel can spin up freely even as
road speed falls. Watch the rear compress and rebound when the tires
touch down. Mass and speed determine whether the car can take off.
See [the 283 mph setup](tools/PIPE.md#the-283-mph-setup) to try it.

To try the same tune on the rollers, leave F7, press **V** for CAR and
tap **1** until **DYNO** appears, one step below 500 kg. Press **T**,
then **F7** and hold **W**. The tire drives the drums. The DYNO speed
is the roller equivalent. The pipe still puffs and flares, and the tire
stays clear of smoke. Press **2** on CAR to put the car back on the road.

<p align="center">
  <img width="48%" src="docs/screenshots/cga.png" alt="Four-color CGA in neutral. The exhaust flares at 0 mph with the rear tire at rest.">
  <img width="48%" src="docs/screenshots/dyno.png" alt="Tandy 1000 in first gear on the dyno. The tire drives the rollers at 60 mph without tire smoke."><br>
  <sub>F7 in DOSBox. Four-color CGA shows a throttle blip in neutral (left). The Tandy 1000 shows a 60 mph pull on the dyno (right).</sub>
</p>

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
| 3 / 4 (car panel) | Reduce / increase final drive |
| 5 / 6 (car panel) | Select gearbox |
| 7 / 8 (car panel) | Decrease / increase bore, 60–120 mm |
| 9 / 0 (car panel) | Decrease / increase stroke, 50–120 mm |
| H | Cycle engine layout |
| T | Stage at idle in first gear |
| W + S | At rest, apply throttle against the front brakes |
| G | Toggle traction control |
| F7 | Show or hide the wheel and tailpipe cutaway |
| U / O / P / M | Units / sound layering / Tandy native mix / mute |
| F2 / F3 / F4 | Save / load / factory builds |
| Esc | Quit |

The on-screen controls change with the current panel. **1–0** adjust
engine or sound parameters when those panels are selected.

## Build from source

Use Python 3 and an Open Watcom v2 environment with the 16-bit DOS
compiler, headers and libraries. Put `wcl`, `wcc` and `wlink` on PATH
and set WATCOM and INCLUDE for your installation. Run this from the source directory.

```sh
python3 build.py
```

Copy `REV88.EXE`, `REV.EXE`, `REVGA.EXE` and `REVPC.EXE` from
`build/` to a DOS directory. Standard Python builds the dashboard
and sound tables. The [Bloodshot wheel and exhaust frames](tools/PIPE.md)
are already packed in `pipeart.h` and `contact.h`.

For **native NEC PC-98 DOS**, run `sh pc98/build.sh` for REV98 and
`PC98_GRIT=1 sh pc98/build.sh` for REV98GR. The programs in
`build/pc98/` start silently. Check the installed board's port before
[enabling 26K audio](pc98/PLAY98.TXT). See the
[recorded audio results](pc98/PCM.md#recorded-results) for both ports.

To try it in DOSBox, mount only the build directory.

```sh
dosbox -c "mount c build" -c "c:" -c "rev88"
```

Set the emulated machine to suit the display you want to try. For example,
`machine=tandy` with Tandy audio enabled, or `machine=vgaonly` for VGA.
Emulator performance depends on its configuration. DOSBox does not emulate
PicoMEM's second PSG.

## Technical reference

The tuning model intentionally keeps its scope manageable for the 8088.
Open the sections for hardware details, save formats and how the engine works.

### Hardware notes

<details>
<summary>Setup, VGA timing and sound cards</summary>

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

#### Sound Blaster 386 PCM

For this build, choose **Sound Blaster 386 PCM** in the DOS setup menu.
Enter saves the choice as `SOUND=SB386`. You can also run `REVPC /SB386`
in color text or `REVGA /VGA60 /SB386` on a compatible VGA display. Use
the same BLASTER settings as for `/SB`.

1. Press **F4**, then **4** for the Blown Big Block. Listen to the idle.
2. Tap **W** a couple of times. Let the revs drop between taps.
3. Press **T**, **F7**, then **F** to launch. Use **S** to slow down.
4. Try **F4**, then **2** for the Turbo Six. Listen for the valve on lift.
   Press **O** to cycle outputs, or **M** to mute.

The DSP plays a continuous 12,500 Hz, unsigned 8-bit mono stream.
Each ignition adds a pressure pulse and its reflections to the exhaust.
RPM and firing geometry determine the intervals. Bore and stroke select
a runner size, and throttle and exhaust settings change its bark. Boost
and transmission whine follow their own phases. The starter, shift,
afterfire and turbo valve can overlap. `/SB` keeps its FM engine and
single-cycle digital effects. Both modes support `/LAYER`.

Use a 386 or later with a Sound Blaster 2.0, Pro or 16 compatible
with auto-init 8-bit DMA. A CPU or DSP older than that selects ordinary
`/SB`. Missing BLASTER settings or an unresponsive DSP leave FM active.
If OPL detection fails the program uses native audio. When audio IRQs
stop arriving, the driver stops the stream and switches to FM.

Run `REVPC /SB386 /DEMO` to check your machine. Look for `underruns 0`,
`late 0` and `restored 1` on exit. Use `/SB` if you hear breakup or see
late ticks. DOSBox-X with `core=normal`, `cputype=386`, `cycles=5000`,
SB16 at 220h, IRQ 7 and DMA 1 is a tested starting point. Emulator cycles
do not establish a minimum physical CPU speed. Real ISA hardware still
needs testing.

#### Other sound cards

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
<summary>Timing and garage details</summary>

### Compare two launches

On the CAR panel, **1** removes 100 kg and **2** adds 100 kg. The range
is 500–3,000 kg. One step below 500 selects the unloaded DYNO roller.
**ROAD** measures vehicle speed. **TIRE** shows the equivalent speed of
the driven wheel. A higher TIRE speed means the tire is slipping.

Both clocks run on every page, including F7. The first tick of forward
motion counts. Shifting, coasting and flight count too. The first split
is always 60 mph (96.56 km/h), at or above 3,284 normalized shaft RPM.
The quarter uses road distance, so a stationary burnout adds nothing.
On DYNO, the old roller 0–60 test still works and the quarter is off.

The quarter ends on the first tick covering 1,320 ft (402.336 m).
Each 60 Hz tick adds normalized road speed to the distance accumulator.
There are 7,344 units per meter. **TRAP** is the average speed over the
final 66 ft, with both crossings interpolated to 1/256 tick. **PB** is the
trap speed paired with the quickest quarter. **U** changes speed units.
The last trap stays visible until another finish. Elapsed times display
hundredths rounded from whole ticks. A slow car can finish the quarter
before it reaches 60 mph.

Stop or press **T** to rearm. A completed time stays visible until
restaging or moving off again. Each clock has a 99.98 s limit. ERR or
RETRY means that attempt cannot set a record. A performance edit clears
both bests and voids an attempt in motion. LAST keeps the previous finishes.
Sound, units and camera changes leave timing alone. Save manually after
a personal best to keep it on disk.

### Save and load

Press **F4** and a number to start a factory build. **Space** switches
between the two banks of eight engines. On the first page, try **4** for the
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

Version 1–3 `.ENG` files load with stock gearing. Version 1 supplies the default
1,400 kg weight. On recall, an older vehicle time appears as LAST so
you can set a fresh BEST on street tires. DYNO roller records retain
their BEST. Loading alone leaves the original file intact.

The writer uses the oldest format that can hold the tune.
In a 44-byte version 3 file, the low five bits of
the weight byte store mass in 100 kg steps, with zero for DYNO. The high
three bits hold 1 for Street (TC off) or 2 for TC on. A little-endian
word holds the best time in ticks, followed by the two check bytes.
Changing final drive or engine layout uses a 46-byte version 4 file.
A nonstock gearbox uses a 47-byte version 5 file.

A custom bore or stroke, or a completed quarter-mile best, uses a 53-byte
version 6 file. After the gearbox byte come bore and stroke in mm (zero
pair for stock), best quarter in ticks and that run’s trap speed in normalized
road units. The last two values are little-endian words. Two check bytes
follow. Partial runs and LAST stay in memory. Versions 1–5 load with
factory geometry and no quarter record. Use a separate slot if you also
play an older version, which cannot open v6.

Loading restarts in neutral. The engine, boost, limiter, pops, sound
settings, weight, TC setting, both records and Tandy mix travel with the
build. Units, card routing, mute and /TWIN stay local. The DOS bench
releases the keyboard, timer and sound card IRQ hooks for the garage.

</details>

<details>
<summary>Engine and vehicle model, performance data and implementation</summary>

### What to tune

The [reference](https://keir.is/revving) inspired the interaction. The
graphics, motor and synthesis in this project are original. This is the
practical subset in the DOS build.

| Reference area | REV/88 treatment |
| --- | --- |
| Engine internals | Three base curves, cylinder count, bore, stroke, torque, idle, flywheel mass and redline |
| Firing pattern and exhaust | Three pulse patterns, one exhaust control for tone and noise, switchable pops |
| Forced induction | Natural, turbo or belt blower, adjustable boost, turbo lag, whine, hiss or flutter |
| Transmission | Seven selectable gearbox presets, adjustable final drive, automatic clutch slip, manual clutch override, neutral, throttle latch and roller brake |
| Limiter | Timed ignition cuts with adjustable duration or smooth RPM hold |
| Vehicle | Adjustable mass, wheelspin, traction control, 0–60, quarter-mile elapsed time, trap speed and saved bests |
| Measurements | Speed, estimated live and peak mechanical hp and Nm, full-load plot and RPM cursor in graphics modes |

Firing patterns shape a chip effect. The model uses a torque curve for
each engine family. CAR 3/4 adjusts final drive (2.48–5.52 in 0.04 steps);
5/6 selects a stock six-speed, muscle wide four-speed, rally close five-speed,
sport close six-speed, touring six-speed, 6AUTO or CVT. Gear counts, ratios and shift
interruptions all differ. Swapping the gearbox selects neutral. 6AUTO selects drive with E
and then shifts automatically with throttle-sensitive upshift and kickdown.
T stages in drive. CVT adjusts the ratio continuously to hold
a pedal-dependent engine speed; use the same drive controls. It omits detailed
cylinder pressure, pipe acoustics and individual valve settings.

### What changes when I bore or stroke the engine?

On **CAR**, each tap changes the selected dimension by 1 mm. Bore is the
cylinder diameter. Stroke is piston travel. The swept volume in cc
is π × bore² × stroke × cylinders / 4,000 with both lengths in mm. CAR
shows the total in cc and liters, plus the count and cc per cylinder.
The total is rounded once, independently of the per-cylinder figure.
Liters use the displayed cc divided by 1,000, rounded to two decimals.
The twin rotor has two fixed 654 cc rotors and shows N/A for both
piston controls. Switching back restores the piston settings.

The pushrod family starts at 105 × 95 mm. Turbo and twin cam start at
86 × 86 mm. The torque knob rates the whole engine at those dimensions.
Stock curves are unchanged. Cylinder count still affects firing and the
curve center. For a custom bore or stroke, the torque multiplier is
`2V / (V + V0)`, using current and reference cc per cylinder. This models
diminishing returns with fixed heads. Base torque tops out at 900 Nm
before boost. Each extra mm of stroke moves the curve 30 rpm lower and
each extra mm of bore moves it 10 rpm higher. The model leaves vehicle
weight and the rev limiter under your control. These are illustrative
relationships for comparing tunes.

### What determines acceleration?

Vehicle mode starts at 1,400 kg. At 60 Hz the simulation multiplies
available torque by throttle and gearing. An approximate wheel force of
11 times geared torque in Nm includes the final drive, tire radius and
drivetrain losses. Rolling resistance, speed-squared air drag and engine
braking oppose that force. Dividing the net force by vehicle mass gives
acceleration. Fractional shaft RPM carries forward between ticks.

Street tires can transmit 6 newtons of drive force per kg before
breakaway and 5 while sliding. Holding both pedals at rest lowers these
limits to 4 and 3. Excess force spins the tire. TC limits the delivered
torque to keep it gripping. The 1,400 kg Blown Big Block takes **5.70 s**
to reach 60 mph with TC off and **4.73 s** with TC on, using the same
shift points. A lighter build can lose grip sooner and take longer.

Each additional cylinder shifts the center of the torque curve by 100 RPM.
The flywheel setting controls free-rev inertia. The speedometer uses reference shaft units normalized to
a 4.08 final drive and 2.00 m tire circumference. At 3,400 normalized RPM it
reads 100 km/h or 62 MPH. Selecting DYNO restores the original roller.

These simulated 0–60 mph times use street tires with TC off. Stage with
**T**, use full throttle and shift up 100 RPM below redline. The vehicle
test repeats the comparison across the first eight factory builds.

| Build | 1,000 kg | 1,400 kg | 2,000 kg |
| --- | ---: | ---: | ---: |
| Blown Big Block | 5.72 s | 5.70 s | 5.68 s |
| Turbo Six | 5.73 s | 5.55 s | 6.30 s |
| Rally Five | 5.72 s | 5.67 s | 6.55 s |
| Grand Tourer V12 | 5.73 s | 5.60 s | 6.95 s |
| Pushrod Eight | 5.72 s | 5.40 s | 7.78 s |
| Boosted Triple | 6.08 s | 7.65 s | 11.07 s |
| Twin Cam Four | 6.68 s | 9.43 s | 13.72 s |
| Sunday Single | 19.82 s | 28.78 s | 43.70 s |

### How it works

* setup.c draws the text menu and runs the selected EXE from the
  launcher's directory. choices.c maps validated settings to a fixed
  set of arguments. The launcher and dashboards share the BIOS adapter
  check in adapter.c, supported port lists in cards.c and the environment
  parsers in blaster.c and gusconf.c.
* sb.c checks the CPU and DSP before calling mix386.c. The 60 Hz service
  renders at most two 128-byte blocks per tick into scratch space. The
  sound IRQ acknowledges completion and advances a counter. Immediately
  before each copy into the 1 KiB DMA ring, the driver checks that counter
  again. It leaves the current block and the following block untouched,
  since DMA keeps moving even with interrupts masked. Each skipped block
  counts as one underrun. The queue starts with three silent blocks
  (30.72 ms) and targets four blocks ahead of the active one. Each
  garage visit stops DMA, restores the interrupt and resets the playback
  position before restarting. tools/pulse.py generates the pressure waves.
* track.c times each run from road motion. motor.c tracks tire speed
  separately and advances the wheel angle for F7. A damped spring uses
  the force at the tire, vehicle weight and torque cuts to animate the
  rear suspension. Neither body travel nor smoke affects acceleration.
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
  Drawing and the peak scan happen with updates enabled. For F7, pipe.c
  plays [pre-rendered Bloodshot artwork](tools/PIPE.md) with independent
  wheel, body, road, exhaust, smoke and dyno layers. It reuses the DOS garage
  workspace while the camera is active. Visual rotation is capped for
  visibility at speed. CAR reports the simulated tire and road speeds.
* pcgfx.c converts changed areas of a 32 KiB packed dashboard into
  interleaved CGA mode 04h, planar EGA mode 0Dh, planar VGA mode 12h
  or packed VGA mode 13h. In CGA the F7 wheel, lamp, pavement and smoke
  use native two-bit pixels. Two bank copies put the changing strips on
  screen. Mode 12h doubles each pixel horizontally and
  maps every five source lines to twelve scanlines to fill a 4:3 screen.
  In EGA and mode 12h, the driver finishes all four color planes of
  each four-row band before moving down the screen. This keeps a moving
  wheel from flashing a whole frame of stale color planes. The picture
  can still tear during a repaint on a slow machine.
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
The build regenerates the packed dashboard, five mechanical effects and
ten GF1 loops with tools/dash.py, tools/effects.py and tools/gus.py
using standard Python.
The usual flags include -bt=dos -0 -ms -ecc -os -s. Only mix386.c
uses -3 in a separate code segment with far entry points. All code
reachable from interrupts uses the small model without stack probes.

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
  tests/grip.c motor.c track.c factory.c dyno.c -o build/grip
./build/grip
for name in inset lift quarter; do
  cc -std=c89 -pedantic -Wall -Wextra -Werror -I. \
    "tests/$name.c" motor.c track.c factory.c dyno.c -o "build/$name"
  "./build/$name"
done
cc -std=c89 -pedantic -Wall -Wextra -Werror -I. -Ilibtandy/include \
  tests/configs.c w16/frame.c motor.c track.c factory.c dyno.c timbre.c \
  synth.c libtandy/src/lt_chip.c -o build/configs
./build/configs
for layout in DOS_MODEL REV_W16; do
  cc -std=c89 -pedantic -Wall -Wextra -Werror -I. -D"$layout" \
    tests/film.c pipe.c motor.c track.c factory.c dyno.c -o build/filmtest
  ./build/filmtest
done
cc -std=c89 -pedantic -Wall -Wextra -Werror -I. \
  tests/settings.c choices.c cards.c -o build/settings
./build/settings
cc -std=c89 -pedantic -Wall -Wextra -Werror -I. \
  tests/duotest.c duo.c timbre.c motor.c factory.c track.c dyno.c -o build/duotest
./build/duotest
python3 tools/effects.py
python3 tools/pulse.py
cc -std=c89 -pedantic -Wall -Wextra -Werror -I. -Ibuild \
  tests/pcm386.c mix386.c timbre.c motor.c factory.c track.c dyno.c -o build/pcm386
./build/pcm386
python3 tools/gus.py
cc -std=c89 -pedantic -Wall -Wextra -Werror -I. -Ibuild -DGUS_TEST \
  tests/gustest.c gus.c gusconf.c timbre.c motor.c factory.c track.c dyno.c -o build/gustest
./build/gustest
```

After `python3 build.py`, run `sh tests/sb386.sh` with Open Watcom v2
and DOSBox-X on PATH. This compares PCM checksums across the host and
the 16-bit DOS mixer, records the VGA demo through the emulated SB16,
checks for silence and clipping, and runs the 8086 fallback. It covers
all 16 engines, the maximum V12, mute and simultaneous effects.
A DOS regression injects completions during either render and checks
every byte of the ring across skipped deadlines and counter wrap. The
last demo deliberately slows the 386 to 1,550 emulator cycles and
requires reported underruns and a clean exit with `restored 1`.

On Linux with Open Watcom v2 and DOSBox-X on PATH, run
`sh tests/quarter16.sh`. This runs the quarter test as a 16-bit DOS
program with 8086 emulation. A 32-bit host can miss overflow in the
stock-axle roller calculation. On a 120 × 120 mm Turbo Six set to
700 Nm and 20 psi, both 4WIDE first and CVT at maximum reduction should
add 257 shaft units at 4,800 rpm and 261 at peak torque in one tick.
The test also checks a CVT ratio change across the signed limit,
nonstock axles and full-throttle pulls from idle.

Run `python3 tests/panels.py` to check the banked dashboard, CAR panel,
both F7 frame sets, the stop-lamp exposures and the ground under the tires.
With DOSBox and Open Watcom configured, `sh tests/cga.sh` compares
1,916 CGA camera frames and 594 dashboard and view-switch frames.
It also times three drawing workloads. See the
[CGA measurements](tools/PIPE.md#cga-measurements).

For native PC-98 DOS, see [26K capture and verification](pc98/PCM.md).
Run `sh tests/pc98opn.sh` to test the YM2203 register writes and
`python3 tests/test_pc98pcm.py` to check the detector with synthetic
samples. Use `tests/pc98pcm.py` on the WAVs from each F7 build.

Run `python3 tests/effects.py` to check the five synthesized PCM clips,
their attack and decay, the timing of the turbo flutter and the 7,200-byte
bank size. See [W16 audio tests](w16/README.md#build-and-check) for the
optional native helper checks.

The tests use a C89 host compiler. The setup test uses
a fresh CFGTEST directory and checks all 21,000 combinations for normal
launches and video tests, file replacement, malformed settings and
conflicting files. The save test creates
a new SAVETEST directory and refuses to reuse an existing one. It checks
old and new formats, malformed files, slot conflicts and round trips of the first eight factory
builds, comparing both PSG command streams under identical inputs.

The engine test checks speed conversion, roller inertia, tuning limits,
boost, shifts, power, muting, key decoding and over 40,000 randomized
steps. The vehicle test checks all 24 weight comparisons above and
the 0–60 clock. The quarter test checks dimensions, rotary behavior,
curve changes, distance and trap crossings, slow finishes, both record
pairs, restarts and timed manual, automatic and CVT launches.
The grip test compares traction control on and off,
checks the driven wheel angle, brake release, load transfer and smoke
buildup and decay. The lift test drives a 1,200 kg car through takeoff,
braking and recovery. The film test checks both memory layouts through
timer wrap, skipped frames, repeated landings, restaging, idle, limiter
cuts, stop-lamp changes and dyno transitions.
See [frame comparisons](tools/PIPE.md#compare-16-bit-playback) to check
the assembly paths against the portable renderer.
The audio test checks OPL register writes, layered output,
effect triggers and BLASTER parsing across all sixteen factory builds.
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
