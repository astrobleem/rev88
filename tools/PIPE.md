# F7 wheel and exhaust camera

REV/88 has one engine bench. F7 changes the camera and leaves the same
engine, controls, sound and clock running. The DOS graphics versions and
W16 use the original [Bloodshot scene](revpipe.blood). REVPC draws the
same events with text characters. Everything needed at run time lives
in the executable. A normal build uses the checked-in `pipeart.h` and
`contact.h` tables. No renderer or movie file is required at runtime.

## What to try

1. Load the Blown Big Block with **F4**, **4**. Press **F7**. Watch the
   small puffs at idle. Hold **W** in neutral. The wheel stays put while
   the pipe flares on limiter cuts. Lift for the exhaust pops.
2. Press **T**, hold **S** and add **W**. Look for SPIN at 0 mph. The rear
   squats, the yellow tire mark starts moving, and smoke rolls out of
   the contact patch. A brief slip or a weak engine may make no smoke.
3. While holding both pedals, press **G**. TC CUT unloads the suspension
   and stops the spin. The old smoke drifts away. Toggle TC off again and
   release **S** to launch. Road motion starts the timer.
4. Watch the grit at the bottom of the screen as you accelerate. Hit
   **S**. The lamp gets brighter and the rear lifts. Ease off or come to
   a stop and the tail settles. The front brakes can hold the vehicle
   at rest without leaving the rear suspension extended.
5. Release both pedals. Return with **F7**, press **V** for CAR and tap
   **1** until DYNO appears. **T**, **F7**, **W** spins the tire on the
   stand. The steel drum turns the other way. There is no road squat
   or tire smoke. The exhaust still works. The speed shown on the stand
   is the roller equivalent. On CAR use **2** to restore vehicle weight.

## The 283 mph setup

In a fresh copy of the preview kit, load **FLIGHT 88** with **F3**, **8**.
Use **T** to stage, **F7** to change the view and **F** to hold the throttle
open. Leave the transmission in AUTO and traction control on. The same
setup is reproducible without a save. Start with **F4**, **1** and keep the
Pushrod Eight defaults except for the following changes.

| Adjustment | Setting |
| --- | --- |
| Cylinders, torque, redline | 12, 700 Nm, 8,500 rpm |
| Induction, pressure | Supercharger, 20 psi |
| Vehicle mass, gearbox | 1,200 kg, AUTO |
| Final drive, TC | 4.76, on |

At 60 simulation ticks per second, takeoff occurs 3,380 ticks after
applying gas, about 56.3 seconds. **LIFT** means the suspension is
extending. The tires still touch. At **AIR**, both wheels rise and
the driven wheel can accelerate while road speed drops. The gap peaks
at eight rows. When you land, the tires catch first and the body
compresses and rebounds. Press **S** to stop the pull. AIR lasts less
than a second on this tune and a slow adapter can skip some poses.
Other builds can lift earlier or stay on the ground.

## How playback works

The camera is 16.5 cm above the road. A recessed mesh grille carries the
88 badge. A dark inner liner closes the wheel arch behind the tread.
The Bloodshot scene has a separate wheel, body and roller cradle. The
1280x880 reference and 640x440 spin frames reduce to 320x182 with tall DOS
pixels on a 4:3 screen. The remaining 18 rows hold gear, RPM, speed, grip
status and the return key. Ordered dithering stays fixed in screen space.

* **Wheel.** Each of the 24 source angles advances 2.5 degrees. The tread
  repeats 24 times per turn. The six spokes repeat every 60 degrees.
  Integrating several angles in linear light gives a second bank for fast
  rotation. Each bank stores three one-bit tread exposures and four two-bit
  metal exposures. A single yellow mark on the sidewall gives the eye one
  reference per revolution. At low speed the loops use the actual angle.
  At speed, bounded forward steps and a longer exposure avoid a stopped or
  backward-looking wheel on a slow screen. Use TIRES on CAR for measurement.
  Eight groups of eight pixels follow the underside of the bumper.
  For each exposure the game keeps 40 extra bytes of tread, five rows
  per group. Compression hides rows from the top. Rebound reveals the
  current angle even if the last change of stance happened at rest.
  The first five rows of tire in the roller bed also turn with the wheel.
  The drum starts to cover the rubber at row 141.
* **Pavement.** Each 60 Hz tick adds the unrounded road speed to a separate
  distance counter. Foreground grit moves down and left at about 96
  source pixels per second horizontally at 60 mph and 192 at 120 mph.
  The far layer moves at three quarters of that speed. Both use absolute
  distance so missed frames and returning to F7 preserve travel. Text
  mode maps each 524,288 units to 80 columns. The shadow stays below
  the car. The ground stays still at zero road speed
  and on the dyno, even when the driven wheel is spinning.
* **Load transfer.** The spring follows tire force and mass. Travel ranges
  from five rows of compression to five of extension. The body, badge,
  glowing lamp, pipe, flame and vapor share that height while the arch
  moves around the tire. The brake response tapers over the last 3 mph.
  The lamp uses a reversible difference between two Bloodshot exposures.
* **Road contact.** The original air pressure and mass thresholds, grip,
  wheel force and landing hysteresis remain in motor.c. LIFT extends the
  spring. Only AIR raises the axle. A short visual ramp follows time
  airborne and the pressure remaining before contact. The newly exposed
  floor comes from the Bloodshot gap and grazing-light passes. Touchdown
  gives the body an impulse. These display values never change acceleration,
  the 0–60 clock or saved builds. REVPC rounds the travel to text rows.
* **Exhaust.** Eight density masks give idle vapor a repeating cadence
  based on the idle setting. A limiter event or pop lights the pipe.
  The motor holds a short flash across several ticks for slow adapters.
  The jet starts inside the rolled lip. A blue cone feeds a white core
  and a turbulent amber plume. The flash pass lights the sleeve and rim. There are six hot exposures on DOS and four on W16.
* **Smoke.** The offline solver injects density behind the slipping
  contact patch, advects it in three dimensions, projects the velocity
  field and integrates light along camera rays. The wheel and body block
  the flow and cast shadows. The bake groups twelve opacity samples per
  tile, with four screen pixels per sample on each axis. A shared dictionary
  of 128 tiles plus 24 maps of 180 indices costs 5,856 bytes. Sixteen
  coverage levels preserve the spinning wheel beneath the haze. At run
  time the difference between driven tire and road speed controls buildup
  and spread. Slip under about 8 mph adds no smoke. It clears faster as
  road speed increases. Switching to DYNO clears any remaining cloud.
* **Rollers.** The near drum has one third of the tire radius. The camera
  projects its ribs onto eight steps across the steel face. The guards,
  bearing block and caution stripes stay fixed. The drum covers the lower
  tread. Its shadow and the rotating tread restore independently.

The 16-color DOS renderer keeps a clean 108-row background in the same 22,800 bytes
used for the garage. Only one is visible at a time. In small-model DOS
the fast paths expand rubber and metal and composite four smoke rows into
the four 8 KiB banks together. The portable path produces identical pixels.

The CGA camera uses the same allocation for a two-bank four-color plate,
tile densities, spans and color tables. After conversion it reuses the
upper part of the packed drawing surface for the fast tread and rim
exposures. Six exhaust patches sit beside the cold pipe and drum ribs.
The strip under the car serves two purposes. On the ground it holds
256 pairs of smoke masks. Each lookup covers eight pixels on four
scan lines. A clear run goes straight to video RAM. During AIR the
source row changes at scanout and that same memory holds the exposed
road and both tire silhouettes. Remaining haze uses the single-sample
masks in flight. The table rebuilds the next time smoke needs it.

REVGA also caches both row addresses for each step of the tire mark
in the 16-color renderer's unused clip buffer. The dashboard groups
sprite rows into one copy operation and uses needle positions baked
by `tools/dash.py` at build time. Only changed digits and regions are
sent to the adapter. Leaving F7 restores the dashboard before the
garage can reuse its buffer. A DOS small-model build of REVGA uses
about 10 KiB more disk space for the precomputed needle paths.

W16 uses a single packed surface and rebuilds the clean region when smoky.
It samples every other smoke map. The active Win16 resource holds
13,606 bytes for the dashboard or 7,342 for the camera. F7 also
loads one temporary resource at a time for backgrounds, wheel frames
and exhaust. On ordinary W16 the GDI adapter groups
2x2 camera pixels and leaves the instrument row at full detail. With the
optional W16P4 server, the same EXE sends packed device indices at full
camera resolution. It yields between completed strips on slow displays.
The [Win16 guide](../w16/README.md#developer-only-full-detail-display-experiment) describes
the handshake and pixel comparison.

## Rebuild the art

Only the offline bake needs [Bloodshot](https://github.com/anomalyco/bloodshot),
a C++17 compiler with OpenMP, NumPy and Pillow. Use the CPU tracer on Linux.
The original bake used Bloodshot revision
`7c64a94110ee9d2d0caf14271bce71fd6f809d46`. Build it separately. Start at the
REV/88 repo root with BLOODSHOT_ROOT pointing to that source tree.

```sh
set -e
cp tools/revpipe.blood "$BLOODSHOT_ROOT/src/examples/flagship/"
(
    cd "$BLOODSHOT_ROOT"
    export BLOODSHOT_TRACE=cpu
    ./scripts/bloodshot verify revpipe
    BLOODSHOT_SPP=18 ./target/revpipe --size 1280x880 --stills target/plates \
        --at f0,f24,f35,f60,f63,f65
    BLOODSHOT_SPP=18 ./target/revpipe --size 640x440 --stills target/plates \
        --at f1,f2,f3,f4,f5,f6,f7,f8,f9,f10,f11,f12,f13,f14,f15,f16,f17,f18,f19,f20,f21,f22,f23
)
mkdir -p build/volume
g++ -std=c++17 -fopenmp -O3 -ffast-math -march=native -Wall tools/volume.cpp -o build/volume/smoke
python3 tools/smoke.py >build/volume/drive.dat
OMP_NUM_THREADS=1 build/volume/smoke build/volume build/volume/drive.dat 76 240 165 4 88
python3 tools/bakepipe.py "$BLOODSHOT_ROOT/target/plates" build/volume pipeart.h
python3 tools/contact.py "$BLOODSHOT_ROOT/target/plates" contact.h
python3 tests/panels.py
```

The sequence file gives time, slip, heat, exhaust power and jet length per
tick. The solver arguments after the file are cells per metre, width,
height, frame stride and first output tick. It warms up from tick zero.
The 32 premultiplied RGBA frames feed a loop with overlapping exposures
at the join. Floating-point rounding can vary by compiler and CPU.

Every angle in frames 0 through 23 renders the complete rear assembly.
Frame 0 supplies the cold outlet and frame 24 supplies its flash lighting.
The mouth projects to (66.5, 102.5). Keep the gap between the collar and
tire in shadow and align both the jet and idle vapor with the mouth. DOS
reserves the larger of the hot patch and the 1,920-byte idle patch
before the wheel schedule in the shared workspace.

Frame 35 supplies the stand. Frames 25 through 31 give seven body pitch poses
for offline film work. Frames 35 through 58 cover a full wheel cycle on
the drums. Frame 59 adds the light pass on the stand. Frame 60 shows the
brake lamp. Frames 61–64 show braking, unloaded suspension, both wheels
off the road and compression on landing. Frame 65 lights the pavement
beneath the wheels. To rebuild only `contact.h`, render frames 0, 60, 63
and 65 at the same 18 samples per pixel. Run `tools/contact.py` as above.
The remaining poses are visual references for the moving layers.
If the lens changes, check the projection, arch edges and masks in
`tools/bakepipe.py`, `tools/contact.py` and `tools/volume.cpp`.

## Compare 16-bit playback

The host test checks idle, cuts, both pedal inputs, traction, key-off,
dropped repaints, frame restoration, timer wrap and the moving stand.
Its optional `sample` argument writes raw 320x200 packed frames in a
fixed order. To compare both renderer layouts with an 8086, install
Open Watcom v2 and DOSBox and use a new test directory per layout.
Run this from the source root with a POSIX shell.

```sh
set -e
root=$PWD
mkdir -p build
for mode in DOS_MODEL REV_W16; do
    (
        cd "$(mktemp -d "$root/build/film.XXXXXX")"
        set -- "$root/tests/film.c" "$root/pipe.c" "$root/motor.c" \
            "$root/track.c" "$root/dyno.c" "$root/factory.c"
        cc -std=c89 -pedantic -Wall -Wextra -Werror -O2 -D"$mode" -I"$root" "$@" -o host
        ./host sample
        mv PIPE.RAW reference.raw
        wcl -q -bt=dos -0 -ms -ecc -os -s -w4 -wx -i="$root" -D"$mode" \
            -k4096 -fe=FILM.EXE "$@"
        dosbox -c 'mount c .' -c 'c:' -c 'cycles 45000' \
            -c 'film sample >result.txt' -c 'exit'
        grep 'checks passed' RESULT.TXT
        cmp reference.raw PIPE.RAW
    )
done
```

This compares the packed surfaces before display scaling. The W16 variant
exercises the smaller frame set and portable decoder under DOS. The
host tests in w16/check.sh also compare the ordinary byte arrays with
the Win16 resources across 45 saved frames. They also check repeated
view changes and recovery.
Check actual GDI presentation, file operations, sound and exit in an ELKS
guest as described in [the W16 guide](../w16/README.md).

## CGA measurements

With Open Watcom v2, Python 3 and DOSBox 0.74-3 installed, run
`sh tests/cga.sh` on Linux. Allow 90 MB free. The script uses a separate
directory under `build/` and prints its name. It runs the benchmark at
2,000 fixed cycles, then checks the palette, bank order and dirty
rectangles. For each of 1,916 frames, two DOS executables read all
16,000 visible bytes at B800h. One uses the full 16-color camera and
converts the entire display. The other uses native CGA updates. The
files must match exactly. The extra 1,600 stress frames combine skipped
updates, extreme travel, brake changes, fading smoke, rollers and AIR.

The other 594 frames sweep every reachable needle angle, roll digits
over, change pages and switch between the dashboard and camera. A
second build compiled with `REV_PANEL_REFERENCE` uses the ordinary
glyph and needle routines with a full dashboard flush. The test
compares both CGA banks after each draw.

`bench.exe` runs on a DOS CGA machine without writing any files.
Each pass times 120 draws after an initial untimed draw. Each measured
draw includes three motor steps. Driving uses the automatic Blown Big
Block with TC. Smoke uses the same engine with TC off and both pedals
down after 120 ticks of warm-up. The timing harness omits keyboard and
sound interrupts. For comparison, build the same `tests/cgaperf.c`
against the original preview sources and headers, including their
original `motor.h`. Use the same compiler, adapter and CPU for each run.

| 120 draws, elapsed seconds | Preview b43c428 | F7 camera | Throughput |
| --- | ---: | ---: | ---: |
| Dashboard | 10.271 | 4.724 | 2.17× |
| F7 driving | 73.874 | 12.194 | 6.06× |
| F7 dense burnout | 179.221 | 22.080 | 8.12× |

These measurements predate the new tread and exhaust. They used the MartyPC 0.4.1 core,
IBM 5160, 4.772727 MHz 8088, wait states on, 640 KiB, CGA and GLaBIOS.
The DOS clock is coarse. A separate `REVGA /CGA /DEMO` run with the
actual timer, input and speaker rendered 554 frames over 871 ticks,
up from 261. Both reported zero late ticks and restored the timer.
A real XT or a different emulator can differ. The 60 Hz engine
update rate is independent of the number of display repaints.
