#!/bin/bash
# Re-generates mods/Cruor/hookmap.h and checks it matches the committed one.
# Needs: Exanima.exe (EXANIMA_EXE or the default Steam path) and a python with pefile + capstone (PY).
set -u
cd "$(dirname "$0")/.."
EXE=${EXANIMA_EXE:-$HOME/.local/share/Steam/steamapps/common/Exanima/Exanima.exe}
PY=${PY:-python3}
[ -f "$EXE" ] || { echo "SKIP: no Exanima.exe at $EXE"; exit 0; }
"$PY" -I tools/re/hookmap.py "$EXE" third_party/Cruor/cruor.dll > tests/out/hookmap.h || { echo "FAIL: hookmap.py"; exit 1; }
diff -u mods/Cruor/hookmap.h tests/out/hookmap.h && echo "PASS: hookmap.h up to date"
