/* Better Controls - interact.c */
#include "bcint.h"

/* ---- interact: logged, and a double-click on a living character also talks ---- */
GcIaT g_ia;
const wchar_t *kind_name(int k)
{
    switch (k) {
    case 0: return L"nothing"; case 1: return L"item"; case 3: return L"lever/part"; case 4: return L"container";
    case 8: return L"body"; case 0x10: return L"character"; case 0x20: return L"door"; default: return L"other";
    }
}

void interact_press(int kind, const wchar_t *dev)
{
    DWORD now = GetTickCount();
    int dbl = g_ia.last && now - g_ia.last <= GetDoubleClickTime() && kind == g_ia.lastKind;
    if (g_log) g_log(L"[BetterControls] interact (%ls): %ls on %ls (kind 0x%x)", dev, dbl ? L"double" : L"press", kind_name(kind), kind);
    if (dbl) { g_ia.check = 1; g_ia.wait = 0.35f; g_ia.kind = kind; }
    g_ia.last = dbl ? 0 : now; g_ia.lastKind = kind;
}

/* one click opens: a short click on a chest, body, person or item gets the game's double click from us
   (the second click right after yours, on the same spot); a longer press is left alone (drag / move / throw) */
GcOneT g_one;
GcOneTrack g_oneMouse, g_onePad;
int one_kind(int k) { return k == 1 || k == 4 || k == 8 || k == 0x10; }
void one_click(GcOneTrack *s, int down, int kind)
{
    DWORD now = GetTickCount();
    if (down && !s->was) { s->at = now; s->kind = kind; }
    if (!down && s->was && !g_one.stage && now - s->at < 300 && one_kind(s->kind)) { g_one.stage = 1; g_one.frames = 0; g_one.kind = s->kind; g_one.left = 1; g_one.retried = 0; }
    s->was = down;
}
void one_frame(void)
{
    if (!g_one.stage) return;
    g_one.frames++;
    if (g_one.stage == 1 && g_one.frames >= 2) {
        send_scan(0x8000 | VK_LBUTTON, 1); g_one.stage = 2; g_one.frames = 0;
        interact_press(g_one.kind, L"single click");
    } else if (g_one.stage == 2 && g_one.frames >= 2) {
        send_scan(0x8000 | VK_LBUTTON, 0);
        if (--g_one.left > 0) { g_one.stage = 1; g_one.frames = 0; return; }
        g_one.stage = 0;
        g_one.blockUntil = GetTickCount() + 400;          /* a habitual second press on the pad doesn't click a third time */
    }
}
int one_busy(void) { return g_one.stage != 0 || (int)(g_one.blockUntil - GetTickCount()) > 0; }

void interact_frame(float dt)
{
    if (g_ia.check && (g_ia.wait -= dt) <= 0) {
        g_ia.check = 0;
        int w = gc_game_window(NULL);
        if (g_log) g_log(L"[BetterControls] interact: after the double on %ls, %ls", kind_name(g_ia.kind),
                         w == GC_WIN_WORLD ? L"a window opened (inventory/loot)" : w == GC_WIN_MENU ? L"a menu or talk opened" : L"nothing opened");
        if ((g_ia.kind == 4 || g_ia.kind == 8) && w == GC_WIN_NONE && !g_one.stage && !g_one.retried) {
            g_one.stage = 1; g_one.frames = 0; g_one.left = 2; g_one.retried = 1; g_ia.last = 0;   /* once more: a double of our own */
            if (g_log) g_log(L"[BetterControls] interact: nothing opened - one more double click");
        }
        if (g_ia.kind == 0x10 && w == GC_WIN_NONE) {
            g_ia.talkFrames = 2;
            if (g_log) g_log(L"[BetterControls] interact: pressing Talk");
        }
    }
    set_out(OUT_TALK, g_ia.talkFrames > 0, key_scan(GC_BIND_TALK));
    if (g_ia.talkFrames > 0) g_ia.talkFrames--;
}
