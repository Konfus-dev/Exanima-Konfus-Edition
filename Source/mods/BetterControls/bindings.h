/* Better Controls - actions, buttons, modes and the default button layout (pure C). */
#ifndef GC_BINDINGS_H
#define GC_BINDINGS_H
#include <stdint.h>
#include "keys.h"

/* Inventory: a window that leaves the world running (inventory, containers, journal, skills,
   trading): walk with the left stick, point with the right. Menu: everything else on screen. */
typedef enum { GC_EXPLORE, GC_COMBAT, GC_MENU, GC_INVENTORY, GC_NMODES } GcMode;
typedef enum { GC_BTN_A, GC_BTN_B, GC_BTN_X, GC_BTN_Y, GC_BTN_LB, GC_BTN_RB, GC_BTN_LT, GC_BTN_RT,
               GC_BTN_L3, GC_BTN_R3, GC_BTN_START, GC_BTN_BACK, GC_BTN_DUP, GC_BTN_DDOWN,
               GC_BTN_DLEFT, GC_BTN_DRIGHT, GC_NBTN } GcButton;
typedef enum { GC_HOLD, GC_TAP, GC_TOGGLE } GcStyle;
typedef enum { GC_ACT_NONE, GC_ACT_ATTACK, GC_ACT_ALT_ATTACK, GC_ACT_BLOCK /* the right mouse button: walks you to the pointer (the game has no block button) */, GC_ACT_USE,
               GC_ACT_TOGGLE_COMBAT, GC_ACT_SWITCH_EQUIPPED, GC_ACT_SPRINT, GC_ACT_CROUCH,
               GC_ACT_INVENTORY, GC_ACT_JOURNAL, GC_ACT_PAUSE, GC_ACT_ORBIT, GC_ACT_CURSOR_LOOK,
               GC_ACT_CAMERA_SNAP, GC_ACT_LOCK_ON, GC_ACT_OVERHEAD, GC_ACT_HEARTH_MENU, GC_ACT_CLICK, GC_ACT_RIGHT_CLICK,
               GC_ACT_BACK, GC_ACT_SCROLL_UP, GC_ACT_SCROLL_DOWN,
               GC_ACT_TRANSFER, GC_ACT_EQUIP,   /* Inventory mode only */
               GC_ACT_ZOOM_IN, GC_ACT_ZOOM_OUT, /* the camera, as the mouse wheel does: Explore and Combat only */
               GC_ACT_DOUBLE_CLICK,             /* "Use": a double click at the pointer (a key, then the door): Menu and Inventory */
               GC_ACT_USE_DRAG,                 /* a tap: a double click (use); held: drag (doors too). Explore, Menu, Inventory */
               GC_ACT_NEXT_SPELL, GC_ACT_PREV_SPELL, GC_ACT_CAST_SPELL,   /* Exanima's powers: Explore and Combat */
               GC_NACT } GcAction;

typedef struct { GcAction action; GcStyle style; } GcBinding;
/* b: the controller's buttons per mode. key: keyboard & mouse, per mode, for each of the game's
   key actions (keys.h) a virtual-key code; 0 = keep the key set in Exanima's own controls. */
typedef struct { GcBinding b[GC_NMODES][GC_NBTN]; uint16_t key[GC_NMODES][GC_NKEYACT]; } GcBindings;

void gc_bindings_default(GcBindings *out);
const char *gc_action_id(GcAction);      /* stable file id, e.g. "ToggleCombat" (NULL if out of range) */
const char *gc_action_label(GcAction);   /* bar/page text, e.g. "Combat"; Use = "Interact" */
const char *gc_button_id(GcButton);      /* "A".."DRight" */
const char *gc_button_label(GcButton);   /* "A", "LB", "D-pad ↑" (UTF-8) */
const char *gc_mode_id(GcMode);          /* "Explore", "Combat", "Menu", "Inventory" */
int gc_action_from_id(const char *id);   /* -1 if unknown */
int gc_button_from_id(const char *id);   /* -1 if unknown */
int gc_mode_from_id(const char *id);     /* -1 if unknown */
/* Explore/Combat: game actions (Attack..Overhead, ZoomIn/Out). Menu: pointer actions (Click, RightClick,
   Back, ScrollUp/Down, DoubleClick, UseDrag). Inventory: pointer actions plus Inventory, Journal, Pause, Sprint, Crouch,
   Transfer, Equip. None and HearthMenu anywhere. */
int gc_action_allowed(GcMode, GcAction);

/* Rebinds one button; 0 (and no change) if the action isn't allowed in that mode or an argument is out of range. */
int gc_bindings_set(GcBindings *b, GcMode mode, GcButton btn, GcAction act, GcStyle style);
/* Bar text per button for a mode: the action's label, NULL if unbound. */
void gc_bar_labels(const GcBindings *b, GcMode mode, const char *out[GC_NBTN]);

#endif
