/* Better Controls - the two game hooks and everything the controller does each frame. */
#ifndef GC_INPUT_H
#define GC_INPUT_H
#include <stdint.h>
#include <windows.h>
#include "hearth_sdk.h"
#include "bindings.h"
#include "snap.h"

typedef void (*GcNotifyFn)(const wchar_t *text, int kind);
typedef void (*GcLogFn)(const wchar_t *fmt, ...);

/* Installs the pad-poll and frame hooks. settingsVk = Hearth's menu key. 0 = ok. */
int gc_input_start(uint8_t *exe, HMODULE hearthCore, const HearthCallHookApiV1 *calls,
                   GcNotifyFn notify, GcLogFn log, unsigned settingsVk);
void gc_input_set_bindings(const GcBindings *b);   /* copied; takes effect next frame */

/* What the overlay needs this frame (Tasks 8-9). */
typedef struct {
    int active;            /* a controller is driving the game */
    GcMode mode;
    GcSource source;
    int hearthMenu;
    int reticle, rx, ry;   /* reticle on screen at client px */
    int reticleShown;      /* drawn: the right stick was used lately, or it is on something usable */
    int snapped;           /* the reticle was steered onto a usable object */
    int canUse, useKind;   /* something usable is under the reticle (orange), and its kind */
    int hand; float hx, hy;      /* mouse over something usable: the orange hand at client px, instead of the game's arrow */
    int pointer; float px, py;   /* our drawn pointer (menus, controller): the game reads it instead of the OS cursor */
    int lock, lx, ly;            /* locked-on target marker at client px (combat) */
} GcFrameView;
const GcFrameView *gc_input_view(void);
const GcBindings *gc_input_bindings(void);
int gc_input_game_key(int action);
extern unsigned g_settingsVk;       /* the key that opens Hearth's menu */
/* Called by the frame hook after the controller logic, before the frame is shown. */
extern void (*gc_input_draw)(void);
extern void (*gc_input_poll)(void);   /* every frame, before the controller logic */

#endif
