OpenAL64.dll stand-in (our code, MIT).

Exanima loads OpenAL64.dll (its sound library) from its own folder. Our OpenAL64.dll passes every
OpenAL call to the game's real library, which our installer renames to OpenAL64-real.dll. On the first
call it starts Hearth Loader (HearthLoader\HearthCore.dll, HearthStart). So Konfus Edition does not use
winmm.dll, and the co-op mod can keep it. Log: HearthLoader\Logs\openal-start.log.

openal_names.txt lists the functions of the game's OpenAL64.dll. gen_openal.py makes openal.def,
openal_stubs.S and openal_names.h from it. Source/build.sh builds GameFiles/OpenAL64.dll.
