# Better Controls - design (approved 2026-12-17)

Replaces Good Controller. One Hearth mod for the controller **and** mouse & keyboard:
the same four modes, one interact button, rebinding for both, clean handover.

## Why
Exanima's controls change by context and spread "use" over several keys (Ctrl to grab,
T to talk, clicks for the rest). The player wants simple, standard controls on both devices.

## Modes (both devices)
Explore, Combat (guard up), Inventory (inventory, containers/bodies, journal, skills, trading:
the world keeps running), Menu (pause/main menu, dialogs, dialogue choices, settings, loading).

## Who drives
Whichever device was touched last. When the mouse/keyboard takes over, the controller lets
go at once: keys and buttons up, no movement/aim left in the game, reticle off, normal pointer.
When the controller takes over: pointer hidden in Explore/Combat (only while the reticle shows).
Only one pointer or reticle is ever on screen.

## One interact button
- Mouse: left click. Controller: A or RT out of combat, A in combat.
- The controller's interact is a real left click at the reticle, held as long as the button:
  tap = use / pick up / open, double = open (loot) / talk, hold = move, drag, throw - the same
  as the mouse.
- Assist on both devices: a double-click on a living character also presses Talk.
- Shown: the mouse pointer becomes a hand over anything usable (our own pick at the pointer,
  out of combat, over the 3D view); the controller reticle turns gold.
- Every interact is logged (object kind, single/double/hold) for in-game checking.

## Controller in Menu / Inventory
Menu: either stick moves the pointer; A or RT click; X or LT right click; B/Start/Back back;
LB/RB scroll. Inventory: left stick walks, right stick moves the pointer; A or RT click; X or LT
right click; B closes the front window with its own key; Y inventory; Back journal; Start pause.

## Keyboard & mouse bindings
Per mode, each game action (the game's own table: move, run, crouch, orbit, look, interact
(grab), combat, inventory, skills, journal, alt attack, switch, talk, powers, flip) gets a key.
On every mode change the mod writes that mode's keys into the game's key table, so the game
does the work. Defaults = Exanima's defaults in every mode. Better Controls' F10 tab is the one
place to change them (Exanima's own Controls screen gets overruled). Stored in
`Config/BetterControls/Bindings.ini` (`[Keys.<Mode>]` sections, key names like `W`, `Ctrl`,
`Mouse3`); the controller keeps `[Explore]`… sections.

## F10
Page "Better Controls" (bar, reticle, dead zones, pointer speed, snap distance, reset) and tab
"Better Controls - Buttons": Controller / Keyboard & Mouse switch, mode, button or action list,
pick. Keyboard rows: action -> key ("press a key" capture, Esc cancels).

## Migration
Old `Config/GoodController/Bindings.ini` is copied to `Config/BetterControls/` on first start
(then upgraded as today). Installers move aside `GoodController.*`.

## Not now
Combat interact with mouse & keyboard (left click attacks): the grab key (Ctrl) still works.
