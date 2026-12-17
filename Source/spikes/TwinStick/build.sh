#!/bin/bash
# Builds the twin-stick trial into Source/build/spikes (not part of GameFiles).
set -e
cd "$(dirname "$0")"
OUT=../../build/spikes; mkdir -p "$OUT"
x86_64-w64-mingw32-gcc -O2 -Wall -Wextra -shared -static-libgcc -s -I../../third_party/Hearth/SDK -o "$OUT/TwinStickSpike.dll" mod.c
cp TwinStickSpike.hearth.ini "$OUT/"
echo "built $OUT/TwinStickSpike.dll"
