#!/bin/sh
# A host with 32-bit int cannot catch signed 16-bit roller overflow.
# Build with the game's 8086 code generation and run a fresh DOS guest.
set -eu
cd "$(dirname "$0")/.."
root=$PWD
mkdir -p build
cd "$(mktemp -d "$root/build/quarter16.XXXXXX")"
echo "Test files are in $PWD"
wcl -q -bt=dos -0 -ms -ecc -os -s -w4 -wx -k4096 -i="$root" \
    -fe=quarter.exe "$root/tests/quarter.c" "$root/motor.c" \
    "$root/track.c" "$root/factory.c" "$root/dyno.c"
cat > test.conf <<'END'
[dosbox]
machine=cga
[cpu]
core=normal
cputype=8086
cycles=8000
[mixer]
nosound=true
[midi]
mpu401=none
mididevice=none
[autoexec]
mount c .
c:
quarter > result.txt
exit
END
mkdir home
HOME="$PWD/home" SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
    timeout 30 dosbox-x -fastlaunch -conf test.conf > guest.log 2>&1
cat RESULT.TXT
grep -q 'High-torque dyno checks passed' RESULT.TXT
grep -q 'Geometry, quarter-mile timing and trap speed passed' RESULT.TXT
