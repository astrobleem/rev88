#!/bin/sh
# Run python3 build.py first. Match the portable mixer's output to the
# actual Watcom -3 segment, then record a full 60 Hz run through the DSP.
set -eu
cd "$(dirname "$0")/.."
root=$PWD
cd "$(mktemp -d "$root/build/sb386.XXXXXX")"
echo "Test files are in $PWD"
set -- "$root/tests/pcm386.c" "$root/timbre.c" "$root/motor.c" \
    "$root/factory.c" "$root/track.c" "$root/dyno.c"
cc -std=c89 -pedantic -Wall -Wextra -Werror -I"$root" -I"$root/build" \
    "$@" "$root/mix386.c" -o host
./host > expected
wcl -q -bt=dos -0 -ms -ecc -os -s -w4 -wx -k4096 \
    -i="$root" -i="$root/build" -fe=check.exe "$@" "$root/build/mix386.o"
wcl -q -bt=dos -0 -ms -ecc -os -s -w4 -wx -k4096 \
    -i="$root" -i="$root/build" -fe=dma.exe "$root/tests/dma386.c" \
    "$root/blaster.c" "$root/duo.c" "$root/fm.c" "$root/gus.c" \
    "$root/gusconf.c" "$root/timbre.c" "$root/motor.c" "$root/track.c" "$root/dyno.c"
cp "$root/build/REVGA.EXE" "$root/build/REVPC.EXE" .
mkdir home
export HOME="$PWD/home" SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
run_guest() {
    cat > test.conf <<END
[sdl]
output=surface
showmenu=false
[dosbox]
machine=vgaonly
captures=.
show recorded filename=false
[cpu]
core=normal
cputype=$1
cycles=${4:-5000}
[mixer]
rate=48000
nosound=false
[midi]
mpu401=none
mididevice=none
[sblaster]
sbtype=sb16
sbbase=220
irq=7
dma=1
oplmode=opl2
[autoexec]
mount c .
c:
set BLASTER=A220 I7 D1 T6
$2
$3
exit
END
    timeout 65 dosbox-x -fastlaunch -conf test.conf > "$1-${4:-5000}.log" 2>&1
}
run_guest 386 'check > output.txt' 'dx-capture /a /-v REVGA /VGA60 /SB386 /DEMO > qa.txt'
tr -d '\r' < OUTPUT.TXT > actual
cat actual QA.TXT
cmp expected actual
grep -Eq 'SB386 12500 Hz PCM +blocks 14[0-9][0-9] +underruns 0' QA.TXT
grep -Eq 'ticks 871 .*late 0 +restored 1' QA.TXT

# Check the actual output, not just the IRQ count. Exclude the silent
# capture padding before and after the demo and inspect the center 10 s.
python3 - <<'PY'
import array, pathlib, sys, wave
path, = pathlib.Path('.').glob('*.[wW][aA][vV]')
with wave.open(str(path)) as f:
    assert f.getsampwidth() == 2 and f.getframerate() == 48000
    f.setpos(2*48000)
    samples = array.array('h', f.readframes(10*48000))
    if sys.byteorder != 'little':
        samples.byteswap()
    second = f.getnchannels()*48000
    assert len(samples) == 10*second
    peak = max(map(abs, samples))
    assert peak < 32767
    for i in range(0, len(samples), second):
        assert sum(x*x for x in samples[i:i+second]) > second * 100**2
    print('Captured 10 s of active PCM, peak', peak)
PY

run_guest 8086 'dma > dma.txt' 'REVPC /SB386 /DEMO > old.txt'
cat DMA.TXT OLD.TXT
grep -q 'DMA playback race and wrap checks passed' DMA.TXT
grep -Eq 'Sound Blaster FM .*samples [1-9]' OLD.TXT
grep -Eq 'ticks 871 .*late 0 +restored 1' OLD.TXT

# Force missed deadlines. The bounded timer drain can finish a few
# ticks past the normal demo length under this much CPU pressure.
run_guest 386 'echo Checking overload' 'REVPC /SB386 /DEMO > slow.txt' 1550
cat SLOW.TXT
grep -Eq 'SB386 12500 Hz PCM +blocks [1-9][0-9]* +underruns [1-9]' SLOW.TXT
grep -Eq 'ticks [0-9]+ .*restored 1' SLOW.TXT
