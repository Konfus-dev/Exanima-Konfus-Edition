# sourced by test_build.sh
[ -f ../GameFiles/HearthLoader/Mods/FemaleDerrin.dll ] || { echo "missing FemaleDerrin.dll"; false; } &&
x86_64-w64-mingw32-objdump -p ../GameFiles/HearthLoader/Mods/FemaleDerrin.dll | grep -q 'HearthModInitialize' || { echo "FemaleDerrin.dll lacks HearthModInitialize"; false; } &&
[ -f ../GameFiles/HearthLoader/Mods/FemaleDerrin.hearth.ini ] && [ -f ../GameFiles/HearthLoader/Documentation/FemaleDerrin-README.txt ]
