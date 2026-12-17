#include <string.h>
#include "pad.h"

GcMode gc_mode_choose(GcModeInputs in)
{
    if (in.hearthMenu || in.gameWindow || in.outOfWorld) return GC_MENU;
    if (in.worldWindow) return GC_INVENTORY;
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

void gc_pad_block_held(GcPadState *s)
{
    s->blocked |= s->held;
    if (s->started) memset(s->toggled[s->mode], 0, sizeof s->toggled[s->mode]);
    memset(s->tapLeft, 0, sizeof s->tapLeft);
}

uint32_t gc_chord_filter(GcChord *c, uint32_t btn, float dt, int *toggled)
{
    const uint32_t CH = (1u << GC_BTN_START) | (1u << GC_BTN_BACK);
    uint32_t down = btn & CH, newly = down & ~c->prev;
    *toggled = 0;
    c->prev = down;
    c->swallow &= down;                                   /* let go: free again */
    if (down == CH && !c->swallow) { *toggled = 1; c->swallow = CH; c->pending = 0; }
    uint32_t out = btn & ~c->swallow;
    if (c->swallow) { c->pending = 0; return out; }
    if (newly) { if (!c->pending) c->t = 0; c->pending |= newly; }
    if (c->pending) {
        c->t += dt;
        uint32_t released = c->pending & ~down;
        if (c->t >= GC_CHORD_WAIT) c->pending = 0;        /* held alone long enough: through */
        else { out &= ~c->pending; out |= released; c->pending &= down; }
    }
    return out;
}
