/* Better Controls - stance.c */
#include "bcint.h"

/* buttons bound to an action in a mode, as pressed right now (ignoring tap/hold/toggle and mode-switch blocking) */
int held_for(GcMode mode, GcAction act, uint32_t btn)
{
    for (int k = 0; k < GC_NBTN; k++)
        if (g_bind.b[mode][k].action == act && (btn & (1u << k))) return 1;
    return 0;
}
/* crouch: press on/off (the setting's default) or hold */
int crouch_on(GcMode mode, uint32_t btn, const GcActions *a)
{
    static int latched;
    if (mode != GC_COMBAT) latched = 0;                  /* the game crouches only in combat stance: out of it you stand */
    if (a->pressed[GC_ACT_CROUCH]) latched = !latched;
    return g_gcCfg.crouchToggle ? latched : held_for(mode, GC_ACT_CROUCH, btn);
}
/* combat on a hold (the setting's default): press -> fight, let go -> guard down, through the game's own toggle key.
   The raw button is read in both modes, since the mode switch would otherwise swallow the held button. */
int g_combatPulse;
void combat_hold(GcMode mode, uint32_t btn)
{
    static int was;
    if (mode != GC_EXPLORE && mode != GC_COMBAT) { was = 0; return; }
    int held = held_for(GC_EXPLORE, GC_ACT_TOGGLE_COMBAT, btn) || held_for(GC_COMBAT, GC_ACT_TOGGLE_COMBAT, btn);
    if (held != was && !g_combatPulse && held != gc_game_combat()) g_combatPulse = 3;
    was = held;
}
