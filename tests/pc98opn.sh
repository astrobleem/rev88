#!/bin/sh
# Run on a host, without DOS, real I/O or a sound card.
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
for voice in standard grit; do
    set --
    if [ "$voice" = grit ]; then set -- -DREV_PC98_GRIT; fi
    cc -std=c89 -pedantic -Wall -Wextra -Werror -I. -Itests/pc98mock "$@" \
        tests/pc98opn.c pc98/audio.c -o "build/pc98-$voice"
    "build/pc98-$voice" 188
    "build/pc98-$voice" 088
done
