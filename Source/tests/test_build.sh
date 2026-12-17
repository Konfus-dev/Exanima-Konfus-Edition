#!/bin/bash
# Builds the repo and checks the GameFiles/ layout matches the bundled third-party files.
set -u
cd "$(dirname "$0")/.."
fail() { echo "FAIL: $*"; exit 1; }
./build.sh >/dev/null || fail "build.sh failed"
same() { [ -f "$1" ] || fail "missing $1"; cmp -s "$1" "$2" || fail "$1 differs from $2"; }
same ../GameFiles/winmm.dll third_party/Hearth/Loader/winmm.dll
same ../GameFiles/HearthLoader/HearthCore.dll third_party/Hearth/Loader/HearthLoader/HearthCore.dll
same ../GameFiles/HearthLoader/Mods/HearthController.dll third_party/HearthController/HearthController.dll
same ../GameFiles/HearthLoader/Mods/HearthController.hearth.ini third_party/HearthController/HearthController.hearth.ini
same ../GameFiles/HearthLoader/Mods/Cruor/cruor.dll third_party/Cruor/cruor.dll
[ -d ../GameFiles/HearthLoader/AddressLibrary ] || fail "missing AddressLibrary"
for t in tests/build.d/*.sh; do [ -e "$t" ] || continue; . "$t" || fail "$t"; done
echo "PASS: build layout"
