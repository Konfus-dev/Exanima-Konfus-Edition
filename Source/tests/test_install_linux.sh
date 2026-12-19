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
mkdir -p "$G/AnvilLoader" "$G/emtk" "$G/mods/Cruor"; echo x > "$G/AnvilLoader/a.ini"; echo foreign > "$G/winmm.dll"; : > "$G/AnvilWinmmBase.dll"
run || bad "exit $? $(tail -3 "$T/out")"
for f in AnvilLoader/a.ini winmm.dll AnvilWinmmBase.dll emtk mods/Cruor; do
    ls -d "$G"/_konfus-replaced/*/"$f" >/dev/null 2>&1 && ok || bad "$f not moved aside"
done
[ -e "$G/AnvilLoader" ] && bad "AnvilLoader still there" || ok
check_installed "$G"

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
echo first > "$G/winmm.dll"; run; echo second > "$G/winmm.dll"; run || bad "second quick run failed"
n=$(cat "$G"/_konfus-replaced/*/winmm.dll 2>/dev/null | sort | tr '\n' ' '); [ "$n" = "first second " ] && ok || bad "moved-aside files lost: '$n'"

# (g) launch option: added to what the player already has, never replacing it
CASE=g; H=$(newhome); S=$H/.local/share/Steam; mkgame "$S"
mkdir -p "$H/.steam"; ln -s "$S" "$H/.steam/steam"          # the usual Linux symlink: same config twice
vdf() { printf '\t\t\t\t\t"362490"\n\t\t\t\t\t{\n\t\t\t\t\t\t"LastPlayed"\t\t"1"\n%s\t\t\t\t\t}\n' "$1"; }
lo()  { printf '\t\t\t\t\t\t"LaunchOptions"\t\t"%s"\n' "$1"; }
for u in 1 2 3 4; do mkdir -p "$S/userdata/$u/config"; done
vdf "$(lo 'gamemoderun %command%')"                    > "$S/userdata/1/config/localconfig.vdf"
vdf ""                                                 > "$S/userdata/2/config/localconfig.vdf"
vdf "$(lo 'WINEDLLOVERRIDES=winmm=n,b ./x.sh %command%')" > "$S/userdata/3/config/localconfig.vdf"
vdf "$(lo '-windowed')"                                > "$S/userdata/4/config/localconfig.vdf"
cp "$S/userdata/1/config/localconfig.vdf" "$T/orig1"
run --set-launch-option || bad "exit $? $(tail -3 "$T/out")"
run --set-launch-option || bad "second run: exit $?"
want() { grep -qF "\"LaunchOptions\"		\"$2\"" "$S/userdata/$1/config/localconfig.vdf" && ok || bad "user $1: want '$2', got: $(grep LaunchOptions "$S/userdata/$1/config/localconfig.vdf")"; }
want 1 'WINEDLLOVERRIDES=winmm=n,b gamemoderun %command%'
want 2 'WINEDLLOVERRIDES=winmm=n,b %command%'
want 3 'WINEDLLOVERRIDES=winmm=n,b ./x.sh %command%'
want 4 'WINEDLLOVERRIDES=winmm=n,b %command% -windowed'
cmp -s "$T/orig1" "$S/userdata/1/config/localconfig.vdf.bak-konfus" && ok || bad "user 1 backup isn't the original"
for u in 1 2 3 4; do [ "$(grep -c LaunchOptions "$S/userdata/$u/config/localconfig.vdf")" = 1 ] && ok || bad "user $u: duplicate LaunchOptions"; done
echo steam > "$T/running"; run --set-launch-option; [ $? -ne 0 ] && ok || bad "set launch option while Steam runs"; rm -f "$T/running"

# (l) a shell whose command line merely mentions Exanima.exe doesn't count as the game
CASE=l; H=$(newhome); S=$H/.local/share/Steam; mkgame "$S"; echo "bash -c pgrep -af Exanima.exe" > "$T/running"
run && ok || bad "blocked by a non-game process: $(tail -2 "$T/out")"; rm -f "$T/running"

# (c1-c5) co-op: the co-op launcher's winmm.dll becomes winmm-coop.dll; ours stays winmm.dll
txt() { [ -f "$1" ] && cat "$1" || echo "<none>"; }
aside_texts() { find "$1/_konfus-replaced" -type f -name "$2" -exec cat {} + 2>/dev/null | paste -sd, -; }
OURS=$REPO/GameFiles/winmm.dll
coopdir() {   # $1 steam library, $2 text: a stand-in co-op folder in the game's Proton Documents (only the file we compare)
    local d="$1/steamapps/compatdata/362490/pfx/drive_c/users/steamuser/Documents/Exanima Co-op/gui/game-files"
    mkdir -p "$d"; echo "$2" > "$d/winmm.dll"
}
CASE="c1 co-op installed"; H=$(newhome); S=$H/.local/share/Steam; mkgame "$S"; G=$S/steamapps/common/Exanima
run; echo coop-winmm > "$G/winmm.dll"; coopdir "$S" coop-winmm
run || bad "exit $?"
cmp -s "$OURS" "$G/winmm.dll" && ok || bad "winmm.dll is not ours"
[ "$(txt "$G/winmm-coop.dll")" = coop-winmm ] && ok || bad "winmm-coop.dll: $(txt "$G/winmm-coop.dll")"
[ -z "$(aside_texts "$G" 'winmm*.dll')" ] && ok || bad "winmm moved aside: $(aside_texts "$G" 'winmm*.dll')"
CASE="c2 rerun is a no-op"; before=$(find "$G/_konfus-replaced" -type f 2>/dev/null | wc -l)
run || bad "exit $?"
cmp -s "$OURS" "$G/winmm.dll" && [ "$(txt "$G/winmm-coop.dll")" = coop-winmm ] && ok || bad "files changed"
[ "$(find "$G/_konfus-replaced" -type f 2>/dev/null | wc -l)" = "$before" ] && ok || bad "files were moved aside"
CASE="c3 co-op reinstalled"; echo coop-winmm-2 > "$G/winmm.dll"
run || bad "exit $?"
cmp -s "$OURS" "$G/winmm.dll" && [ "$(txt "$G/winmm-coop.dll")" = coop-winmm-2 ] && ok || bad "winmm-coop.dll: $(txt "$G/winmm-coop.dll")"
[ "$(aside_texts "$G" winmm-coop.dll)" = coop-winmm ] && ok || bad "old winmm-coop.dll not moved aside: $(aside_texts "$G" winmm-coop.dll)"
CASE="c4 uninstall keeps co-op working"
run --uninstall || bad "exit $?"
[ "$(txt "$G/winmm.dll")" = coop-winmm-2 ] && [ ! -e "$G/winmm-coop.dll" ] && ok || bad "winmm.dll: $(txt "$G/winmm.dll")"
CASE="c5 co-op uninstalled"; H=$(newhome); S=$H/.local/share/Steam; mkgame "$S"; G=$S/steamapps/common/Exanima
run; echo left-over > "$G/winmm-coop.dll"
run || bad "exit $?"
[ ! -e "$G/winmm-coop.dll" ] && [ "$(aside_texts "$G" winmm-coop.dll)" = left-over ] && ok || bad "winmm-coop.dll not moved aside"
cmp -s "$OURS" "$G/winmm.dll" && ok || bad "winmm.dll is not ours"
CASE="c6 update with co-op"; H=$(newhome); S=$H/.local/share/Steam; mkgame "$S"; G=$S/steamapps/common/Exanima
run; echo coop-winmm > "$G/winmm.dll"; coopdir "$S" coop-winmm; run
printf 'old build HearthLoader\\HearthCore.dll' | iconv -t UTF-16LE > "$G/winmm.dll"
run || bad "exit $?"
cmp -s "$OURS" "$G/winmm.dll" && [ "$(txt "$G/winmm-coop.dll")" = coop-winmm ] && ok || bad "winmm-coop.dll: $(txt "$G/winmm-coop.dll" | tr -d '\0')"
CASE="c7 uninstall after co-op reinstall"; echo coop-winmm-new > "$G/winmm.dll"
run --uninstall || bad "exit $?"
[ "$(txt "$G/winmm.dll")" = coop-winmm-new ] && [ ! -e "$G/winmm-coop.dll" ] && ok || bad "winmm.dll: $(txt "$G/winmm.dll"), winmm-coop.dll: $(txt "$G/winmm-coop.dll")"
CASE="c8 uninstall left-over"; H=$(newhome); S=$H/.local/share/Steam; mkgame "$S"; G=$S/steamapps/common/Exanima
run; echo left-over > "$G/winmm-coop.dll"
run --uninstall || bad "exit $?"
[ ! -e "$G/winmm.dll" ] && [ ! -e "$G/winmm-coop.dll" ] && ok || bad "winmm.dll: $(txt "$G/winmm.dll")"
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
