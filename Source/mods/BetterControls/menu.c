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
    g_view.reticle = 0; g_view.snapped = 0; g_view.canUse = 0;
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
    if (g_qd.stage == QD_IDLE) {                   /* a quick move owns the left button while it runs */
        if (!g_one.stage) set_out(OUT_CLICK, a.active[GC_ACT_CLICK], 0x8000 | VK_LBUTTON);
        set_out(OUT_RCLICK, a.active[GC_ACT_RIGHT_CLICK], 0x8000 | VK_RBUTTON);
    }
    if (inv && (a.pressed[GC_ACT_TRANSFER] || a.pressed[GC_ACT_EQUIP]) && !g_out[OUT_CLICK].down)
    {
        int w = gc_game_pointer_on_world(), k = 1;
        if (w) { int x, y; k = pointer_client(&x, &y) ? gc_game_pick((float)x, (float)y, (float[3]){ 0 }) : 0; }
        if (k == 1) qd_start(a.pressed[GC_ACT_EQUIP] ? 1 : 0, (int)g_vx, (int)g_vy, gc_game_dragging(), w);
        else if (g_log) g_log(L"[BetterControls] quick move: no item under the pointer");
    }
    static int backDone;                           /* B closed a chest/body window itself: no key for this press */
    if (inv && a.pressed[GC_ACT_BACK]) backDone = gc_game_close_loot();
    if (!a.active[GC_ACT_BACK]) backDone = 0;
    if (backDone && a.pressed[GC_ACT_BACK] && g_log) g_log(L"[BetterControls] B closed a loot window");
    set_out(OUT_BACK, a.active[GC_ACT_BACK] && !backDone, inv && closeKey >= 0 ? key_scan(closeKey) : SC_ESC);   /* inventory & co close with their own key */
    set_out(OUT_USE, 0, 0); set_out(OUT_COMBAT, 0, 0); set_out(OUT_SWITCH, 0, 0);
    set_out(OUT_INVENTORY, inv && a.active[GC_ACT_INVENTORY], key_scan(GC_BIND_INVENTORY));
    set_out(OUT_JOURNAL, inv && a.active[GC_ACT_JOURNAL], key_scan(GC_BIND_JOURNAL));
    set_out(OUT_PAUSE, inv && a.active[GC_ACT_PAUSE], SC_ESC);
    static int worldKind;
    if (inv && a.pressed[GC_ACT_CLICK] && gc_game_pointer_on_world()) {   /* clicking the world past the window */
        int x, y; worldKind = pointer_client(&x, &y) ? gc_game_pick((float)x, (float)y, (float[3]){ 0 }) : 0;
        interact_press(worldKind, L"controller");
    } else if (a.pressed[GC_ACT_CLICK]) worldKind = 0;
    one_click(&g_onePad, inv && a.active[GC_ACT_CLICK], worldKind);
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
