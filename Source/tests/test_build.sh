#!/bin/bash
# Builds the repo and checks the GameFiles/ layout matches the bundled third-party files.
set -u
cd "$(dirname "$0")/.."
fail() { echo "FAIL: $*"; exit 1; }
./build.sh >/dev/null || fail "build.sh failed"
same() { [ -f "$1" ] || fail "missing $1"; cmp -s "$1" "$2" || fail "$1 differs from $2"; }
[ -f ../GameFiles/winmm.dll ] || fail "missing winmm.dll"
[ -e third_party/Hearth/Loader/winmm.dll ] && fail "the prebuilt winmm.dll is back (it is built from third_party/Hearth/proxy)"
x86_64-w64-mingw32-objdump -p ../GameFiles/winmm.dll | grep -q 'timeGetTime' || fail "winmm.dll exports no winmm functions"
same ../GameFiles/HearthLoader/HearthCore.dll third_party/Hearth/Loader/HearthLoader/HearthCore.dll
[ -e ../GameFiles/HearthLoader/Mods/HearthController.dll ] && fail "Hearth Controller is still bundled"
same ../GameFiles/HearthLoader/Mods/BloodGalore/cruor.dll third_party/Cruor/cruor.dll
[ -e ../GameFiles/HearthLoader/Mods/CruorHearth.dll ] && fail "the old Cruor mod is still bundled"
[ -d ../GameFiles/HearthLoader/AddressLibrary ] || fail "missing AddressLibrary"
for t in tests/build.d/*.sh; do [ -e "$t" ] || continue; . "$t" || fail "$t"; done
echo "PASS: build layout"
