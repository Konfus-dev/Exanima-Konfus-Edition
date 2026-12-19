#!/bin/bash
# Builds the repo and checks the GameFiles/ layout matches the bundled third-party files.
set -u
cd "$(dirname "$0")/.."
fail() { echo "FAIL: $*"; exit 1; }
./build.sh >/dev/null || fail "build.sh failed"
same() { [ -f "$1" ] || fail "missing $1"; cmp -s "$1" "$2" || fail "$1 differs from $2"; }
[ -e ../GameFiles/winmm.dll ] && fail "winmm.dll is shipped (it belongs to the co-op mod or Windows)"
[ -f ../GameFiles/OpenAL64.dll ] || fail "missing OpenAL64.dll"
n=$(x86_64-w64-mingw32-objdump -p ../GameFiles/OpenAL64.dll | sed -n '/Ordinal\/Name Pointer/,/^$/p' | grep -cE '^\s*\[ *[0-9]+\]')
[ "$n" = "$(wc -w < loader/openal_names.txt)" ] || fail "OpenAL64.dll exports $n functions, not $(wc -w < loader/openal_names.txt)"
(cd loader && python3 gen_openal.py >/dev/null) && git diff --quiet -- loader/openal.def loader/openal_stubs.S loader/openal_names.h || fail "loader/ generated files are out of date (run loader/gen_openal.py)"
same ../GameFiles/HearthLoader/HearthCore.dll third_party/Hearth/Loader/HearthLoader/HearthCore.dll
[ -e ../GameFiles/HearthLoader/Mods/HearthController.dll ] && fail "Hearth Controller is still bundled"
same ../GameFiles/HearthLoader/Mods/BloodGalore/cruor.dll third_party/Cruor/cruor.dll
[ -e ../GameFiles/HearthLoader/Mods/CruorHearth.dll ] && fail "the old Cruor mod is still bundled"
[ -d ../GameFiles/HearthLoader/AddressLibrary ] || fail "missing AddressLibrary"
for t in tests/build.d/*.sh; do [ -e "$t" ] || continue; . "$t" || fail "$t"; done
echo "PASS: build layout"
