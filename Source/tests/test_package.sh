#!/bin/bash
# Packages a release (tools/package.sh) and checks each platform's archive, then
# runs the Linux installer tests against the unpacked Linux archive.
set -u
cd "$(dirname "$0")/.."
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
fail() { echo "FAIL: $*"; exit 1; }
tools/package.sh 1.2.3 "$T/out" >/dev/null || fail "package.sh failed"
W=$T/out/Exanima-Konfus-Edition-1.2.3-Windows.zip
L=$T/out/Exanima-Konfus-Edition-1.2.3-Linux.tar.gz
[ -f "$W" ] && [ -f "$L" ] || fail "missing archives: $(ls "$T/out")"
mkdir "$T/w" "$T/l"
(cd "$T/w" && unzip -q "$W") || fail "Windows zip doesn't unpack"
tar -xzf "$L" -C "$T/l" || fail "Linux archive doesn't unpack"
WD=$T/w/Exanima-Konfus-Edition; LD=$T/l/Exanima-Konfus-Edition
for f in install.bat install.ps1 README.md CREDITS.md LICENSE GameFiles/OpenAL64.dll GameFiles/HearthLoader/HearthCore.dll; do
    [ -f "$WD/$f" ] || fail "Windows package lacks $f"; done
for f in install.sh README.md CREDITS.md LICENSE GameFiles/OpenAL64.dll GameFiles/HearthLoader/HearthCore.dll; do
    [ -f "$LD/$f" ] || fail "Linux package lacks $f"; done
[ -e "$WD/install.sh" ] && fail "Windows package has install.sh"
[ -e "$LD/install.bat" ] && fail "Linux package has install.bat"
[ -x "$LD/install.sh" ] || fail "install.sh isn't executable in the Linux package"
[ -e "$WD/Source" ] || [ -e "$LD/Source" ] && fail "a package carries Source/"
diff -r ../GameFiles "$WD/GameFiles" >/dev/null || fail "Windows GameFiles differ from the build"
diff -r ../GameFiles "$LD/GameFiles" >/dev/null || fail "Linux GameFiles differ from the build"
grep -q 'Version 1.2.3' "$WD/README.md" || fail "README doesn't name the version"
unzip -l "$W" | grep -q 'install.bat' || fail "zip listing"
INSTALL_ROOT=$LD bash tests/test_install_linux.sh | tail -1 | grep -q ', 0 failed' || fail "Linux installer tests fail on the package"
echo "PASS: package"
