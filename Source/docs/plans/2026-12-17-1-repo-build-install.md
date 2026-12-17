# Konfus's Exanima: repo, build and installers - Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Turn `~/Source/Mods/Exanima/Custom` into the shareable git repo "Konfus's Exanima" that friends clone (or download as a zip) and install with one script on Windows or Linux.

**Architecture:** The repo holds sources (`mods/`), bundled third-party files (`third_party/`), and a ready-to-copy game layout (`GameFiles/`) that `build.sh` assembles and that is committed, so friends need no compiler. `install.sh` (Linux) and `install.bat` + `install.ps1` (Windows) find Exanima through Steam, back up saves, move aside conflicting loaders, and copy `GameFiles/` in.

**Tech Stack:** bash, PowerShell 5.1+ (Windows built-in; `pwsh` at /snap/bin/pwsh for tests here), MinGW-w64 cross gcc.

**Spec:** `docs/specs/2026-12-17-female-derrin-design.md`, `docs/specs/2026-12-17-cruor-hearth-design.md`, plus the user's request (2026-12-17): repo named "Konfus's-Exanima", pushable, easy install script for friends on any Windows or Linux.

## Global Constraints

- Repo display name `Konfus's Exanima`; GitHub repo slug `Konfus-s-Exanima` (GitHub turns `'` into `-`). Local folder stays `~/Source/Mods/Exanima/Custom`.
- Targets Exanima 0.9.5.2 x64 (Steam app 362490), Hearth Loader 0.9.32, Hearth Controller 1.0.3, Cruor 1.0.1.
- Bundled third-party files keep their licences and credits: Hearth Loader + Hearth Controller (MIT, ColtonDev), Cruor (penni; "credit EMTK if used" - credit Exanima Modding Toolkit). Female Derrin idea credit: surg23 (Nexus mod 16); none of that mod's files are shipped.
- Installers never delete anything: replaced files go to `<game>/_konfus-replaced/<yyyy-mm-dd_HHMMSS>/`.
- Installers refuse to run while `Exanima.exe` is running.
- Linux needs the Steam launch option `WINEDLLOVERRIDES=winmm=n,b %command%`; Windows needs none.
- Nothing is pushed without the user's explicit OK; `gh` is not logged in yet.

## Review Focus

- Steam library on a second drive (game not under the default Steam folder) -> found via `libraryfolders.vdf`.
- Flatpak Steam on Linux (`~/.var/app/com.valvesoftware.Steam/.local/share/Steam`) -> found.
- Game folder path with spaces (`C:\Program Files (x86)\Steam\...`) -> install works.
- Anvil Loader or standalone EMTK/Cruor already installed -> moved aside, not overwritten, and named in the output.
- Running the installer twice -> second run succeeds, makes a fresh backup, result identical.

---

### Task 1: Repo skeleton, third-party bundle, `build.sh`

**Files:**
- Create: `third_party/HearthLoader/` (`winmm.dll`, `HearthLoader/HearthCore.dll`, `HearthLoader/AddressLibrary/*`, `HearthLoader/LICENSE.txt`) from `../Hearth Loader - for players ... .zip`
- Create: `third_party/HearthController/` (`HearthController.dll`, `HearthController.hearth.ini`, `HearthController-README.txt`, `HearthController-LICENSE.txt`) from `../HearthController 1.0.3p ... .zip`
- Create: `third_party/Cruor/` (`cruor.dll`, `README - Cruor.txt`, `CREDITS.txt`) from `../Cruor 1.0.1 ... .zip`
- Create: `build.sh`, `.gitignore` (`build/`, `*.o`, `tests/out/`), `CREDITS.md`, `LICENSE` (MIT for our own code)
- Modify: `README.md` (title "Konfus's Exanima", what's included, install steps for friends, credits)
- Test: `tests/test_build.sh`

**Interfaces:**
- Produces: `./build.sh` -> for each `mods/<Mod>/` with a `mod.mk.sh` (sourced; defines `MOD_SOURCES` and `MOD_LIBS`), compiles `GameFiles/HearthLoader/Mods/<Mod>.dll`, copies `<Mod>.hearth.ini` beside it and `README.txt` to `GameFiles/HearthLoader/Documentation/<Mod>-README.txt`; then copies `third_party/` into `GameFiles/` in install layout (Cruor's `cruor.dll` -> `GameFiles/HearthLoader/Mods/Cruor/cruor.dll`).
- Produces: `GameFiles/` - the exact tree copied into the Exanima folder (committed).
- `CC` defaults to `x86_64-w64-mingw32-gcc`; flags `-O2 -Wall -Wextra -shared -static-libgcc -s -Isdk`.

- [ ] **Step 1: Install the compiler** - run `sudo apt install -y mingw-w64` in the user's terminal (they type the password). Expect `x86_64-w64-mingw32-gcc --version` to print a version.
- [ ] **Step 2: Write `tests/test_build.sh`** - runs `./build.sh` and asserts `game/winmm.dll`, `GameFiles/HearthLoader/HearthCore.dll`, `GameFiles/HearthLoader/Mods/HearthController.dll`, `GameFiles/HearthLoader/Mods/Cruor/cruor.dll` exist and are byte-identical (`cmp`) to their `third_party/` source; exits non-zero on the first miss.
- [ ] **Step 3: Run it** - `bash tests/test_build.sh`; expect FAIL (`build.sh` missing).
- [ ] **Step 4: Fill `third_party/`; write `build.sh`, `CREDITS.md`, `LICENSE`, `.gitignore`, README.**
- [ ] **Step 5: Run it** - expect PASS.
- [ ] **Step 6: Commit** - `git add -A && git commit -m "Repo skeleton: third-party bundle and build.sh"`

### Task 2: Linux installer `install.sh`

**Files:**
- Create: `install.sh` (bash, `set -euo pipefail`)
- Test: `tests/test_install_linux.sh` (fake `$HOME` in a temp dir)

**Interfaces:**
- Consumes: `GameFiles/` from Task 1.
- Produces: `./install.sh [--game-dir DIR] [--uninstall] [--set-launch-option] [--yes]`. Exit 0 on success; non-zero with a one-line reason otherwise.
- Steam roots searched in order: `$STEAM_DIR` (if set), `~/.local/share/Steam`, `~/.steam/steam`, `~/.var/app/com.valvesoftware.Steam/.local/share/Steam`. Libraries = each root plus the `"path"` values in its `steamapps/libraryfolders.vdf`. Game dir = `<lib>/steamapps/common/Exanima` containing `Exanima.exe`.
- Save folder = `<lib>/steamapps/compatdata/362490/pfx/drive_c/users/steamuser/AppData/Roaming/Exanima`; backup to `~/Exanima-save-backups/<stamp>/`.
- Conflicts moved aside: `AnvilLoader/`, `AnvilWinmmBase.dll`, `emtk/`, `mods/Cruor/`, `Play Exanima with Cruor.vbs`, and `winmm.dll` / `HearthLoader/HearthCore.dll` when not byte-identical to ours. Existing `HearthLoader/Config/` stays in place (player settings).
- `--set-launch-option`: only when no `steam` process runs; for every `userdata/*/config/localconfig.vdf` containing app `362490`, set its `LaunchOptions` to `WINEDLLOVERRIDES=winmm=n,b %command%` (adding the key if absent), after copying the file to `localconfig.vdf.bak-konfus`. Without the flag: print the launch option and how to set it in Steam.
- `--uninstall`: moves `winmm.dll` and `HearthLoader/` (except `Config/`) into `_konfus-replaced/<stamp>/`.

- [ ] **Step 1: Write `tests/test_install_linux.sh`** with cases: (a) default root, game found, files copied, `cmp` equal to `GameFiles/`; (b) game only in a second library under a path with spaces; (c) Flatpak root; (d) pre-existing `AnvilLoader/` and a foreign `winmm.dll` end up under `_konfus-replaced/*/`; (e) save folder copied to the backup dir; (f) second run succeeds; (g) `--set-launch-option` on sample `localconfig.vdf` files with and without a `LaunchOptions` line; (h) `--uninstall` keeps `HearthLoader/Config/x.ini`; (i) refuses when a fake `pgrep` on `PATH` reports `Exanima.exe` running.
- [ ] **Step 2: Run** - expect FAIL (no `install.sh`).
- [ ] **Step 3: Write `install.sh`.**
- [ ] **Step 4: Run** - expect all cases PASS.
- [ ] **Step 5: Commit** - `git commit -m "Linux installer" -- install.sh tests/test_install_linux.sh`

### Task 3: Windows installer `install.bat` + `install.ps1`

**Files:**
- Create: `install.ps1`; `install.bat` (`powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1" %*` then `pause`)
- Test: `tests/test_install_windows.ps1` (runs under `pwsh` here using the override parameters)

**Interfaces:**
- Produces: `install.ps1 [-GameDir DIR] [-Uninstall] [-Yes] [-SteamRoot DIR] [-SaveDir DIR]` (last two for tests). Same conflict list, backup and `_konfus-replaced` rules as Task 2.
- Steam root: `-SteamRoot`, else registry `HKCU:\Software\Valve\Steam` value `SteamPath`, else `${env:ProgramFiles(x86)}\Steam`. Libraries from `steamapps\libraryfolders.vdf` (`"path"` values, `\\` unescaped).
- Save folder: `-SaveDir`, else `$env:APPDATA\Exanima`; backup to `$HOME\Documents\Exanima-save-backups\<stamp>\`.
- Game running check: `Get-Process Exanima -ErrorAction SilentlyContinue`.
- Must run on Windows PowerShell 5.1 (no `??`, no ternary operator, no `-Parallel`).

- [ ] **Step 1: Write `tests/test_install_windows.ps1`** mirroring Task 2 cases (a), (b), (d), (e), (f), (h); `Join-Path` everywhere so it runs on Linux `pwsh`.
- [ ] **Step 2: Run** - `pwsh -NoProfile -File tests/test_install_windows.ps1`; expect FAIL.
- [ ] **Step 3: Write `install.ps1` and `install.bat`.**
- [ ] **Step 4: Run** - expect PASS.
- [ ] **Step 5: Commit** - `git commit -m "Windows installer" -- install.ps1 install.bat tests/test_install_windows.ps1`

### Task 4: Install here, then publish with the user's OK

- [ ] **Step 1:** `./install.sh` against the real game (without `--set-launch-option`: the launch option is already set through `cruor-launch.sh`). Expect Hearth files reported identical and the save backed up.
- [ ] **Step 2:** Ask the user to log in to GitHub (`gh auth login`, run in their terminal) and to choose public or private; only then `gh repo create Konfus-s-Exanima --<visibility> --source . --push`.
