/* Better Controls - keyboard & mouse: the game's key actions and key names (pure C). */
#ifndef GC_KEYS_H
#define GC_KEYS_H

/* The game's own key table, in its order (slot 21 is unused): Forward, Back, Left, Right, Run,
   Crouch, OrbitCamera, CursorLook, Interact (grab), ToggleCombat, Inventory, Skills, Journal,
   AltAttack, SwitchEquipped, Talk, PowerBar, PowerTree, PrevPower, NextPower, UsePower, -, FlipWeapon. */
#define GC_NKEYACT 28
#define GC_KEY_LOCK_ON 23              /* Better Controls' own: lock on to an enemy in combat (not one of the game's keys) */
#define GC_KEY_TRANSFER 24             /* own: hold + left click in inventory windows = move to the other side */
#define GC_KEY_EQUIP 25                /* own: hold + left click = equip */
#define GC_KEY_JAB 26                  /* own (combat): a jab - the game's alternate attack with the attack */
#define GC_KEY_OVERHEAD 27             /* own (combat): an overhead - the game's quick double attack press */
/* Better Controls' own keys work in one mode each: 1 (combat) for lock on, jab and overhead, 3 (inventory)
   for transfer and equip. -1 for the game's keys, which each mode can set. */
int gc_keyact_mode(int i);
int gc_keyact_game(int i);             /* 1 if i is one of the game's own key actions (0..22 except 21) */
const char *gc_keyact_id(int i);       /* "Forward".."FlipWeapon"; NULL for slot 21 or out of range */
const char *gc_keyact_label(int i);    /* "Forward", "Grab (interact key)"... */
int gc_keyact_from_id(const char *id); /* -1 if unknown */

/* Key names for files and the F10 tab: "W", "7", "F10", "Shift", "Ctrl", "Mouse1".."Mouse5",
   "Num0", "Up"... and "VK_xx" for anything else. Returns the length written (0 for vk 0). */
int gc_key_name(unsigned vk, char *buf, int cap);
int gc_key_from_name(const char *name);  /* virtual-key code, or -1; any letter case */

#endif
