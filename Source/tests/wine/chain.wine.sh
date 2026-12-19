# sourced by run_wine_tests.sh: our winmm.dll chains to winmm-coop.dll only when the co-op files are there
$CC -O2 -o "$OUT/chain_host.exe" chain_host.c || return 1
$CC -O2 -shared -o "$OUT/fake_coop.dll" fake_coop_winmm.c || return 1
chain_ok=1
chain_case() {   # name exe coop-winmm(none|good|bad) coop-dll(0|1) expect-time(coffee|other) expect-log
    local d="$OUT/chain-$1"; mkdir -p "$d"
    cp "$OUT/chain_host.exe" "$d/$2"; cp "$SRC/../GameFiles/winmm.dll" "$d/"
    case $3 in self) cp "$SRC/../GameFiles/winmm.dll" "$d/winmm-coop.dll";; good) cp "$OUT/fake_coop.dll" "$d/winmm-coop.dll";; bad) echo "not a dll" > "$d/winmm-coop.dll";; esac
    [ "$4" = 1 ] && echo "stand-in" > "$d/exanima_coop.dll"
    local o; o=$(cd "$d" && WINEDLLOVERRIDES="$WINEDLLOVERRIDES;winmm=n,b" timeout 60 "$WINE" "$2" 2>&1 | tr -d '\r')
    local ok=1
    if [ "$5" = coffee ]; then grep -q '^time=c0ffee$' <<<"$o" || ok=0; else grep -q '^time=' <<<"$o" && ! grep -q '^time=c0ffee$' <<<"$o" || ok=0; fi
    grep -qF "log=$6" <<<"$o" || ok=0
    [ $ok = 1 ] && echo "chain $1: ok" || { echo "chain $1: FAILED"; echo "$o" | sed 's/^/    /'; chain_ok=0; }
}
chain_case chained      Exanima.exe good 1 coffee 'chained to winmm-coop.dll'
chain_case no-coop      Exanima.exe none 0 other  'system winmm.dll (no co-op files)'
chain_case no-coop-dll  Exanima.exe good 0 other  'system winmm.dll (no co-op files)'
chain_case bad-coop     Exanima.exe bad  1 other  'system winmm.dll (winmm-coop.dll did not load'
chain_case self-chain    Exanima.exe self 1 other  'system winmm.dll (winmm-coop.dll is a Hearth loader'
chain_case other-exe    Other.exe   good 1 other  'none'
[ $chain_ok = 1 ] && echo "chain: all passed" || { echo "chain: FAILED"; false; }
