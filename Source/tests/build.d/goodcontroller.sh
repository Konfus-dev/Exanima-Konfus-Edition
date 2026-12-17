# sourced by test_build.sh
gc_build_check() {
    local D=../GameFiles/HearthLoader/Mods/GoodController.dll
    [ -f "$D" ] || { echo "missing GoodController.dll"; return 1; }
    local P; P=$(x86_64-w64-mingw32-objdump -p "$D")
    grep -q 'HearthModInitialize' <<<"$P" || { echo "GoodController.dll lacks HearthModInitialize"; return 1; }
    grep -q 'SendInput' <<<"$P" || { echo "GoodController.dll doesn't import SendInput"; return 1; }
    ! grep -qi 'DLL Name: xinput' <<<"$P" || { echo "GoodController.dll links XInput at load time"; return 1; }
    [ -f ../GameFiles/HearthLoader/Mods/GoodController.hearth.ini ] || { echo "missing GoodController.hearth.ini"; return 1; }
    [ -f ../GameFiles/HearthLoader/Documentation/GoodController-README.txt ] || { echo "missing GoodController-README.txt"; return 1; }
}
gc_build_check
