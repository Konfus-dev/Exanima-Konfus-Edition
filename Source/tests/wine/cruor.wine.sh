# sourced by run_wine_tests.sh: the real cruor.dll on our emf.dll (needs Exanima.exe)
EXE=${EXANIMA_EXE:-$HOME/.local/share/Steam/steamapps/common/Exanima/Exanima.exe}
if [ -f "$EXE" ]; then
    $CC -O2 -I"$SRC/third_party/Hearth/SDK" -o "$OUT/cruor_abi.exe" cruor_abi.c || return 1
    cp "$SRC/../GameFiles/HearthLoader/Mods/BloodGalore/emf.dll" "$SRC/../GameFiles/HearthLoader/Mods/BloodGalore/cruor.dll" "$OUT/"
    cp "$EXE" "$OUT/Exanima-copy.exe"
    (cd "$OUT" && timeout 120 "$WINE" cruor_abi.exe Exanima-copy.exe) 2>&1 | tr -d '\r' | tee "$OUT/cruor.txt"
    (cd "$OUT" && timeout 120 "$WINE" cruor_abi.exe Exanima-copy.exe fail) 2>&1 | tr -d '\r' | tee "$OUT/cruor-fail.txt" | grep -E 'refusing|enable|cruor_abi|Failed|panic'
    grep -q 'cruor_abi: all passed' "$OUT/cruor.txt" && grep -q 'cruor_abi fail-path: all passed' "$OUT/cruor-fail.txt"
else
    echo "SKIP cruor_abi: no Exanima.exe"
fi
