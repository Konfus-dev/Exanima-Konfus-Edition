/* Better Controls - mode choice and press styles (pure C). */
#ifndef GC_PAD_H
#define GC_PAD_H
#include <stdint.h>
#include "bindings.h"

/* gameWindow: a window that takes the keyboard or stops play; worldWindow: one that leaves the world
   running (inventory and the like); outOfWorld: no character in a 3D view (main menu, loading). */
typedef struct { int hearthMenu, gameWindow, combat, worldWindow, outOfWorld; } GcModeInputs;
GcMode gc_mode_choose(GcModeInputs);

typedef struct {
    GcMode mode; int started;
    uint32_t held;                      /* button bits (1u << GcButton) held last poll */
    uint32_t blocked;                   /* held across a mode change: ignored until released */
    uint8_t toggled[GC_NMODES][GC_NBTN];
    uint8_t tapLeft[GC_NBTN];           /* polls a tap stays active */
} GcPadState;
typedef struct { uint8_t active[GC_NACT]; uint8_t pressed[GC_NACT]; } GcActions;  /* active = on this poll; pressed = press edge this poll */

void gc_pad_reset(GcPadState *);
/* One poll. On a mode change every held button becomes blocked and the old mode's toggles clear. */
void gc_pad_step(GcPadState *, const GcBindings *, GcMode mode, uint32_t buttons, GcActions *out);

/* Hearth's menu opened or closed: what's held now does nothing until let go (the mode may stay the same). */
void gc_pad_block_held(GcPadState *);

/* Back + Start together pauses the controller. Their single presses are held back up to
   GC_CHORD_WAIT seconds so a chord never also opens the journal or the pause menu. Returns the
   buttons to use this poll; *toggled = 1 on the poll the chord happens. */
#define GC_CHORD_WAIT 0.09f
typedef struct { uint32_t prev, pending, swallow; float t; } GcChord;
uint32_t gc_chord_filter(GcChord *, uint32_t buttons, float dt, int *toggled);

#endif
