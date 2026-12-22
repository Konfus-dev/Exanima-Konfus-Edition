/* Better Controls - world.c */
#include "bcint.h"

volatile int g_kbJab, g_kbOver;

void my_poll(void)
{
    static GcStrike strike;
    check_steam();
    if (!g_steam) gc_game_native_pad_off();
    g_nextPoll();                                       /* Steam's path when it's on; nothing otherwise */
    if (g_steam) return;
    if (g_world.valid && g_view.active && !g_view.hearthMenu && g_view.mode != GC_MENU) {
        float aim[3], cur[3];
        memcpy(aim, g_world.aim, 12);
        /* turn toward the stick at most ~500 degrees a second from what we sent last, always the short way:
           the game blends its facing toward what we send, and a blend toward something behind you swings
           whichever way, so what we send never gets far ahead of it */
        if (g_view.mode == GC_COMBAT) {
            float L = sqrtf(aim[0] * aim[0] + aim[2] * aim[2]);   /* the aim point right in front of you */
            if (L > 1e-4f) { aim[0] *= 0.15f / L; aim[2] *= 0.15f / L; }
        }
        static float sent[3]; static DWORD at;
        DWORD now = GetTickCount();
        float dt = at ? (now - at) / 1000.0f : 0; at = now;
        if (dt > 0.1f) dt = 0.1f;
        if (sent[0] * sent[0] + sent[2] * sent[2] > 1e-4f) gc_aim_limit(sent, aim, 9.0f * dt + 0.02f);
        /* and never more than ~60 degrees from where the game has you facing: it won't turn toward an aim
           more than ~120 degrees off (0xC0111), so a big ask would just stall */
        if (gc_game_aim_smooth(cur)) gc_aim_limit(cur, aim, 1.0f);
        memcpy(sent, aim, 12);
        uint32_t sm, sk;
        gc_strike_step(&strike, g_world.slash, g_world.jab, g_world.over, &sm, &sk);
        gc_game_write_pad(g_world.move, aim, g_world.run, g_world.sprint);
        gc_game_or_bits(g_world.keys | sk, g_world.mouse | sm);
    } else {
        gc_game_write_pad(g_zero, g_zero, 0, 0);
        uint32_t sm, sk;                                /* the keyboard's jab / overhead keys (combat) */
        gc_strike_step(&strike, 0, g_kbJab, g_kbOver, &sm, &sk);
        if (sm || sk) gc_game_or_bits(sk, sm);
    }
}

/* crouch / alternate attack: what the game makes of them, on pressing and half a second later (the log) */
void move_log(int crouch, int alt, const wchar_t *dev)
{
    static int was, lines, pending; static DWORD at; static const wchar_t *what;
    int now = crouch | alt << 1, pressed = now & ~was;
    DWORD t = GetTickCount();
    was = now;
    if (!g_log || lines >= 60) return;
    char info[200];
    if (pressed) {
        what = (pressed & 2) ? L"alternate attack" : L"crouch";
        if (gc_game_move_info(info, sizeof info)) { g_log(L"[BetterControls] %ls (%ls): %hs", what, dev, info); lines++; }
        at = t; pending = 1;
    } else if (pending && t - at >= 500) {
        pending = 0;
        if (gc_game_move_info(info, sizeof info)) { g_log(L"[BetterControls] %ls (%ls) +0.5 s, %ls: %hs", what, dev, now ? L"still held" : L"let go", info); lines++; }
    }
}

/* Explore / Combat: the sticks become the game's move (and lock-on aim) values */
int world_sticks(const GcTick *t, GcWorldFrame *wf)
{
    float dt = t->dt;
    GcMode mode = t->mode;
    uint32_t btn = t->btn;
    float lx = t->lx;
    float ly = t->ly;
    float rx = t->rx;
    float ry = t->ry;
    const GcActions a = t->a;
    /* Explore / Combat */
    set_out(OUT_CLICK, 0, 0); set_out(OUT_RCLICK, 0, 0); set_out(OUT_BACK, 0, 0);
    float *R = wf->R, *U = wf->U;
    if (!gc_game_cam_axes(R, U)) { g_world.valid = 0; return 0; }
    {   /* combat: the camera follows where you face, so camera-relative sticks would chase themselves (turn
           -> camera turns -> "right" moves on -> turn again). Hold the camera's directions still while a
           stick is in use; take them fresh once both are let go. */
        static float lr[3], lu[3]; static int latched;
        int using = lx * lx + ly * ly > 0.01f || rx * rx + ry * ry > 0.01f;
        if (mode != GC_COMBAT || !using || !latched) { memcpy(lr, R, 12); memcpy(lu, U, 12); latched = mode == GC_COMBAT && using; }
        if (latched) { memcpy(R, lr, 12); memcpy(U, lu, 12); }
    }
    int orbit = wf->orbit = a.active[GC_ACT_ORBIT];
    gc_cam_relative(R, U, lx, ly, g_world.move);
    if (orbit) {
        g_world.aim[0] = g_world.aim[1] = g_world.aim[2] = 0;
        static float ox;
        ox += rx * 900.0f * dt;
        int ix = (int)ox; ox -= ix;
        if (ix) { INPUT in; memset(&in, 0, sizeof in); in.type = INPUT_MOUSE; in.mi.dx = ix; in.mi.dwFlags = MOUSEEVENTF_MOVE; g_orbitSent = GetTickCount(); SendInput(1, &in, sizeof in); }
    }
    /* The right stick moves a pointer like a mouse (reticle.c); we never aim with the controller, since the
       game fights stick aiming. The one exception is lock-on: you face the target. */
    g_world.aim[0] = g_world.aim[1] = g_world.aim[2] = 0;
    {   /* lock-on: R3 (by default) locks and unlocks, a right-stick flick switches */
        float flick = !g_lock.on ? 0 : rx > 0.75f ? 1.0f : rx < -0.75f ? -1.0f : 0;
        lock_frame(mode, a.pressed[GC_ACT_LOCK_ON], flick, dt);
        float aim[3];
        if (g_lock.on && gc_game_aim_for(g_lock.pos, aim)) memcpy(g_world.aim, aim, 12);
    }
    wf->freePtr = !g_lock.on;
    g_world.run = lx * lx + ly * ly > 0.8f;
    g_world.sprint = a.active[GC_ACT_SPRINT];
    /* slash / jab / overhead: turned into the game's attack inputs once a poll (strike.c, in my_poll) */
    g_world.slash = a.active[GC_ACT_ATTACK];
    g_world.jab = a.active[GC_ACT_ALT_ATTACK];
    g_world.over = a.active[GC_ACT_OVERHEAD];
    int crouch = crouch_on(mode, btn, &a);
    g_world.mouse = a.active[GC_ACT_BLOCK] ? 2u : 0;
    g_world.keys = (crouch ? 0x10u : 0) | (orbit ? 0x100u : 0) | (a.active[GC_ACT_CURSOR_LOOK] ? 0x200u : 0);
    move_log(crouch, g_world.jab, L"controller");
    g_world.valid = 1;
    return 1;
}

/* Explore / Combat: buttons become the game's keys and clicks */
void world_buttons(const GcTick *t)
{
    GcMode mode = t->mode;
    uint32_t btn = t->btn;
    const GcActions a = t->a;
    /* interact: a real left click at the reticle, held as long as the button (tap / double / hold like the mouse).
       In combat the left button attacks, so there it is Exanima's interact key instead. */
    /* Use / drag (RT in Explore) is the same click as A: one press does it (interact.c) */
    static int swallow;                                /* a press that starts while our own click is under way: part of it */
    int explore = mode == GC_EXPLORE;
    int use = a.active[GC_ACT_USE] || (a.active[GC_ACT_USE_DRAG] && explore);
    int pressed = a.pressed[GC_ACT_USE] || (a.pressed[GC_ACT_USE_DRAG] && explore), kind = g_view.reticle ? g_view.useKind : 0;
    if (pressed && explore && one_busy()) swallow = 1;
    if (!use) swallow = 0;
    use = use && !swallow;
    if (pressed && !swallow) interact_press(kind, L"controller");
    one_click(&g_onePad, use && explore, 0, 0, kind, 0);   /* the click stays where it was pressed (reticle.c) */
    if (g_out[OUT_USE].down && (g_out[OUT_USE].sc == (0x8000 | VK_LBUTTON)) != (mode != GC_COMBAT)) set_out(OUT_USE, 0, 0);
    set_out(OUT_USE, use && (mode != GC_COMBAT || g_view.reticle),
            mode == GC_COMBAT ? key_scan(GC_BIND_INTERACT) : 0x8000 | VK_LBUTTON);
    if (g_gcCfg.combatHold) {
        combat_hold(mode, btn);
        set_out(OUT_COMBAT, g_combatPulse > 0, key_scan(GC_BIND_TOGGLE_COMBAT));
        if (g_combatPulse > 0) g_combatPulse--;
    } else set_out(OUT_COMBAT, a.active[GC_ACT_TOGGLE_COMBAT], key_scan(GC_BIND_TOGGLE_COMBAT));
    set_out(OUT_SWITCH, a.active[GC_ACT_SWITCH_EQUIPPED], key_scan(GC_BIND_SWITCH_EQUIP));
    set_out(OUT_INVENTORY, a.active[GC_ACT_INVENTORY], key_scan(GC_BIND_INVENTORY));
    set_out(OUT_JOURNAL, a.active[GC_ACT_JOURNAL], key_scan(GC_BIND_JOURNAL));
    set_out(OUT_PAUSE, a.active[GC_ACT_PAUSE], SC_ESC);
    if (a.pressed[GC_ACT_CAMERA_SNAP]) gc_game_camera_snap();
    spell_buttons(t);
    {   /* zoom: mouse wheel notches to the 3D view (it has the keyboard focus, so the wheel goes to it
           wherever the pointer is): one per press, then repeating while held */
        static GcRepeat zoom;
        int n = gc_repeat_step(&zoom, a.active[GC_ACT_ZOOM_IN] - a.active[GC_ACT_ZOOM_OUT], t->dt);
        RECT rc;
        if (n && t->hwnd && GetClientRect(t->hwnd, &rc)) {
            POINT c = { rc.right / 2, rc.bottom / 2 }; ClientToScreen(t->hwnd, &c);
            PostMessageW(t->hwnd, WM_MOUSEWHEEL, MAKEWPARAM(0, (WORD)(SHORT)(n * WHEEL_DELTA)), MAKELPARAM(c.x, c.y));
        }
    }
}
