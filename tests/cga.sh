#!/bin/sh
# Run from a Linux host with Open Watcom v2 and DOSBox 0.74 configured.
# Use a disposable directory so no save or capture is ever replaced.
set -eu
cd "$(dirname "$0")/.."
root=$PWD
mkdir -p build
python3 tools/dash.py
cd "$(mktemp -d "$root/build/cga.XXXXXX")"
compile() {
    name=$1
    shift
    wcl -q -bt=dos -0 -ms -ecc -os -s -w4 -wx -k4096 -dPC_ONLY \
        -i="$root" -i="$root/build" -i="$root/libtandy/include" \
        -fe="$name.exe" "$@" "$root/pcgfx.c" "$root/adapter.c" \
        "$root/libtandy/src/lt_gfx.c" "$root/libtandy/adapters/lt_dos.c" \
        "$root/libtandy/adapters/lt_dos_app_dos.c"
}
run() {
    cat >test.conf <<END
[dosbox]
machine=cga
[midi]
mpu401=none
[cpu]
core=normal
cycles=$1
END
    shift
    SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
        dosbox -conf test.conf -c 'mount c .' -c 'c:' "$@" -c 'exit'
}
set -- "$root/pipe.c" "$root/motor.c" "$root/track.c" "$root/dyno.c" "$root/factory.c"
compile bench -dPC_GRAPHICS "$root/tests/cgaperf.c" "$root/tandy.c" \
    "$root/speaker.c" "$root/timbre.c" "$@"
echo "Test files are in $PWD"
run 2000 -c 'bench > bench.txt'
grep 'dash .* road .* smoke ' BENCH.TXT

compile video "$root/tests/video.c"
compile ref -dCGA_STRESS "$root/tests/cgafilm.c" "$@"
compile fast -dCGA_STRESS -dPC_GRAPHICS "$root/tests/cgafilm.c" "$@"
run 80000 -c 'video >video.txt' -c 'ref ref.raw >ref.txt' -c 'fast fast.raw >fast.txt'
grep 'CGA .* passed' VIDEO.TXT
for game in REF FAST; do
    grep '1916 CGA frames captured' "$game.TXT"
    test "$(wc -c <"$game.RAW")" -eq 30656000
done
cmp REF.RAW FAST.RAW
echo 'All 1,916 frames of native and reference CGA video memory agree.'

# Repeat with the 16-color dashboard and full dirty area as reference.
set -- "$root/tests/cgadash.c" "$root/tandy.c" "$root/speaker.c" "$root/timbre.c" "$@"
compile panelref -dPC_GRAPHICS -dREV_PANEL_REFERENCE "$@"
compile panel -dPC_GRAPHICS "$@"
run 80000 -c 'panelref baseline.raw >base.txt' -c 'panel panel.raw >panel.txt'
grep '594 dash frames' BASE.TXT
grep '594 dash frames' PANEL.TXT
test "$(wc -c <BASELINE.RAW)" -eq 9504000
cmp BASELINE.RAW PANEL.RAW
echo 'All 594 dashboard and view-switch frames agree.'
