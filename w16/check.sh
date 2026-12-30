#!/bin/sh
# Host tests. Optionally check the real Wonderland protocol and mappings.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
set -- -std=c89 -pedantic -Wall -Wextra -Werror -I. -Ilibtandy/include "$@"
cc "$@" -DREV_W16 tests/saves.c tests/w16store.c builds.c factory.c motor.c \
    track.c dyno.c timbre.c synth.c libtandy/src/lt_chip.c -o build/w16store
./build/w16store
if [ -n "${W16SFX:-}" ]; then
    set -- "$@" -DOPN_TEST -DWONDERLAND_TEST "-I$W16SFX/helpers/w16snd/windows"
elif [ -n "${WONDERLAND:-}" ]; then
    set -- "$@" -DWONDERLAND_TEST "-I$WONDERLAND/windows"
fi
cc "$@" -Itests/winmock tests/w16audio.c w16/audio.c w16/frame.c motor.c \
    dyno.c track.c factory.c timbre.c synth.c libtandy/src/lt_chip.c -o build/w16audio
./build/w16audio
