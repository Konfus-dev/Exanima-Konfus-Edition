# sourced by test_build.sh
bloodgalore_check() {
    local M=../GameFiles/HearthLoader/Mods o
    x86_64-w64-mingw32-objdump -p $M/BloodGalore.dll 2>/dev/null | grep -q HearthModInitialize || { echo "BloodGalore.dll missing or lacks HearthModInitialize"; return 1; }
    [ -f $M/BloodGalore.hearth.ini ] && [ -f ../GameFiles/HearthLoader/Documentation/BloodGalore-README.txt ] || { echo "Blood Galore manifest/README missing"; return 1; }
    for o in 2 3 5 8 9 10 13 16 17 18 19; do
        x86_64-w64-mingw32-objdump -p $M/BloodGalore/emf.dll | grep -q "+base\[ *$o\]" || { echo "emf.dll lacks ordinal $o"; return 1; }
    done
    cmp -s $M/BloodGalore/cruor.dll third_party/Cruor/cruor.dll || { echo "cruor.dll changed"; return 1; }
}
bloodgalore_check
