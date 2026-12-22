#!/bin/bash
# Tests install.sh against fake Steam installs in a temp HOME.
set -u
REPO=${INSTALL_ROOT:-$(cd "$(dirname "$0")/../.." && pwd)}   # INSTALL_ROOT: an unpacked release instead
INST=$REPO/install.sh
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
pass=0; failn=0
ok()   { pass=$((pass+1)); }
bad()  { echo "FAIL [$CASE]: $*"; failn=$((failn+1)); }
check_installed() {   # $1 game dir
    local g=$1 f
    while IFS= read -r f; do
        cmp -s "$REPO/GameFiles/$f" "$g/$f" || { bad "not installed: $f"; return; }
    done < <(cd "$REPO/GameFiles" && find . -type f | sed 's|^\./||')
    ok
}
# fake tools: pgrep reports processes listed in $T/running
mkdir -p "$T/bin"
cat > "$T/bin/pgrep" <<'EOF'
#!/bin/bash
pat="${@: -1}"; [ -f "$FAKE_RUNNING" ] && grep -q -- "$pat" "$FAKE_RUNNING" && exit 0; exit 1
EOF
chmod +x "$T/bin/pgrep"
export PATH="$T/bin:$PATH"

newhome() {           # fresh fake home; echoes its path
    local h=$T/home$RANDOM; mkdir -p "$h"; echo "$h"
}
mkgame() {            # $1 steam library dir -> creates the game + a save
    mkdir -p "$1/steamapps/common/Exanima" "$1/steamapps/compatdata/362490/pfx/drive_c/users/steamuser/AppData/Roaming/Exanima"
    : > "$1/steamapps/common/Exanima/Exanima.exe"
    echo save > "$1/steamapps/compatdata/362490/pfx/drive_c/users/steamuser/AppData/Roaming/Exanima/Exanima001.rsg"
}
run() { HOME="$H" FAKE_RUNNING="$T/running" STEAM_DIR= bash "$INST" --yes "$@" > "$T/out" 2>&1; }

# (a) default root
CASE=a; H=$(newhome); S=$H/.local/share/Steam; mkgame "$S"
run && check_installed "$S/steamapps/common/Exanima" || bad "exit $? $(tail -3 "$T/out")"
# (e) save backed up
CASE=e; ls "$H"/Exanima-save-backups/*/Exanima001.rsg >/dev/null 2>&1 && ok || bad "no save backup"
# (f) second run
CASE=f; sleep 1; run && check_installed "$S/steamapps/common/Exanima" || bad "second run failed"
[ "$(ls -d "$H"/Exanima-save-backups/* | wc -l)" -ge 2 ] && ok || bad "second backup missing"

# (b) second library, path with spaces
CASE=b; H=$(newhome); S=$H/.local/share/Steam; mkdir -p "$S/steamapps"; L="$T/Other Drive/Steam Lib"; mkgame "$L"
printf '"libraryfolders"\n{\n\t"0"\n\t{\n\t\t"path"\t\t"%s"\n\t}\n\t"1"\n\t{\n\t\t"path"\t\t"%s"\n\t}\n}\n' "$S" "$L" > "$S/steamapps/libraryfolders.vdf"
run && check_installed "$L/steamapps/common/Exanima" || bad "exit $? $(tail -3 "$T/out")"

# (c) flatpak root
CASE=c; H=$(newhome); S=$H/.var/app/com.valvesoftware.Steam/.local/share/Steam; mkgame "$S"
run && check_installed "$S/steamapps/common/Exanima" || bad "exit $? $(tail -3 "$T/out")"

# (d) conflicts moved aside
CASE=d; H=$(newhome); S=$H/.local/share/Steam; mkgame "$S"; G=$S/steamapps/common/Exanima
mkdir -p "$G/AnvilLoader" "$G/emtk" "$G/mods/Cruor"; echo x > "$G/AnvilLoader/a.ini"; echo "anvil proxy AnvilWinmmBase.dll" > "$G/winmm.dll"; : > "$G/AnvilWinmmBase.dll"
run || bad "exit $? $(tail -3 "$T/out")"
for f in AnvilLoader/a.ini winmm.dll AnvilWinmmBase.dll emtk mods/Cruor; do
    ls -d "$G"/_konfus-replaced/*/"$f" >/dev/null 2>&1 && ok || bad "$f not moved aside"
done
[ -e "$G/AnvilLoader" ] && bad "AnvilLoader still there" || ok
check_installed "$G"

# (d2) a leftover Anvil file does not push aside a winmm.dll that is not Anvil's (the co-op mod's)
CASE=d2; H=$(newhome); S=$H/.local/share/Steam; mkgame "$S"; G=$S/steamapps/common/Exanima
echo coop-winmm > "$G/winmm.dll"; : > "$G/AnvilWinmmBase.dll"
run || bad "exit $? $(tail -3 "$T/out")"
[ "$(cat "$G/winmm.dll")" = coop-winmm ] && ok || bad "co-op winmm.dll moved aside"
[ ! -e "$G/AnvilWinmmBase.dll" ] && ok || bad "AnvilWinmmBase.dll not moved aside"

# (m) Better Controls replaces Hearth Controller and Good Controller: old controller and the trial moved aside,
#     the player's Bindings.ini kept, the old controller no longer switched off by name
CASE=m; H=$(newhome); S=$H/.local/share/Steam; mkgame "$S"; G=$S/steamapps/common/Exanima
mkdir -p "$G/HearthLoader/Mods" "$G/HearthLoader/Config/GoodController"
for f in HearthController.dll HearthController.hearth.ini TwinStickSpike.dll TwinStickSpike.hearth.ini GoodController.dll GoodController.hearth.ini; do echo old > "$G/HearthLoader/Mods/$f"; done
printf '[GoodController]\r\nVersion=1\r\n[Explore]\r\nA=Crouch,tap\r\n' > "$G/HearthLoader/Config/GoodController/Bindings.ini"
cp "$G/HearthLoader/Config/GoodController/Bindings.ini" "$T/bind"
printf '[Loader]\r\nModsFolder=HearthLoader\\Mods\r\nDisabledMods=HearthController,GoodController,Cruor\r\nLogsToKeep=10\r\n' > "$G/HearthLoader/HearthLoader.ini"
run || bad "exit $? $(tail -3 "$T/out")"
for f in HearthController.dll HearthController.hearth.ini TwinStickSpike.dll TwinStickSpike.hearth.ini GoodController.dll GoodController.hearth.ini; do
    [ ! -e "$G/HearthLoader/Mods/$f" ] && ls "$G"/_konfus-replaced/*/HearthLoader/Mods/"$f" >/dev/null 2>&1 && ok || bad "$f not moved aside"
done
cmp -s "$T/bind" "$G/HearthLoader/Config/GoodController/Bindings.ini" && ok || bad "Bindings.ini changed"
grep -q $'^DisabledMods=BloodGalore\r$' "$G/HearthLoader/HearthLoader.ini" && ok || bad "DisabledMods not cleaned: $(grep DisabledMods "$G/HearthLoader/HearthLoader.ini" | cat -A)"
[ -f "$G/HearthLoader/Mods/BetterControls.dll" ] && ok || bad "BetterControls.dll not installed"
[ -f "$G/HearthLoader/Mods/SaveBackups.dll" ] && ok || bad "SaveBackups.dll not installed"

# (n) Blood Galore replaces our Cruor port: the old files moved aside, the new ones in
CASE=n; H=$(newhome); S=$H/.local/share/Steam; mkgame "$S"; G=$S/steamapps/common/Exanima
mkdir -p "$G/HearthLoader/Mods/Cruor"; echo old > "$G/HearthLoader/Mods/Cruor/cruor.dll"
echo old > "$G/HearthLoader/Mods/CruorHearth.dll"; echo old > "$G/HearthLoader/Mods/CruorHearth.hearth.ini"
run || bad "exit $? $(tail -3 "$T/out")"
for f in CruorHearth.dll CruorHearth.hearth.ini Cruor/cruor.dll; do
    [ ! -e "$G/HearthLoader/Mods/$f" ] && ls "$G"/_konfus-replaced/*/HearthLoader/Mods/"$f" >/dev/null 2>&1 && ok || bad "$f not moved aside"
done
[ -f "$G/HearthLoader/Mods/BloodGalore.dll" ] && [ -f "$G/HearthLoader/Mods/BloodGalore/cruor.dll" ] && ok || bad "Blood Galore not installed"

# (k) two runs in the same second keep both sets of moved-aside files
CASE=k; H=$(newhome); S=$H/.local/share/Steam; mkgame "$S"; G=$S/steamapps/common/Exanima
run; echo first > "$G/HearthLoader/HearthCore.dll"; run; echo second > "$G/HearthLoader/HearthCore.dll"; run || bad "second quick run failed"
n=$(cat "$G"/_konfus-replaced/*/HearthLoader/HearthCore.dll 2>/dev/null | sort | tr '\n' ' '); [ "$n" = "first second " ] && ok || bad "moved-aside files lost: '$n'"

# (g) the Steam launch option: never changed, never called unnecessary (the co-op mod's winmm.dll needs it
#     under Proton); --set-launch-option only explains it. Another game's option is not ours.
CASE=g; H=$(newhome); S=$H/.local/share/Steam; mkgame "$S"
mkdir -p "$S/userdata/1/config"
printf '\t\t\t\t\t"362490"\n\t\t\t\t\t{\n\t\t\t\t\t\t"LaunchOptions"\t\t"WINEDLLOVERRIDES=winmm=n,b %%command%%"\n\t\t\t\t\t}\n' > "$S/userdata/1/config/localconfig.vdf"
cp "$S/userdata/1/config/localconfig.vdf" "$T/orig1"
run --set-launch-option || bad "exit $? $(tail -3 "$T/out")"
cmp -s "$T/orig1" "$S/userdata/1/config/localconfig.vdf" && ok || bad "localconfig.vdf changed"
grep -q 'Keep it if you use the co-op mod' "$T/out" && ok || bad "flag: not told to keep it for co-op: $(tail -4 "$T/out")"
! grep -q 'not needed' "$T/out" && ok || bad "still says the option is not needed"
run || bad "exit $?"; ! grep -qi 'launch option' "$T/out" && ok || bad "launch option mentioned without the flag"

# (l) a shell whose command line merely mentions Exanima.exe doesn't count as the game
CASE=l; H=$(newhome); S=$H/.local/share/Steam; mkgame "$S"; echo "bash -c pgrep -af Exanima.exe" > "$T/running"
run && ok || bad "blocked by a non-game process: $(tail -2 "$T/out")"; rm -f "$T/running"

# (o1-o7) loaders: our OpenAL64.dll starts Hearth; winmm.dll is not ours
txt() { [ -f "$1" ] && cat "$1" || echo "<none>"; }
aside_texts() { find "$1/_konfus-replaced" -type f -name "$2" -exec cat {} + 2>/dev/null | tr -d '\0' | paste -sd, -; }
old_hearth() { printf 'old build HearthLoader\\HearthCore.dll' | iconv -t UTF-16LE > "$1"; }
OAL=$REPO/GameFiles/OpenAL64.dll
CASE="o1 fresh install"; H=$(newhome); S=$H/.local/share/Steam; mkgame "$S"; G=$S/steamapps/common/Exanima
echo real-oal > "$G/OpenAL64.dll"
run || bad "exit $? $(tail -3 "$T/out")"
cmp -s "$OAL" "$G/OpenAL64.dll" && [ "$(txt "$G/OpenAL64-real.dll")" = real-oal ] && ok || bad "OpenAL64-real.dll: $(txt "$G/OpenAL64-real.dll")"
[ ! -e "$G/winmm.dll" ] && ok || bad "winmm.dll installed"
CASE="o2 rerun is a no-op"; before=$(find "$G/_konfus-replaced" -type f 2>/dev/null | wc -l)
run || bad "exit $?"
cmp -s "$OAL" "$G/OpenAL64.dll" && [ "$(txt "$G/OpenAL64-real.dll")" = real-oal ] && ok || bad "files changed"
[ "$(find "$G/_konfus-replaced" -type f 2>/dev/null | wc -l)" = "$before" ] && ok || bad "files were moved aside"
CASE="o3 Steam restored the original"; echo real-oal-2 > "$G/OpenAL64.dll"
run || bad "exit $?"
cmp -s "$OAL" "$G/OpenAL64.dll" && [ "$(txt "$G/OpenAL64-real.dll")" = real-oal-2 ] && ok || bad "OpenAL64-real.dll: $(txt "$G/OpenAL64-real.dll")"
[ "$(aside_texts "$G" OpenAL64-real.dll)" = real-oal ] && ok || bad "old OpenAL64-real.dll not moved aside: $(aside_texts "$G" OpenAL64-real.dll)"
CASE="o4 older Hearth winmm.dll"; old_hearth "$G/winmm.dll"
run || bad "exit $?"
[ ! -e "$G/winmm.dll" ] && [ -n "$(aside_texts "$G" winmm.dll)" ] && ok || bad "Hearth winmm.dll not moved aside"
CASE="o5 co-op loader renamed by the chain build"; old_hearth "$G/winmm.dll"; echo coop-winmm > "$G/winmm-coop.dll"
run || bad "exit $?"
[ "$(txt "$G/winmm.dll")" = coop-winmm ] && [ ! -e "$G/winmm-coop.dll" ] && ok || bad "winmm.dll: $(txt "$G/winmm.dll" | tr -d '\0')"
CASE="o6 co-op winmm.dll left alone"
run || bad "exit $?"
[ "$(txt "$G/winmm.dll")" = coop-winmm ] && ok || bad "winmm.dll: $(txt "$G/winmm.dll")"
CASE="o7 uninstall restores the original"
run --uninstall || bad "exit $?"
[ "$(txt "$G/OpenAL64.dll")" = real-oal-2 ] && [ ! -e "$G/OpenAL64-real.dll" ] && ok || bad "OpenAL64.dll: $(txt "$G/OpenAL64.dll")"
[ "$(txt "$G/winmm.dll")" = coop-winmm ] && ok || bad "co-op winmm.dll touched"
# o8: files bigger than a pipe buffer are still recognised (a big build of ours is not taken for the game's)
big() { { printf "$2\n" | iconv -t UTF-16LE; yes x | head -c 3000000; } > "$1"; }
CASE="o8 big files recognised"; H=$(newhome); S=$H/.local/share/Steam; mkgame "$S"; G=$S/steamapps/common/Exanima
echo real-oal > "$G/OpenAL64-real.dll"; big "$G/OpenAL64.dll" 'OpenAL64-real.dll'; big "$G/winmm.dll" 'HearthLoader\\HearthCore.dll'
run || bad "exit $? $(tail -3 "$T/out")"
[ "$(txt "$G/OpenAL64-real.dll")" = real-oal ] && ok || bad "our big OpenAL64.dll taken for the game's: $(txt "$G/OpenAL64-real.dll" | head -c 40 | tr -d '\0')"
[ ! -e "$G/winmm.dll" ] && ok || bad "big Hearth winmm.dll not moved aside"
CASE="o9 uninstall after Steam restored the original"; H=$(newhome); S=$H/.local/share/Steam; mkgame "$S"; G=$S/steamapps/common/Exanima
echo real-oal > "$G/OpenAL64.dll"; run; echo steam-oal > "$G/OpenAL64.dll"
run --uninstall || bad "exit $?"
[ "$(txt "$G/OpenAL64.dll")" = steam-oal ] && [ ! -e "$G/OpenAL64-real.dll" ] && ok || bad "OpenAL64.dll: $(txt "$G/OpenAL64.dll"), real left: $(txt "$G/OpenAL64-real.dll")"
CASE="o10 uninstall without the original warns"; H=$(newhome); S=$H/.local/share/Steam; mkgame "$S"; G=$S/steamapps/common/Exanima
run; rm -f "$G/OpenAL64-real.dll"
run --uninstall || bad "exit $?"
grep -q 'Verify integrity' "$T/out" && ok || bad "no warning: $(tail -3 "$T/out")"
CASE="coop note"; run; grep -q 'Co-op' "$T/out" && grep -q 'Windows only' "$T/out" && grep -q 'github.com/Veliathon/UnofficialExanimaMPMod' "$T/out" && ok || bad "no co-op note: $(tail -5 "$T/out")"

# (h) uninstall keeps Config
CASE=h; H=$(newhome); S=$H/.local/share/Steam; mkgame "$S"; G=$S/steamapps/common/Exanima
run; mkdir -p "$G/HearthLoader/Config/X"; echo k > "$G/HearthLoader/Config/X/x.ini"
run --uninstall || bad "exit $? $(tail -3 "$T/out")"
[ -f "$G/HearthLoader/Config/X/x.ini" ] && ok || bad "Config lost"
[ ! -e "$G/winmm.dll" ] && [ ! -e "$G/HearthLoader/HearthCore.dll" ] && ok || bad "loader still installed"

# (i) game running
CASE=i; H=$(newhome); S=$H/.local/share/Steam; mkgame "$S"; echo "/proton/wine64 Z:\\steamapps\\common\\Exanima\\Exanima.exe" > "$T/running"
run; [ $? -ne 0 ] && [ ! -e "$S/steamapps/common/Exanima/winmm.dll" ] && ok || bad "installed while game running"; rm -f "$T/running"

# (j) --game-dir, game not found
CASE=j; H=$(newhome); mkgame "$T/manual"; run --game-dir "$T/manual/steamapps/common/Exanima" && check_installed "$T/manual/steamapps/common/Exanima" || bad "--game-dir failed"
H=$(newhome); run; [ $? -ne 0 ] && grep -q -i 'not find' "$T/out" && ok || bad "missing game not reported"

echo "install.sh: $pass passed, $failn failed"
[ $failn -eq 0 ]
