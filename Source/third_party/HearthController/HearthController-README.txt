CONTROLLER 1.0.3 by ColtonDev - open source (MIT License)
Requires Exanima 0.9.5.2 x64 and Hearth Loader 0.9.28 or later (open source).

INSTALL
Copy HearthController.dll and HearthController.hearth.ini into
Exanima\HearthLoader\Mods\.

WHAT IT DOES
Play Exanima with an Xbox controller, or any controller Windows sees as one.
Exanima only understands keyboard and mouse, so this mod reads the controller
and presses keys and mouse buttons for you:
- Left stick: walks (W, A, S, D).
- Right stick: moves the mouse, to look and aim.
- Triggers: right trigger = left mouse button, left trigger = right mouse.
- Every other button presses a key. Change any of them on the
  "Controller buttons" tab in F10: press a button on your controller to pick
  it, then choose its key and whether it's held, tapped or toggled.
- F8, or Back + Start together, pauses and resumes the controller.
- D-pad down opens and closes Hearth's F10 menu (any button can do this:
  pick "Hearth menu" for it on the Controller buttons tab).
- In Hearth's F10 menu (needs Hearth Loader 0.9.8 or later): the left stick or
  D-pad moves a highlight through the tabs and settings, A selects or changes
  the highlighted one, B goes back, LB / RB switch tabs, LT / RT scroll and
  Start closes the menu. The right stick moves the pointer; after using it,
  A and B click (left / right) until you use the stick or D-pad again.
  Full-screen views like the full map: pointer, A / B click, LT / RT scroll.
- In the game's own windows (inventory, menus): A = left click and
  B = right click, so you don't need the triggers there.
- Controls bar (on by default; F10 -> Controller -> "Show controls bar"): a
  see-through strip at the top of the screen showing what each button does
  right now. It changes in menus, and Hearth's messages move below it.
- "Controller test" tab in F10: a live picture of your controller that lights
  up as you press buttons, move sticks and pull triggers, and shows what the
  last button pressed does in game. On this tab and on "Controller buttons"
  the controller's buttons only light up or pick, so you can test them
  freely; hold Start for a second to close the menu, or use the mouse.
It only works while the game is the window in front and the F10 menu is
closed, and it lets go of every key when it stops, so nothing gets stuck.

DEFAULT BUTTONS
  A ............ E (held)          B ............ Space (held)
  X ............ Tab (tap)         Y ............ I (tap)
  LB ........... Left Ctrl (held)  RB ........... Left Shift (held)
  LT ........... Right mouse       RT ........... Left mouse
  Back ......... J (tap)           Start ........ Esc (tap)
  Left stick click .. B (tap)      Right stick click .. F (tap)
  D-pad up ..... Q   D-pad left ... Left   D-pad right ... Right
  D-pad down ... Hearth menu: opens the F10 menu, and closes it again
Back and Start tap their key when you let go of them, so that pressing both
together can pause the controller instead.

SETTINGS (F10 -> "Controller")
Controller on/off, which controller (Auto or 1-4), look speed, stick dead
zone, look smoothing, invert look up/down, and messages. The pause key is in
F10 -> Controls. Button choices are saved in
HearthLoader\Config\HearthController\Buttons.ini.

NOTES
- Xbox controllers (and pads that copy them) work through Windows, with
  nothing else to install. PlayStation and other controllers need a tool that
  makes them look like an Xbox controller (Steam Input, DS4Windows and the like).
- Don't hold the same key on the keyboard while the controller holds it.
- No rumble yet.

CHANGES
1.0.3
- Now uses the Hearth Address Library (in Hearth Loader 0.9.28): the mod asks the loader for the game
  things it needs by name, so after a game update only the loader's table needs renewing.
- Needs Hearth Loader 0.9.28. Nothing else changed.

CREDITS
- Hearth Loader (required), the open-source loader these mods run on.
