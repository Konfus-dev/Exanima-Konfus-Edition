/* Better Controls - menu.c */
#include "bcint.h"

/* menus and inventory with the controller: the pointer, clicks, scroll, back, quick moves, walking in Inventory */
void menu_frame(const GcTick *t)
{
    float dt = t->dt;
    GcMode mode = t->mode;
    HWND hwnd = t->hwnd;
    int closeKey = t->closeKey;
    uint32_t btn = t->btn;
    float lx = t->lx;
    float ly = t->ly;
    float rx = t->rx;
    float ry = t->ry;
    const GcActions a = t->a;
    int inv = mode == GC_INVENTORY;
    g_view.reticle = 0;
    /* the pointer: either stick in menus, the right stick in Inventory (the left one walks) */
    float px = inv ? rx : lx + rx, py = inv ? ry : ly + ry;
    if (px > 1) px = 1;
    if (px < -1) px = -1;
    if (py > 1) py = 1;
    if (py < -1) py = -1;
    float dx, dy; static float wheel;
    gc_pointer_step(px, py, dt, g_gcCfg.pointerSpeed, &dx, &dy);
    move_pointer(dx, dy);
    if (!g_view.pointer) { g_view.pointer = g_virt; g_view.px = g_vx; g_view.py = g_vy; }
    float sy = (a.active[GC_ACT_SCROLL_UP] ? 1.0f : 0) - (a.active[GC_ACT_SCROLL_DOWN] ? 1.0f : 0);
    int n = gc_scroll_step(sy, dt, &wheel);
    if (n && hwnd) {
        POINT c = { (LONG)g_vx, (LONG)g_vy }; ClientToScreen(hwnd, &c);
        PostMessageW(hwnd, WM_MOUSEWHEEL, MAKEWPARAM(0, (WORD)(SHORT)(n * WHEEL_DELTA)), MAKELPARAM(c.x, c.y));
    }
    /* a press that starts while our own second click is under way is part of the same gesture: not another click */
    static int swallow;
    int clickHeld = a.active[GC_ACT_CLICK] || a.active[GC_ACT_USE_DRAG], clickPressed = a.pressed[GC_ACT_CLICK] || a.pressed[GC_ACT_USE_DRAG];
    if (clickPressed && g_one.stage) swallow = 1;
    if (!clickHeld) swallow = 0;
    int click = clickHeld && !swallow;
    if (g_qd.stage == QD_IDLE) {                   /* a quick move owns the left button while it runs */
        if (!g_one.stage) set_out(OUT_CLICK, click, 0x8000 | VK_LBUTTON);
        set_out(OUT_RCLICK, a.active[GC_ACT_RIGHT_CLICK], 0x8000 | VK_RBUTTON);
    }
    if (inv && (a.pressed[GC_ACT_TRANSFER] || a.pressed[GC_ACT_EQUIP]) && !g_out[OUT_CLICK].down)
    {
        int w = gc_game_pointer_on_world(), k = 1;
        if (w) { int x, y; k = pointer_client(&x, &y) ? gc_game_pick((float)x, (float)y, (float[3]){ 0 }) : 0; }
        if (gc_kind_item(k)) qd_start(a.pressed[GC_ACT_EQUIP] ? 1 : 0, (int)g_vx, (int)g_vy, gc_game_dragging(), w);
        else if (g_log) g_log(L"[BetterControls] quick move: no item under the pointer");
    }
    /* use: the game's double click at the pointer (a key in the inventory, then click the door) - two quick
       clicks of our own (one_frame), never while a click, a quick move or another double is going on */
    if (a.pressed[GC_ACT_DOUBLE_CLICK]) {
        if (g_qd.stage == QD_IDLE && !g_one.stage && !g_out[OUT_CLICK].down) {
            g_one.stage = 1; g_one.frames = 0; g_one.kind = 0; g_one.left = 2;
            if (g_log) g_log(L"[BetterControls] use: double click at the pointer");
        } else if (g_log) g_log(L"[BetterControls] use: busy (a click or quick move is going on)");
    }
    static int backDone;                           /* B closed a description, chest or body window itself: no key for this press */
    if (inv && a.pressed[GC_ACT_BACK]) backDone = cards_close() || gc_game_close_loot();
    if (!a.active[GC_ACT_BACK]) backDone = 0;
    if (backDone && a.pressed[GC_ACT_BACK] && g_log) g_log(L"[BetterControls] B closed a description or loot window");
    set_out(OUT_BACK, a.active[GC_ACT_BACK] && !backDone, closeKey >= 0 ? key_scan(closeKey) : SC_ESC);   /* inventory & co close with their own key, a talk with Talk */
    set_out(OUT_USE, 0, 0); set_out(OUT_COMBAT, 0, 0); set_out(OUT_SWITCH, 0, 0); set_out(OUT_SPELL, 0, 0);
    set_out(OUT_INVENTORY, inv && a.active[GC_ACT_INVENTORY], key_scan(GC_BIND_INVENTORY));
    set_out(OUT_JOURNAL, inv && a.active[GC_ACT_JOURNAL], key_scan(GC_BIND_JOURNAL));
    set_out(OUT_PAUSE, inv && a.active[GC_ACT_PAUSE], SC_ESC);
    int world = inv && gc_game_pointer_on_world(), kind = 0;   /* clicking the world past the window: as in Explore */
    if (world && clickPressed && !swallow) {
        int x, y; kind = pointer_client(&x, &y) ? gc_game_pick((float)x, (float)y, (float[3]){ 0 }) : 0;
        interact_press(kind, L"controller");
    }
    /* Use / drag (RT) on an item in a window: a tap is the game's double click (a key: then click the door) */
    one_click(&g_onePad, inv && click && g_qd.stage == QD_IDLE, (int)g_vx, (int)g_vy, kind, a.active[GC_ACT_USE_DRAG] && !world);
    float R[3], U[3];
    if (inv && gc_game_cam_axes(R, U)) {           /* the world keeps going: walk with the left stick */
        gc_cam_relative(R, U, lx, ly, g_world.move);
        g_world.aim[0] = g_world.aim[1] = g_world.aim[2] = 0;
        g_world.run = lx * lx + ly * ly > 0.8f;
        g_world.sprint = a.active[GC_ACT_SPRINT];
        g_world.mouse = 0;
        g_world.keys = crouch_on(mode, btn, &a) ? 0x10u : 0;
        g_world.valid = 1;
    } else {
        g_world.valid = 0;
        if (!g_steam) gc_game_write_pad(g_zero, g_zero, 0, 0);
    }
}
