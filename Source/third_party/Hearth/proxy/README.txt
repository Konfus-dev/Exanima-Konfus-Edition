Hearth Loader's winmm.dll, built from source.

The files here are from Hearth Loader 0.9.32 by ColtonDev (MIT, see LICENSE):
winmm_proxy.c, winmm_stubs.S, winmm.def, winmm_names.h.

Exanima: Konfus Edition changed winmm_proxy.c in one place: in Exanima.exe, when
winmm-coop.dll is next to the game, it takes the winmm functions from winmm-coop.dll
instead of the system winmm.dll (never from a file that is itself a Hearth loader). winmm-coop.dll is the co-op mod's
own winmm.dll, renamed by our installer. So both loaders start. The choice is written
to HearthLoader\Logs\winmm-chain.log. Source/build.sh builds GameFiles/winmm.dll from here.
