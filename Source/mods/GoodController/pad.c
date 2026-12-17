#include <string.h>
#include "pad.h"

GcMode gc_mode_choose(GcModeInputs in)
{
    if (in.hearthMenu || in.gameWindow) return GC_MENU;
    return in.combat ? GC_COMBAT : GC_EXPLORE;
}

void gc_pad_reset(GcPadState *s) { memset(s, 0, sizeof *s); }

void gc_pad_step(GcPadState *s, const GcBindings *b, GcMode mode, uint32_t buttons, GcActions *out)
{
    memset(out, 0, sizeof *out);
    if (s->started && mode != s->mode) {
        memset(s->toggled[s->mode], 0, sizeof s->toggled[s->mode]);
        memset(s->tapLeft, 0, sizeof s->tapLeft);
        s->blocked |= buttons | s->held;
    }
    s->mode = mode; s->started = 1;
    s->blocked &= buttons;                      /* released buttons are free again */
    uint32_t live = buttons & ~s->blocked;
    uint32_t edge = live & ~s->held;
    for (int k = 0; k < GC_NBTN; k++) {
        const GcBinding *x = &b->b[mode][k];
        uint32_t bit = 1u << k;
        int on = 0;
        switch (x->style) {
        case GC_HOLD: on = (live & bit) != 0; break;
        case GC_TAP:
            if (edge & bit) s->tapLeft[k] = 2;
            if (s->tapLeft[k]) { on = 1; s->tapLeft[k]--; }
            break;
        case GC_TOGGLE:
            if (edge & bit) s->toggled[mode][k] ^= 1;
            on = s->toggled[mode][k];
            break;
        }
        if (x->action == GC_ACT_NONE) continue;
        if (on) out->active[x->action] = 1;
        if (edge & bit) out->pressed[x->action] = 1;
    }
    s->held = buttons;
}
