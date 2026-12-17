/* Good Controller - mode choice and press styles (pure C). */
#ifndef GC_PAD_H
#define GC_PAD_H
#include <stdint.h>
#include "bindings.h"

typedef struct { int hearthMenu, gameWindow, combat; } GcModeInputs;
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

#endif
