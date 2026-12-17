#!/bin/bash
# Builds Konfus's Exanima into ../GameFiles - the exact tree the installers copy
# into the Exanima folder. Needs MinGW-w64 (x86_64-w64-mingw32-gcc) only when there
# are mods to compile. Usage: ./build.sh
#
# Each mods/<Mod>/mod.mk.sh is sourced and sets:
#   MOD_SOURCES   C files (relative to mods/<Mod>) built into <Mod>.dll
#   MOD_LIBS      extra linker flags
#   MOD_NAME      optional: the DLL/manifest name if not the folder name
#   mod_extra     optional function, run in mods/<Mod> with $OUT (= GameFiles/HearthLoader/Mods)
set -euo pipefail
cd "$(dirname "$0")"
ROOT=$PWD
CC="${CC:-x86_64-w64-mingw32-gcc}"
CF="-O2 -Wall -Wextra -shared -static-libgcc -s -Wl,--no-insert-timestamp -I$ROOT/third_party/Hearth/SDK"
G=$ROOT/../GameFiles; H=$G/HearthLoader; OUT=$H/Mods; DOC=$H/Documentation

rm -rf "$G"
mkdir -p "$OUT" "$DOC"

# third-party files, in install layout
cp -r third_party/Hearth/Loader/. "$G/"
cp third_party/HearthController/HearthController.dll third_party/HearthController/HearthController.hearth.ini "$OUT/"
cp third_party/HearthController/HearthController-README.txt third_party/HearthController/HearthController-LICENSE.txt "$DOC/"
mkdir -p "$OUT/Cruor"
cp third_party/Cruor/cruor.dll "$OUT/Cruor/"
cp "third_party/Cruor/README - Cruor.txt" "$DOC/Cruor-original-README.txt"
cp third_party/Cruor/CREDITS.txt "$DOC/Cruor-CREDITS.txt"

# our mods
for mk in mods/*/mod.mk.sh; do
    [ -e "$mk" ] || continue
    dir=$(dirname "$mk"); mod=$(basename "$dir")
    MOD_SOURCES=""; MOD_LIBS=""; MOD_NAME=""; unset -f mod_extra 2>/dev/null || true
    . "$mk"
    [ -n "$MOD_NAME" ] && mod=$MOD_NAME
    echo "Building $mod"
    (cd "$dir" && $CC $CF -o "$OUT/$mod.dll" $MOD_SOURCES $MOD_LIBS)
    cp "$dir/$mod.hearth.ini" "$OUT/"
    [ -f "$dir/README.txt" ] && cp "$dir/README.txt" "$DOC/$mod-README.txt"
    if declare -F mod_extra >/dev/null; then (cd "$dir" && OUT="$OUT" CC="$CC" CF="$CF" mod_extra); fi
done
cp ../CREDITS.md "$DOC/Konfus-Exanima-CREDITS.md"
echo "Done: GameFiles/"
