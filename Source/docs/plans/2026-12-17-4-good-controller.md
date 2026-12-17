# Good Controller - Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A Hearth mod, Good Controller, that lets an Xbox-style controller play Exanima 0.9.5.2: twin-stick movement and aim, Explore/Combat/Menu modes with rebindable buttons, a steered pointer in menus, a snapping reticle instead of the mouse cursor, camera snap/orbit and a controller-button bar. It replaces Hearth Controller.

**Architecture:** One DLL, `GoodController.dll`, built from `Source/mods/GoodController/`. Pure logic (bindings, file format, mode choice, press styles, stick maths, pointer, snap choice, Steam detection) lives in small C files with host unit tests. Thin glue files talk to the game: one Hearth CALL hook on the game's pad-poll call (proven by the trial `Source/spikes/TwinStick/mod.c`) feeds Exanima's built-in pad globals each frame and applies the bindings; Hearth's settings/panel APIs carry the F10 page; an overlay draws the reticle and bar.

**Tech Stack:** C11 + MinGW-w64 (`Source/build.sh`); host gcc unit tests (`Source/tests/run_unit_tests.sh`); Python venv with pefile + capstone for static checks (`/tmp/claude-1000/s/224991264102/scratchpad/venv/bin/python -I`); `Source/third_party/Hearth/SDK/hearth_sdk.h`; XInput (`xinput1_4`, falling back to `xinput1_3`, `xinput9_1_0`).

**Spec:** `Source/docs/specs/2026-12-17-controller-design.md`

## Global Constraints

- Exanima 0.9.5.2 x64 only: Hearth address id `EX-00602000-F12F27F3`. On any other version the mod stays off and logs/notifies "Good Controller: this Exanima version isn't supported - off."
- Hearth Loader 0.9.32 APIs only. Every game change goes through Hearth (CALL hooks, pointer hooks, patches); owner `L"GoodController"`.
- Manifest: `Id=GoodController`, `Name=Good Controller`, `Version=1.0.0`, `Author=Konfus`, `RequiredHearth=1`, `Tags=Controls`.
- Settings and bindings: `HearthLoader\Config\GoodController\` (bindings file `Bindings.ini`, settings page id `GoodController`). Saved per install. The installers never overwrite `Bindings.ini`.
- Known game addresses (RVAs from Exanima.exe base, from the trial; re-verified in Task 1):
  - pad-poll CALL site `+0xAA225` → `+0x22EC60` (no args, no return)
  - move vec3 `+0x5B29F0`, aim vec3 `+0x5B2A00` (world, y = 0, length 0..1), run byte `+0x5B2A10`, sprint byte `+0x5B2A20`
  - game key bits `+0x49CDC0` (1 W, 2 A, 4 S, 8 D, 0x10 X, 0x20 Shift, 0x40 sprint, 0x80 Alt, 0x100 Orbit, 0x200 Cursor Look); mouse bits `+0x49CDD0` (bit0 LMB, bit1 RMB)
  - camera rows `[[+0x4EFC90]+0x1C0]`: screen-right `+0x40`, screen-up `+0x4C`
  - player `[+0x4F0830]`; behaviour `[char+0xD40]`; smoothed aim `char+0xCB0`
  - nav camera `[[+0x4EFD70]+0x48]`; camera turn function `+0x90460(float *dir, void *nav)`, called on the game thread with dir = −aim
  - game cursor client position `[+0x49CE50]`, `[+0x49CE60]`
- Dead zones (defaults): left stick 0.22, right stick 0.24, radial and rescaled. Triggers count as pressed above 60/255. Run when |left|² > 0.8.
- Modes, decided each poll in this order: Hearth menu open (`HearthMenuOpen()`) → Menu; a game window open → Menu; combat stance on → Combat; else Explore.
- Bindings: one button + press style (`hold`, `tap`, `toggle`). Buttons: A, B, X, Y, LB, RB, LT, RT, L3, R3, Start, Back, DUp, DDown, DLeft, DRight. Sticks are not rebindable. No general chords; fixed chords: hold-to-orbit + right stick, Back+Start = pause the controller (all input released, mod passive until Back+Start again).
- In Menu mode B is always "back/close" (Esc) unless rebound to another Menu action; no Explore/Combat action ever fires from a button press that began in another mode.
- Steam Input on (Steam's poller wrote the globals this frame): the mod steps back for the session and notifies once: "Steam Input is on for Exanima - switch it off in Steam to use Good Controller".
- Copy: the controls bar and the F10 page name buttons by controller names (A, B, X, Y, LB, RB, LT, RT, L3, R3, Start, Back, D-pad ↑↓←→), never keyboard keys.

## Review Focus

1. Controller unplugged, game window loses focus, or Hearth menu opens while a button is held: every key, mouse bit and toggle is released; nothing stays held. (Task 5 `test_release_on_disconnect`, Task 7 glue releases on `!active`.)
2. A button held across a mode change (B held while the inventory closes): it does nothing in the new mode until released. (Task 5 `test_held_across_mode_change_is_ignored`.)
3. `Bindings.ini` missing, empty, from a future version, or with unknown action/button names: defaults are used for the bad lines, the file is backed up as `Bindings.ini.bad` before it is rewritten, the mod still starts. (Task 3 tests.)
4. The player rebinds the game's keyboard keys: actions delivered as key presses use the game's current binding read at run time, not hard-coded keys. (Task 7 `gc_game_key_for` reads the table; Task 1 records its layout.)
5. Mouse moved while playing with the controller: the normal pointer comes back and the reticle hides until the controller is used again. (Task 6 `test_input_source_switch`.)

---

### Task 1: Find the game's remaining pieces (research)

The design leaves these to the builder. Static analysis only; write findings to `Source/docs/reference/exanima-controller-re.md` and a checker that proves each address still holds the bytes it was found at.

**Files:**
- Create: `Source/docs/reference/exanima-controller-re.md`
- Create: `Source/tools/check_controller_addrs.py`
- Create: `Source/mods/GoodController/gameaddr.h` (every RVA as a `#define GC_RVA_*`, plus expected bytes for the hook site)

**Interfaces:**
- Produces, as `GC_RVA_*` defines and doc sections:
  - **game window open**: a read (global byte/pointer or function) that is non-zero while any pointer-needing window is open: inventory, journal, map, pause/options, dialogue, containers, trading, character creation, death screen. If one flag doesn't cover all, list each.
  - **combat stance**: where the player's combat flag lives (offset from character or behaviour).
  - **binding table**: layout at `+0x2B72E0` and the full list of the game's actions with display names and how to read each one's current key (VK); which actions the poll reads as state bits (above) vs as key presses.
  - **usable objects**: how to enumerate usable objects (items, doors, containers, bodies, levers, NPCs) with world position, or the game's own pick-under-pointer test; and how to place the game's cursor on a world point (world→client pixel, then the cursor globals or `SetCursorPos`).
  - **pointer hide**: how the game draws its cursor (Win32 cursor vs drawn sprite) and the least invasive way to hide it.
  - **drawing**: how to draw 2D on the game's frame each frame (Hearth's own overlay path in `Hearth_Loader-source/src/overlay.c`, e.g. swap-buffers hook), with the GL context available.
  - **scroll**: how the game reads the mouse wheel (window message vs polled) so the right stick can scroll in menus.

- [ ] **Step 1: Write the checker** `check_controller_addrs.py EXE` that, for each entry in a table (name, RVA, expected hex bytes), prints `OK name` or `MISMATCH name` and exits 1 on any mismatch. Seed it with the pad-poll site: `+0xAA225` = `e8364a1800`.
- [ ] **Step 2: Run it** — `PY -I Source/tools/check_controller_addrs.py ~/.local/share/Steam/steamapps/common/Exanima/Exanima.exe` — Expected: `OK pad_poll_site`, exit 0.
- [ ] **Step 3: Research each item above**, adding each found address to the checker table, `gameaddr.h` and the doc (with a short disassembly excerpt and confidence). Anything not found gets a `Ruling:` in the ledger with the fallback (e.g. game window open = "game cursor visible" if no flag exists).
- [ ] **Step 4: Run the checker again** — Expected: every line `OK`, exit 0.
- [ ] **Step 5: Commit** — `git add Source/docs/reference/exanima-controller-re.md Source/tools/check_controller_addrs.py Source/mods/GoodController/gameaddr.h && git commit -m "Good Controller: game addresses for modes, bindings, objects, drawing"`

### Task 2: Actions and default bindings (pure)

**Files:**
- Create: `Source/mods/GoodController/bindings.h`, `bindings.c`
- Create: `Source/tests/test_gc_bindings.c`
- Modify: `Source/tests/run_unit_tests.sh` (add `t test_gc_bindings test_gc_bindings.c ../mods/GoodController/bindings.c`)

**Interfaces:**
- Produces:
  ```c
  typedef enum { GC_EXPLORE, GC_COMBAT, GC_MENU, GC_NMODES } GcMode;
  typedef enum { GC_BTN_A, GC_BTN_B, GC_BTN_X, GC_BTN_Y, GC_BTN_LB, GC_BTN_RB, GC_BTN_LT, GC_BTN_RT,
                 GC_BTN_L3, GC_BTN_R3, GC_BTN_START, GC_BTN_BACK, GC_BTN_DUP, GC_BTN_DDOWN,
                 GC_BTN_DLEFT, GC_BTN_DRIGHT, GC_NBTN } GcButton;
  typedef enum { GC_HOLD, GC_TAP, GC_TOGGLE } GcStyle;
  typedef enum { GC_ACT_NONE, GC_ACT_ATTACK, GC_ACT_ALT_ATTACK, GC_ACT_BLOCK, GC_ACT_USE,
                 GC_ACT_TOGGLE_COMBAT, GC_ACT_SWITCH_EQUIPPED, GC_ACT_SPRINT, GC_ACT_CROUCH,
                 GC_ACT_INVENTORY, GC_ACT_JOURNAL, GC_ACT_PAUSE, GC_ACT_ORBIT, GC_ACT_CURSOR_LOOK,
                 GC_ACT_CAMERA_SNAP, GC_ACT_HEARTH_MENU, GC_ACT_CLICK, GC_ACT_RIGHT_CLICK,
                 GC_ACT_BACK, GC_ACT_TAB_PREV, GC_ACT_TAB_NEXT, GC_NACT } GcAction;
  typedef struct { GcAction action; GcStyle style; } GcBinding;
  typedef struct { GcBinding b[GC_NMODES][GC_NBTN]; } GcBindings;
  void gc_bindings_default(GcBindings *out);
  const char *gc_action_id(GcAction);      /* stable file id, e.g. "ToggleCombat" */
  const char *gc_action_label(GcAction);   /* bar/page text, e.g. "Combat" */
  const char *gc_button_id(GcButton);      /* "A".."DRight" */
  const char *gc_button_label(GcButton);   /* "A", "LB", "D-pad ↑" (UTF-8) */
  int gc_action_from_id(const char *id);   /* -1 if unknown */
  int gc_button_from_id(const char *id);   /* -1 if unknown */
  int gc_action_allowed(GcMode, GcAction); /* Menu-only actions (Click, RightClick, Back, TabPrev/Next) only in Menu; ATTACK..CURSOR_LOOK not in Menu */
  ```
  Task 1 may show an action has no game binding (e.g. Block): keep the enum value, mark it unavailable in `gc_action_allowed` with a ledger ruling.

- [ ] **Step 1: Write failing tests** in `test_gc_bindings.c`:
  - `test_defaults_match_spec_table`: Explore A=Use tap, B=Crouch tap, X=SwitchEquipped tap, Y=Inventory tap, LB=Orbit hold, RB=Sprint hold, LT=ToggleCombat tap, RT=Attack hold, L3=Sprint toggle, R3=CameraSnap tap, Start=Pause tap, Back=Journal tap, DDown=HearthMenu hold; Combat A=Use tap, B=AltAttack hold, LB=Block hold, RT=Attack hold, LT=ToggleCombat tap, R3=CameraSnap tap; Menu A=Click hold, X=RightClick hold, B=Back tap, Start=Back tap, Back=Back tap, LB=TabPrev tap, RB=TabNext tap, DDown=HearthMenu hold; every other slot GC_ACT_NONE.
  - `test_ids_roundtrip`: for every action and button, `from_id(id(x)) == x`; `gc_action_from_id("Nope") == -1`.
  - `test_menu_never_allows_game_actions`: `gc_action_allowed(GC_MENU, GC_ACT_ALT_ATTACK) == 0`, `gc_action_allowed(GC_EXPLORE, GC_ACT_BACK) == 0`, `gc_action_allowed(GC_MENU, GC_ACT_BACK) == 1`.
- [ ] **Step 2: Run** `Source/tests/run_unit_tests.sh` — Expected: `FAIL: test_gc_bindings did not compile`.
- [ ] **Step 3: Implement** `bindings.c`.
- [ ] **Step 4: Run** — Expected: `unit tests: all passed`.
- [ ] **Step 5: Commit** `Good Controller: actions and default bindings`.

### Task 3: Bindings file (pure)

**Files:**
- Create: `Source/mods/GoodController/bindfile.h`, `bindfile.c`
- Create: `Source/tests/test_gc_bindfile.c`; add it to `run_unit_tests.sh` (with `bindings.c`)

**Interfaces:**
- Consumes: Task 2 types and id functions.
- Produces:
  ```c
  #define GC_BINDFILE_VERSION 1
  /* Parses text into out (starting from defaults). Returns number of lines it couldn't use;
     *newer = 1 if Version > GC_BINDFILE_VERSION. Never fails. */
  int gc_bindfile_parse(const char *text, GcBindings *out, int *newer);
  /* Writes the whole table; returns bytes written (excluding NUL), or -1 if cap is too small. */
  int gc_bindfile_write(const GcBindings *in, char *buf, int cap);
  ```
  Format (CRLF on write, LF or CRLF on read; `;` comments):
  ```
  [GoodController]
  Version=1
  [Explore]
  A=Use,tap
  RB=Sprint,hold
  ```
  Empty value or `None` = unbound. Style missing = `hold`.

- [ ] **Step 1: Write failing tests**: `test_roundtrip_defaults` (write then parse equals defaults, 0 bad lines); `test_rebind_one` (`[Combat]\nB=Crouch,toggle` changes only that slot); `test_bad_lines_counted` (unknown button, unknown action, unknown style, action not allowed in that mode → each counted, slot keeps default); `test_newer_version_flag` (`Version=2` sets `*newer`, still parses known lines); `test_empty_text_is_defaults`; `test_small_buffer_returns_minus1`.
- [ ] **Step 2: Run** — Expected: compile failure for `test_gc_bindfile`.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** — Expected: `unit tests: all passed`.
- [ ] **Step 5: Commit** `Good Controller: bindings file`.

### Task 4: Sticks, pointer, Steam detection (pure)

**Files:**
- Create: `Source/mods/GoodController/sticks.h`, `sticks.c`; `Source/tests/test_gc_sticks.c` (link `-lm`)

**Interfaces:**
- Produces:
  ```c
  void gc_radial(float *x, float *y, float dead);                 /* trial's radial dead zone */
  void gc_cam_relative(const float right[3], const float up[3], float sx, float sy, float out[3]); /* xz-normalises right/up, y = 0 */
  void gc_pointer_step(float sx, float sy, float dt, float maxPxPerSec, float *dx, float *dy); /* speed = max * m², screen y down */
  int  gc_scroll_step(float sy, float dt, float *accum);           /* wheel notches this poll; 8 notches/s at full push */
  #define GC_SENTINEL 12345.0f
  void gc_sentinel_fill(float move[3], float aim[3]);
  int  gc_steam_wrote(const float move[3], const float aim[3]);   /* 1 if any component != sentinel */
  ```

- [ ] **Step 1: Write failing tests**: radial (inside dead zone → 0; edge of full push → length 1); cam_relative (right=(1,0,0), up=(0,0.7,0.7) with stick (0,1) gives (0,0,1)); pointer (full push right, dt 0.1, max 1400 → dx 140, dy 0; stick up gives negative dy); scroll accumulates fractions (full push, dt 0.05: polls 1 and 2 return 0, poll 3 returns 1, since 8 notches/s × 0.15 s = 1.2); sentinel (fill then `gc_steam_wrote` = 0; change one component → 1).
- [ ] **Step 2: Run** — Expected: compile failure.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** — Expected: `unit tests: all passed`.
- [ ] **Step 5: Commit** `Good Controller: stick maths and Steam detection`.

### Task 5: Modes and press styles (pure)

**Files:**
- Create: `Source/mods/GoodController/pad.h`, `pad.c`; `Source/tests/test_gc_pad.c`

**Interfaces:**
- Consumes: Task 2.
- Produces:
  ```c
  typedef struct { int hearthMenu, gameWindow, combat; } GcModeInputs;
  GcMode gc_mode_choose(GcModeInputs);
  typedef struct {
      GcMode mode; uint32_t held;        /* button bits (1u << GcButton) held last poll */
      uint32_t blocked;                  /* held across a mode change: ignored until released */
      uint8_t toggled[GC_NMODES][GC_NBTN];
  } GcPadState;
  typedef struct { uint8_t active[GC_NACT]; uint8_t pressed[GC_NACT]; } GcActions; /* active = on this poll; pressed = edge this poll */
  void gc_pad_reset(GcPadState *);
  /* One poll: buttons now (bits), mode now. Fills actions. On a mode change every
     held button becomes blocked and all toggles of the old mode clear. */
  void gc_pad_step(GcPadState *, const GcBindings *, GcMode mode, uint32_t buttons, GcActions *out);
  ```
  Styles: `hold` = active while held; `tap` = active on the press poll and the one after (2 polls) then off even if still held; `toggle` = each press flips; active while on.

- [ ] **Step 1: Write failing tests**: `test_mode_order` (hearthMenu beats gameWindow beats combat); `test_hold`, `test_tap_two_polls`, `test_toggle_flips`; `test_held_across_mode_change_is_ignored` (B held in Menu → mode becomes Explore with B still held → Crouch not active; release then press → active); `test_release_on_disconnect` (toggle Sprint on, hold RT, then `gc_pad_reset` and a step with buttons 0 → no action active, toggle cleared).
- [ ] **Step 2–4: Run / implement / run** — Expected as in Task 2.
- [ ] **Step 5: Commit** `Good Controller: modes and press styles`.

### Task 6: Snap choice and input source (pure)

**Files:**
- Create: `Source/mods/GoodController/snap.h`, `snap.c`; `Source/tests/test_gc_snap.c` (link `-lm`)

**Interfaces:**
- Produces:
  ```c
  typedef struct { float pos[3]; int kind; } GcObject;
  /* Index of the object nearest (xz distance) to aim within radius, -1 if none.
     Ties go to the one nearer the player. */
  int gc_snap_pick(const GcObject *objs, int n, const float aim[3], const float player[3], float radius);
  typedef enum { GC_SRC_MOUSE, GC_SRC_PAD } GcSource;
  /* pad moved (any button or stick past dead zone) → PAD; mouse moved more than 4 px or clicked → MOUSE; else unchanged */
  GcSource gc_source_step(GcSource cur, int padUsed, int mouseDx, int mouseDy, int mouseClicked);
  ```
  Default snap radius 60 world units (setting), measured from the aim point.

- [ ] **Step 1: Write failing tests**: `test_pick_nearest`, `test_pick_none_outside_radius`, `test_pick_tie_prefers_near_player`, `test_input_source_switch` (pad → mouse on 5 px move; 3 px jitter keeps pad; pad use returns to pad).
- [ ] **Step 2–4.** **Step 5: Commit** `Good Controller: snap choice and input source`.

### Task 7: The mod - poll hook, movement, actions, menus

**Files:**
- Create: `Source/mods/GoodController/game.h`, `game.c` (reads/writes through `gameaddr.h`), `input.c` (XInput, SendInput, poll hook), `host.c` (`HearthModInitialize`), `GoodController.hearth.ini`, `mod.mk.sh` (`MOD_SOURCES="host.c input.c game.c bindings.c bindfile.c sticks.c pad.c snap.c"`, `MOD_LIBS="-luser32"`)
- Create: `Source/tests/build.d/goodcontroller.sh` (exports `HearthModInitialize`; imports `SendInput`; no import of `xinput*` at link time — loaded with `LoadLibraryW`)

**Interfaces:**
- Consumes: Tasks 1–6.
- Produces (`game.h`): `int gc_game_init(uint8_t *exe)`; `int gc_game_window_open(void)`; `int gc_game_combat(void)`; `int gc_game_key_for(GcAction)` (current VK from the game's table, 0 if none); `void gc_game_write_pad(const float move[3], const float aim[3], int run, int sprint)`; `void gc_game_or_bits(uint32_t keys, uint32_t mouse)`; `void gc_game_camera_snap(void)`; `int gc_game_cam_axes(float right[3], float up[3])`.
- Poll hook (`input.c`), per call: fill sentinel → call original → if `gc_steam_wrote` → step back for the session + notify once (Global Constraints copy). Then read pad; if no pad, window unfocused, or Back+Start pause on → release all, `gc_pad_reset`, return. Choose mode; `gc_pad_step`; Explore/Combat: write move/aim/run/sprint and deliver actions (state bits for Attack/RMB-style actions, Sprint, Orbit, Cursor Look; key presses via SendInput scan codes of `gc_game_key_for` for the rest; CameraSnap → `gc_game_camera_snap`; HearthMenu → Hearth's F10 key). Menu (game window): zero move/aim, left stick → `SetCursorPos` steps from `gc_pointer_step`, right stick → wheel via `SendInput` `MOUSEEVENTF_WHEEL`, Click/RightClick as mouse buttons, Back → Esc key. Menu (Hearth): call `HearthMenuNav` with its actions (stick/D-pad → move, A → select, B → back, LB/RB → tabs), nothing to the game.
- Bindings loaded from `Bindings.ini` at start (created with defaults if missing; on bad lines → copy to `Bindings.ini.bad`, rewrite, notify "Good Controller: some bindings weren't understood - reset to defaults").

- [ ] **Step 1: Write the build test** `tests/build.d/goodcontroller.sh` — Expected now: FAIL (no DLL).
- [ ] **Step 2: Implement** the files above.
- [ ] **Step 3: Run** `Source/tests/test_build.sh` and `Source/tests/run_unit_tests.sh` — Expected: PASS / all passed.
- [ ] **Step 4: Wine load test**: add a case to `Source/tests/wine/run_wine_tests.sh` that loads `GoodController.dll` with `fakehearth.c` reporting a wrong game version → logs the "isn't supported - off" line and installs no hook. Expected: PASS.
- [ ] **Step 5: Commit** `Good Controller: poll hook, modes, actions, menus`.

### Task 8: Pointer hide, reticle and snap

**Files:**
- Create: `Source/mods/GoodController/overlay.h`, `overlay.c` (drawing path from Task 1)
- Modify: `input.c`, `game.c` (object list, world→screen, cursor placement)

**Interfaces:**
- Produces: `void gc_overlay_init(void)`; `void gc_overlay_set(int showReticle, float sx, float sy, int highlight)`; `void gc_overlay_bar(const char *const labels[GC_NBTN], int show)` (used by Task 9).
- In Explore/Combat with source PAD: hide the game pointer; reticle at the game cursor position; in Explore, `gc_snap_pick` near the aim point → place the game cursor on that object's screen point and draw the reticle highlighted. Source MOUSE or Menu mode: pointer shown, no reticle.

- [ ] **Step 1:** Extend `test_gc_snap.c` only if the glue needs new pure logic; otherwise this task's check is the build + Wine load test.
- [ ] **Step 2: Implement.** **Step 3: Run** build, unit and Wine tests — Expected: all pass.
- [ ] **Step 4: Commit** `Good Controller: reticle, snapping and pointer hide`.

### Task 9: Controls bar

**Files:** Modify `overlay.c`, `input.c`; add a pure `gc_bar_labels(const GcBindings *, GcMode, const char *out[GC_NBTN])` to `bindings.c` with test `test_bar_labels_menu_mode` in `test_gc_bindings.c` (Menu: A "Click", B "Back"; unbound buttons NULL).

- [ ] **Step 1: Write the failing test. Step 2: Run** — FAIL. **Step 3: Implement** the labels and a thin strip at the top: button label + action label pairs for bound buttons of the current mode, only while the bar setting is on and source is PAD. **Step 4: Run** all tests — pass. **Step 5: Commit** `Good Controller: controls bar`.

### Task 10: F10 page and rebinding with the controller

**Files:** Create `Source/mods/GoodController/page.c`; modify `host.c`, `mod.mk.sh`.

**Interfaces:**
- Settings page `GoodController`: BOOL `ControlsBar` (on), BOOL `Reticle` (on), FLOAT `LeftDeadZone` 0.22 (0–0.6), `RightDeadZone` 0.24 (0–0.6), `PointerSpeed` 1400 (200–4000, step 50), `SnapRadius` 60 (0–200), BUTTON `ResetBindings`.
- A Hearth panel tab "Good Controller - Buttons": choose mode (LB/RB), list of 16 buttons with their action and style; A on a row → pick action from the list allowed in that mode (`gc_action_allowed`), then style; changes saved to `Bindings.ini` at once. Usable with HearthMenuNav (controller) and mouse.

- [ ] **Step 1:** Pure helper `gc_bindings_set(GcBindings *, GcMode, GcButton, GcAction, GcStyle)` returning 0 when the action isn't allowed — test `test_set_rejects_disallowed` in `test_gc_bindings.c`. **Step 2: Run** — FAIL. **Step 3: Implement** helper + page + panel. **Step 4: Run** all tests — pass. **Step 5: Commit** `Good Controller: settings page and controller rebinding`.

### Task 11: Ship it in place of Hearth Controller

**Files:**
- Modify: `Source/build.sh` (stop copying HearthController), `install.sh`, `install.ps1` (move `HearthLoader/Mods/HearthController.dll`/`.hearth.ini` and `HearthLoader/Mods/TwinStickSpike.*` aside; never overwrite `HearthLoader/Config/GoodController/Bindings.ini`; remove `HearthController` from `DisabledMods` if present)
- Modify: `Source/tests/test_install_linux.sh`, `Source/tests/test_install_windows.ps1` (cases: old controller moved aside; existing `Bindings.ini` kept byte-identical; `DisabledMods=HearthController` cleaned)
- Create: `Source/mods/GoodController/README.txt` (controls per mode, rebinding, Steam Input note)
- Modify: root `README.md` mod table, `CREDITS.md`; delete `Source/spikes/TwinStick/`
- Delete (the player's request: no longer bundled): `Source/third_party/HearthController/`, any Hearth Controller copy under `Bundled/`, its README/LICENSE lines in `build.sh`, and its entries in `CREDITS.md`/`README.md`; `test_build.sh` asserts `GameFiles/HearthLoader/Mods/HearthController.dll` does not exist

- [ ] **Step 1: Write the failing installer test cases. Step 2: Run** both installer suites — Expected: the new cases FAIL. **Step 3: Implement. Step 4: Run** `test_install_linux.sh`, `pwsh test_install_windows.ps1`, `test_build.sh`, unit and Wine tests — all pass. **Step 5: Commit** `Good Controller replaces Hearth Controller`.

### Task 12: In-game check with the player

- [ ] Install (`./install.sh`), ask the player to try: left stick screen-direction movement, right stick aim, combat strafe, B backs out of inventory without casting, pointer in menus, reticle snapping onto a floor item and A picking it up, R3 camera snap, LB+right stick orbit, bar shows controller buttons, a rebind made with the controller survives a restart, unplugging mid-run leaves nothing held.
- [ ] Read `HearthLoader/Logs` for Good Controller errors; fix what the session shows (each fix with a failing test first where it's pure logic).
- [ ] After the final review: push the branch to the repo's remote (the player asked for this; it needs a configured remote and `gh auth login`, see the repo plan).
