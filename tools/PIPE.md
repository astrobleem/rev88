# F7 wheel and exhaust camera

REV/88 has one engine bench. F7 changes the camera and leaves the same
engine, controls, sound and clock running. The DOS graphics versions and
W16 use the original [Bloodshot scene](revpipe.blood). REVPC draws the
same events with text characters. Everything needed at run time lives
in the executable. The regular build uses the checked-in `pipeart.h`.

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
4. Release both pedals. Return with **F7**, press **V** for CAR and tap
   **1** until DYNO appears. **T**, **F7**, **W** spins the tire on the
   stand. The steel drum turns the other way. There is no road squat
   or tire smoke. The exhaust still works. The speed shown on the stand
   is the roller equivalent. On CAR use **2** to restore vehicle weight.

## How playback works

The camera is 16.5 cm above the road. A recessed mesh grille carries the
88 badge. A dark inner liner closes the wheel arch behind the tread.
The Bloodshot scene has a separate wheel, body and roller cradle. At
1280x880 the composition leaves room to reduce to 320x182 with tall DOS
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
* **Load transfer.** At 60 Hz a damped spring follows delivered tire force
  per unit mass. It unloads on a cut, on lift and under TC. The picture
  shifts just the sprung body, including lamps, badge and pipe. The wheel
  stays planted. Two scanline boundaries trace the arch. A five-row
  scratch area restores whatever the moving edges covered.
* **Exhaust.** Eight density masks give idle vapor a repeating cadence
  based on the idle setting. A limiter event or pop lights the pipe.
  The motor holds a short flash across several ticks for slow adapters.
  The jet includes the cold mouth, blue core, orange plume and reflected
  light. There are six hot exposures on DOS and four on W16.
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

The DOS renderer keeps a clean 108-row background in the same 22,800 bytes
used for the garage. Only one is visible at a time. In small-model DOS
the fast paths expand rubber and metal and composite four smoke rows into
the four 8 KiB banks together. The portable path produces identical pixels.
W16 uses a single packed surface and rebuilds the clean region when smoky.
It samples every other smoke map. The dashboard and wheel tables share
one 14,696-byte slot through Win16 resources, with reads only at startup
and on view changes. On ordinary W16 the GDI adapter groups
2x2 camera pixels and leaves the instrument row at full detail. With the
optional W16P4 server, the same EXE sends packed device indices at full
camera resolution. It yields between completed strips on slow displays.
The [Win16 guide](../w16/README.md#optional-full-detail-display) describes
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
        --at f0,f1,f2,f3,f4,f5,f6,f7,f8,f9,f10,f11,f12,f13,f14,f15,f16,f17,f18,f19,f20,f21,f22,f23,f24,f35
)
mkdir -p build/volume
g++ -std=c++17 -fopenmp -O3 -ffast-math -march=native -Wall tools/volume.cpp -o build/volume/smoke
python3 tools/smoke.py >build/volume/drive.dat
OMP_NUM_THREADS=1 build/volume/smoke build/volume build/volume/drive.dat 76 240 165 4 88
python3 tools/bakepipe.py "$BLOODSHOT_ROOT/target/plates" build/volume pipeart.h
python3 tests/panels.py
```

The sequence file gives time, slip, heat, exhaust power and jet length per
tick. The solver arguments after the file are cells per metre, width,
height, frame stride and first output tick. It warms up from tick zero.
The 32 premultiplied RGBA frames feed a loop with overlapping exposures
at the join. Floating-point rounding can vary by compiler and CPU.

The game uses frames 0 through 23 for the wheel, 24 for flame lighting
and 35 for the stand. Frames 25 through 31 give seven body pitch poses
for offline film work. Frames 35 through 58 cover a full wheel cycle on
the drums. Frame 59 adds the light pass on the stand. Only the stills
in the command above are needed to build the game art. If you change
the lens, also check the projection, arch edges and masks in
`tools/bakepipe.py` and camera constants in `tools/volume.cpp`.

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
the two Win16 resources, including repeated view changes and recovery.
Check actual GDI presentation, file operations, sound and exit in an ELKS
guest as described in [the W16 guide](../w16/README.md).
