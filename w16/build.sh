#!/bin/sh
# Open Watcom v2 on Linux. Keep DOS and NE outputs in separate directories.
set -eu
cd "$(dirname "$0")/.."
: "${WATCOM:?Set WATCOM to your Open Watcom v2 root}"
export PATH="$WATCOM/binl64:$WATCOM/binl:$PATH"
export INCLUDE="$WATCOM/h:$WATCOM/h/win"
mkdir -p build/w16
python3 tools/dash.py
cd build/w16
objs=
for f in w16/window w16/display w16/storage w16/audio w16/frame timbre synth libtandy/src/lt_chip motor track dyno \
    builds factory garage tandy libtandy/src/lt_gfx
do
    obj=${f##*/}.obj
    wcc -bt=windows -0 -ms -zW -s -os -zq -wx -we -dREV_W16 \
        -i=../.. -i=.. -i=../../libtandy/include -fo="$obj" "../../$f.c"
    objs="$objs file $obj"
done
wlink system windows name REVW16.EXE $objs segment class FAR_DATA readonly \
    option stack=5120,heapsize=256,packcode=0,map=revw16.map,quiet \
    libpath "$WATCOM/lib286:$WATCOM/lib286/win"
