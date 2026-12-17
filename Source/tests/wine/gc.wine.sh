# sourced by run_wine_tests.sh: Good Controller on an unsupported game version stays off
$CC -O2 -I"$SRC/third_party/Hearth/SDK" -o "$OUT/gc_load.exe" gc_load.c || return 1
cp "$SRC/../GameFiles/HearthLoader/Mods/GoodController.dll" "$OUT/" || return 1
(cd "$OUT" && timeout 60 "$WINE" gc_load.exe) 2>&1 | tr -d '\r' | tee "$OUT/gc.txt" | grep -v '^log:'
grep -q "isn't supported - off" "$OUT/gc.txt" && ! grep -q 'call hook at' "$OUT/gc.txt" && grep -q 'gc_load: done' "$OUT/gc.txt" &&
    echo "gc_load: all passed" || { echo "gc_load: FAILED"; false; }
