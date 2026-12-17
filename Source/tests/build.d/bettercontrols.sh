# sourced by test_build.sh
gc_build_check() {
    local D=../GameFiles/HearthLoader/Mods/BetterControls.dll
    [ -f "$D" ] || { echo "missing BetterControls.dll"; return 1; }
    local P; P=$(x86_64-w64-mingw32-objdump -p "$D")
    grep -q 'HearthModInitialize' <<<"$P" || { echo "BetterControls.dll lacks HearthModInitialize"; return 1; }
    grep -q 'SendInput' <<<"$P" || { echo "BetterControls.dll doesn't import SendInput"; return 1; }
    ! grep -qi 'DLL Name: xinput' <<<"$P" || { echo "BetterControls.dll links XInput at load time"; return 1; }
    [ -f ../GameFiles/HearthLoader/Mods/BetterControls.hearth.ini ] || { echo "missing BetterControls.hearth.ini"; return 1; }
    [ -f ../GameFiles/HearthLoader/Documentation/BetterControls-README.txt ] || { echo "missing BetterControls-README.txt"; return 1; }
}
gc_build_check
