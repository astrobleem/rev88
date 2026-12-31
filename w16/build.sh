#!/bin/sh
# Open Watcom v2 on Linux. Keep DOS and NE outputs in separate directories.
set -eu
cd "$(dirname "$0")/.."
: "${WATCOM:?Set WATCOM to your Open Watcom v2 root}"
export PATH="$WATCOM/binl64:$WATCOM/binl:$PATH"
export INCLUDE="$WATCOM/h:$WATCOM/h/win"
mkdir -p build/w16
python3 tools/dash.py
python3 w16/packart.py
cd build/w16
objs=
for f in w16/window w16/art w16/display w16/storage w16/audio w16/frame timbre synth libtandy/src/lt_chip motor track dyno \
    builds factory garage tandy pipe libtandy/src/lt_gfx
do
    obj=${f##*/}.obj
    wcc -bt=windows -0 -ms -zW -s -os -zq -wx -we -dREV_W16 -dREV_ART_BANKS -dREV_ART_STREAM \
        -i=../.. -i=.. -i=. -i=../../libtandy/include -fo="$obj" "../../$f.c"
    objs="$objs file $obj"
done
wlink system windows name REVW16.EXE $objs segment class FAR_DATA readonly \
    option stack=5120,heapsize=256,packcode=0,packdata=28000,map=revw16.map,quiet \
    libpath "$WATCOM/lib286:$WATCOM/lib286/win"
wrc -q -r -30 -bt=windows -fo=art.res ../../w16/art.rc
wrc -q -30 -bt=windows art.res REVW16.EXE
