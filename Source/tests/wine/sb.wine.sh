# sourced by run_wine_tests.sh: Save Backups copies, restores, switches off and prunes
$CC -O2 -I"$SRC/third_party/Hearth/SDK" -o "$OUT/sb_e2e.exe" sb_e2e.c || return 1
cp "$SRC/../GameFiles/HearthLoader/Mods/SaveBackups.dll" "$OUT/" || return 1
(cd "$OUT" && timeout 120 "$WINE" sb_e2e.exe) 2>&1 | tr -d '\r' | tee "$OUT/sb.txt" | grep -v '^log:\|^row '
grep -q 'sb_e2e: all passed' "$OUT/sb.txt"
