#include <string.h>
#include "bindings.h"
#include "keys.h"
_Static_assert(GC_COMBAT == 1 && GC_INVENTORY == 3, "gc_keyact_mode numbers");

static const char *const k_actId[GC_NACT] = {
    "None", "Attack", "AltAttack", "Block", "Use", "ToggleCombat", "SwitchEquipped", "Sprint",
    "Crouch", "Inventory", "Journal", "Pause", "Orbit", "CursorLook", "CameraSnap", "LockOn", "Overhead", "HearthMenu",
    "Click", "RightClick", "Back", "ScrollUp", "ScrollDown", "Transfer", "Equip", "ZoomIn", "ZoomOut", "DoubleClick", "UseDrag", "NextSpell", "PrevSpell", "CastSpell" };
static const char *const k_actLabel[GC_NACT] = {
    "-", "Slash", "Jab", "Walk to pointer", "Interact", "Combat", "Switch", "Sprint",
    "Crouch", "Inventory", "Journal", "Pause", "Orbit", "Look", "Camera", "Lock on", "Overhead", "Mods menu",
    "Click", "Right click", "Back", "Scroll up", "Scroll down", "Transfer", "Equip", "Zoom in", "Zoom out", "Use", "Use / drag", "Next spell", "Previous spell", "Cast spell" };
static const char *const k_btnId[GC_NBTN] = {
    "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "L3", "R3", "Start", "Back",
    "DUp", "DDown", "DLeft", "DRight" };
static const char *const k_btnLabel[GC_NBTN] = {
    "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "L3", "R3", "Start", "Back",
    "D-pad \xE2\x86\x91", "D-pad \xE2\x86\x93", "D-pad \xE2\x86\x90", "D-pad \xE2\x86\x92" };
static const char *const k_modeId[GC_NMODES] = { "Explore", "Combat", "Menu", "Inventory" };

static int find(const char *const *tab, int n, const char *id)
{
    if (!id) return -1;
    for (int i = 0; i < n; i++) if (!strcmp(tab[i], id)) return i;
    return -1;
}

const char *gc_action_id(GcAction a) { return (unsigned)a < GC_NACT ? k_actId[a] : NULL; }
const char *gc_action_label(GcAction a) { return (unsigned)a < GC_NACT ? k_actLabel[a] : NULL; }
const char *gc_button_id(GcButton b) { return (unsigned)b < GC_NBTN ? k_btnId[b] : NULL; }
const char *gc_button_label(GcButton b) { return (unsigned)b < GC_NBTN ? k_btnLabel[b] : NULL; }
const char *gc_mode_id(GcMode m) { return (unsigned)m < GC_NMODES ? k_modeId[m] : NULL; }
int gc_action_from_id(const char *id) { return find(k_actId, GC_NACT, id); }
int gc_button_from_id(const char *id) { return find(k_btnId, GC_NBTN, id); }
int gc_mode_from_id(const char *id) { return find(k_modeId, GC_NMODES, id); }

int gc_action_allowed(GcMode m, GcAction a)
{
    if ((unsigned)m >= GC_NMODES || (unsigned)a >= GC_NACT) return 0;
    if (a == GC_ACT_NONE || a == GC_ACT_HEARTH_MENU) return 1;
    if (a == GC_ACT_TRANSFER || a == GC_ACT_EQUIP) return m == GC_INVENTORY;
    if (a == GC_ACT_ZOOM_IN || a == GC_ACT_ZOOM_OUT || a == GC_ACT_NEXT_SPELL || a == GC_ACT_PREV_SPELL || a == GC_ACT_CAST_SPELL)
        return m == GC_EXPLORE || m == GC_COMBAT;
    if (a == GC_ACT_USE_DRAG) return m != GC_COMBAT;      /* Explore: interact, but a tap double-clicks */
    int pointer = (a >= GC_ACT_CLICK && a <= GC_ACT_SCROLL_DOWN) || a == GC_ACT_DOUBLE_CLICK || a == GC_ACT_USE_DRAG;
    if (m == GC_MENU) return pointer;
    if (m == GC_INVENTORY) return pointer || a == GC_ACT_INVENTORY || a == GC_ACT_JOURNAL || a == GC_ACT_PAUSE ||
                                  a == GC_ACT_SPRINT || a == GC_ACT_CROUCH;
    return !pointer;
}

void gc_bindings_default(GcBindings *o)
{
    memset(o, 0, sizeof *o);
#define B(m, k, a, s) (o->b[m][k].action = (a), o->b[m][k].style = (s))
    B(GC_EXPLORE, GC_BTN_A, GC_ACT_USE, GC_HOLD);         /* interact = a left click at the reticle: */
    B(GC_EXPLORE, GC_BTN_RT, GC_ACT_USE_DRAG, GC_HOLD);   /* the same, but a tap is the game's double click (use) */
    B(GC_EXPLORE, GC_BTN_X, GC_ACT_SWITCH_EQUIPPED, GC_TAP);
    B(GC_EXPLORE, GC_BTN_Y, GC_ACT_INVENTORY, GC_TAP);
    B(GC_EXPLORE, GC_BTN_LB, GC_ACT_ORBIT, GC_HOLD);
    B(GC_EXPLORE, GC_BTN_RB, GC_ACT_SPRINT, GC_HOLD);
    B(GC_EXPLORE, GC_BTN_LT, GC_ACT_TOGGLE_COMBAT, GC_TAP);
    B(GC_EXPLORE, GC_BTN_L3, GC_ACT_SPRINT, GC_TOGGLE);
    B(GC_EXPLORE, GC_BTN_R3, GC_ACT_CAMERA_SNAP, GC_TAP);
    B(GC_EXPLORE, GC_BTN_START, GC_ACT_PAUSE, GC_TAP);
    B(GC_EXPLORE, GC_BTN_BACK, GC_ACT_HEARTH_MENU, GC_HOLD);  /* Select / View: the F10 mods menu */
    B(GC_EXPLORE, GC_BTN_DUP, GC_ACT_ZOOM_IN, GC_HOLD);       /* the camera, like the mouse wheel */
    B(GC_EXPLORE, GC_BTN_DDOWN, GC_ACT_ZOOM_OUT, GC_HOLD);
    B(GC_EXPLORE, GC_BTN_DLEFT, GC_ACT_PREV_SPELL, GC_TAP);   /* spells: pick with left/right, cast with B */
    B(GC_EXPLORE, GC_BTN_DRIGHT, GC_ACT_NEXT_SPELL, GC_TAP);
    B(GC_EXPLORE, GC_BTN_B, GC_ACT_CAST_SPELL, GC_HOLD);

    B(GC_COMBAT, GC_BTN_A, GC_ACT_USE, GC_HOLD);
    B(GC_COMBAT, GC_BTN_RT, GC_ACT_ATTACK, GC_HOLD);
    B(GC_COMBAT, GC_BTN_LB, GC_ACT_ALT_ATTACK, GC_HOLD);  /* jab */
    B(GC_COMBAT, GC_BTN_RB, GC_ACT_OVERHEAD, GC_HOLD);    /* overhead (RT slashes) */
    B(GC_COMBAT, GC_BTN_X, GC_ACT_SPRINT, GC_HOLD);
    B(GC_COMBAT, GC_BTN_LT, GC_ACT_TOGGLE_COMBAT, GC_TAP);
    B(GC_COMBAT, GC_BTN_L3, GC_ACT_CROUCH, GC_TOGGLE);   /* the game crouches only in combat stance (0xC25A0), while its key is held */
    B(GC_COMBAT, GC_BTN_R3, GC_ACT_LOCK_ON, GC_TAP);
    B(GC_COMBAT, GC_BTN_Y, GC_ACT_INVENTORY, GC_TAP);
    B(GC_COMBAT, GC_BTN_START, GC_ACT_PAUSE, GC_TAP);
    B(GC_COMBAT, GC_BTN_BACK, GC_ACT_HEARTH_MENU, GC_HOLD);  /* Select / View: the F10 mods menu */
    B(GC_COMBAT, GC_BTN_DUP, GC_ACT_ZOOM_IN, GC_HOLD);       /* the camera, like the mouse wheel */
    B(GC_COMBAT, GC_BTN_DDOWN, GC_ACT_ZOOM_OUT, GC_HOLD);
    B(GC_COMBAT, GC_BTN_DLEFT, GC_ACT_PREV_SPELL, GC_TAP);   /* spells: pick with left/right, cast with B */
    B(GC_COMBAT, GC_BTN_DRIGHT, GC_ACT_NEXT_SPELL, GC_TAP);
    B(GC_COMBAT, GC_BTN_B, GC_ACT_CAST_SPELL, GC_HOLD);

    for (int m = GC_MENU; m <= GC_INVENTORY; m++) {      /* the pointer modes click alike */
        B(m, GC_BTN_A, GC_ACT_CLICK, GC_HOLD);
        B(m, GC_BTN_RT, GC_ACT_CLICK, GC_HOLD);
        B(m, GC_BTN_X, GC_ACT_RIGHT_CLICK, GC_HOLD);
        B(m, GC_BTN_LT, GC_ACT_RIGHT_CLICK, GC_HOLD);
        B(m, GC_BTN_B, GC_ACT_BACK, GC_TAP);
        B(m, GC_BTN_LB, GC_ACT_SCROLL_UP, GC_HOLD);
        B(m, GC_BTN_RB, GC_ACT_SCROLL_DOWN, GC_HOLD);
        B(m, GC_BTN_BACK, GC_ACT_HEARTH_MENU, GC_HOLD);
    }
    B(GC_MENU, GC_BTN_START, GC_ACT_BACK, GC_TAP);
    B(GC_INVENTORY, GC_BTN_RT, GC_ACT_USE_DRAG, GC_HOLD); /* tap: use (the game's double click - a key, then the door); hold: drag */
    B(GC_INVENTORY, GC_BTN_Y, GC_ACT_INVENTORY, GC_TAP);  /* your inventory beside a chest or body */
    B(GC_INVENTORY, GC_BTN_R3, GC_ACT_TRANSFER, GC_TAP);  /* the item under the pointer to the other side */
    B(GC_INVENTORY, GC_BTN_X, GC_ACT_EQUIP, GC_TAP);      /* ... or onto you */
    B(GC_INVENTORY, GC_BTN_START, GC_ACT_PAUSE, GC_TAP);
    B(GC_INVENTORY, GC_BTN_L3, GC_ACT_SPRINT, GC_TOGGLE);
    o->key[GC_COMBAT][GC_KEY_LOCK_ON] = 4;                /* middle mouse button */
    o->key[GC_COMBAT][GC_KEY_JAB] = 0x06;                 /* Mouse5 (Alt + click and a double click still work the game's way) */
    o->key[GC_COMBAT][GC_KEY_OVERHEAD] = 0x05;            /* Mouse4 */
    o->key[GC_INVENTORY][GC_KEY_TRANSFER] = 0x11;         /* Ctrl + left click */
    o->key[GC_INVENTORY][GC_KEY_EQUIP] = 0x10;            /* Shift + left click */
#undef B
}

void gc_bar_labels(const GcBindings *b, GcMode mode, const char *out[GC_NBTN])
{
    for (int k = 0; k < GC_NBTN; k++) {
        GcAction a = (unsigned)mode < GC_NMODES ? b->b[mode][k].action : GC_ACT_NONE;
        out[k] = a == GC_ACT_NONE ? NULL : gc_action_label(a);
    }
}

int gc_bindings_set(GcBindings *b, GcMode mode, GcButton btn, GcAction act, GcStyle style)
{
    if ((unsigned)mode >= GC_NMODES || (unsigned)btn >= GC_NBTN || (unsigned)style > GC_TOGGLE) return 0;
    if (!gc_action_allowed(mode, act)) return 0;
    b->b[mode][btn].action = act;
    b->b[mode][btn].style = act == GC_ACT_NONE ? GC_HOLD : style;
    return 1;
}
