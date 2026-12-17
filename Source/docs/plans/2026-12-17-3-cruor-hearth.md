# Cruor on Hearth - Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Run the unmodified `cruor.dll` (Cruor 1.0.1) under Hearth Loader, with its settings, a "Test blood stream" switch and its keys managed from Hearth's F10 menu.

**Architecture:** Two DLLs. `emf.dll` is a stand-in for EMTK's framework exporting the 11 ordinals Cruor imports; it does no game changes itself but calls a backend table that the host provides. `Cruor.dll` (the Hearth mod) loads `emf.dll` and `cruor.dll` from `Mods/Cruor/`, gives emf a backend built on Hearth's CALL hooks, pointer hooks and code patches (using an offline-made, verified map of where the game reaches each hooked function), redirects Cruor's key and file calls, and owns the F10 settings page.

**Tech Stack:** C11 + MinGW-w64; host gcc for unit tests; Python 3 + pefile + capstone (venv, offline mapping only); `sdk/hearth_sdk.h`; EMTK API reference in `docs/reference/emtk-api/` (MIT/Apache).

**Spec:** `docs/specs/2026-12-17-cruor-hearth-design.md`

## Global Constraints

- `cruor.dll` is shipped byte-identical to Cruor 1.0.1's (`third_party/Cruor/cruor.dll`).
- EMTK ABI (x64 Microsoft calling convention; `bool` = 1 byte):
  - `repr_c::String` / `repr_c::Vec<u8>` = `struct { uint8_t *ptr; size_t len; size_t cap; }`, passed and returned by value (24 bytes -> hidden pointers, which mingw gcc does for a C struct of that size).
  - `repr_c::Box<T>` = `T *`. Every pointer Cruor may free (Box, Vec) is allocated with `HeapAlloc(GetProcessHeap(), 0, n)` (what Rust's Windows System allocator frees with). Strings Cruor passes to us are never freed by us (leak; init-time only).
  - Ordinals: 2 `void *scan_memory(String sig)`; 3 `Vec read_bytes(const void *p, size_t n)`; 5 `Patch *patch_new(uint64_t addr, Vec data)`; 8 `bool patch_apply(Patch *)`; 9 `bool patch_revert(Patch *)`; 10 `bool patch_is_applied(const Patch *)`; 13 `Hook *hook_new(String name, void **target, void *replacement)`; 16 `bool hook_apply(Hook *)`; 17 `bool hook_revert(Hook *)`; 18 `bool hook_is_applied(const Hook *)`; 19 `GetSettingBool *get_setting_bool(String id, String key)` with `struct { bool value; bool found; }`.
  - Hook semantics (Detours-style): after `hook_apply`, calls to `*target` go to `replacement`, and `*target` holds a pointer that runs the original function.
- Signature string format: hex bytes separated by spaces, `??` = any byte.
- Game changes only through Hearth (`HearthGetCallHookApi`, `HearthGetHooksApi`, `HearthGetPatchApi`); owner `L"Cruor"`. Inline detours only as a logged fallback for a target the map doesn't cover (MinHook vendored only if Task 1 shows it is needed).
- Map is valid only for Address Library version `EX-00602000-F12F27F3` (Exanima 0.9.5.2); on any other version Cruor is not enabled and a BAD notify says so.
- Manifest: `Id=Cruor`, `Name=Cruor - liquid blood`, `Version=1.0.1-hearth.1`, `Author=penni (Cruor), Konfus (Hearth port)`, `RequiredHearth=1`, `Tags=Visuals`. README credits penni and the Exanima Modding Toolkit (EMTK).
- Settings (page id `Cruor`, FLOAT, step 0.01 unless noted; defaults from Cruor 1.0.1's shipped `Cruor-settings.txt`): amount 0.977, force 0.958, spread 2.273, drop_size 0.753, splat_size 0.570, gravity 1.463, stickiness 0.175, drip_seconds 15.000 (0-60, step 0.5), darkness 1.150, drip_amount 2.615, hit_impact 0.400, cast_off 0.750, cast_off_string 0.750. Range for all others: 0 to max(1, 3 x default). Plus BOOL `TestStream` "Test blood stream" (default off, not saved on between sessions: reset to 0 at start).
- Keys (Hearth KEY settings on the same page): `ClearBlood` default F6 (Cruor sees F8 while held), `BloodOnOff` default F5 (Cruor sees F5). Cruor's view of F10 = `TestStream`; real F8/F10 are never passed to Cruor. Numpad keys and F7 pass through unchanged. All Cruor keys read as up while `HearthInputCaptured()` or `HearthMenuOpen()` returns 1.
- Cruor's files (`Cruor-settings.txt`, `Cruor-log.txt`, `blood-log.txt`) live in `HearthLoader/Config/Cruor/`.

## Review Focus

- Signature found in the exe but reached only through a stored function pointer (not CALL, not a class slot) -> fallback path logged, mod still runs.
- Two Cruor signatures resolving to the same address (`char_update` and `world_intersect` share their first 40 bytes) -> one hook per address, both names logged.
- Player changes a value with the numpad (Cruor rewrites its file) -> F10 page shows the new value within ~1 s.
- `TestStream` left on when the menu opens -> stream keeps going (it is a mode, not a key) and stops the moment it's switched off.
- Hearth Controller pause (F8) pressed -> blood is not cleared.

---

### Task 1: Offline hook map for Exanima 0.9.5.2

**Files:**
- Create: `tools/re/hookmap.py` (run with `python3 -I` from a venv with `pefile` and `capstone`)
- Create (generated, committed): `mods/Cruor/hookmap.h`
- Test: `tests/test_hookmap.sh` (re-runs the tool; `diff` with the committed header must be empty)

**Interfaces:**
- Produces (`hookmap.h`):
  - `typedef struct { const char *name; uint32_t target; uint32_t nCalls; const uint32_t *calls; uint32_t nSlots; const uint32_t *slots; } CruorHookSite;` (RVAs relative to Exanima.exe)
  - `typedef struct { const char *name; uint32_t at; uint8_t len; } CruorPatchSite;`
  - `extern const CruorHookSite g_cruorHooks[]; extern const uint32_t g_cruorHookCount;` and the same for patches; `#define CRUOR_MAP_GAME L"EX-00602000-F12F27F3"`.
- Tool: `hookmap.py <Exanima.exe> <cruor.dll> > hookmap.h`. Reads every signature string from cruor.dll (lines matching `^([0-9A-F?]{2} )+` followed by a name), finds each in the exe's code (unique match required; report duplicates and misses), linear-disassembles the exe's code sections with capstone and records: every `call rel32` whose target is the match address; every 8-byte value in data sections equal to the match VA (class slots); for patch signatures the match RVA and length.

- [ ] **Step 1:** Create the venv in scratch, write `tests/test_hookmap.sh` (fails: no tool).
- [ ] **Step 2:** Write `hookmap.py`; run it; read the output. For each hook name, confirm by disassembling 10 instructions at the target that it is a function start (`push`/`sub rsp`/`lea rsp` prologue). For any target with zero calls and zero slots, record it in a `// FALLBACK:` comment and tell the user before Task 3 (decides whether MinHook is vendored).
- [ ] **Step 3:** Run `bash tests/test_hookmap.sh` -> PASS.
- [ ] **Step 4: Commit** `git commit -m "Cruor: verified hook map for Exanima 0.9.5.2" -- tools/re/hookmap.py mods/Cruor/hookmap.h tests/test_hookmap.sh`

### Task 2: Stand-in `emf.dll` core

**Files:**
- Create: `mods/Cruor/emf/emf.h`, `mods/Cruor/emf/emf.c`, `mods/Cruor/emf/emf.def` (exports by the ordinals above, plus `emf_set_backend @100`)
- Test: `tests/test_emf.c` (host gcc, fake backend), added to `tests/run_unit_tests.sh`

**Interfaces:**
- Produces (`emf.h`):
  - `typedef struct { uint8_t *ptr; size_t len; size_t cap; } EmfVec;` (String uses the same layout)
  - `typedef struct EmfBackend { uint8_t *imageBase; size_t imageSize; void *(*alloc)(size_t); int (*hookInstall)(const char *name, void *target, void *replacement, void **original); int (*hookRemove)(const char *name, void *target); int (*patchApply)(uint8_t *at, const uint8_t *bytes, size_t len, uint8_t *saved); int (*patchRevert)(uint8_t *at, const uint8_t *saved, size_t len); int (*settingBool)(const char *key, int *found); void (*log)(const char *line); } EmfBackend;` (returns 0 = ok)
  - `__declspec(dllexport) void emf_set_backend(const EmfBackend *b);` plus the 11 EMTK functions with the exact signatures in Global Constraints.
  - `void *emf_scan(const uint8_t *base, size_t size, const char *sig);` (pure; exported for tests)
- `hook_apply`: calls `hookInstall(name, *target, replacement, &orig)`; on success `*target = orig`, marks applied. `hook_revert`: `hookRemove`, restores `*target`.

- [ ] **Step 1: Write failing tests** in `tests/test_emf.c`: `test_scan_exact`, `test_scan_wildcards` (`"48 ?? 05"`), `test_scan_none` (NULL), `test_scan_bad_sig` (`"4G"` -> NULL); `test_hook_apply_sets_original` (fake backend returns orig `0x1234` -> `*target == 0x1234`, `hook_is_applied` true, revert restores the first value); `test_hook_apply_fail` (backend error -> false, `*target` unchanged); `test_patch_roundtrip` (fake memory buffer: apply writes bytes, revert restores, `patch_is_applied` reflects it); `test_read_bytes` (copy of n bytes, `len == cap == n`); `test_setting_bool_not_found` (`found == 0`).
- [ ] **Step 2: Run** `bash tests/run_unit_tests.sh` -> FAIL.
- [ ] **Step 3: Implement `emf.c` and `emf.def`.** On the host build, `alloc` comes from the backend (`malloc` in tests); in the DLL the host passes a `HeapAlloc(GetProcessHeap())` wrapper.
- [ ] **Step 4: Run** -> PASS.
- [ ] **Step 5: Commit** `git commit -m "Cruor: EMTK stand-in core" -- mods/Cruor/emf tests/test_emf.c tests/run_unit_tests.sh`

### Task 3: Hearth backend, key and file redirection, start-up

**Files:**
- Create: `mods/Cruor/host.c` (loading, backend on Hearth, IAT redirection of cruor.dll), `mods/Cruor/keys.c` + `keys.h` (pure key mapping), `mods/Cruor/mod.mk.sh` (builds `Cruor.dll` from `host.c keys.c settings.c` and `Cruor/emf.dll` from `emf/emf.c emf/emf.def`)
- Test: `tests/test_keys.c` (host gcc)

**Interfaces:**
- Consumes: `hookmap.h` (Task 1), `emf.h` (Task 2), `CruorSettings` (Task 4: `int cruor_settings_test_stream(void); unsigned cruor_settings_key(int which);`).
- Produces (`keys.h`): `typedef struct { int testStream; int menuOpen; unsigned clearKey, onOffKey; } KeyState;` and `SHORT cruor_map_key(int vk, const KeyState *s, SHORT (*real)(int));` - F10 -> `0x8000` iff `testStream`; F8 -> pressed iff `clearKey` binding held (vk + modifiers via `real`); F5 -> iff `onOffKey` held; everything 0 when `menuOpen`; other keys -> `real(vk)`.
- Backend `hookInstall`: look up `target - exeBase` in `g_cruorHooks`; install a Hearth CALL hook at each `calls[i]` (expected = target) and a pointer hook (with `next`) at each `slots[i]`; `*original = target`. Not in the map -> fallback per Task 1 outcome, logged. `patchApply` -> `HearthGetPatchApi` `Patch`.
- Start-up in `HearthModInitialize`: check `HearthGetAddressApi(1)->Version()` equals `CRUOR_MAP_GAME`; `LoadLibraryExW(<loaderDir>\Mods\Cruor\emf.dll, LOAD_WITH_ALTERED_SEARCH_PATH)`, `emf_set_backend`, same for `cruor.dll`; replace cruor.dll's import slots for `GetAsyncKeyState` (-> `cruor_map_key`), `CreateFileW`/`CreateFileA` (paths whose file name is one of Cruor's three files -> same name in `configDir`); register settings (Task 4); call `enable`.

- [ ] **Step 1: Write failing `tests/test_keys.c`**: F10 follows `testStream` only (real F10 held, `testStream` 0 -> 0); F8 real held, clear binding F6 not held -> 0; F6 held -> F8 reads `0x8000`; Shift+F6 binding needs Shift; `menuOpen` -> every mapped key and numpad 0; numpad 8 with menu closed -> passes `real`.
- [ ] **Step 2: Run** -> FAIL. **Step 3:** implement `keys.c`. **Step 4:** run -> PASS.
- [ ] **Step 5: Implement `host.c` and `mod.mk.sh`; extend `tests/test_build.sh`**: `GameFiles/HearthLoader/Mods/Cruor.dll` exports `HearthModInitialize`; `GameFiles/HearthLoader/Mods/Cruor/emf.dll` exports ordinals 2,3,5,8,9,10,13,16,17,18,19 (`objdump -p`); `cruor.dll` beside it is identical to `third_party`.
- [ ] **Step 6: Run** build and unit tests -> PASS.
- [ ] **Step 7: Commit** `git commit -m "Cruor: Hearth host, backend and key mapping" -- mods/Cruor tests ../GameFiles/`

### Task 4: F10 settings page and settings-file sync

**Files:**
- Create: `mods/Cruor/settings.c`, `settings.h`, `mods/Cruor/settings_file.c` + `.h` (pure parse/format of Cruor's file), `mods/Cruor/Cruor.hearth.ini`, `mods/Cruor/README.txt`
- Test: `tests/test_settings_file.c`

**Interfaces:**
- Produces (`settings_file.h`): `#define CRUOR_NSET 13`, `extern const char *const g_cruorKeys[CRUOR_NSET];` (order as in Global Constraints), `int cruor_parse(const char *text, double out[CRUOR_NSET]);` (returns number of keys found; unknown lines ignored; missing keys keep `out`'s value), `size_t cruor_format(const double v[CRUOR_NSET], char *buf, size_t cap);` (header line `# Cruor settings (...)` then `key = %.3f` lines, same order as Cruor writes).
- Produces (`settings.h`): `void cruor_settings_register(const HearthInitV1 *ctx, const wchar_t *settingsPath);`, `int cruor_settings_test_stream(void);`, `unsigned cruor_settings_key(int which);` (`0` = clear, `1` = on/off).
- Behaviour: on start, if the file is missing write defaults; load file values into the page (`Commit`). On Apply: write the file (Cruor reloads it). A watcher thread checks the file's write time every second and `Commit`s changed values (numpad edits). `TestStream` and keys are polled every 100 ms by the key function's state.

- [ ] **Step 1: Write failing tests**: parse the shipped file -> 13 values equal to the defaults; `format` then `parse` round-trips to 3 decimals; a file with only `gravity = 2` -> 1 found, others unchanged; CRLF line endings parse; garbage line ignored.
- [ ] **Step 2: Run** -> FAIL. **Step 3:** implement `settings_file.c`. **Step 4:** run -> PASS.
- [ ] **Step 5:** Implement `settings.c`, manifest, README (keys, test stream, credits: penni, EMTK, Hearth). Build -> PASS.
- [ ] **Step 6: Commit** `git commit -m "Cruor: F10 settings page and file sync" -- mods/Cruor tests ../GameFiles/`

### Task 5: In-game check (user launches)

- [ ] **Step 1:** `./install.sh`; ask the user to start the game, enter a level, fight something.
- [ ] **Step 2:** Read the newest `HearthLoader/Logs/` file: version check passed, 9 hooks and 1 patch installed through Hearth (or named fallbacks), Cruor's own "this Exanima version is supported" line in `HearthLoader/Config/Cruor/Cruor-log.txt`.
- [ ] **Step 3:** User checks: blood sprays on hits; F10 opens Hearth's menu without blood stream; Cruor page shows 13 values; "Test blood stream" switch starts/stops the stream; F6 clears blood; controller pause (F8) doesn't clear it.
