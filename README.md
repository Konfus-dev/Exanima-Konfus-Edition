# Exanima: Konfus Edition

A ready-to-install mod pack for **Exanima 0.9.5.2** (64-bit, Steam), built on
[Hearth Loader](https://www.nexusmods.com/exanima/mods/26). It plays well with a
controller, adds liquid blood, and offers a female Derrin, all without touching
your save files.

Every mod can be switched on or off in the game: press **F10**, open **Mods**, and
restart the game for the change to apply.

## Features

### Better Controls: controller and mouse & keyboard

Simple, standard controls for an Xbox-style controller and for mouse & keyboard.

- **Four modes that switch by themselves:** Explore (walking around), Combat (guard
  raised), Inventory (your bag, a chest or body, the journal, trading, with the world
  still running) and Menu (pause menu, dialogs, conversation choices).
- **Switch devices any time.** Whichever device you touched last is in charge, and
  the other lets go cleanly.
- **One interact button.** Click to use, pick up, open a door, loot a body or chest,
  or talk. Hold to move, drag or throw. The pointer turns into a hand (gold on the
  controller) over anything you can use, and settles on the nearest usable thing
  when you stand still.
- **A manual camera.** The right stick moves a pointer like a mouse and never spins
  the camera. R3 swings the camera behind you.
- **Lock-on (Dark Souls style):** R3 in combat (middle mouse on the keyboard) locks on
  to the enemy in front of you, preferring ones already fighting you, and keeps the
  camera on them. Flick the right stick to switch targets.
- **Dedicated attacks.** Exanima picks slash, jab or overhead from how you click;
  here each has its own button.
- **Quick inventory moves:** send the item under the pointer to the other side
  (chest ↔ bag), or put an item lying in the world straight into your bag, and equip
  with one button.
- **Hold or toggle:** combat stance is hold-to-fight and crouch is press on/off by
  default; either can be switched.
- **Everything is rebindable**, per mode, for the controller and the keyboard, in
  **F10 → Better Controls**. A controls bar shows your current buttons.

| Controller | Explore | Combat | Inventory | Menu |
|---|---|---|---|---|
| Left stick | walk (push fully to run) | move | walk | pointer |
| Right stick | pointer | pointer (you face it) | pointer | pointer |
| A | interact | interact | click | click |
| RT | interact | slash | click | click |
| B | Nothing | Nothing | close window | back |
| X | switch equipped | sprint (hold) | equip item | right click |
| Y | inventory | inventory | your inventory (beside a chest or body) | Nothing |
| LB | hold + right stick: orbit camera | jab | scroll up | scroll up |
| RB | sprint (hold) | overhead | scroll down | scroll down |
| LT | hold to fight | hold to fight | right click | right click |
| L3 | sprint on/off | crouch on/off | sprint on/off | Nothing |
| R3 | camera behind you | lock on | item to the other side | Nothing |
| Start | pause | pause | pause | back |
| Back | journal | journal | journal | back |
| D-pad down | F10 mod menu | F10 mod menu | F10 mod menu | F10 mod menu |

Inventory is any window that leaves the world running: your bag, a chest or body, the
journal, skills or trading. Menu is everything else on screen: the pause and main menus,
dialogs and conversation choices. Back + Start together pauses the controller.

| Mouse & keyboard | Explore | Combat | Inventory | Menu |
|---|---|---|---|---|
| Left click | interact (hold: drag, throw) | slash | click | click |
| E | Nothing | jab | Nothing | Nothing |
| Z | Nothing | overhead | Nothing | Nothing |
| Middle mouse | orbit camera | lock on | Nothing | Nothing |
| Shift + click | Nothing | Nothing | item to the other side | Nothing |
| Ctrl + click | Nothing | Nothing | equip item | Nothing |

Everything else uses Exanima's own keys (WASD, Tab for combat, I for inventory, X to
crouch in combat...).

Exanima has no block button: you defend by not attacking and facing the blow, and
you can let go of an attack to abandon it. Crouching only works in combat stance.

Full guide: `HearthLoader/Documentation/BetterControls-README.txt` in the game folder
([source](Source/mods/BetterControls/README.txt)).

### Blood Galore: liquid blood

Wounds spray and drip real liquid blood that splashes, pools, runs down walls and
stains floors, objects and characters (you, Darrinette and everyone else). Bloody
weapons fling strings of blood when swung.

- **F10 → Blood Galore:** amount, force, spread, drop size, gravity, stickiness,
  darkness and more, applied at once.
- **Debug mode** (on the same page) unlocks three buttons: **Spray** on/off (your
  character sprays blood continuously in a circle, no health lost), **Blood** on/off,
  and **Clear** all blood.

Built on penni's [Cruor](https://www.nexusmods.com/exanima/mods/20) blood engine,
moved onto Hearth Loader. [Details](Source/mods/BloodGalore/README.txt).

### Darrinette: female Derrin

Derrin, your companion, is a woman, on the save you already have, in the normal game.
The save file on disk always keeps the normal Derrin, so switching the mod off brings
him straight back. Only the body changes; face, skills, gear and story stay the same.
[Details](Source/mods/FemaleDerrin/README.txt).

## Install

1. **Close Exanima.**
2. Download the package for your system from the
   [latest release](https://github.com/Konfus-dev/Exanima-Konfus-Edition/releases/latest) and unpack it:
   - **Windows:** `Exanima-Konfus-Edition-<version>-Windows.zip`
   - **Linux (Steam / Proton, Steam Deck):** `Exanima-Konfus-Edition-<version>-Linux.tar.gz`

   (Or take the latest code: the green **Code** button → **Download ZIP**, or
   `git clone https://github.com/Konfus-dev/Exanima-Konfus-Edition.git`.)
3. Run the installer:
   - **Windows:** double-click `install.bat`.
   - **Linux:** run `./install.sh` in a terminal.
4. **Linux only:** set Exanima's Steam launch options (right-click Exanima →
   Properties → Launch Options) to:

   ```
   WINEDLLOVERRIDES=winmm=n,b %command%
   ```

   Or run `./install.sh --set-launch-option` while Steam is closed and it sets it for you.
5. **Using a controller?** Turn Steam Input off for Exanima (Steam → Exanima →
   Properties → Controller), so Better Controls is the only thing reading the controller.
   While Steam Input is on, Better Controls leaves the controller to the game's own
   Steam support (mouse & keyboard still get everything).

   | Controller | Windows | Linux / Proton |
   |---|---|---|
   | Xbox and other XInput pads | ✔ | ✔ |
   | PlayStation, Switch Pro, generic pads | needs an XInput driver such as DS4Windows | ✔ (Proton presents them as Xbox pads) |
   | Steam Deck built-in controls | — | uses the game's own Steam controller support (Steam Input can't be turned off for them) |
6. Start the game and press **F10** to see the mods.

The installer:

- finds Exanima through Steam, including other library drives and Flatpak or Snap Steam;
- **backs up your saves** before changing anything;
- moves any older loader (Anvil, EMTK) into `_konfus-replaced` in the game folder
  instead of deleting it.

If it can't find the game, point it at the folder:

```
install.bat -GameDir "D:\Games\Exanima"
./install.sh --game-dir ~/Games/Exanima
```

**Update:** download the new version and run the installer again.
**Uninstall:** `install.bat -Uninstall` or `./install.sh --uninstall`.

On Windows, Blood Galore needs the Microsoft Visual C++ 2015-2022 runtime (x64),
which most PCs already have.

## Keys at a glance

| Key | What it does |
|---|---|
| F10 | Hearth menu: mods on/off, settings, rebinding, Blood Galore's debug buttons |
| E / Z | Jab / overhead (combat) |
| Middle mouse | Lock on (combat) |

## For developers

```
GameFiles/                 built files the installers copy into the game folder (committed)
install.sh, install.bat    the installers (install.ps1 does the Windows work)
Source/build.sh            rebuilds GameFiles/ (needs MinGW-w64: x86_64-w64-mingw32-gcc)
Source/mods/<Mod>/         one Hearth mod each: source, <Mod>.hearth.ini, mod.mk.sh, README.txt
Source/third_party/Hearth/ Hearth Loader: Loader/ (shipped files), SDK/ (mod interface)
Source/tools/              helpers (Steam launch wrapper, reverse-engineering scripts)
Source/tests/              unit, build, Wine and installer tests
Source/docs/               designs, plans and reverse-engineering notes
```

Mods follow Hearth's rule: never patch the game's files; use Hearth's hooks, code
patches, settings pages and key bindings.

Run the tests with `Source/tests/run_unit_tests.sh`, `Source/tests/test_build.sh`,
`Source/tests/wine/run_wine_tests.sh` and `Source/tests/test_install_linux.sh`.

**Releases:** GitHub Actions (`.github/workflows/release.yml`) runs Test → Build →
Install → Release on every push to `main`, publishing `v<VERSION>.<commits on main>` (the
`VERSION` file holds the first part) with the Windows and Linux packages. Pull requests
into `main` run Test, Build and Install, and must pass all three to merge. Changes to `.md` files alone
skip the build and release. Packages (`Source/tools/package.sh` makes them,
`Source/tests/test_package.sh` checks them).

**Coming later:** Better Tooltip (compare an item with what you have equipped) and
multiplayer on Hearth.

## Credits

See [CREDITS.md](CREDITS.md). A fan project, not affiliated with Bare Mettle
Entertainment.
