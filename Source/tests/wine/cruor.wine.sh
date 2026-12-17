# sourced by run_wine_tests.sh: the real cruor.dll on our emf.dll (needs Exanima.exe)
EXE=${EXANIMA_EXE:-$HOME/.local/share/Steam/steamapps/common/Exanima/Exanima.exe}
if [ -f "$EXE" ]; then
    $CC -O2 -I"$SRC/sdk" -o "$OUT/cruor_abi.exe" cruor_abi.c || return 1
    cp "$SRC/../GameFiles/HearthLoader/Mods/Cruor/emf.dll" "$SRC/../GameFiles/HearthLoader/Mods/Cruor/cruor.dll" "$OUT/"
    cp "$EXE" "$OUT/Exanima-copy.exe"
    (cd "$OUT" && timeout 120 "$WINE" cruor_abi.exe Exanima-copy.exe) 2>&1 | tr -d '\r' | tee "$OUT/cruor.txt"
    grep -q 'cruor_abi: all passed' "$OUT/cruor.txt"
else
    echo "SKIP cruor_abi: no Exanima.exe"
fi
