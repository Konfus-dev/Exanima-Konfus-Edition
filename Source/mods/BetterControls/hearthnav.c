/* Better Controls - hearthnav.c */
#include "bcint.h"

/* ---- Hearth's F10 menu: its own controller navigation ---- */
int nav_dir(uint32_t now, float lx, float ly)
{
    if ((now >> GC_BTN_DUP) & 1 || ly > 0.5f) return HEARTH_NAV_UP;
    if ((now >> GC_BTN_DDOWN) & 1 || ly < -0.5f) return HEARTH_NAV_DOWN;
    if ((now >> GC_BTN_DLEFT) & 1 || lx < -0.5f) return HEARTH_NAV_LEFT;
    if ((now >> GC_BTN_DRIGHT) & 1 || lx > 0.5f) return HEARTH_NAV_RIGHT;
    return -1;
}

int g_navLast = -1;
/* now = buttons not held over from before the menu opened; fresh = the menu just opened */
void hearth_nav(uint32_t now, uint32_t prev, float lx, float ly, float dt, int fresh)
{
    static float wait;
    int dir = nav_dir(now, lx, ly);
    if (fresh) g_navLast = nav_dir(now | prev, lx, ly);   /* the D-pad press that opened it doesn't move */
    if (dir != g_navLast) { if (dir >= 0) g_menuNav(dir); wait = 0.35f; }
    else if (dir >= 0 && (wait -= dt) <= 0) { g_menuNav(dir); wait = 0.12f; }
    g_navLast = dir;
    uint32_t edge = now & ~prev;
    if (edge & (1u << GC_BTN_A)) g_menuNav(HEARTH_NAV_OK);
    if (edge & (1u << GC_BTN_B)) g_menuNav(HEARTH_NAV_BACK);
    if (edge & (1u << GC_BTN_LB)) g_menuNav(HEARTH_NAV_TAB_PREV);
    if (edge & (1u << GC_BTN_RB)) g_menuNav(HEARTH_NAV_TAB_NEXT);
    set_out(OUT_HEARTH, (now & ((1u << GC_BTN_START) | (1u << GC_BTN_BACK))) != 0, g_settingsScan);   /* Start/Back close it */
}
