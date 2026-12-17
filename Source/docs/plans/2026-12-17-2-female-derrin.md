# Female Derrin (Hearth mod) - Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A Hearth mod that shows Derrin with the female body on an existing save while switched on, and never leaves that change in the save file.

**Architecture:** Pure C core (`derrin.c`) finds Derrin's record in a byte buffer and swaps / restores two fields; it is unit-tested natively with host gcc. Hearth glue (`mod.c`) hooks Exanima.exe's kernel32 imports through Hearth's managed pointer hooks and runs the core on save-file reads and writes.

**Tech Stack:** C11, MinGW-w64 (DLL), host gcc (tests), `sdk/hearth_sdk.h`.

**Spec:** `docs/specs/2026-12-17-female-derrin-design.md`

## Global Constraints

- Record: magic bytes `07 AC CD 00` at +0x00, name `"Derrin\0"` at +0x08, body code (4 ASCII bytes) at +0x48, sex byte at +0x5C (0 male, 1 female). Record lives in the save entry `#worldchrdb`.
- Female body code `HF02`. A body code starting with `HF` is already female: leave it alone.
- Save files: names ending `.rsg` or `.rcp` (case-insensitive).
- On write, restore the original body code and sex byte remembered from the read; if none was remembered, restore `vi04` / 0.
- The game's buffer passed to `WriteFile` is never modified; a patched copy is written instead.
- All game changes go through Hearth's hooks API (`HearthGetHooksApi(1)`, `InstallPointer` with `next` set). Owner string `L"FemaleDerrin"`.
- Mod manifest: `Id=FemaleDerrin`, `Name=Female Derrin`, `Version=1.0.0`, `Author=Konfus`, `RequiredHearth=1`, `Tags=Appearance`.

## Review Focus

- Derrin's record split across two `ReadFile` calls -> still patched (core keeps a tail of the previous read per handle).
- Save read with no Derrin in it (new game before he appears; arena save) -> nothing changed, one log line.
- `WriteFile` partial buffers (game writes the save in pieces) -> each piece restored correctly, including a record split across two writes.
- A second, unrelated "Derrin" string in the save (e.g. in text) without the magic -> not touched.
- Mod switched off after playing with it on -> save on disk still has `vi04`/0 (checked by diffing the save against the backup's Derrin fields).

---

### Task 1: Core: find, patch and restore Derrin's record

**Files:**
- Create: `mods/FemaleDerrin/derrin.h`, `mods/FemaleDerrin/derrin.c`
- Create: `tests/fixtures/derrin_save_record.bin` (the 1200 bytes at offset 0x2254 of the user's `Exanima001.rsg`, i.e. Derrin's record as saved)
- Test: `tests/test_derrin.c`, run by `tests/run_unit_tests.sh` (host `gcc -std=c11 -Wall -Werror`)

**Interfaces:**
- Produces (in `derrin.h`):
  - `typedef struct { uint8_t tail[0x60]; uint32_t tailLen; char origBody[4]; uint8_t origSex; int haveOrig; int patched; } FdStream;`
  - `void fd_stream_reset(FdStream *s);`
  - `int fd_patch_read(FdStream *s, uint8_t *buf, size_t len);` - patches in place, returns how many records it changed (0 or 1); handles a record whose header started in the previous buffer of the same stream by using `tail`. Remembers the original body/sex in `s`.
  - `int fd_restore_write(FdStream *s, const FdStream *orig, uint8_t *buf, size_t len);` - restores body/sex from `orig` (or `vi04`/0 if `!orig->haveOrig`) in `buf`, returns records changed.
  - `#define FD_FEMALE_BODY "HF02"`

- [ ] **Step 1: Write failing tests** in `tests/test_derrin.c`:
  - `test_patch_whole_record`: fixture in one buffer -> returns 1; bytes +0x48..+0x4B == `HF02`; byte +0x5C == 1; `origBody == "vi04"`, `origSex == 0`; all other bytes unchanged (compare with a copy).
  - `test_patch_split`: same fixture fed as two buffers split at every offset 1..0x60 -> exactly one patch in total, final bytes as above.
  - `test_no_magic`: buffer with `"Derrin"` but magic `00 00 00 00` -> returns 0, unchanged.
  - `test_already_female`: fixture with body `HF01` -> returns 0, unchanged.
  - `test_restore`: patch then restore -> byte-identical to the original fixture.
  - `test_restore_default`: restore on a patched buffer with an empty `orig` -> body `vi04`, sex 0.
- [ ] **Step 2: Run** `bash tests/run_unit_tests.sh` -> FAIL (no `derrin.c`).
- [ ] **Step 3: Implement `derrin.c`.** Search for the 4-byte magic, then check the name and that the record reaches +0x5C within (tail + buffer); a field that falls in the tail part is written in the buffer only if it lies inside the current buffer - if the header is in the tail but the fields fall in the tail too, the previous call must already have handled it, so keep `tail` only for the last 0x5F bytes.
- [ ] **Step 4: Run** -> PASS.
- [ ] **Step 5: Commit** `git commit -m "FemaleDerrin: record patch/restore core" -- mods/FemaleDerrin/derrin.[ch] tests/test_derrin.c tests/run_unit_tests.sh tests/fixtures/derrin_save_record.bin`

### Task 2: Hearth glue, manifest, README, build

**Files:**
- Create: `mods/FemaleDerrin/mod.c`, `mods/FemaleDerrin/mod.mk.sh` (`MOD_SOURCES="mod.c derrin.c"`, `MOD_LIBS="-luser32"`), `mods/FemaleDerrin/FemaleDerrin.hearth.ini`, `mods/FemaleDerrin/README.txt`
- Test: `tests/test_build.sh` gains: `GameFiles/HearthLoader/Mods/FemaleDerrin.dll` exists and `x86_64-w64-mingw32-objdump -p` lists export `HearthModInitialize`.

**Interfaces:**
- Consumes: `derrin.h` (Task 1); `HearthGetHooksApi`, `HearthGetNotifyApi` from `HearthCore.dll`.
- Produces: `__declspec(dllexport) void HearthModInitialize(const HearthInitV1 *ctx);`

- [ ] **Step 1: Extend `tests/test_build.sh`** with the FemaleDerrin checks; run -> FAIL.
- [ ] **Step 2: Implement `mod.c`:**
  - Find Exanima.exe's import slots for `CreateFileW`, `CreateFileA`, `ReadFile`, `WriteFile`, `CloseHandle` (walk the exe's import descriptors for `kernel32.dll`, case-insensitive) and install one pointer hook each (`expected` = current slot value, `sigLen` 0, `next` = the mod's call-on variable).
  - Handle table (64 entries, `CRITICAL_SECTION`): handle -> `FdStream` read state and write state. Added in the CreateFile hooks when the path ends `.rsg`/`.rcp` and the call succeeded; removed in the CloseHandle hook.
  - ReadFile hook: call on; if handle tracked and success, `fd_patch_read` on the bytes read; on a patch, log + `Notify(L"Female Derrin: on", HEARTH_NOTE_INFO)` once per game run.
  - WriteFile hook: if tracked, copy the buffer, `fd_restore_write` on the copy using the read stream's remembered originals, write the copy.
  - If any hook fails to install: log the Hearth error code, remove the others (`ReleaseOwner`), `Notify(..., HEARTH_NOTE_BAD)`.
  - Hearth log line on start naming the version and which hooks went in.
- [ ] **Step 3: Write manifest and README** (what it does, on/off in F10 -> Mods, applies at next start, save stays unchanged, credit surg23 for the idea).
- [ ] **Step 4: Run** `bash tests/test_build.sh` and `bash tests/run_unit_tests.sh` -> PASS.
- [ ] **Step 5: Commit** `git commit -m "FemaleDerrin: Hearth mod" -- mods/FemaleDerrin tests/test_build.sh ../GameFiles/`

### Task 3: In-game check (user launches)

- [ ] **Step 1:** Fresh save backup to `~/Exanima-save-backups/<stamp>-before-female-derrin/`; install with `./install.sh`.
- [ ] **Step 2:** Ask the user to start the game from Steam, load the save, find Derrin, then save/quit.
- [ ] **Step 3:** Read `HearthLoader/Logs/` newest log: expect the mod's start line, five hooks installed, "Female Derrin: on" after loading.
- [ ] **Step 4:** Check the save on disk: Derrin's record still has `vi04` and sex 0 (`python3 -I` one-liner reading +0x48/+0x5C after the magic). If the game read the save some other way (no patch logged), stop and report - don't guess.
