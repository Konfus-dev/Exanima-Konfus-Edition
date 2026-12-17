# Cruor on Hearth Loader - design

## Intent
Keep Cruor's liquid blood (Nexus mod 20, Rust DLL built for the Exanima Modding Toolkit,
EMTK) but run it under Hearth Loader, managed from Hearth's F10 menu, alongside Hearth
Controller. The blood-stream test must be a setting you switch on, not a held key.

## Goals / non-goals / anti-goals
- Goal: Cruor's blood works with only Hearth installed (no EMTK, no extra launcher).
- Goal: Cruor on/off and all its settings in F10 (its own page); "Test blood stream" is a switch.
- Goal: no key clashes with Hearth (F10 menu) or Hearth Controller (F8 pause).
- Non-goal: changing Cruor's blood code itself - `cruor.dll` is used unmodified.
- Anti-goal: an EMTK overlay or second menu; anything that changes game files.

## How Cruor works (from earlier reverse engineering)
- `mods/Cruor/cruor.dll` exports `enable`, `disable`, `setting_changed_bool/float/int/string`.
- It imports 11 functions from EMTK's `emf.dll` by ordinal: 2 scan_memory, 3 read_bytes,
  5 patch_new, 8 patch_apply, 9 patch_revert, 10 patch_is_applied, 13 hook_new,
  16 hook_apply, 17 hook_revert, 18 hook_is_applied, 19 get_setting_bool. Rust/safer_ffi
  types (String/Vec as {ptr,len,cap}, returned through a hidden pointer; get_setting_bool
  returns a Box of {value, found}).
- Hooks are inline detours on 9 game functions found by signature (Detours-style: the hook
  gets a pointer to the target variable and writes a trampoline back).
- Keys: only via USER32 `GetAsyncKeyState` (one import slot): F10 = blood stream (held),
  F8 = clear blood, F5 = blood on/off, F7 and numpad keys = other debug actions.
- Settings: `Cruor-settings.txt` (13 settings), reloaded live and rewritten by Cruor.
- Licence: "do whatever you please... credit EMTK if used".

## Approaches
1. **Host Cruor in a small Hearth mod with a stand-in `emf.dll` (chosen).** `CruorHearth.dll`
   (the Hearth mod) loads a stand-in `emf.dll` providing the 11 functions, then loads
   `cruor.dll` and calls `enable`. Hooks use MinHook (inline detours), memory scans and
   patches are plain code. Settings come from a Hearth page. Cruor unchanged.
2. Rewrite Cruor's effect from scratch as a native Hearth mod. Full control, but means
   re-creating its blood simulation - far larger. Rejected.
3. Run EMTK alongside Hearth. Brings back its overlay and the launcher problems we saw
   under Proton. Rejected.

## Design
- Files in `Exanima/HearthLoader/Mods/`: `CruorHearth.dll`, `CruorHearth.hearth.ini`
  (Id=Cruor, Name=Cruor - liquid blood, credits EMTK and Cruor's author), and a folder
  `Cruor/` with `cruor.dll`, `emf.dll` (stand-in) and Cruor's own data.
- Start-up: load `emf.dll` then `cruor.dll` from that folder (so Windows resolves cruor's
  `emf.dll` import to ours), call `enable` once the game is running.
- Stand-in emf: implements the 11 ordinals with the same signatures, built on Hearth's
  framework so Hearth checks, records and can undo every change:
  - hook_new/apply/revert: Hearth has no function-start hooks, so each of Cruor's 9 hooks is
    installed where the game reaches that function: every `CALL` to it through
    `HearthGetCallHookApi` (shared, call-on via `*next`), or the class-table slot through
    managed pointer hooks if it's a virtual method. Cruor's trampoline variable is set to the
    game's original function. Build step: map each target's callers (direct calls vs. slots).
    Fallback only if a target is reached some other way (e.g. a stored function pointer):
    an inline detour (MinHook) for that one hook, logged as outside Hearth's management.
  - patch_new/apply/revert: Hearth's code patch service (`HearthGetPatchApi`).
  - scan_memory/read_bytes: plain reads of Exanima.exe's image (no changes).
  - Game addresses come from Cruor's own signatures; where the Hearth Address Library has
    the same function by name, use that and cross-check.
- Settings page "Cruor" in F10: Cruor's 13 settings with their defaults, plus
  "Test blood stream" (switch). On Apply: pass values to Cruor through
  `setting_changed_*` and answer `get_setting_bool` from them; keep `Cruor-settings.txt`
  in step so Cruor's own reload agrees.
- Messages via `HearthGetNotifyApi`; logs to Hearth's log; Cruor's settings file kept in the
  mod's own `configDir` (`HearthLoader\Config\Cruor`).
- Keys: the mod replaces Cruor's `GetAsyncKeyState` import (in cruor.dll, which this mod
  loads - not game code) with its own function:
  F10 reads as held exactly while "Test blood stream" is on (the real F10 is never passed
  to Cruor); Clear blood and Blood on/off become Hearth key bindings (F10 -> Keybinds),
  defaults chosen to avoid F8/F10 (e.g. Shift+F8, F5); other debug keys pass through
  unchanged. Keys are ignored while `HearthInputCaptured()` or the F10 menu is open.

## Left to the builder
- Toolchain: MinGW-w64 (`sudo apt install mingw-w64`); MinHook (BSD-2) vendored only if a
  fallback hook turns out to be needed.
- Lives in `mods/Cruor/` of the Custom workspace; built by the workspace `build.sh` into
  `build/HearthLoader/Mods/` the way Hearth mods are installed.
- Exact meaning of F7 and the numpad keys - check in Cruor's README/strings, keep them as-is.
- Cruor files from `~/Source/Mods/Exanima/Cruor 1.0.1 ... .zip`.
