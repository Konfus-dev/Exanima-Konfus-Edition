# Credits

Exanima: Konfus Edition bundles and builds on:

- **Hearth Loader** 0.9.32 by ColtonDev - MIT License
  (https://www.nexusmods.com/exanima/mods/26, /31; source: https://github.com/cmfyanon12/Hearth_Loader).
  `Source/third_party/Hearth/SDK/hearth_sdk.h` is from Hearth Loader (MIT, see `hearth_sdk-LICENSE.txt` beside it).
  `winmm.dll` is built from Hearth's own source (`Source/third_party/Hearth/proxy`, MIT) with one change: it
  can chain-load a second loader, `winmm-coop.dll`, so the co-op mod can run with our mods.
- **Cruor** 1.0.1 by penni (https://www.nexusmods.com/exanima/mods/20) - Blood Galore's blood engine:
  `cruor.dll` is shipped unchanged, with the author's permission ("do whatever you please... credit EMTK").
- **Exanima Modding Toolkit (EMTK)** (https://github.com/ExanimaModding/Toolkit, MIT/Apache-2.0) -
  Cruor was built for it; `mods/BloodGalore/emf` re-implements the part of its interface Cruor uses.
- **Female Derrin for Hellmode** by surg23 (https://www.nexusmods.com/exanima/mods/16) - the idea and
  the female body code; none of its files are included.
- **Unofficial Exanima Multiplayer Mod** by Veliathon (https://github.com/Veliathon/UnofficialExanimaMPMod) -
  not included. On request, the installer downloads the author's own release and checks its checksum.
  Konfus Edition does not use its code; it only renames its `winmm.dll` to `winmm-coop.dll` on the player's PC.
- **Exanima** by Bare Mettle Entertainment. This is a fan project, not affiliated with them.
