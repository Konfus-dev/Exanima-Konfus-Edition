#!/usr/bin/env bash
# Exanima: Konfus Edition - Linux installer (Steam + Proton).
#
#   ./install.sh                      install (finds Exanima through Steam)
#   ./install.sh --game-dir DIR       install into this Exanima folder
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
        --set-launch-option) SET_LAUNCH=1 ;;   # not needed any more; kept so old instructions still run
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

# File checks by a name written (UTF-16) inside the file: Hearth's winmm.dll loaders (ours of older builds,
# or Hearth's own) name HearthCore.dll; our OpenAL64.dll names OpenAL64-real.dll.
# (Not a pipe into grep -q: with pipefail, grep stopping early kills tr and a match reads as "not found".)
has_text() { [ -f "$1" ] && grep -qaF "$2" < <(tr -d '\000' < "$1"); }
is_hearth() { has_text "$1" 'HearthCore.dll'; }
is_our_openal() { has_text "$1" 'OpenAL64-real.dll'; }

# Konfus Edition starts Hearth from its own OpenAL64.dll, so winmm.dll is left to the co-op mod (or Windows).
# A Hearth or Anvil winmm.dll goes (Anvil's names AnvilWinmmBase.dll, the file it loads); any other (the co-op
# mod's) stays. A co-op loader that an older Konfus build renamed to winmm-coop.dll gets its name back.
fix_winmm() {
    local w=$GAME_DIR/winmm.dll wc=$GAME_DIR/winmm-coop.dll
    if is_hearth "$w" || has_text "$w" 'AnvilWinmmBase'; then move_aside winmm.dll; fi
    if [ -e "$wc" ]; then
        if [ -e "$w" ]; then move_aside winmm-coop.dll
        else mv "$wc" "$w"; say "  co-op mod: winmm-coop.dll is its winmm.dll again"; fi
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
    fix_winmm
    is_our_openal "$GAME_DIR/OpenAL64.dll" && move_aside OpenAL64.dll
    if [ -e "$GAME_DIR/OpenAL64-real.dll" ]; then
        if [ -e "$GAME_DIR/OpenAL64.dll" ]; then move_aside OpenAL64-real.dll   # Steam already put the original back
        else mv "$GAME_DIR/OpenAL64-real.dll" "$GAME_DIR/OpenAL64.dll"; say "  OpenAL64-real.dll is OpenAL64.dll again"; fi
    fi
    [ -e "$GAME_DIR/OpenAL64.dll" ] || say "Warning: the game's OpenAL64.dll is missing, so the game has no sound. In Steam, use \"Verify integrity of game files\"."
    if [ -d "$GAME_DIR/HearthLoader" ]; then
        for e in "$GAME_DIR/HearthLoader"/* ; do
            [ -e "$e" ] || continue
            n=$(basename "$e"); [ "$n" = Config ] && continue
            move_aside "HearthLoader/$n"
        done
    fi
    say "Uninstalled. Your mod settings stay in HearthLoader/Config; removed files are in ${ASIDE#$GAME_DIR/}."
    say "If you do not use the co-op mod, you can remove the Steam launch option ($LAUNCH)."
    exit 0
fi

# ---- install ----------------------------------------------------------------------
fix_winmm   # first: it looks for Anvil's files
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
if [ -e "$GAME_DIR/OpenAL64.dll" ] && ! is_our_openal "$GAME_DIR/OpenAL64.dll"; then   # the game's own (new install, or put back by Steam)
    move_aside OpenAL64-real.dll
    mv "$GAME_DIR/OpenAL64.dll" "$GAME_DIR/OpenAL64-real.dll"
    say "  the game's OpenAL64.dll is now OpenAL64-real.dll (ours starts Hearth and passes sound on to it)"
fi
for c in HearthLoader/HearthCore.dll; do
    if [ -e "$GAME_DIR/$c" ] && ! cmp -s "$GAME_DIR/$c" "$FILES/$c"; then move_aside "$c"; fi
done
cp -r "$FILES/." "$GAME_DIR/"
say "Installed Hearth Loader and the mods."
[ -e "$GAME_DIR/OpenAL64-real.dll" ] || say "Warning: OpenAL64-real.dll is missing, so the game has no sound. In Steam, use \"Verify integrity of game files\", then run this installer again."

# ---- Steam launch option: Konfus Edition does not need it; the co-op mod's winmm.dll does under Proton ----
if [ $SET_LAUNCH -eq 1 ]; then
    say ""
    say "Konfus Edition does not need the Steam launch option $LAUNCH any more."
    say "Keep it if you use the co-op mod: it lets Proton load the co-op mod's winmm.dll."
fi
say ""
say "Co-op (third-party, Windows only for now): https://github.com/Veliathon/UnofficialExanimaMPMod"
say ""
say "Done. Start Exanima from Steam and press F10 for the mod menu."
