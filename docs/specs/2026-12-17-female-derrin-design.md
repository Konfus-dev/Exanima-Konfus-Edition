# Female Derrin (normal mode) - Hearth mod design

## Intent
Play the normal (non-Hellmode) game with Derrin as a woman, switchable on/off in
Hearth's F10 mod menu, on the existing save. Turning it on or off must never damage
or permanently change the save; the switch may take effect at the next game start.

Based on "Female Derrin for Hellmode" (Nexus mod 16, by surg23), which swaps
Derrin's template in `Resource.rpk/actors.rpk`. That only affects new games, and it
targets Hellmode's actors file, so it can't be used as-is.

## Goals / non-goals / anti-goals
- Goal: Derrin uses the female body (`HF02`) on the current save while the mod is on.
- Goal: the save file on disk always holds normal Derrin (as it does today).
- Non-goal: the Hellmode starting gear (plate cuirass etc.) - body only (user's choice).
- Non-goal: Hellmode support.
- Anti-goal: anything that needs a new game, or leaves the save changed after the mod is off.

## What the data shows
- The save (`Exanima001.rsg`, same for the `.rcp` checkpoint) is a package with named
  entries; Derrin's character record lives in `#worldchrdb` (a record starting
  `07 AC CD 00 <len> "Derrin"`).
- Fields that make him female, compared with the female template:
  - offset 0x48, 4 bytes: body model. Save: `vi04`; vanilla template `HM04`; female `HF02`.
  - offset 0x5C, 1 byte: sex flag (0 male, 1 female).
- His face/morph data (`d22dr...`) is the same in both, so it carries over.
- The game reads and writes files through kernel32 `CreateFileW` / `ReadFile` / `WriteFile`
  (imported by Exanima.exe). The save is not compressed and has no visible checksum.

## Approaches
1. **Change the save as it is read, put it back as it is written (chosen).** A Hearth mod
   hooks the game's file reads/writes for `Exanima*.rsg` / `.rcp`; on read it sets the two
   fields in Derrin's record; on write it restores the original values it saw. Small, no
   game-code reverse engineering, the file on disk never changes.
2. Find Derrin's character object in memory after loading and edit it. No file hooks, but
   needs reverse engineering of the character class and the right moment to edit; more fragile.
3. Hearth content pack replacing the actors template. Only affects new games - rejected.

## Design
- A Hearth mod `FemaleDerrin.dll` + `FemaleDerrin.hearth.ini` (Id=FemaleDerrin,
  Name=Female Derrin). On/off is Hearth's own mod switch (F10 -> Mods; applies next start).
- Built on Hearth's framework: it never patches the game itself. Exanima.exe's import entries
  for `CreateFileW`, `ReadFile`, `WriteFile` and `CloseHandle` are function pointers inside
  Exanima.exe, so they go through Hearth's managed pointer hooks (`HearthGetHooksApi`,
  `InstallPointer` with a `next` variable, so other mods can share the same slot). It tracks
  handles whose file name ends in `.rsg` or `.rcp` under the Exanima save folder.
- Read: after the real `ReadFile`, scan the returned bytes for Derrin's record (magic
  `07 AC CD 00`, name "Derrin" at +8). If found and the body is a known male body, remember
  the original 4-byte body code and sex byte, write `HF02` and `1`.
  A record split across two reads is handled by keeping a short tail of the previous read.
- Write: before the real `WriteFile`, on a copy of the buffer, find Derrin's record and put
  back the remembered original body code and sex byte (default `vi04`/0 if none remembered).
- Messages through Hearth (`HearthGetNotifyApi`): one line when Derrin is changed, a warning
  if he isn't found. Log lines go to Hearth's log.
- The mod's Hearth settings page (optional): body choice (`HF02` default; other female
  bodies `HF01`.. if they exist), shown as named choices.

## Risks / checks during build
- Confirm the game reads the save with `ReadFile` on a `CreateFileW` handle (not a memory map)
  - check in Hearth's log on first run.
- Confirm `vi04` restores correctly (the save shows `vi04`, the template `HM04`).
- Back up the save before the first test (already have `~/Exanima-save-backup-2026-12-04`;
  take a fresh one too).

## Left to the builder
- Toolchain: MinGW-w64 cross compiler (`x86_64-w64-mingw32-gcc`), needs `sudo apt install
  mingw-w64` (not installed; clang/lld-link are present but have no Windows headers).
- Source in `mods/FemaleDerrin/` of the Custom workspace; built with the workspace's
  `build.sh` into `build/HearthLoader/Mods/` (with `FemaleDerrin.hearth.ini` and
  `HearthLoader/Documentation/FemaleDerrin-README.txt`), then installed into the game.
