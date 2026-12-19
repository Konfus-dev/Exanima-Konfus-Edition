#!/usr/bin/env bash
# Exanima: Konfus Edition - Linux installer (Steam + Proton).
#
#   ./install.sh                      install (finds Exanima through Steam)
#   ./install.sh --game-dir DIR       install into this Exanima folder
#   ./install.sh --set-launch-option  also set Exanima's Steam launch option (Steam must be closed)
#   ./install.sh --uninstall          remove Hearth Loader and the mods (keeps your mod settings)
#   ./install.sh --yes                don't ask before going ahead
#
# Nothing is deleted: files it replaces are moved to <game>/_konfus-replaced/<date>/,
# and your saves are copied to ~/Exanima-save-backups/<date>/ first.
set -euo pipefail

HERE=$(cd "$(dirname "$0")" && pwd)
FILES=$HERE/GameFiles
APPID=362490
LAUNCH='WINEDLLOVERRIDES=winmm=n,b %command%'
STAMP=$(date +%Y-%m-%d_%H%M%S)

die()  { echo "ERROR: $*" >&2; exit 1; }
say()  { echo "$*"; }

GAME_DIR=""; UNINSTALL=0; SET_LAUNCH=0; YES=0
while [ $# -gt 0 ]; do
    case "$1" in
        --game-dir) [ $# -ge 2 ] || die "--game-dir needs a folder"; GAME_DIR=$2; shift ;;
        --uninstall) UNINSTALL=1 ;;
        --set-launch-option) SET_LAUNCH=1 ;;
        --yes|-y) YES=1 ;;
        -h|--help) sed -n '2,12p' "$0"; exit 0 ;;
        *) die "unknown option: $1 (try --help)" ;;
    esac
    shift
done

[ -d "$FILES/HearthLoader" ] || die "GameFiles/ is missing next to this script - download the whole repo."

# ---- find Steam libraries and the game ---------------------------------------------
steam_roots() {
    [ -n "${STEAM_DIR:-}" ] && echo "$STEAM_DIR"
    echo "$HOME/.local/share/Steam"
    echo "$HOME/.steam/steam"
    echo "$HOME/.var/app/com.valvesoftware.Steam/.local/share/Steam"
    echo "$HOME/snap/steam/common/.local/share/Steam"
}
libraries() {
    local r
    steam_roots | while IFS= read -r r; do
        [ -d "$r" ] || continue
        echo "$r"
        local vdf=$r/steamapps/libraryfolders.vdf
        [ -f "$vdf" ] && sed -n 's/^[[:space:]]*"path"[[:space:]]*"\(.*\)"[[:space:]]*$/\1/p' "$vdf" | sed 's/\\\\/\\/g'
    done | awk '!seen[$0]++'
}
if [ -z "$GAME_DIR" ]; then
    while IFS= read -r lib; do
        if [ -f "$lib/steamapps/common/Exanima/Exanima.exe" ]; then GAME_DIR=$lib/steamapps/common/Exanima; break; fi
    done < <(libraries)
    [ -n "$GAME_DIR" ] || die "could not find Exanima in your Steam libraries. Run again with --game-dir /path/to/Exanima"
fi
[ -f "$GAME_DIR/Exanima.exe" ] || die "could not find Exanima.exe in $GAME_DIR"
GAME_DIR=$(cd "$GAME_DIR" && pwd)
LIB=$(cd "$GAME_DIR/../../.." && pwd)

if pgrep -f '[\\/]Exanima[.]exe' >/dev/null 2>&1; then die "Exanima is running - close it first."; fi

say "Exanima folder: $GAME_DIR"
if [ $YES -eq 0 ]; then
    if [ $UNINSTALL -eq 1 ]; then read -r -p "Uninstall Exanima: Konfus Edition from there? [y/N] " a; else read -r -p "Install Exanima: Konfus Edition there? [y/N] " a; fi
    case "$a" in y|Y|yes|YES) ;; *) say "Nothing changed."; exit 0 ;; esac
fi

ASIDE=$GAME_DIR/_konfus-replaced/$STAMP
n=1; while [ -e "$ASIDE" ]; do n=$((n+1)); ASIDE=$GAME_DIR/_konfus-replaced/${STAMP}_$n; done
move_aside() {   # $1 = path relative to the game folder
    local src=$GAME_DIR/$1
    [ -e "$src" ] || return 0
    mkdir -p "$(dirname "$ASIDE/$1")"
    mv "$src" "$ASIDE/$1"
    say "  moved aside: $1"
}

# Co-op: the co-op launcher puts its own winmm.dll here. Ours chain-loads it as winmm-coop.dll,
# so both mods start. Safe to run any number of times.
# A Hearth loader (ours of any version, or Hearth's own) names HearthLoader\HearthCore.dll in UTF-16.
is_hearth() { [ -f "$1" ] && tr -d '\000' < "$1" | grep -qaF 'HearthCore.dll'; }
# The co-op mod is installed when its folder (in the game's Proton Documents) has the loader that its
# launcher copies into the game folder.
COOP_DIR=${KONFUS_COOP_DIR:-$LIB/steamapps/compatdata/$APPID/pfx/drive_c/users/steamuser/Documents/Exanima Co-op}
coop_present() { [ -f "$COOP_DIR/gui/game-files/winmm.dll" ]; }
repair_coop() {
    local w=$GAME_DIR/winmm.dll wc=$GAME_DIR/winmm-coop.dll
    if coop_present; then
        if [ -e "$w" ] && ! is_hearth "$w"; then   # an older Hearth loader is only replaced, below
            move_aside winmm-coop.dll
            mv "$w" "$wc"
            say "  co-op mod found: its winmm.dll is now winmm-coop.dll (our loader starts it)"
        fi
    elif [ -e "$wc" ]; then
        move_aside winmm-coop.dll   # the co-op mod was removed
    fi
}

# ---- saves ------------------------------------------------------------------------
SAVES=$LIB/steamapps/compatdata/$APPID/pfx/drive_c/users/steamuser/AppData/Roaming/Exanima
if [ -d "$SAVES" ]; then
    B=$HOME/Exanima-save-backups/$STAMP
    mkdir -p "$B"; cp -a "$SAVES/." "$B/"
    say "Saves backed up to: $B"
else
    say "No saves found to back up (that's fine for a new install)."
fi

# ---- uninstall --------------------------------------------------------------------
if [ $UNINSTALL -eq 1 ]; then
    if coop_present && [ -e "$GAME_DIR/winmm.dll" ] && ! is_hearth "$GAME_DIR/winmm.dll"; then
        move_aside winmm-coop.dll   # the co-op mod's own (newer) loader is already in place
    else
        move_aside winmm.dll
        if [ -e "$GAME_DIR/winmm-coop.dll" ] && coop_present; then   # give the co-op mod its loader back
            mv "$GAME_DIR/winmm-coop.dll" "$GAME_DIR/winmm.dll"
            say "  co-op mod: winmm-coop.dll is its winmm.dll again"
        else
            move_aside winmm-coop.dll
        fi
    fi
    if [ -d "$GAME_DIR/HearthLoader" ]; then
        for e in "$GAME_DIR/HearthLoader"/* ; do
            [ -e "$e" ] || continue
            n=$(basename "$e"); [ "$n" = Config ] && continue
            move_aside "HearthLoader/$n"
        done
    fi
    say "Uninstalled. Your mod settings stay in HearthLoader/Config; removed files are in ${ASIDE#$GAME_DIR/}."
    say "Remove the Steam launch option ($LAUNCH) if you set it."
    exit 0
fi

# ---- install ----------------------------------------------------------------------
for c in AnvilLoader AnvilWinmmBase.dll emtk mods/Cruor "Play Exanima with Cruor.vbs"; do move_aside "$c"; done
# Better Controls replaces Hearth Controller, the twin-stick trial and Good Controller (its settings carry over)
for c in HearthController.dll HearthController.hearth.ini TwinStickSpike.dll TwinStickSpike.hearth.ini GoodController.dll GoodController.hearth.ini; do move_aside "HearthLoader/Mods/$c"; done
# Blood Galore replaces our Cruor port (its settings carry over)
for c in CruorHearth.dll CruorHearth.hearth.ini Cruor; do move_aside "HearthLoader/Mods/$c"; done
HINI=$GAME_DIR/HearthLoader/HearthLoader.ini
if [ -f "$HINI" ] && grep -q '^DisabledMods=' "$HINI"; then   # forget the replaced mods in the switched-off list (a switched-off Cruor stays off as Blood Galore)
    awk 'BEGIN { RS = "\n" } /^DisabledMods=/ { cr = sub(/\r$/, ""); v = substr($0, 14); n = split(v, a, /[,; ]+/); out = "";
         for (i = 1; i <= n; i++) if (a[i] != "" && a[i] != "HearthController" && a[i] != "TwinStickSpike" && a[i] != "GoodController") out = out (out == "" ? "" : ",") (a[i] == "Cruor" ? "BloodGalore" : a[i]);
         $0 = "DisabledMods=" out (cr ? "\r" : "") } { print }' "$HINI" > "$HINI.tmp" && mv "$HINI.tmp" "$HINI"
fi
repair_coop
for c in winmm.dll HearthLoader/HearthCore.dll; do
    if [ -e "$GAME_DIR/$c" ] && ! cmp -s "$GAME_DIR/$c" "$FILES/$c"; then move_aside "$c"; fi
done
cp -r "$FILES/." "$GAME_DIR/"
say "Installed Hearth Loader and the mods."

# ---- Steam launch option ----------------------------------------------------------
set_launch_option() {
    pgrep -x steam >/dev/null 2>&1 && die "Steam is running - close Steam first to set the launch option (or set it by hand)."
    local found=0 f r b
    while IFS= read -r f; do
        grep -q "\"$APPID\"" "$f" || continue
        b=$f.bak-konfus; [ -e "$b" ] && b=$f.bak-konfus-$(date +%Y%m%d-%H%M%S)   # never overwrite the first backup
        cp "$f" "$b"
        # Keep the player's own launch options: add the winmm override in front of them.
        awk -v app="\"$APPID\"" '
            function indent(s) { match(s, /^[ \t]*/); return substr(s, 1, RLENGTH) }
            function merged(v) {
                if (v ~ /winmm=n,b/) return v                       # already there
                if (v ~ /WINEDLLOVERRIDES=/) { bad = 1; return v }   # their own overrides: leave to the player
                if (v == "") return "WINEDLLOVERRIDES=winmm=n,b %command%"
                if (v ~ /%command%/) return "WINEDLLOVERRIDES=winmm=n,b " v
                return "WINEDLLOVERRIDES=winmm=n,b %command% " v     # plain game arguments
            }
            { line = $0; t = line; gsub(/^[ \t]+|[ \t]+$/, "", t) }
            state == 0 && t == app { state = 1; print; next }
            state == 1 { if (t == "{") { state = 2; depth = 1; ind = indent(line) "\t"; done = 0 } else state = 0; print; next }
            state == 2 {
                if (t == "{") depth++
                if (t == "}") { depth--; if (depth == 0) { if (!done) print ind "\"LaunchOptions\"\t\t\"" merged("") "\""; state = 0; print; next } }
                if (depth == 1 && match(t, /^"LaunchOptions"[ \t]+"/)) {
                    v = substr(t, RLENGTH + 1); sub(/"$/, "", v)
                    print ind "\"LaunchOptions\"\t\t\"" merged(v) "\""; done = 1; next
                }
                print; next
            }
            { print }
            END { if (bad) print "konfus: own WINEDLLOVERRIDES" > "/dev/stderr" }' "$b" > "$f" 2> "$f.konfus-msg"
        if grep -q 'own WINEDLLOVERRIDES' "$f.konfus-msg"; then
            say "Your Exanima launch options already set WINEDLLOVERRIDES in $f - left as is. Add winmm=n,b to it by hand."
        else
            say "Launch option set in $f (backup: $b)"
        fi
        rm -f "$f.konfus-msg"; found=1
    done < <(steam_roots | while IFS= read -r r; do
                 for f in "$r"/userdata/*/config/localconfig.vdf; do [ -f "$f" ] && readlink -f "$f"; done
             done | awk '!seen[$0]++')
    [ $found -eq 1 ] || die "no Steam user config mentions Exanima - set the launch option by hand."
}
if [ $SET_LAUNCH -eq 1 ]; then
    set_launch_option
else
    say ""
    say "One more step: in Steam, right-click Exanima -> Properties -> Launch Options, and enter:"
    say "    $LAUNCH"
    say "(or close Steam and run: ./install.sh --set-launch-option)"
fi
say ""
say "Co-op (third-party, Windows only for now): https://github.com/Veliathon/UnofficialExanimaMPMod"
say ""
say "Done. Start Exanima from Steam and press F10 for the mod menu."
