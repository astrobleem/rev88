# Checking native PC-98 26K audio

The F7 preview based on `b43c428` already contains the audio changes from
`REV98POP.PAT`. The Git blob IDs start with `41c6b58` for `pc98/audio.c`,
`18e184f` for `pc98/opn.h` and `fb52d62` for `pc98/voice.c`. Leave the
patch off this tree. The player guide also covers F7 road contact.

## Recorded results

DOSBox-X 2025.02.01 (32b2c24, Linux SDL2) captured the stereo mixer
at 48 kHz and 16 bits per sample. Each of the four rows covers the
demo and scripted profile on both the default and 8086 CPU settings.
The control used the same F7 source with just the three audio files
reverted in a separate build. The table counts large transients using
the [thresholds below](#measure-the-pcm). Each pair used a fresh
emulator session for each build.

| Program | Port | Matched pairs | Older driver | F7 |
| --- | --- | ---: | ---: | ---: |
| REV98 | 188h | 4 | 170 | 0 |
| REV98 | 088h | 4 | 175 | 0 |
| REV98GR | 188h | 4 | 194 | 0 |
| REV98GR | 088h | 4 | 181 | 0 |
| **Total** | | **16** | **720** | **0** |

Every control recording triggered the detector. Across the 16 pairs,
the largest adjacent jump fell from 9,117 to 1,094 counts and the
largest slope change fell from 14,753 to 841. Neither set clipped.
A more sensitive slope check at 768 counts found 924 events in the
controls and one in F7, at 13.748 s in the 8086 REV98GR demo at 188h.
At 512 counts it found 1,380 and 22 events respectively.

Four additional muted demos produced only zeros. A separate 84-second
REV98 pull at 188h reached [LIFT and AIR](../tools/PIPE.md#the-283-mph-setup),
braked to a stop and returned from F7 with no large transients. These
five checks are outside the table. Physical NEC hardware remains untested.

## Register check

Run `sh tests/pc98opn.sh` at the source root with a host C compiler.
It links the native driver and operator code to a simulated port and a
controlled three-voice input. It checks the port selection, rotation through
three sustained voices, release rate 15 on every operator, and a maximum
change of two total-level steps per update for live operators. First key-on
sets the level before the attack. The driver releases just one voice, waits
at least two centiseconds to re-key it, then waits at least six centiseconds
before starting the next release. Delayed frames may extend those intervals.
The test also checks a mute during release, ignition off, skipped frames and
the absence of writes to the SSG. This test does not produce sound.

## Capture the game

Build with Open Watcom v2, Python 3 and the normal dashboard dependencies.
Run these commands at the source root.

```sh
sh pc98/build.sh
PC98_GRIT=1 sh pc98/build.sh
```

Make a fresh directory on a host with DOSBox-X. Copy the two programs from
`build/pc98` and the emulator's `FREECG98.BMP` there. For each run, use an
empty capture directory with its own configuration. Save the following as
`test.conf` and run `dosbox-x -fastlaunch -conf test.conf` from that directory.

```ini
[sdl]
output=surface
showmenu=false
autolock=false
[dosbox]
machine=pc98
captures=.
show recorded filename=false
[pc98]
pc-98 fm board=board26k
pc-98 fm board io port=0x188
pc-98 show graphics layer on initialize=false
pc-98 enable 256-color=false
[cpu]
core=normal
cycles=10000
[mixer]
rate=48000
nosound=false
[midi]
mpu401=none
mididevice=none
[autoexec]
mount c .
c:
dx-capture /a /-v REV98 /PIPE /QA /26K /DEMO >QA.TXT
exit
```

Repeat with `REV98GR`. Test both executables again with the FM board at
`0x088` and select `/26K:88` in the command. Check the actual 26K base I/O
address in the emulator log. On physical PCs use only the installed board's
port. The commands above target the DOSBox-X shell.

For the second CPU pass add `cputype=8086` to the CPU section and
`memalias=24` to the DOSBox section. DOSBox-X 2025.02.01 on Linux crashed
before launching the game with the experimental 8086 core and its default
20-bit mapping. The 24-bit mapping let the emulator boot. This setup tests
the code path in emulation. Physical NEC hardware remains untested.

## Exercise the sound

* **Demo** runs the normal 870-tick motor input sequence in F7. Look for
  `late_cs 0`, nonzero `OPN writes` and `audio_ok 1` in `QA.TXT`.
* **Profile** replaces the DX-CAPTURE line with the two lines below. This
  checks idle, a climb to the soft limiter, steady 6,200 RPM, lift-off,
  switching to the turbo six, the hard limiter, and releasing the throttle.
  Keep the commas. Use the corresponding program and port for each run.
* **Mute** adds `/MUTE` to the demo. Expect zero OPN writes and zero PCM.

```text
autotype -w 6 -p 0.5 l f , , , , , , f , , , , c , , f , , , f , , esc
dx-capture /a /-v REV98 /PIPE /QA /26K >QA.TXT
```

`/PIPE` opens F7 directly, so `pipe 0` is normal. That counter tracks manual
view switches. The profile uses the F latch and can report `gas 0` because
that counter only tracks held gas input. Check the WAV and the displayed
RPM. DOSBox-X adds about three seconds of silence after exit.

## Measure the PCM

Use Python 3 and NumPy. Run `python3 tests/test_pc98pcm.py` to check the
detector and its failure cases without any recordings. That test uses
synthetic samples. For a driver test, pass original 48 kHz stereo 16-bit WAVs
directly to the checker. These commands assume one capture per directory.

```sh
python3 tests/pc98pcm.py --case demo demo/*.wav
python3 tests/pc98pcm.py --case profile profile/*.wav
python3 tests/pc98pcm.py --case demo --expect silent mute/*.wav
python3 tests/pc98pcm.py --case profile --expect spikes --times before/*.wav
```

The last command is for a known click-prone control. To reproduce that
control, put a separate copy of the F7 sources in an empty directory and
reverse only the three audio files there with the supplied patch. Run the
build steps and the same emulated pulls in that copy. Keep the control
executables out of the kit.

```sh
git apply -R --include=pc98/audio.c --include=pc98/opn.h --include=pc98/voice.c /path/to/REV98POP.PAT
```

The test reads both channels as signed integers and widens before taking
differences. A large event is either an adjacent sample step of at least
2,048 counts or an absolute second difference of at least 1,024 counts.
The second difference measures a sudden change in slope. Both thresholds
are local regression criteria at the original mixer level. The patch does
not specify a numeric detector. The checker groups hits up to 96 samples
apart (2 ms) across both channels, scans the complete recording and also
reports second-difference counts at 768 and 512. Clipping, missing signal
and incomplete captures are separate failures. The profile checks pitch
in fixed windows, so use the same key sequence, CPU budget and mixer rate.

Play back the WAVs too. Ordinary FM level changes, intentional exhaust
pops and brief clicks below the threshold can all be audible. These
measurements only cover the captured emulation and mixer settings.
