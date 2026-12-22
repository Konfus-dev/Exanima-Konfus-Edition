/* Better Controls - spell.c: Exanima's powers ("spells").
 * The game picks a spell with 1-9, Next / Previous Power only while its power bar shows, and casts the
 * picked one with Use Power (Q) any time. Here: the controller picks with Next / Previous spell (D-pad
 * left/right) and casts with Cast spell (B) in Explore and Combat; on the keyboard 1-9 pick a spell while
 * the bar is hidden (with the bar showing they're the game's own: cast that one). */
#include "bcint.h"

static void say_picked(void)
{
    int i = gc_game_power_picked();
    wchar_t t[64];
    if (i < 0) return;
    _snwprintf(t, 63, L"Spell %d ready - %ls to cast", i + 1, g_view.source == GC_SRC_PAD ? L"B" : L"Use Power"); t[63] = 0;
    if (g_notify) g_notify(t, HEARTH_NOTE_INFO);
}

void spell_keys(GcMode mode)
{
    static uint16_t was; static int playing;
    uint16_t now = 0;
    int before = playing;
    playing = (mode == GC_EXPLORE || mode == GC_COMBAT) && !(g_captured && g_captured());
    for (int i = 0; i < 9; i++) if (GetAsyncKeyState('1' + i) & 0x8000) now |= (uint16_t)(1u << i);
    uint16_t edge = now & ~was;
    was = now;
    /* a number that just answered a conversation (which ended it) isn't for a spell; with the bar showing 1-9 are the game's own */
    if (!edge || !playing || !before || gc_game_power_bar()) return;
    for (int i = 0; i < 9; i++) {
        if (!(edge >> i & 1)) continue;
        if (gc_game_power_pick(i)) say_picked();
        else if (g_notify) { wchar_t t[48]; _snwprintf(t, 47, L"No spell in slot %d", i + 1); t[47] = 0; g_notify(t, HEARTH_NOTE_INFO); }
        if (g_log) g_log(L"[BetterControls] key %d: spell slot %d %ls", i + 1, i + 1, gc_game_power_picked() == i ? L"picked" : L"not picked");
        break;
    }
}

void spell_buttons(const GcTick *t)
{
    const GcActions a = t->a;
    if (a.pressed[GC_ACT_NEXT_SPELL] || a.pressed[GC_ACT_PREV_SPELL]) {
        int was = gc_game_power_picked();
        gc_game_power_cycle(a.pressed[GC_ACT_NEXT_SPELL] ? 1 : -1);
        int now = gc_game_power_picked();
        if (now != was) say_picked();
        else if (g_notify) g_notify(now < 0 ? L"No spells yet" : a.pressed[GC_ACT_NEXT_SPELL] ? L"That's the last spell" : L"That's the first spell", HEARTH_NOTE_INFO);
        if (g_log) g_log(L"[BetterControls] spell: slot %d -> %d", was + 1, now + 1);
    }
    set_out(OUT_SPELL, a.active[GC_ACT_CAST_SPELL], key_scan(GC_BIND_USE_POWER));
}
