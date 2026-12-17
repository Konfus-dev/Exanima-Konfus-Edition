#!/bin/bash
# Runs the Windows end-to-end tests under Proton's Wine (no system Wine needed).
set -u
cd "$(dirname "$0")"
SRC=$(cd ../.. && pwd)
WINE=${WINE:-$(ls -d "$HOME/.local/share/Steam/steamapps/common/Proton - Experimental/files/bin/wine" 2>/dev/null)}
[ -x "$WINE" ] || { echo "SKIP: no Wine/Proton found"; exit 0; }
CC=x86_64-w64-mingw32-gcc
OUT=$SRC/tests/out/wine; rm -rf "$OUT"; mkdir -p "$OUT"
export WINEPREFIX=$SRC/tests/out/wineprefix WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml="
$CC -O2 -shared -I"$SRC/third_party/Hearth/SDK" -o "$OUT/HearthCore.dll" fakehearth.c || exit 1
cp "$SRC/../GameFiles/HearthLoader/Mods/FemaleDerrin.dll" "$OUT/" || exit 1
$CC -O2 -I"$SRC/third_party/Hearth/SDK" -o "$OUT/derrin_e2e.exe" derrin_e2e.c || exit 1
cp "$SRC/tests/fixtures/derrin_save_record.bin" "$OUT/rec.bin"
rc=0
(cd "$OUT" && "$WINE" derrin_e2e.exe rec.bin) 2>&1 | tr -d '\r' | tee "$OUT/derrin.txt" | grep -v '^log:'
grep -q 'derrin_e2e: all passed' "$OUT/derrin.txt" || rc=1
for t in "$SRC"/tests/wine/*.wine.sh; do [ -e "$t" ] || continue; . "$t" || rc=1; done
[ $rc -eq 0 ] && echo "wine tests: all passed" || echo "wine tests: FAILED"
exit $rc
