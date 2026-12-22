# Exanima: Konfus Edition

A mod pack for **Exanima 0.9.5.2** (64-bit, Steam). It uses
[Hearth Loader](https://www.nexusmods.com/exanima/mods/26).

The pack contains four mods:

- **Better Controls:** controls for a controller and for mouse and keyboard.
- **Blood Galore:** liquid blood.
- **Darrinette:** Derrin is a woman.
- **Save Backups:** copies of your saves, to go back after you die.

The mods do not change your save files. Save Backups puts back a copy only when you
tell it to. Co-op is optional and comes from a different
mod. See [Co-op](#co-op).

To turn a mod on or off, push **F10** in the game and open **Mods**. The change
starts when you start the game again.

## Better Controls

Controls for an Xbox-type controller and for mouse and keyboard.

- **Four modes.** The mod changes the mode for you:
  - **Explore:** you walk.
  - **Combat:** your guard is up.
  - **Inventory:** a window is open and the world does not stop. Examples: your
    bag, a chest, a body, the journal, skills, trade.
  - **Menu:** all other screens. Examples: the pause menu, the main menu, dialogs,
    talk choices.
- **Two devices.** The last device that you used has control.
- **One click does it.** One click (left mouse button, A or RT) opens a chest or a
  body, talks, or shows what an item is. You do not have to double-click. Stand close:
  Exanima opens only what your character can reach. Hold the button to pull or push a
  door, and to move, take (drag it into your bag) or throw an object.
- **Use an item on something.** In a window, tap RT on the item (Exanima's double-click),
  for example a key. Then click the door one time. While you hold the item, the game's
  own pointer shows it.
- **Compare items.** Click an item to open its description, as in Exanima. If it is a
  weapon, a shield or clothing, a second card opens beside it. The second card shows the
  item that you hold or wear in that place. Right-click a card to close it.
- **Spells on a controller.** D-pad left and right pick the previous or next spell. B
  casts it. On the keyboard, the keys 1-9 pick a spell, and Exanima's Use Power key (Q)
  casts it. A note at the top of the screen says which spell is ready.
- **Manual camera.** The right stick moves the pointer. It does not turn the camera.
  R3 turns the camera to look toward your pointer. D-pad up and down zoom.
- **Lock on.** In combat, R3 or a click of the mouse wheel locks on to the enemy in front of
  you. Enemies that attack you come first. The camera stays on the target. Move the
  right stick left or right to change the target.
- **One button for each attack:** slash, jab and overhead.
- **Fast inventory.** Move the item under the pointer to the other side (chest to
  bag, bag to chest). Put an item from the ground into your bag. Equip an item with
  one button.
- **Hold or toggle.** By default, you hold LT to fight and push L3 to crouch or
  stand. You can change each one.
- **Change all buttons and keys** for each mode in **F10 → Better Controls**. A bar
  at the top of the screen shows your buttons.

### Controller

| Controller | Explore | Combat | Inventory | Menu |
|---|---|---|---|---|
| Left stick | Walk (push fully to run) | Move | Walk | Pointer |
| Right stick | Pointer | Pointer (you face it) | Pointer | Pointer |
| A | Interact (hold: drag, throw) | Interact | Click | Click |
| RT | Interact (hold: drag, throw) | Slash | Tap: use (double-click). Hold: drag | Click |
| B | Cast spell | Cast spell | Close window | Back |
| X | Switch equipped | Sprint (hold) | Equip item | Right click |
| Y | Inventory | Inventory | Your inventory (at a chest or body) | Nothing |
| LB | Hold + right stick: orbit camera | Jab | Scroll up | Scroll up |
| RB | Sprint (hold) | Overhead | Scroll down | Scroll down |
| LT | Hold to fight | Hold to fight | Right click | Right click |
| L3 | Sprint on/off | Crouch on/off | Sprint on/off | Nothing |
| R3 | Camera toward pointer | Lock on | Item to the other side | Nothing |
| Start | Pause | Pause | Pause | Back |
| Back (Select / View) | F10 mod menu | F10 mod menu | F10 mod menu | F10 mod menu |
| D-pad up / down | Zoom in / out | Zoom in / out | Nothing | Nothing |
| D-pad left / right | Previous / next spell | Previous / next spell | Nothing | Nothing |

The journal has no controller button: use the game's key (J).

Push Back and Start together to stop the controller. Push them again to start it.

### Mouse and keyboard

| Mouse and keyboard | Explore | Combat | Inventory | Menu |
|---|---|---|---|---|
| Left click | Interact (hold: drag, throw) | Slash | Click | Click |
| Mouse 5 (side button) | Nothing | Jab | Nothing | Nothing |
| Mouse 4 (side button) | Nothing | Overhead | Nothing | Nothing |
| Middle mouse | Orbit camera | Lock on | Nothing | Nothing |
| Ctrl + click | Nothing | Nothing | Item to the other side | Nothing |
| Shift + click | Nothing | Nothing | Equip item | Nothing |
| 1-9 | Pick that spell | Pick that spell | Nothing | Nothing |
| Q (Use Power) | Cast spell | Cast spell | Nothing | Nothing |

All other keys are the keys of Exanima. Examples: WASD to walk, Tab for combat, I for
the inventory, X to crouch. With Exanima's power bar (C) open, 1-9 do what they do in
Exanima: cast that spell. [Full guide](Guides/Better-Controls.md).

## Blood Galore

Wounds spray and drip liquid blood. The blood splashes, makes pools and runs down
walls. It stays on floors, objects and characters. Weapons with blood on them throw
blood when you swing them.

- **F10 → Blood Galore:** set the amount, force, spread, drop size, gravity,
  stickiness, darkness and more. Push **Apply**. The change is immediate.
- **Debug mode** (same page): turn it on and push **Apply**. Then these buttons
  operate:
  - **Spray** on/off: your character sprays blood in a circle. You do not lose
    health.
  - **Blood** on/off: Blood Galore blood or the blood of Exanima.
  - **Clear:** removes all blood.

Blood Galore uses the [Cruor](https://www.nexusmods.com/exanima/mods/20) blood engine
by penni. [Full guide](Source/mods/BloodGalore/README.txt).

## Darrinette

Derrin, your companion, is a woman. It works with your current save in the normal
game. The save file always keeps the original Derrin. When you turn the mod off,
Derrin is a man again. Only the body changes. The face, skills, equipment and story
do not change. [Full guide](Source/mods/FemaleDerrin/README.txt).

## Save Backups

Exanima keeps one save for each character. When you die, it deletes the save. Save
Backups makes a copy of your save and your checkpoint each time the game writes them.

- **F10 → Saves:** a list of your copies, newest first. Select one and push
  **Restore this one**. Do it from the main menu, then push **Continue**. Your current
  save is copied first, so you can undo a restore.
- **Back up saves: on / off:** stops the copies. The copies that you have stay.
- **Copies kept of each save:** 20 by default (3 to 100). The oldest copies are
  deleted.

The copies are in `%APPDATA%\Exanima\Backups`. [Full guide](Source/mods/SaveBackups/README.txt).

## Co-op

Co-op comes from the **Unofficial Exanima Multiplayer Mod** by Veliathon
([GitHub](https://github.com/Veliathon/UnofficialExanimaMPMod)). It is not part of
Konfus Edition. It has its own license. Konfus Edition does not include its files.
The installer can download it from its author's release page for you.

With co-op, up to 4 players play the campaign together over Steam. Better Controls,
Blood Galore and Darrinette also operate in co-op games. They change only your own
game.

**Windows only for now.** Co-op support is new. Tell us about problems in Konfus
Edition. Tell [the co-op mod's author](https://github.com/Veliathon/UnofficialExanimaMPMod)
about problems in co-op itself.

To get co-op:

1. Start `install.bat`. When it asks about the co-op mod, type `y`. The installer
   downloads the co-op mod and puts it in `Documents\Exanima Co-op`.
2. In that folder, start `Exanima Co-op.exe` and click **Install**.

- **Play co-op:** start the game from `Exanima Co-op.exe`.
- **Play alone:** start Exanima from Steam.
- Co-op saves are in `%APPDATA%\ExanimaCoop`. They are not your normal saves.
- `install.bat -Uninstall` removes Konfus Edition and keeps the co-op mod. To remove
  the co-op mod, follow its own instructions.

## Install

1. Close Exanima.
2. Download the package for your system from the
   [latest release](https://github.com/Konfus-dev/Exanima-Konfus-Edition/releases/latest):
   - **Windows:** `Exanima-Konfus-Edition-<version>-Windows.zip`
   - **Linux (Steam / Proton, Steam Deck):** `Exanima-Konfus-Edition-<version>-Linux.tar.gz`
3. Unpack the package.
4. Start the installer:
   - **Windows:** double-click `install.bat`.
   - **Linux:** in a terminal, type `./install.sh`.
5. **Controller only:** turn off Steam Input for Exanima. In Steam, right-click
   Exanima, then click **Properties → Controller**. When Steam Input is on, Better
   Controls does not read the controller. Mouse and keyboard controls still operate.
6. Start the game. Push **F10** to see the mods.

Older versions needed the Steam launch option `WINEDLLOVERRIDES=winmm=n,b %command%`
on Linux. Konfus Edition does not need it now. Keep it if you use the co-op mod: it lets
Proton load the co-op mod's `winmm.dll`.

### Controllers

| Controller | Windows | Linux / Proton |
|---|---|---|
| Xbox and other XInput controllers | Yes | Yes |
| PlayStation, Switch Pro, other controllers | Install an XInput driver (example: DS4Windows) | Yes |
| Steam Deck controls | Not applicable | No. Steam Input cannot be turned off. The game uses its own Steam controls. |

### What the installer does

- It finds Exanima in all Steam libraries. Flatpak Steam and Snap Steam are also
  found.
- It makes a copy of your saves before it changes files.
- It moves old mod loaders (Anvil, EMTK) to `_konfus-replaced` in the game folder.
  It does not delete them.
- It renames the game's `OpenAL64.dll` (sound) to `OpenAL64-real.dll` and puts the
  Konfus Edition `OpenAL64.dll` in its place. It sends all sound to the game's file
  and starts the mods. Steam's **Verify integrity of game files** puts the original
  file back. Then start the installer again.
- The mods start when the game first plays sound, a moment after the game starts.
  If the game crashes at start-up with the mods and not without them, tell us. Add
  `HearthLoader/Logs/openal-start.log` and the newest `Hearth-*.log`.

If the installer does not find the game, give the game folder:

```
install.bat -GameDir "D:\Games\Exanima"
./install.sh --game-dir ~/Games/Exanima
```

- **Update:** download the new package and start the installer again.
- **Remove:** type `install.bat -Uninstall` or `./install.sh --uninstall`.
- **Windows:** Blood Galore needs the Microsoft Visual C++ 2015-2022 runtime (x64).
  Most computers have it.

## Contributions

Contributions are welcome. Read these rules before you start.

1. Open an issue before you start a large change. Tell what you want to change and
   why.
2. Make one change in each pull request.
3. Send pull requests to the `dev` branch, not `main`.
4. All tests must pass. The pull request cannot merge if a test fails.
5. Add a test for each new function or each fix, when it is possible.
6. Do not change game files. Use the hooks and patches of Hearth Loader.
7. Do not add files that you do not have the right to share.
8. Your contribution uses the MIT license of this project.
9. The owner decides what goes into the pack. The owner can refuse a change that does
   not fit the pack. This decision is final.
10. Be respectful. Do not insult or attack other persons. The owner removes
    comments that break this rule.

### Build and test

You need MinGW-w64 (`x86_64-w64-mingw32-gcc`). For the Wine tests, you also need Wine
or Proton.

```
Source/build.sh                       # builds GameFiles/
Source/tests/run_unit_tests.sh
Source/tests/test_build.sh
Source/tests/wine/run_wine_tests.sh
Source/tests/test_install_linux.sh
```

| Folder | Contents |
|---|---|
| `GameFiles/` | The built files. The installers copy them into the game folder. |
| `Source/mods/<Mod>/` | One Hearth mod: source, settings file, build file, guide. |
| `Source/third_party/Hearth/` | Hearth Loader files and its SDK. |
| `Source/tools/` | Tools: packages, Steam launch wrapper, reverse-engineering scripts. |
| `Source/tests/` | Unit, build, Wine and installer tests. |
| `Source/docs/` | Designs, plans and reverse-engineering notes. |

### Releases

GitHub Actions (`.github/workflows/release.yml`) has five steps: Changes, Test,
Build, Install and Release.

- A push to `main` does all five steps. The `VERSION` file holds the release number.
  The first release of a number is `v<VERSION>` (for example `v1.0`). Each later push
  to `main` adds the number of commits since then (`v1.0.1`, `v1.0.2`).
- A pull request to `main` or `dev` does all steps but Release. It cannot merge if a
  step fails.
- When only `.md` files change, the pipeline stops after Changes. No release occurs.

## Future work

- **Co-op on Linux**, when the co-op mod operates under Proton.

## License

[MIT](LICENSE). Third-party files keep their own licenses. See
[CREDITS.md](CREDITS.md).

This is a fan project. It is not related to Bare Mettle Entertainment.
