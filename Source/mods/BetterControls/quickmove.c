/* Better Controls - quickmove.c */
#include "bcint.h"

/* ---- quick transfer / equip: a drag the game does itself (its own weight / slot checks) ----
   Press on the item, check the game picked it up, move the game's pointer to the target, let go; if
   the game still holds it (click-to-place), click once more there. */
GcQdT g_qd;   /* kind 0 transfer, 1 equip */

int qd_target(int kind, int world, int *x, int *y)
{
    GcInvLayout l; gc_game_inv_layout(&l);
    const GcRect *r = NULL; float fx = 0.5f, fy = 0.5f;
    if (kind == 1) { r = &l.charView; fx = 0.3f; fy = 0.45f; }   /* the character faces you: screen-left is your right hand */
    else if (l.hover == 3 || world) r = &l.invList;     /* from a chest/body or the floor: into your bag */
    else if (l.hover == 1 || l.hover == 2) r = &l.lootList;
    if (!r || !r->have) {
        if (g_log) g_log(L"[BetterControls] quick %ls: no %ls open", kind ? L"equip" : L"transfer",
                         kind || l.hover == 3 || world ? L"inventory window" : L"chest or body");
        return 0;
    }
    *x = r->x + (int)(r->w * fx); *y = r->y + (int)(r->h * fy);
    return 1;
}

void qd_start(int kind, int x, int y, int held, int world)
{
    if (g_qd.stage != QD_IDLE) return;
    int tx, ty;
    if (!qd_target(kind, world, &tx, &ty)) return;
    g_qd.kind = kind; g_qd.world = world; g_qd.sx = g_qd.nx = x; g_qd.sy = g_qd.ny = y; g_qd.tx = tx; g_qd.ty = ty; g_qd.frames = 0;
    g_qd.stage = held ? QD_MOVE : QD_PLACE;               /* held: the game already holds it (a mouse drag) */
    if (g_log) g_log(L"[BetterControls] quick %ls: from %d,%d to %d,%d", kind ? L"equip" : L"transfer", x, y, tx, ty);
}

/* The game picks an item up only once the pointer moves with the button down: press, nudge it toward the
   target until the game holds the item, glide there, let go (and click once more if it's still held). */
void qd_frame(float dt)
{
    (void)dt;
    if (g_qd.stage == QD_IDLE) { g_qdHold = 0; return; }
    g_qd.frames++;
    float dx = (float)(g_qd.tx - g_qd.sx), dy = (float)(g_qd.ty - g_qd.sy), d = sqrtf(dx * dx + dy * dy);
    if (d < 1) d = 1;
    uint32_t lb = 0x8000 | VK_LBUTTON;
    switch (g_qd.stage) {
    case QD_PLACE: g_qdX = g_qd.sx; g_qdY = g_qd.sy; if (g_qd.frames >= 2) { g_qd.stage = QD_PRESS; g_qd.frames = 0; } break;
    case QD_PRESS: send_scan(lb, 1); g_qd.stage = QD_NUDGE; g_qd.frames = 0; break;
    case QD_NUDGE: {
        float step = 6.0f * g_qd.frames;                  /* client pixels; a few at 1080p, more each frame */
        g_qd.nx = g_qd.sx + (int)(dx / d * step); g_qd.ny = g_qd.sy + (int)(dy / d * step);
        g_qdX = g_qd.nx; g_qdY = g_qd.ny;
        if (gc_game_dragging() || (g_qd.world && g_qd.frames >= 6)) { g_qd.stage = QD_MOVE; g_qd.frames = 0; }   /* the world: you hold it in hand */
        else if (g_qd.frames > 20) {
            send_scan(lb, 0);
            if (g_log) g_log(L"[BetterControls] quick move: the game didn't pick anything up there");
            g_qd.stage = QD_END; g_qd.frames = 0;
        }
        break;
    }
    case QD_MOVE: {                                       /* glide over 8 frames so the game follows the pointer */
        float f = g_qd.frames / 8.0f; if (f > 1) f = 1;
        g_qdX = g_qd.nx + (int)((g_qd.tx - g_qd.nx) * f); g_qdY = g_qd.ny + (int)((g_qd.ty - g_qd.ny) * f);
        if (g_qd.frames >= 11) { send_scan(lb, 0); g_qd.stage = QD_DROP; g_qd.frames = 0; }
        break;
    }
    case QD_DROP:
        g_qdX = g_qd.tx; g_qdY = g_qd.ty;
        if (g_qd.frames >= 3) {
            if (gc_game_dragging()) { send_scan(lb, 1); g_qd.stage = QD_CLICK2; }   /* click-to-place: click there */
            else g_qd.stage = QD_END;
            g_qd.frames = 0;
        }
        break;
    case QD_CLICK2:
        if (g_qd.frames >= 2) { send_scan(lb, 0); g_qd.stage = QD_END; g_qd.frames = -2; }
        break;
    case QD_END:
        if (g_qd.frames >= 2) {
            if (g_log) g_log(L"[BetterControls] quick move: %ls", gc_game_dragging() ? L"the game didn't take it there (still held)" : L"finished");
            g_qd.stage = QD_IDLE; g_qdHold = 0;
        }
        return;
    }
    g_qdHold = 1;
}

/* probe for quick transfer / equip: the windows' layout when an inventory opens, the window under
   the pointer at each left click there */
void probe(GcMode mode)
{
    static GcMode was; static int n, down;
    static char buf[6000];
    int d = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0, click = d && !down;
    down = d;
    if (!g_log || n > 60) { was = mode; return; }
    if (mode == GC_INVENTORY && was != GC_INVENTORY && gc_game_probe_windows(buf, sizeof buf)) { n++; g_log(L"[BetterControls] probe: windows\n%hs", buf); }
    if (mode == GC_INVENTORY && click && gc_game_probe_hover(buf, sizeof buf)) { n++; g_log(L"[BetterControls] probe: %hs", buf); }
    was = mode;
}
