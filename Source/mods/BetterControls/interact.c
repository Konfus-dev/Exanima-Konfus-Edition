/* Better Controls - interact.c */
#include <stdlib.h>
#include "bcint.h"

/* ---- interact: logged, and a double-click on a living character also talks ---- */
GcIaT g_ia;
const wchar_t *kind_name(int k)
{
    switch (k) {
    case 0: return L"nothing"; case 1: return L"item"; case 3: return L"weapon/armour"; case 4: return L"container";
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

/* One click does it: Exanima wants a double click to open or talk. After a short, still click on such a
   thing in the world the second click is ours, right after yours on the same spot. Only then: a longer press or
   one that moved is a drag, a door is pulled, not clicked, an item on the floor shows its
   description with one click (and is taken by dragging it), and an item on the pointer (a key) is
   used with the one click. In windows a click stays a click; "use" (RT) is the game's double click there. */
#define CLICK_MS 300
#define CLICK_PX 8                                     /* a mouse; a stick may still be steering while you tap */
#define CLICK_PX_PAD 30
GcOneT g_one;
GcOneTrack g_oneMouse, g_onePad;
int one_kind(int k) { return k == 4 || k == 8 || k == 0x10; }
void one_click(GcOneTrack *s, int down, int x, int y, int kind, int use)
{
    DWORD now = GetTickCount();
    if (down && !s->was) {
        s->at = now; s->x = x; s->y = y; s->kind = kind;
        s->on = !gc_game_holding() && (use ? !g_one.stage : one_kind(kind) && !one_busy());
        if (s == &g_oneMouse && g_one.stage == 1) g_one.stage = 0;   /* you double-clicked yourself */
    }
    int slack = s == &g_onePad ? CLICK_PX_PAD : CLICK_PX;
    if (down && (abs(x - s->x) > slack || abs(y - s->y) > slack)) s->on = 0;
    if (!down && s->was && s->on && !g_one.stage && now - s->at < CLICK_MS) {
        g_one.stage = 1; g_one.frames = 0; g_one.kind = s->kind; g_one.left = 1;
    }
    s->was = down;
}
void one_frame(void)
{
    if (!g_one.stage) return;
    g_one.frames++;
    if (g_one.stage == 1 && g_one.frames >= 2) {
        /* the first click already opened a window, or a fight began: no second one */
        if (g_view.mode == GC_COMBAT || (g_one.kind && (g_view.mode == GC_MENU || !gc_game_pointer_on_world()))) {
            g_one.stage = 0; g_one.blockUntil = GetTickCount() + 400;
            return;
        }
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
        if (g_ia.kind == 0x10 && w == GC_WIN_NONE) {
            g_ia.talkFrames = 2;
            if (g_log) g_log(L"[BetterControls] interact: pressing Talk");
        }
    }
    set_out(OUT_TALK, g_ia.talkFrames > 0, key_scan(GC_BIND_TALK));
    if (g_ia.talkFrames > 0) g_ia.talkFrames--;
}
