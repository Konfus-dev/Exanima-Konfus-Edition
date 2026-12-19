#!/bin/bash
# Packages a release from the built GameFiles/: one archive per platform.
#   Windows: .zip with install.bat / install.ps1
#   Linux:   .tar.gz with install.sh (a .tar keeps its executable bit; a .zip would not)
# The mod files are the same for both: Exanima is a Windows game (Linux runs it in Proton).
# Usage: tools/package.sh <version> <out-dir>
set -euo pipefail
VER=${1:?version}; OUT=${2:?out dir}
cd "$(dirname "$0")/../.."
ROOT=$PWD; NAME=Exanima-Konfus-Edition
[ -f GameFiles/OpenAL64.dll ] || { echo "GameFiles/ isn't built - run Source/build.sh" >&2; exit 1; }
mkdir -p "$OUT"; OUT=$(cd "$OUT" && pwd)
STAGE=$(mktemp -d); trap 'rm -rf "$STAGE"' EXIT

stage() {   # $1 platform, $2.. installer files
    local d=$STAGE/$1/$NAME; shift
    mkdir -p "$d"
    cp -r GameFiles CREDITS.md LICENSE "$d/"
    cp "$@" "$d/"
    { printf '> Version %s - %s\n\n' "$VER" "$(date -u +%Y-%m-%d)"; cat README.md; } > "$d/README.md"
}
stage Windows install.bat install.ps1
stage Linux install.sh
chmod +x "$STAGE/Linux/$NAME/install.sh"

rm -f "$OUT/$NAME-$VER-Windows.zip" "$OUT/$NAME-$VER-Linux.tar.gz"
(cd "$STAGE/Windows" && zip -qr -X "$OUT/$NAME-$VER-Windows.zip" "$NAME")
tar -czf "$OUT/$NAME-$VER-Linux.tar.gz" -C "$STAGE/Linux" --owner=0 --group=0 "$NAME"
(cd "$OUT" && sha256sum "$NAME-$VER-Windows.zip" "$NAME-$VER-Linux.tar.gz" > "$NAME-$VER-SHA256SUMS.txt")
ls "$OUT"
