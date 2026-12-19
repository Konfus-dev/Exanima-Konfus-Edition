# sourced by run_wine_tests.sh: our OpenAL64.dll passes calls to OpenAL64-real.dll and starts Hearth once
$CC -O2 -o "$OUT/openal_host.exe" openal_host.c || return 1
$CC -O2 -shared -o "$OUT/fake_openal_real.dll" fake_openal_real.c || return 1
$CC -O2 -shared -o "$OUT/fake_hearthcore.dll" fake_hearthcore.c || return 1
oal_ok=1
oal_case() {   # name exe real(0|1) core(0|1), then grep patterns that must all match
    local name=$1 exe=$2 d="$OUT/openal-$1"; shift 4 2>/dev/null
    mkdir -p "$d/HearthLoader"
    cp "$OUT/openal_host.exe" "$d/$exe"; cp "$SRC/../GameFiles/OpenAL64.dll" "$d/"
    [ "$OAL_REAL" = 1 ] && cp "$OUT/fake_openal_real.dll" "$d/OpenAL64-real.dll"
    [ "$OAL_REAL" = self ] && cp "$SRC/../GameFiles/OpenAL64.dll" "$d/OpenAL64-real.dll"   # a copy of ours by mistake
    [ "$OAL_CORE" = 1 ] && cp "$OUT/fake_hearthcore.dll" "$d/HearthLoader/HearthCore.dll"
    local o; o=$(cd "$d" && timeout 60 "$WINE" "$exe" 2>&1 | tr -d '\r')
    local ok=1 pat
    for pat in "$@"; do grep -qE -- "$pat" <<<"$o" || ok=0; done
    [ $ok = 1 ] && echo "openal $name: ok" || { echo "openal $name: FAILED"; echo "$o" | sed 's/^/    /'; oal_ok=0; }
}
# result = 7*1000 + 4100 + 0.5 + 2*10 + 3*100 = 11420.5: all five arguments arrived through the first-call path
OAL_REAL=1 OAL_CORE=1 oal_case game Exanima.exe 1 1 '^err=a001$' '^result=11420\.5$' '^starts=1$' '^log=Hearth started$'
OAL_REAL=0 OAL_CORE=1 oal_case no-real Exanima.exe 0 1 '^err=0$' '^starts=1$' 'log=OpenAL64-real.dll did not load'
# each argument register and the stack through the first-call path: ints (rcx rdx r8 r9 + stack), floats (xmm0-3)
OTHERS='^others=i=11,22,33,44,55 l=66,1\.5,2\.5,3\.5 sos=343\.5$'
for f in src3i lis3f sos; do
    OAL_FIRST=$f OAL_REAL=1 OAL_CORE=1 oal_case "first-$f" Exanima.exe 1 1 '^result=11420\.5$' "$OTHERS" '^starts=1$'
done
OAL_REAL=1 OAL_CORE=0 oal_case no-hearth Exanima.exe 1 0 '^err=a001$' '^result=11420\.5$' 'log=.*HearthCore.dll not found'
# a copy of ours as OpenAL64-real.dll: no endless self-loading, Hearth started once (silence, not a crash)
OAL_REAL=self OAL_CORE=1 oal_case self-copy Exanima.exe 1 1 '^err=0$' '^starts=1$' '^log=Hearth started$'
OAL_REAL=1 OAL_CORE=1 oal_case other-exe Other.exe 1 1 '^err=a001$' '^result=11420\.5$' '^starts=0$' '^log=none$'
[ $oal_ok = 1 ] && echo "openal: all passed" || { echo "openal: FAILED"; false; }
