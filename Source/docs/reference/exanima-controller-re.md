# Exanima 0.9.5.2 x64 - controller research (Better Controls, Task 1)

Static analysis of `Exanima.exe` (Hearth id `EX-00602000-F12F27F3`), no game runs.
All numbers are RVAs from the exe base. The defines are in
`mods/BetterControls/gameaddr.h`; `tools/check_controller_addrs.py <Exanima.exe>`
checks every code site named here still holds the bytes it was found at.

Confidence: **high** = read straight from the code, no doubt about meaning;
**medium** = the code is clear, the meaning is inferred; **low** = guess, verify in game.

## Threads and the two per-frame points

The whole frame runs on the window thread: the window procedure (0x22F80) handles
the private message 0xFC01 by calling the frame function 0x263C0 (`0x234E9: call
0x263C0`). Everything below (game calls, `SetCursor`, `PostMessage`) is safe from
either hook point; nothing needs its own thread.

1. **Pad poll** - CALL `0xAA225 -> 0x22EC60` inside the input poll MovementA
   (0xAA080). **Runs only while the 3D view has keyboard focus**:

   ```
   0aa085: mov rax, [0x49A980]      ; focused GUI form
   0aa08c: cmp rax, [0x4EFC90]      ; the 3D viewport
   0aa093: je  0xaa0b0
   0aa095: mov dword [0x49CDD0], 0  ; mouse bits cleared
   0aa09f: mov dword [0x49CDC0], 0  ; key bits cleared
   0aa0a9: jmp 0xaa22a              ; skips the pad-poll CALL at 0xaa225
   ```
   So in Menu mode (pause menu, dialogs, char creation...) the pad-poll hook does
   **not** run. High.

2. **Frame / draw** - CALL `0x2699B -> 0x21E60` in the frame function (the last thing
   before the frame is shown). 0x21E60 just calls `[0x498900]` (wglSwapBuffers, which
   Hearth has taken over to draw its menu and messages). Runs every drawn frame, on
   the window thread, with the game's GL context current. Cruor already CALL-hooks this
   site through Hearth (`mods/Cruor/hookmap.h`), so Hearth stacks a second hook here.
   High.

   **Ruling:** Better Controls uses both: the pad-poll hook for world input (Explore/
   Combat), and the frame hook as the every-frame tick for Menu mode (pointer steering,
   clicks, scroll, mode choice) and for drawing the reticle and the controls bar.

## Drawing

Hearth's SDK has no per-frame render callback for mods: panels/screens
(`RegisterPanel`, `RegisterScreenEx`) are only drawn while Hearth's own menu or a
screen is open, and opening a screen makes `HearthMenuOpen()` 1 and takes the game's
input - not usable for an always-on overlay. Hearth's own overlay hooks the game's
swap pointer `[0x498900]` directly (overlay.c `hearth_swap`, re-pointed about once a
second by `overlay_poll`); a mod must **not** write that pointer (Hearth would take it
back and call the mod's function as its "original" - infinite recursion).

**Ruling:** CALL hook (`HearthGetCallHookApi(1)->Install`) on `0x2699B`, expected
target `0x21E60` (bytes `e8 c0 b4 ff ff`), owner `L"BetterControls"`. In the hook:
save GL state, draw (OpenGL 3.2 core: the same calls Hearth uses in
`render_frame`), restore, then call `*next`. Window size: `GetClientRect` of HWND
`[0x499570]`. The mod draws before Hearth's swap hook, so Hearth's menu and messages
stay on top. Pass the bar's bottom edge to `HearthSetMessageTop`. High.

## Pointer hide

The game uses the **Win32 cursor**, not a drawn sprite. Cursors come from the exe's
resources (`CurDflt, CurUpDn, CurLfRt, CurNWSE, CurDLUR, CurPSel, CurAdd`, loaded at
0x239B0 into `HCURSOR[7]` at 0x4996D0). The window procedure answers `WM_SETCURSOR`:

```
0231a8: cmp word [lParam], 1        ; HTCLIENT
0231b5: cmp dword [0x2ABF00], 0     ; current shape index
0231bc: jl  0x231d4
0231be: mov edx, [0x2ABF00]
0231c4: lea rax, [0x4996D0]
0231cb: mov rcx, [rax+rdx*8]
0231cf: call SetCursor
```
`0x24810(idx)` sets the shape (idx -1 hides it with `ShowCursor(FALSE)`), called via
`TCursor.SetShape` 0x304C0 (`[0x49A960]`, field +0x5C). The `TCursor` class
(VMT 0x2F8EB0) is the game's mouse object, not a sprite.

**Ruling (least invasive, no game change):** while the reticle shows, call
`SetCursor(NULL)` from the frame hook (window thread) each frame. Windows only sends
`WM_SETCURSOR` when the mouse moves, so the game puts its own cursor back by itself the
moment the mouse is touched - exactly the wanted "mouse moved -> pointer back". When the
controller goes back to Menu mode, stop calling it and call
`SetCursor(table[[0x2ABF00]])` once (or just let the next mouse move do it; for
steered-pointer movement `SetCursorPos` generates `WM_MOUSEMOVE`/`WM_SETCURSOR`, so the
pointer reappears as soon as it is steered). Don't touch `ShowCursor` (counter shared
with the game's 0x24810). High (mechanism), medium (Proton sends `WM_SETCURSOR` the
same way - verify).

## Reticle position (where the game aims)

With controller aim (`[0x5B2A00]` non-zero) the exploration control 0xBF680 projects
the aim point to the screen and **writes it into the game cursor globals**:

```
0bf94b: mov rax, [0x4EFC90]; mov rax, [rax+0x1C0]; lea r8, [rax+0x40]
0bf962: call 0x18960            ; world -> camera space
0bf97d: call 0x4C5F0            ; camera space -> viewport pixels
0bf9b5: call 0x19480            ; smooth into behaviour+0x948/+0x94C
0bf9c7: mov [0x49CE50], eax     ; x
0bf9da: mov [0x49CE60], eax     ; y
```
The aim point is `char+0xAB4 + aim * (50 + 250*|aim|)`, y = `char+0xA60 + 80`.
So the reticle = (`[0x49CE50]`, `[0x49CE60]`) client pixels, read in the frame hook
(after the poll and control update of that frame). Only taken when
`[0x2B72D0]` ("Controller mode enabled" option, default 1) is non-zero. High.

## World point -> client pixels

Pure maths (the mod can do it without calling the game), from 0x18960 and 0x4C5F0.
`V = [0x4EFC90]` (T3DViewport), `C = [V+0x1C0]` (TCamera), `P = [V+0x1A8]`:

```
d  = p - C.pos(+0x64)
v  = (dot(d, C+0x40), dot(d, C+0x4C), dot(d, C+0x58))
if v.z < 0 (in front):
   x = W/2 + P[+0xA0] * W/2 * v.x / -v.z           W = int [V+0x19C]
   y = H - (H/2 + P[+0xB4] * H/2 * v.y / -v.z)     H = int [V+0x1A0]
```
Viewport pixels = client pixels (the game stores them straight into the cursor
globals). To put the game's pointer there: `SetCursorPos` after `ClientToScreen`
(HWND `[0x499570]`) - the same as the game's own `0x22780(x, y)`. The game reads the
pointer back each poll through 0x22710 (`GetCursorPos` + `ScreenToClient`). High.

## Usable objects

The game picks under the pointer with a ray test; there is no "list of usable things
near a point".

- `0x8FB30(V, float x, float y, GcHit *out, filter)` - bool, ray pick at viewport
  pixel x,y; `out` (0x38 bytes) = node at +0x00, world hit point +0x08, ray direction
  +0x14, ray origin +0x20, distance +0x2C. The 5th argument is a plain function
  `bool filter(node*)`; the hover code passes 0x11A590. Pure query. High (layout),
  medium (safe to call from the frame hook: it reads scene data only).
- `0x4FCB0(node)` - walks `+0x128` parents up to the object root. High.
- `0x118F80(object)` - kind of use: 0 = nothing; 1 = item, 3 = item with a condition
  (part 0x100000: weapons, armour; seen in game), 4 = door (swings; seen
  in game), 8 = dead body (`[char+0xDF4] == 0xA00`), 0x10 =
  character, 0x20 = door, 0x30 = another part type, 0x40 = class 0x60. Medium (codes
  clear, names inferred). Chests, crates and sacks never reach
  this: the double click in play (0x11DCB0) picks with filter 0x11A520 and opens the window (0x10E7C0)
  of an object with part 0x20000. It does nothing while `[[0x4EFDD0]+0x14D]` is 1: each frame 0x11F610
  sets that when the thing under the pointer is out of reach (0x11E6F0; seen in game).
- The game's hover/use test is 0x11A690, installed as event 0x4001 of the 3D view by
  `TGameEditControls` (`[0x4EFDD0]`, 0x1191EA). It calls 0x8FB30 at the pointer
  (`0x11A799`), classifies, and leaves the result in `[[0x4EFDD0]+0x08]` (kind) /
  `+0x10` (target). Interact (Ctrl) is polled inside it with `GetAsyncKeyState`
  (`0x11A8E9`). Medium.

**Ruling (snap):** in Explore, from the frame hook, sample `0x8FB30` with filter
0x11A590 on a small pattern of pixels around the reticle (e.g. centre + 2 rings of 8,
radius scaled to window height); for each hit take `root = 0x4FCB0(node)`, keep it if
`0x118F80(root) != 0`, use the hit point (+0x08) as its world position and feed those
to `gc_snap_pick`. Snap = `SetCursorPos` to the projected hit point; "A uses it" =
the game's normal use with the pointer there. Medium - verify in game that the
sample calls are cheap enough (cap at ~17 per frame).

## Combat stance

`TPlayerControl` (`[0x4EFD70]`, VMT 0x312398) byte **+0xAE** = combat stance on.
Set only by 0x11FED0(ctl, on), which the Toggle Combat key calls:

```
120c6a: cmp ax, word [0x2B7390]     ; Toggle Combat VK
120c73: cmp byte [rbx+0xAE], 0
120c7a: sete dl
120c80: call 0x11FED0               ; SetCombat(ctl, !combat)
11ff08: mov [rbx+0xAE], dl
1200e6: mov al, [rbx+0xAE]; mov [player+0x12FE], al   ; copied to the character
```
`+0xAF` / `+0xAC` non-zero = key actions off (cutscene/death). High.

## Game window open (Menu mode)

1. **Focus off the 3D view**: `[0x49A980] != [0x4EFC90]`. This is the game's own gate
   for all world input (MovementA above and the control update 0x11EF4A). Any window
   that takes the keyboard (Esc menu `TEndSessionMenu`, main menu, character creation,
   confirm/message boxes, settings, rebinding, text entry) makes it true. High.
2. **Windows that don't take focus** (inventory, containers/bodies, trading, dialogue
   choices, journal, skills): forms are children of the active task `[0x499780]`
   (`TGUITask`); child count `+0xA8`, array `+0xB0` (front first), shown byte `+0x79`,
   class = `*(form) - exeBase` (VMT RVA). The game's own inventory lookup
   (0x132910) walks exactly that list (tag `+0xB8 == 0xCE1C2010`, `+0x79` set).
   Menu when any shown child's VMT is one of: TInventory 0x3174E8, TCharLoot
   0x317A48, TShopWindow 0x323270, TDialogueChoices 0x3276D0, TJournal 0x3176C8,
   TSkillUI 0x339508, TSkillSelector 0x317C28, TThaumTree 0x32B620, TConfirmDlg
   0x315650, TResetToPortalDlg 0x315468, TMessageBox 0x2F9840, TSGSettingDlg 0x3078F0,
   TReadKeyScreen 0x307710. Medium (list walk proven by 0x132910; whether every window
   is a direct child of the active task, and what +0x79 means exactly, needs a check in
   game).
3. **Other tasks**: main menu, character creation, transition/loading and death screens
   are their own tasks: `[0x499780]` is not the task that owns the viewport (walk
   `[0x4EFC90]` up through `+0xA0` to the first `TGUITask` 0x2F9280). Medium.

Per-window globals exist (journal `[0x4F05F0]`, dialogue `[0x56A0B0]`, main menu
`[0x4F0170]`, Esc menu `[0x4F01B0]`, char creation `[0x4F0370]`, game tips `[0x4F04C0]`)
but are never cleared when the window closes - don't use them.

Also useful: `[[0x49A960]+0x30]` = form under the pointer (the game sets
`[0x4F0580] = ([[0x49A960]+0x30] != viewport)` at 0x11F067); `[0x49AA60]` = form
taking the mouse buttons (world LMB/RMB only when it is the viewport). Medium.

## Bindings

Canonical store: **scan codes**, `uint32[23]` at **0x2B7440** (defaults at 0x2B74A0),
saved to the game's config by 0xA5160. `0x8000|n` = mouse button with VK n
(0x8004 = middle); `0x100` = extended key (arrows). 0x118C80 converts them
(`0x118C40`: `MapVirtualKeyA(sc, MAPVK_VSC_TO_VK_EX)`, or `sc & 0x3FFF` for mouse) into
one VK variable per action (16 bytes apart; read the low 16 bits; indices 8+ are
written as words):

| idx | Action (game's label) | default | VK var | read by the game as |
|---|---|---|---|---|
| 0 | Forward | W | 0x2B72E0 | state bit 0x1 (`GetAsyncKeyState`, MovementA) |
| 1 | Back | S | 0x2B7300 | state bit 0x4 |
| 2 | Left | A | 0x2B72F0 | state bit 0x2 |
| 3 | Right | D | 0x2B7310 | state bit 0x8 |
| 4 | Run/Sprint | Shift | 0x2B7330 | state bit 0x20 |
| 5 | Crouch | X | 0x2B7320 | state bit 0x10 |
| 6 | Orbit Camera | Middle mouse | 0x2B7350 | state bit 0x100 (0x11EF68) |
| 7 | Cursor Look | V | 0x2B7360 | state bit 0x200 (0x11EF8E) |
| 8 | Interact | Ctrl | 0x2B7370 | polled `GetAsyncKeyState` (0x11A8E9, 0x121CDA) - not a state bit |
| 9 | Toggle Combat | Tab | 0x2B7390 | key press (3D view KeyDown 0x120AA0) |
| 10 | Inventory | I | 0x2B7380 | key press (also closes TInventory, 0x198107) |
| 11 | Skills | K | 0x2B73A0 | key press |
| 12 | Journal | J | 0x2B73D0 | key press |
| 13 | Alternate Attack | Alt | 0x2B7340 | state bit 0x80 |
| 14 | Switch Equipped | R | 0x2B73B0 | key press |
| 15 | Talk | T | 0x2B73E0 | key press |
| 16 | Power Bar | C | 0x2B73F0 | key press |
| 17 | Power Tree | P | 0x2B7400 | key press |
| 18 | Previous Power | Left arrow | 0x2B7430 | key press |
| 19 | Next Power | Right arrow | 0x2B7420 | key press |
| 20 | Use Power | Q | 0x2B7410 | key press |
| 21 | (unused) | - | - | - |
| 22 | Flip weapon | F | 0x2B73C0 | key press |

Labels and row order come from the settings dialog (layout records at 0x2B1700,
labels refreshed by 0xA78A0 from the working copy 0x49CCF0). Not in the table: Esc
(pause menu, a GUI key), the number keys 1-9 (powers/quick slots in 0x120AA0), mouse
LMB/RMB (state bits in `0x49CDD0`). Bit 0x40 of `0x49CDC0` (sprint) is set by the
pad path only. High.

Key presses reach the game as `WM_KEYDOWN` (window procedure -> focused form ->
the 3D view's KeyDown handler 0x120AA0, installed at 0x1228D6 with data
`[0x4EFD70]`); `TPlayerControl+0xA8` masks which are allowed now.

**Ruling (delivery):** state-bit actions: OR into `0x49CDC0`/`0x49CDD0` in the pad-poll
hook (as the trial). Key-press actions **and Interact**: `SendInput` keyboard events
with the scan code from `0x2B7440[idx]` (`KEYEVENTF_SCANCODE`, plus
`KEYEVENTF_EXTENDEDKEY` when `sc & 0x100`; mouse-button bindings `0x8000|vk` as the
matching `SendInput` mouse button). `SendInput` satisfies both the message path and
`GetAsyncKeyState`. Read the table at run time (the player can rebind in game).
Medium (SendInput under Proton - the trial's key presses worked the same way).

## Scroll and clicks in menus

The wheel is **message-driven**: `WM_MOUSEWHEEL` (0x2316C) is sent to the focused
form's virtual method +0x180 with `HIWORD(wParam)`:

```
02316c: mov rax, [0x49A980]; mov rax, [rax+0x128]; mov [0x499790], rax
02318c: mov rcx, [0x49A980]; mov rax, [rcx]; call [rax+0x180]   ; edx = wheel delta
```
**Ruling:** right stick -> `PostMessage(hwnd [0x499570], WM_MOUSEWHEEL,
MAKEWPARAM(0, delta), screen xy)` in steps of 120. Hearth's window procedure eats it
only while Hearth's menu is open. High.

Clicks: GUI buttons come from `WM_LBUTTONDOWN/UP`, `WM_RBUTTONDOWN/UP` (0x23200,
0x23214, 0x23234, 0x23260); world LMB/RMB from `GetAsyncKeyState` (MovementA).
**Ruling:** `SendInput` mouse button events at the steered pointer (covers both).
The pointer itself is the real cursor (`SetCursorPos`), which the game reads every
poll. High.

## Camera snap

`0x90460(float dir[3], nav)`, nav = `[[0x4EFD70]+0x48]`; the game itself calls it from
0xBF77F with `dir` from `char+0xCC0`. Call from the pad-poll hook (game thread).
High (trial).

## Not found

- **A single "a game window is open" flag**: none. Ruling: the three tests under
  "Game window open" (focus, shown window classes in the active task, other task);
  if those miss a screen in game, fall back to "the game's pointer is over a GUI form
  (`[[0x49A960]+0x30] != [0x4EFC90]`) at the moment the window appeared" and add the
  missing class to the list.
- **A list of usable objects with positions**: none found (the scene has object lists,
  e.g. Hearth's `fn.Objects` 0x1C6ED0, but their layout wasn't worked out). Ruling: the
  pick-sampling snap above, using the game's own pick and classifier.
- **Death screen class**: not identified by name. Ruling: covered by test 1 or 3
  (world input is off then); verify in game.
- **A Hearth per-frame callback for mods**: none in 0.9.32. Ruling: CALL hook on
  0x2699B (above).

## Item description cards and what you wear (for the compare card)

- Card: TPopUpDesc (VMT 0x3103B0, tag 0xCE1C2012), child of form [0x499790]. 0x10DE60(type,
  flags) opens one, NULL if the type has no description. It closes only a card of the same
  type, so several can be open; a card stays until it is right-clicked.
- Card fields: +0x15C item type, +0x80 title (AnsiString), +0x20.. x, y, w, h, +0x11C fade
  (1 in, 2 closing), +0x120 fade time set at opening. Close: vtable slot 0xC8 (form, 0).
- What a character has on: record at char+0x10A0. +0x64 {type, flags}[2] in hand, then [2]
  put away; +0x84 count and +0x88 array of {type, flags} worn.
- 0x1041B0(type, what) finds a data block of an item type (data at +8): 0x1000 apparel, 0x4000
  weapon, 0x8000 shield (0x10AB45 looks for it among the hands), 0x100000 description.
- Apparel data +0x10: uint64[20], areas and layers covered per body part. Two pieces that share a
  bit replace each other (0x115E90, which takes the old one off).
- The reticle no longer snaps to objects (the snap ruling above is history).
