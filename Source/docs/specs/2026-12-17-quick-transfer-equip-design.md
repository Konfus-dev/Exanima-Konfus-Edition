# Better Controls: quick transfer and quick equip (short design)

Approved in conversation, 2026-12-17.

## Intent

Less dragging in Exanima's inventory and loot windows (chests, bodies). One press moves the item
under the pointer to the other side or equips it. It should work with the controller and with
keyboard & mouse, and be rebindable in F10 like the rest of Better Controls.

## What the player gets

- **Controller, in the Inventory mode** (your inventory and/or a loot window open):
  - **Y = transfer**: the item under the pointer goes to the other side: loot window -> your
    inventory, your inventory -> the open loot window. With only your inventory open, Y does nothing.
  - **X = equip**: weapons and shields go into your active hand set (the free hand, else the main
    hand); clothes and armour go on.
  - Y no longer closes the inventory and X no longer right-clicks there (right click stays on LT,
    closing stays on B and the Inventory button).
- **Keyboard & mouse**: **Shift + left click = transfer**, **Ctrl + left click = equip**.
- Both are new actions ("Transfer", "Equip") in the Inventory mode, rebindable in F10 > Better
  Controls > Buttons & keys; the bindings file moves to version 4 (old files get the new defaults
  for Y and X in Inventory if those still hold the old defaults).

## Approaches

1. **Imitate a drag (chosen).** Press the left button on the item, move the game's own pointer
   (the virtual pointer slot Better Controls already uses) to the target, let go. The game runs its
   own checks (weight, slot, two-handed...) exactly as for a hand-made drag. Needs the target's
   screen spot: the other window's item area, or the hand / body slot in the inventory window.
2. **Call the game's item-move code directly.** Faster and invisible, but the drop logic runs
   through the game's cursor drag operations (TCursor +0x70, op 0xFB01/0xFB02 with callbacks) and
   would have to replicate its checks: much more reverse engineering and more ways to corrupt an
   inventory. Kept as a fallback only.
3. **Keyboard macro of the game's own keys.** The game has no transfer or equip key (it reads no
   Shift/Ctrl modifiers in its inventory code), so there is nothing to forward.

## Known so far (game 0.9.5.2)

- Windows: size at form +0x28/+0x2C (root GUI form [0x49A930]), position probably +0x20/+0x24;
  hit test = VMT slot +0x120 (x, y, &form, &shape) from the root.
- The game's pointer object [0x49A960]: +0x30 = window under the pointer, +0x48 = item being dragged.
- Loot windows: tag 0xCE1C2040, your inventory: 0xCE1C2010 (children of [0x4997A0]).

## Open (settled by the probe build in the game)

- Where the hand slots and body slots sit in the inventory window (child window classes and
  rectangles), and whether dropping on the character picture equips.
- Whether a drop anywhere in a container window adds the item, or it must land on its list area.

## Non-goals

- No "take all" button, no sorting, no stack splitting.
- No change to how the game decides whether an item fits or can be worn.
