# Konfus's Exanima

A ready-to-install Exanima mod set, all running on **Hearth Loader**. Every mod
can be switched on or off in the game with **F10 -> Mods** (changes apply the
next time you start the game).

For Exanima **0.9.5.2 (64-bit, Steam)**.

## What's included

| Mod | What it does |
|---|---|
| Hearth Loader 0.9.32 | The mod loader and the F10 menu |
| Better Controls 1.0.0 | Simple controls for controller and mouse & keyboard: four modes, one interact button, rebinding (F10 -> Better Controls) |
| Darrinette | Derrin is a woman (Darrinette), on your existing save. Your save file is never changed. |
| Blood Galore (liquid blood) | Physics blood that sprays, drips and stains you and everyone; testing mode. Settings in F10 -> Blood Galore |

## Install

1. Close Exanima.
2. Download this repo (green **Code** button -> **Download ZIP**) and unzip it, or `git clone` it.
3. Run the installer:
   - **Windows:** double-click `install.bat`.
   - **Linux (Steam/Proton):** run `./install.sh` in a terminal.
4. **Linux only:** set Exanima's Steam launch option (right-click Exanima -> Properties ->
   Launch Options) to:

       WINEDLLOVERRIDES=winmm=n,b %command%

   (`./install.sh --set-launch-option` does it for you while Steam is closed.)

The installer finds Exanima through Steam (including other Steam library drives and
Flatpak Steam), backs up your saves first, and moves any older loader (Anvil, EMTK)
into `_konfus-replaced` inside the game folder instead of deleting it. If it can't find
the game, pass the folder: `install.bat -GameDir "D:\Games\Exanima"` or
`./install.sh --game-dir ~/Games/Exanima`.

**Uninstall:** `install.bat -Uninstall` or `./install.sh --uninstall`.

## Keys

- **F10** - Hearth menu (mods on/off, settings, key bindings).
- **Blood Galore:** F5 blood on/off, F6 clear blood, numpad to tune; "Testing mode" is a switch in F10 -> Blood Galore.
- **Controls:** see `HearthLoader/Documentation/BetterControls-README.txt` (D-pad down opens F10). Switch Steam Input off for Exanima.

## For developers

    GameFiles/               built files that go into the Exanima folder (committed; the installers copy these)
    install.sh / install.bat the installers (install.ps1 does the Windows work)
    Source/build.sh          rebuilds GameFiles/ (needs MinGW-w64: x86_64-w64-mingw32-gcc)
    Source/third_party/Hearth/ Hearth Loader: Loader/ (shipped files), SDK/ (mod interface)
    Source/mods/<Mod>/       one Hearth mod each: source, <Mod>.hearth.ini, mod.mk.sh, README.txt
    Source/third_party/      bundled Hearth Loader and the Cruor blood engine (unchanged)
    Source/tools/            helpers (Steam launch wrapper, reverse-engineering scripts)
    Source/tests/            run_unit_tests.sh, test_build.sh, installer tests
    Source/docs/             designs and plans

Mods follow Hearth's rule: never patch the game directly - use Hearth's pointer hooks,
CALL hooks and code patches, its settings pages, keybinds and messages.

## Roadmap

1. Repo, build and installers (Windows + Linux) - `Source/docs/plans/2026-12-17-1-repo-build-install.md`
2. Female Derrin - `Source/docs/plans/2026-12-17-2-female-derrin.md`
3. Cruor on Hearth - `Source/docs/plans/2026-12-17-3-cruor-hearth.md`
4. Multiplayer (Unofficial Exanima Multiplayer Mod, Nexus 24) on Hearth - to be designed after 1-3.

## Credits

See [CREDITS.md](CREDITS.md). Fan project; not affiliated with Bare Mettle Entertainment.
