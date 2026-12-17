/* Good Controller - actions, buttons, modes and the default button layout (pure C). */
#ifndef GC_BINDINGS_H
#define GC_BINDINGS_H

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
const char *gc_action_id(GcAction);      /* stable file id, e.g. "ToggleCombat" (NULL if out of range) */
const char *gc_action_label(GcAction);   /* bar/page text, e.g. "Combat" */
const char *gc_button_id(GcButton);      /* "A".."DRight" */
const char *gc_button_label(GcButton);   /* "A", "LB", "D-pad ↑" (UTF-8) */
const char *gc_mode_id(GcMode);          /* "Explore", "Combat", "Menu" */
int gc_action_from_id(const char *id);   /* -1 if unknown */
int gc_button_from_id(const char *id);   /* -1 if unknown */
int gc_mode_from_id(const char *id);     /* -1 if unknown */
/* Menu-only actions (Click, RightClick, Back, TabPrev/Next) only in Menu;
   game actions (Attack..CameraSnap) never in Menu. None and HearthMenu anywhere. */
int gc_action_allowed(GcMode, GcAction);

/* Rebinds one button; 0 (and no change) if the action isn't allowed in that mode or an argument is out of range. */
int gc_bindings_set(GcBindings *b, GcMode mode, GcButton btn, GcAction act, GcStyle style);
/* Bar text per button for a mode: the action's label, NULL if unbound. */
void gc_bar_labels(const GcBindings *b, GcMode mode, const char *out[GC_NBTN]);

#endif
