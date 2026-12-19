# Co-op in Exanima: Konfus Edition (v2) - design

Status: approved by the user, 2026-12-18.

## Intent

The user wants to play the Exanima campaign in co-op with friends, with Konfus Edition's
mods (Better Controls, Blood Galore, Darrinette) still working, and with an install that
is close to one step for those friends.

Co-op itself comes from Veliathon's **Unofficial Exanima Multiplayer Mod** ("the co-op
mod"): https://github.com/Veliathon/UnofficialExanimaMPMod, version 0.7.1, 4 players over
Steam, Exanima V 0.9.5.2g. Konfus Edition does not contain, copy or rebuild any of it.

## Constraints (hard)

- **The co-op mod's license** (LICENSE.txt, revision 2026-11-11):
  - No redistribution of its files without the author's written permission. So the
    repo, the release packages and the CI never hold its files. The user asked the
    author for permission; until a written yes, the installer only downloads it from
    the author's own release page onto the player's PC.
  - No use of its code, in whole or in substantial part, directly or by AI analysis,
    translation or rebuilding, to make another multiplayer mod. So nobody working on
    Konfus Edition reads its source or decompiles it to write code. We treat it as a
    black box: file names, sizes and observed behaviour only (allowed by its section 2
    and section 4: "independent mods that work alongside").
- The user's security rules: no download of files without the user's OK (the installer
  asks each player); downloaded archives are untrusted (own folder, checksum check);
  running the co-op launcher on the user's PC needs the user's separate OK.
- Konfus Edition stays MIT. Hearth's `winmm.dll` is MIT (ColtonDev); a changed copy is
  allowed with its notice kept.

## The problem found

The co-op launcher's **Install** copies `gui/game-files/winmm.dll` and
`gui/game-files/exanima_coop.dll` into the game folder. Hearth Loader starts Konfus
Edition through its own `winmm.dll` in the same place. Whichever is installed last
replaces the other.

## Approaches considered

1. **Chain loading in Hearth's winmm.dll (chosen).** Our copy of Hearth's `winmm.dll`
   loads `winmm-coop.dll` (the co-op mod's `winmm.dll`, renamed on the player's PC) in
   place of the system `winmm.dll` when that file exists. The co-op file passes on to
   the system copy itself, so both loaders start. Small change, our own MIT code, no
   contact with the co-op mod's code.
2. **Hearth loads `exanima_coop.dll` as a mod.** Rejected: needs knowledge of how the
   co-op `winmm.dll` starts `exanima_coop.dll`, which means studying their code.
3. **Two separate installs, the player picks one.** Rejected: co-op games would have no
   Better Controls, Blood Galore or Darrinette, which is the point of v2.
4. **Bundle the co-op files in our package.** Not allowed without the author's written
   permission. If it comes, only the download step changes (it reads from our package).

## Design

### A. Hearth winmm.dll: chain loading

- Our build makes Konfus Edition's own `winmm.dll` from Hearth's `winmm_proxy.c` (MIT),
  with one change in `load_system_winmm()`: if `<game folder>\winmm-coop.dll` exists,
  load it and take the winmm functions from it; else load the system `winmm.dll` as now.
- `winmm-coop.dll` loads **before** Hearth puts its gate at the game's entry point, so
  if the co-op file also changes the entry point, Hearth saves that changed code and
  runs it after HearthCore starts: both run.
- The game folder is the folder of `Exanima.exe`; only for `Exanima.exe` (other
  programs that load winmm keep the system copy).
- If `winmm-coop.dll` fails to load, fall back to the system `winmm.dll`. The proxy runs
  before HearthCore makes its log, so it writes its own small file,
  `HearthLoader\Logs\winmm-chain.log` (new each start: which winmm it chained to, or why
  not). HearthCore stays ColtonDev's unchanged binary. (Builder check, my call.)
- Steam start vs co-op launcher start: the proxy does not tell them apart. The co-op
  README says its files do nothing unless its launcher starts the game, so test C.4 is
  an observation. If it fails, the next step is a switch (e.g. load `winmm-coop.dll`
  only when the co-op launcher started the game), designed then. (Builder check, my call.)
- A file version / notice line says "Hearth Loader winmm.dll, changed by Konfus Edition
  to chain-load winmm-coop.dll", with ColtonDev's MIT notice.

### B. Installer: the co-op step (Windows first)

After Konfus Edition is installed:

1. Ask: *"Also download the Unofficial Exanima Multiplayer Mod by Veliathon (co-op,
   third-party, its own license)? [y/N]"* Default No. One line says it is someone
   else's mod, unofficial, AI-written and flagged by Nexus, and links its page.
2. On yes: download `UEMM-0.7.1.zip` from
   `https://github.com/Veliathon/UnofficialExanimaMPMod/releases/download/v0.7.1/UEMM-0.7.1.zip`
   to a new temporary folder. Check SHA-256
   `1a19293ba9ff00b9ef27387e5df055cf5fde6ca502619f9ec5d9041a4159eb49`. On a mismatch,
   delete it and stop the co-op step (Konfus Edition stays installed).
3. Unzip into `Documents\Exanima Co-op` (Windows). If that folder exists with the same
   version, skip; with another version, ask before replacing.
4. Tell the player: start `Exanima Co-op.exe` there and click **Install**, then run our
   installer again (or `install.bat --coop-fix`), which does step 5.
5. **Fix-up:** if the game folder's `winmm.dll` is not ours (by its hash) and
   `exanima_coop.dll` is there, rename that `winmm.dll` to `winmm-coop.dll` and put
   ours back. Our normal install does this check every time too, so re-running the
   installer after the co-op launcher's Install always repairs the pair.
6. Uninstall of Konfus Edition: puts `winmm-coop.dll` back as `winmm.dll` (so co-op
   still works alone) and leaves the co-op folder; the co-op launcher has its own
   Uninstall.
7. The pinned version, URL and checksum live in one file in the repo
   (`Source/tools/coop.ini` or the installer's top), updated in one commit per
   co-op release.

Linux: the same steps in `install.sh` are written only after the Proton test (C) shows
the co-op launcher runs under Proton; until then `install.sh` prints the co-op page
link and says co-op is Windows-only for now.

### C. Tests

- Unit: the chain choice (coop file present / absent / fails to load) in a test build of
  the proxy under Wine; the installer's fix-up and uninstall logic against fake game
  folders (existing installer test style), with a fake `exanima_coop.dll`/`winmm.dll`.
- The download step is tested against a local file and checksum, never the network.
- The real check (needs the user's OK to run the co-op launcher, saves backed up):
  1. Does the co-op launcher start under Proton on the user's PC?
  2. After its Install and our fix-up, does it still start the game (does it check or
     restore its own `winmm.dll`)?
  3. In a co-op game: Hearth's log shows our mods loaded; Better Controls, Blood Galore
     and Darrinette behave; no crash in 10+ minutes.
  4. Starting Exanima from Steam still gives Konfus Edition alone.

### Release gate (user's decision)

The co-op step ships in the installer for everyone (Windows) once the real check (C)
passes on the user's PC under Proton. Nothing co-op merges into main before that.
Windows itself is not tested before the release; the README says co-op is new and to
report problems.

### D. README

A short "Co-op" section: what it is, who made it (credit and link), that it's optional
and separate, how to install it with our installer, that bug reports for co-op go to
its author, that co-op saves live in `%APPDATA%\ExanimaCoop`.

## Non-goals

- Our own multiplayer code. Arena duels (ExanimaLAN, GPLv3) are a possible later idea.
- Changing, patching or wrapping the co-op mod's files beyond renaming `winmm.dll`.
- Linux co-op before the Proton test.

## Anti-goals

- Anything that ships the co-op mod's files without written permission.
- Anything that breaks single-player Konfus Edition when co-op is not installed.
- A silent download: every player says yes first.

## Left to the builder

- Where the co-op settings live (a small ini or constants in each installer).
- Exact wording of the installer messages (ASD-STE100, like the README).
- How the installer recognises "our" `winmm.dll` (hash list in the repo).

## Open risks

- The co-op launcher may check or restore its own `winmm.dll`, which would undo the
  rename. If so, the fallback is to ask the author (the permission talk is open) to
  support chain loading, or to tell players to start co-op without our mods.
- Both mods change the game in memory; they could change the same functions and crash.
- The co-op mod updates often (5 releases in 4 weeks); each needs a new pin.

## Findings from the first real run (2026-12-18, user's PC, Proton Experimental)

Black-box observations only (file names, hashes, messages):
- The co-op launcher runs under Proton (`proton run "<full path>\Exanima Co-op.exe"`) and hosted a game.
- Its Install refuses while another mod's `winmm.dll` is in the game folder ("Another mod's winmm.dll is
  in the game folder"). So the installer moves our loader aside after the download, and the player runs
  our installer again after the co-op Install.
- Install copies only `gui\game-files\winmm.dll` into the game folder; `exanima_coop.dll` stays in the
  co-op folder. So "co-op installed" now means: the co-op folder has `gui\game-files\winmm.dll`
  (Windows: Documents\Exanima Co-op; Linux: the game's Proton Documents), and the proxy chains to any
  `winmm-coop.dll` that is not a Hearth loader.

Release gate changed by the user: "this is a mod by someone else, we don't need to test. Lets go under
the assumption it works." Not checked: whether the co-op launcher starts the game while our loader is
in place (it refused to install next to it).

## Approach changed (2026-12-18, approved by the user: "Do this for now", spike: "Both work")

The co-op launcher will not host while the game folder's `winmm.dll` is not its own ("Another mod's
winmm.dll is in the game folder"). So chain loading through `winmm.dll` cannot work from our side.

New approach: **Hearth starts from an `OpenAL64.dll` stand-in.** Exanima loads `OpenAL64.dll` (sound)
from its own folder at run time. Our stand-in passes every OpenAL call to the game's real library,
renamed `OpenAL64-real.dll`, and on the first call (outside the loader lock) loads
`HearthLoader\HearthCore.dll` and calls `HearthStart`. `winmm.dll` is left to the co-op mod (or Windows).

Spike result on the user's PC (Proton Experimental): the co-op launcher hosted with no warning; the
Hearth log showed Better Controls, Blood Galore and Darrinette loaded from the first OpenAL call.

Consequences:
- Konfus Edition no longer ships a `winmm.dll`; the chain-loading proxy and the vendored Hearth proxy
  source go. Hearth's `HearthCore.dll` stays unchanged.
- Installers: rename the game's `OpenAL64.dll` to `OpenAL64-real.dll` (only when it is not ours), copy
  ours; move an old Hearth `winmm.dll` aside (and give a co-op `winmm-coop.dll` back its name).
  Uninstall: move ours aside, rename `OpenAL64-real.dll` back. Steam's file check ("Verify integrity")
  restores the original `OpenAL64.dll`; re-running our installer repairs it.
- Co-op setup is one step: download, then the co-op launcher's Install. No second installer run.
- Linux: Proton loads the game's `OpenAL64.dll` natively, so Konfus Edition no longer needs the Steam
  launch option (`WINEDLLOVERRIDES=winmm=n,b`). The co-op mod's `winmm.dll` probably does (Wine prefers
  its own winmm), so the installer and README say to keep it for co-op. (Changed after review.)
- Hearth now starts when the game first uses sound, not at the game's entry point. Our mods work
  (spike). Other Hearth mods that must hook start-up code would miss it; none of ours do.
- Hearth starts on whichever thread first uses sound, while other game threads may already run. Before,
  it started on the main thread before any game code. Mods that patch game code while a game thread runs
  it are a small start-up crash risk the old design did not have. The spike started cleanly. If a crash
  at start-up shows up, look here first (openal-start.log names the moment Hearth started).
- Review fixes: install.sh `has_text` no longer pipes into `grep -q` (under pipefail a large file read as
  "not found", and our own OpenAL64.dll would then be renamed to OpenAL64-real.dll). Our DLL under any
  name other than OpenAL64.dll passes through and starts nothing, so a misplaced copy cannot load itself.
