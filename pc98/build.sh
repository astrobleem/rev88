#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
python3 tools/dash.py
mkdir -p build/pc98
cd build/pc98
case "${PC98_GRIT:-0}" in
  0) name=REV98.EXE; extra= ;;
  1) name=REV98GR.EXE; extra=-dREV_PC98_GRIT ;;
  *) echo "PC98_GRIT must be 0 or 1" >&2; exit 1 ;;
esac
wcl -q -bt=dos -0 -ms -ecc -os -s -w4 -wx -i=.. -i=../.. -i=../../libtandy/include -k4096 -fe="$name" $extra -dPC_GRAPHICS -dPC_ONLY -dREV_PC98 ../../pc98/main.c ../../pc98/platform.c ../../pc98/graphics.c ../../pc98/audio.c ../../pc98/voice.c ../../motor.c ../../timbre.c ../../track.c ../../builds.c ../../factory.c ../../garage.c ../../dyno.c ../../tandy.c ../../pipe.c ../../libtandy/src/lt_gfx.c
