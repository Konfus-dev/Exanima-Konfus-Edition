# Konfus Controller - design

A Hearth Loader mod for Exanima 0.9.5.2 x64 that makes the game play well with an
Xbox-style controller. It replaces Hearth Controller 1.0.3 (ColtonDev) in Konfus's
Exanima: that mod presses W/A/S/D and moves the mouse, which gives tank controls, a
controls bar of keyboard keys, no camera snap, and B casting a spell in menus.

## Why

The player plays on Linux (Proton) with an Xbox Wireless controller and Steam Input
switched off for Exanima, and will share the mod set with friends (Windows and Linux).
Success: you can explore, fight and use every menu from the couch without touching the
mouse or keyboard, and it feels like a game made for a controller.

## Goals

1. **Twin-stick movement.** Left stick moves the character in screen directions (push
   far = run). Right stick turns and aims. Proven by the trial (Source/spikes/TwinStick):
   Exanima has a built-in pad path for Steam Input that we feed ourselves.
2. **Three modes with their own button layouts, chosen automatically:**
   - **Explore** - walking around, out of combat.
   - **Combat** - while the game's combat stance is on.
   - **Menu** - while any game window that needs the pointer is open (inventory, journal,
     map, pause/options menu, dialogs, containers, character creation) and while Hearth's
     F10 menu is open.
3. **Rebindable.** Every button of every mode can be bound to any game action (or a mod
   action: camera snap, Hearth menu, pause controller). Rebinding is done in F10 with the
   controller: pick the mode, press the button, pick the action. Saved per player.
4. **Menus work with the controller (steered pointer).** In Menu mode the left stick moves
   the mouse pointer (speed grows with how far you push), A = left click, X = right click,
   B = back/close (the game's Esc), right stick = scroll wheel, Start = close. B never
   fires a game action in Menu mode. In Hearth's F10 menu, Hearth's own controller
   navigation is used (HearthMenuNav: stick/D-pad move the highlight, A select, B back,
   LB/RB tabs).
5. **Reticle instead of the mouse cursor.** While the controller is in use in Explore and
   Combat, the mouse pointer is hidden and a small reticle shows where you're aiming (the
   point the game aims at). In Menu mode the normal pointer comes back. Touching the
   mouse shows the pointer again until the controller is used.
6. **Picking what to use (reticle, then snap; the player's choice).** In Explore the
   reticle snaps onto the closest usable thing (item on the floor, door, container, body,
   lever, person) near where the right stick aims, and highlights it; A uses that one. With
   no usable thing near the aim point, A does the game's normal use. Snapping only moves
   the game's pointer onto the object (the game still decides what "use" does).
7. **Camera.** R3 (default) turns the camera behind the way you're facing (the game's own
   camera turn function). Holding a button (default: LB in Explore) plus the right stick
   orbits the camera (the game's Orbit Camera).
8. **Controls bar (optional, default on).** A thin strip at the top showing the
   controller's buttons (A, B, X, Y, LB, RB, LT, RT... as button glyphs or letters) and
   what each does in the current mode. Switch in F10.

## Non-goals

- Button-jumping navigation in the game's own menus (possible later for the screens used
  most; the steered pointer covers everything now).
- Rumble, gyro, PlayStation-specific glyphs, more than one controller at a time.
- Changing Exanima's keyboard/mouse controls; a player can switch to mouse at any moment.

## Anti-goals (a failure even if it works)

- Keys or buttons stuck down after a menu opens, focus is lost or the mod stops.
- A game action firing from a menu button (the B-casts-a-spell problem).
- Losing the player's bindings on update, or a binding page only usable with a mouse.
- Patching game code without Hearth (house rule: every game change goes through Hearth).

## Constraints

- Exanima 0.9.5.2 x64 only (Hearth address id EX-00602000-F12F27F3); on any other
  version the mod stays off and says so.
- Hearth Loader 0.9.32 APIs only; C, built with build.sh like the other mods (MinGW).
- Works with Steam Input off (the setup we ship); must not break if Steam Input is on
  (the original pad poller still runs first).
- Pure logic (binding tables, mode choice, stick maths, pointer speed) in plain C with
  host unit tests, like the other mods; Windows/game glue thin.

## How it works (decided)

**Movement and aim (from the trial, verified in game):** CALL hook at Exanima+0xAA225
(the input poll's call to the pad poller +0x22EC60). After the original runs, write:
move vec3 +0x5B29F0 and aim vec3 +0x5B2A00 (world, y = 0, length 0..1, built from the
camera's screen-right/up rows at [[+0x4EFC90]+0x1C0]+0x40/+0x4C), run byte +0x5B2A10,
sprint byte +0x5B2A20. Game mouse buttons: OR into +0x49CDD0 (bit0 LMB, bit1 RMB);
game keys: +0x49CDC0 (1 W, 2 A, 4 S, 8 D, 0x10 X, 0x20 Shift, 0x40 sprint, 0x80 Alt,
0x100 Orbit, 0x200 Cursor Look). Camera snap: Exanima+0x90460(&dir, nav) with dir =
-(char+0xCB0), nav = [[+0x4EFD70]+0x48]. Player = [+0x4F0830], behaviour = [char+0xD40].

**Game actions** are the game's own key bindings (its binding table, read at run time so
a player's keyboard rebinding doesn't break the controller). Actions that the poll reads
as state (move keys, Shift, Alt, Orbit, Cursor Look, mouse buttons) are written into the
state words above; the rest are delivered as key presses of the key the game has bound.

**Mode choice**, each frame: Hearth menu open -> Menu; a game window open -> Menu; the
character's combat stance on -> Combat; else Explore. On every mode change all held
inputs are released first.

**Settings** live in HearthLoader\Config\KonfusController (bindings per mode, dead zones,
pointer speed, look/aim options, controls bar on/off, reticle on/off).

**Replaces Hearth Controller**: the installer moves HearthController.dll/.ini aside like
other replaced files; the trial mod is removed.

## Approaches considered

1. **Feed Exanima's built-in pad path (chosen).** The game's own Steam Input code does
   camera-relative movement, analog aim and combat strafing; we only supply the values.
   Proven by the trial.
2. Imitate mouse and keyboard (what Hearth Controller does). Rejected: tank controls,
   aim fights the game's pointer, no analog.
3. Hook the walk/facing code directly. Rejected: more invasive, and the game already
   offers approach 1.

For menus: steered pointer (chosen by the player) over button-jumping (needs every
screen's layout; non-goal for now).

## Calls made in design review (Konfus's call - correct if wrong)

- **A binding** is one button (A, B, X, Y, LB, RB, LT, RT, L3, R3, Start, Back, D-pad
  directions - triggers count as buttons, pressed past a threshold) plus a press style:
  hold, tap or toggle. No general button combinations; the only chords are fixed mod
  features (hold-to-orbit + right stick, Back+Start = pause the controller). The sticks
  are not rebindable (left = move/pointer, right = aim/scroll); their speeds and dead
  zones are settings. The file format has a version number so later additions load old
  files.
- **Saved per install**, not per character: one file in
  HearthLoader\Config\KonfusController. The installer never overwrites it.
- **Steam Input on:** if Steam's pad poller has already written move/aim values in a
  frame, the mod steps back for the session (no writes, no key presses) and shows one
  message: "Steam Input is on for Exanima - switch it off in Steam to use this mod".

## Left to the builder (needs finding in the game)

- How to tell a game window is open (inventory, journal, map, pause menu, dialogs,
  containers, trading, character creation, death screen) and the combat stance flag.
- The game's binding table layout (Exanima+0x2B72E0 for W/A/S/D/X/Shift/Alt; Orbit
  0x2B7350, Look 0x2B7360) and the full list of actions it holds, with display names.
- How to list usable objects near a world point (the game's own hover/pick test under
  the pointer is the place to start) and how to put the game's pointer on one.
- How to hide the pointer and draw the reticle: either swap the game's cursor picture,
  or draw it ourselves on the game's frame (as Cruor draws its blood). Pick the one that
  stays out of the game's code most.
- Where to draw the controls bar (Hearth Controller drew one, so Hearth's overlay can).
- Default layouts per mode (a starting proposal is below; the builder adjusts names to
  the game's real actions).

### Starting default layouts

| Button | Explore | Combat | Menu |
|---|---|---|---|
| Left stick | move (push far = run) | move / strafe | pointer |
| Right stick | aim / look | aim | scroll |
| A | use / pick up | (game's kick/shove if any, else use) | left click |
| B | crouch | alternate attack | back / close (Esc) |
| X | switch equipped | switch equipped | right click |
| Y | inventory | inventory | - |
| LB | hold: orbit camera | block (if separate) | previous tab (if the screen has tabs) |
| RB | sprint (hold) | sprint (hold) | next tab |
| LT | toggle combat | toggle combat | - |
| RT | attack | attack | - |
| L3 | sprint toggle | - | - |
| R3 | camera behind you | camera behind you | - |
| Start | pause menu | pause menu | close |
| Back | journal / map | journal / map | close |
| D-pad | quick items / bindable | bindable | move pointer by steps |
| D-pad down (hold) | Hearth F10 menu | Hearth F10 menu | Hearth F10 menu |
