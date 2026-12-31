#!/bin/sh
# Host tests. Optionally check the real Wonderland protocol and mappings.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
set -- -std=c89 -pedantic -Wall -Wextra -Werror -I. -Ilibtandy/include "$@"
cc "$@" -DREV_W16 tests/saves.c tests/w16store.c builds.c factory.c motor.c \
    track.c dyno.c timbre.c synth.c libtandy/src/lt_chip.c -o build/w16store
./build/w16store
cc "$@" -Itests/winmock tests/w16display.c w16/display.c -o build/w16display
./build/w16display
python3 tools/dash.py
python3 w16/packart.py
cc "$@" -Itests/winmock -Ibuild/w16 tests/w16art.c w16/art.c -o build/w16art
(cd build/w16 && ../w16art)
# The resource and ordinary array decoders must agree on every sample.
for layout in normal banked
do
    defs=
    if [ "$layout" = banked ]; then defs="-DREV_ART_BANKS -DREV_ART_STREAM"; fi
    cc "$@" -Ibuild/w16 -DREV_W16 $defs tests/film.c pipe.c motor.c track.c factory.c dyno.c -o build/w16film
    (cd build/w16 && ../w16film sample && mv PIPE.RAW "$layout.raw")
done
cmp build/w16/normal.raw build/w16/banked.raw
if [ -n "${W16SFX:-}" ]; then
    set -- "$@" -DOPN_TEST -DWONDERLAND_TEST "-I$W16SFX/helpers/w16snd/windows"
elif [ -n "${WONDERLAND:-}" ]; then
    set -- "$@" -DWONDERLAND_TEST "-I$WONDERLAND/windows"
fi
cc "$@" -Itests/winmock tests/w16audio.c w16/audio.c w16/frame.c motor.c \
    dyno.c track.c factory.c timbre.c synth.c libtandy/src/lt_chip.c -o build/w16audio
./build/w16audio
