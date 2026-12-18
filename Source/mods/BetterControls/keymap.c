/* Better Controls - keymap.c */
#include "bcint.h"

/* ---- keyboard & mouse: this mode's keys go into the game's own key table ---- */
uint16_t g_keyBase[GC_NKEYACT], g_keyNow[GC_NKEYACT];
int g_keyInit;

void apply_keys(GcMode m)
{
    for (int i = 0; i < GC_NKEYACT; i++) {
        if (!gc_keyact_id(i)) continue;
        int cur = gc_game_key(i);
        if (!g_keyInit || cur != g_keyNow[i]) g_keyBase[i] = (uint16_t)cur;   /* set by the game (its Controls screen) */
        unsigned want = g_bind.key[m][i] ? g_bind.key[m][i] : g_keyBase[i];
        if (want && want != (unsigned)cur) gc_game_set_key(i, want);
        g_keyNow[i] = (uint16_t)(want ? want : (unsigned)cur);
    }
    g_keyInit = 1;
}

/* what to send for a key action: scan code (0x100 = extended) or 0x8000|vk for a mouse button */
uint32_t key_scan(int i)
{
    unsigned vk = g_keyInit ? g_keyNow[i] : (unsigned)gc_game_key(i);
    if (!vk) return 0;
    if (vk <= 6) return 0x8000 | vk;
    UINT sc = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC_EX);
    return (sc & 0xFF) | ((sc & 0xFF00) == 0xE000 ? 0x100u : 0);
}
