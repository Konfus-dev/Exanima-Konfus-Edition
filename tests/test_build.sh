#!/bin/bash
# Builds the repo and checks the game/ layout matches the bundled third-party files.
set -u
cd "$(dirname "$0")/.."
fail() { echo "FAIL: $*"; exit 1; }
./build.sh >/dev/null || fail "build.sh failed"
same() { [ -f "$1" ] || fail "missing $1"; cmp -s "$1" "$2" || fail "$1 differs from $2"; }
same game/winmm.dll third_party/HearthLoader/winmm.dll
same game/HearthLoader/HearthCore.dll third_party/HearthLoader/HearthLoader/HearthCore.dll
same game/HearthLoader/Mods/HearthController.dll third_party/HearthController/HearthController.dll
same game/HearthLoader/Mods/HearthController.hearth.ini third_party/HearthController/HearthController.hearth.ini
same game/HearthLoader/Mods/Cruor/cruor.dll third_party/Cruor/cruor.dll
[ -d game/HearthLoader/AddressLibrary ] || fail "missing AddressLibrary"
for t in tests/build.d/*.sh; do [ -e "$t" ] || continue; . "$t" || fail "$t"; done
echo "PASS: build layout"
