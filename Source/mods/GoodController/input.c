/*
 * Good Controller - the controller each frame.
 *
 * Two Hearth CALL hooks (see docs/reference/exanima-controller-re.md):
 *  - frame hook (0x2699B -> swap wrapper): every drawn frame, on the window thread. Reads
 *    the controller, chooses the mode, turns buttons into actions, drives menus (pointer,
 *    clicks, wheel, Esc) and Hearth's F10 menu, and works out the world values.
 *  - pad-poll hook (0xAA225 -> pad poller): only while the 3D view has the keyboard. Writes
 *    the world values into the game's built-in pad path (move/aim/run/sprint + state bits).
 *    Before calling the original it fills the pad globals with a sentinel; if the original
 *    changed them, Steam Input is feeding the game and this mod steps back.
 */
#include <math.h>
#include <string.h>
#include <xinput.h>
#include "input.h"
#include "game.h"
#include "gameaddr.h"
#include "config.h"
#include "pad.h"
#include "sticks.h"

GcConfig g_gcCfg = GC_CONFIG_DEFAULTS;
void (*gc_input_draw)(void);
void (*gc_input_poll)(void);

static GcNotifyFn g_notify;
static GcLogFn g_log;
static DWORD (WINAPI *g_xget)(DWORD, XINPUT_STATE *);
static HearthMenuOpenFn g_menuOpen;
static HearthMenuNavFn g_menuNav;
static HearthInputCapturedFn g_captured;
static void (*g_nextFrame)(void);
static void (*g_nextPoll)(void);
static uint32_t g_settingsScan;

static GcBindings g_bind, g_bindNext;
static volatile LONG g_bindDirty;
static GcPadState g_pad;
static GcFrameView g_view;
static int g_steam, g_paused, g_slot;
static LARGE_INTEGER g_freq, g_last;

/* world values for the next pad poll */
static struct { int valid; float move[3], aim[3]; int run, sprint; uint32_t keys, mouse; } g_world;

/* ---- outputs held down through SendInput ---- */
enum { OUT_USE, OUT_COMBAT, OUT_SWITCH, OUT_INVENTORY, OUT_JOURNAL, OUT_PAUSE, OUT_HEARTH,
       OUT_BACK, OUT_CLICK, OUT_RCLICK, OUT_N };
static struct { int down; uint32_t sc; } g_out[OUT_N];
#define SC_ESC 0x01u

static void send_scan(uint32_t sc, int down)
{
    INPUT in; memset(&in, 0, sizeof in);
    if (sc & 0x8000) {                                   /* a mouse button binding: 0x8000 | VK */
        static const DWORD dn[] = { 0, MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_RIGHTDOWN, 0, MOUSEEVENTF_MIDDLEDOWN, MOUSEEVENTF_XDOWN, MOUSEEVENTF_XDOWN };
        static const DWORD up[] = { 0, MOUSEEVENTF_LEFTUP, MOUSEEVENTF_RIGHTUP, 0, MOUSEEVENTF_MIDDLEUP, MOUSEEVENTF_XUP, MOUSEEVENTF_XUP };
        unsigned vk = sc & 0x3FFF;
        if (vk >= 7 || !dn[vk]) return;
        in.type = INPUT_MOUSE;
        in.mi.dwFlags = down ? dn[vk] : up[vk];
        if (vk >= 5) in.mi.mouseData = vk == 5 ? XBUTTON1 : XBUTTON2;
    } else {
        if (!(sc & 0xFF)) return;
        in.type = INPUT_KEYBOARD;
        in.ki.wScan = (WORD)(sc & 0xFF);
        in.ki.dwFlags = KEYEVENTF_SCANCODE | ((sc & 0x100) ? KEYEVENTF_EXTENDEDKEY : 0) | (down ? 0 : KEYEVENTF_KEYUP);
    }
    SendInput(1, &in, sizeof in);
}

static void set_out(int i, int want, uint32_t sc)
{
    if (want && !g_out[i].down && sc) { send_scan(sc, 1); g_out[i].down = 1; g_out[i].sc = sc; }
    else if (!want && g_out[i].down) { send_scan(g_out[i].sc, 0); g_out[i].down = 0; }
}

static void release_all(void)
{
    for (int i = 0; i < OUT_N; i++) set_out(i, 0, 0);
    g_world.valid = 0;
}

/* ---- controller ---- */
static int read_pad(XINPUT_STATE *s)
{
    if (g_xget(g_slot, s) == ERROR_SUCCESS) return 1;
    for (int i = 0; i < 4; i++) if (g_xget(i, s) == ERROR_SUCCESS) { g_slot = i; return 1; }
    return 0;
}

static uint32_t button_bits(const XINPUT_GAMEPAD *p)
{
    static const struct { WORD x; GcButton b; } m[] = {
        { XINPUT_GAMEPAD_A, GC_BTN_A }, { XINPUT_GAMEPAD_B, GC_BTN_B }, { XINPUT_GAMEPAD_X, GC_BTN_X },
        { XINPUT_GAMEPAD_Y, GC_BTN_Y }, { XINPUT_GAMEPAD_LEFT_SHOULDER, GC_BTN_LB },
        { XINPUT_GAMEPAD_RIGHT_SHOULDER, GC_BTN_RB }, { XINPUT_GAMEPAD_LEFT_THUMB, GC_BTN_L3 },
        { XINPUT_GAMEPAD_RIGHT_THUMB, GC_BTN_R3 }, { XINPUT_GAMEPAD_START, GC_BTN_START },
        { XINPUT_GAMEPAD_BACK, GC_BTN_BACK }, { XINPUT_GAMEPAD_DPAD_UP, GC_BTN_DUP },
        { XINPUT_GAMEPAD_DPAD_DOWN, GC_BTN_DDOWN }, { XINPUT_GAMEPAD_DPAD_LEFT, GC_BTN_DLEFT },
        { XINPUT_GAMEPAD_DPAD_RIGHT, GC_BTN_DRIGHT } };
    uint32_t b = 0;
    for (unsigned i = 0; i < sizeof m / sizeof m[0]; i++) if (p->wButtons & m[i].x) b |= 1u << m[i].b;
    if (p->bLeftTrigger > 60) b |= 1u << GC_BTN_LT;
    if (p->bRightTrigger > 60) b |= 1u << GC_BTN_RT;
    return b;
}

static float axis(SHORT v) { float f = v / 32767.0f; return f > 1 ? 1 : f < -1 ? -1 : f; }

/* ---- Hearth's F10 menu: its own controller navigation ---- */
static void hearth_nav(uint32_t now, uint32_t prev, float lx, float ly, float dt)
{
    static int lastDir = -1; static float wait;
    int dir = -1;
    if ((now >> GC_BTN_DUP) & 1 || ly > 0.5f) dir = HEARTH_NAV_UP;
    else if ((now >> GC_BTN_DDOWN) & 1 || ly < -0.5f) dir = HEARTH_NAV_DOWN;
    else if ((now >> GC_BTN_DLEFT) & 1 || lx < -0.5f) dir = HEARTH_NAV_LEFT;
    else if ((now >> GC_BTN_DRIGHT) & 1 || lx > 0.5f) dir = HEARTH_NAV_RIGHT;
    if (dir != lastDir) { if (dir >= 0) g_menuNav(dir); wait = 0.35f; }
    else if (dir >= 0 && (wait -= dt) <= 0) { g_menuNav(dir); wait = 0.12f; }
    lastDir = dir;
    uint32_t edge = now & ~prev;
    if (edge & (1u << GC_BTN_A)) g_menuNav(HEARTH_NAV_OK);
    if (edge & (1u << GC_BTN_B)) g_menuNav(HEARTH_NAV_BACK);
    if (edge & (1u << GC_BTN_LB)) g_menuNav(HEARTH_NAV_TAB_PREV);
    if (edge & (1u << GC_BTN_RB)) g_menuNav(HEARTH_NAV_TAB_NEXT);
    set_out(OUT_HEARTH, (now & ((1u << GC_BTN_START) | (1u << GC_BTN_BACK))) != 0, g_settingsScan);   /* Start/Back close it */
}

/* ---- mouse: who's driving ---- */
static POINT g_lastCur; static int g_haveCur; static float g_padIdle;

static void track_source(int padUsed, float dt)
{
    POINT p; GetCursorPos(&p);
    int dx = g_haveCur ? p.x - g_lastCur.x : 0, dy = g_haveCur ? p.y - g_lastCur.y : 0;
    g_lastCur = p; g_haveCur = 1;
    g_padIdle = padUsed ? 0 : g_padIdle + dt;
    int clicked = (!g_out[OUT_CLICK].down && (GetAsyncKeyState(VK_LBUTTON) & 0x8000)) ||
                  (!g_out[OUT_RCLICK].down && (GetAsyncKeyState(VK_RBUTTON) & 0x8000));
    if (g_padIdle < 0.3f && !clicked) dx = dy = 0;   /* the game and we move the pointer too */
    g_view.source = gc_source_step(g_view.source, padUsed, dx, dy, clicked);
}

static void move_pointer(float dx, float dy)
{
    static float fx, fy;
    fx += dx; fy += dy;
    int ix = (int)fx, iy = (int)fy;
    if (!ix && !iy) return;
    fx -= ix; fy -= iy;
    HWND h = gc_game_hwnd();
    RECT r; POINT p, tl = { 0, 0 };
    if (!h || !GetClientRect(h, &r) || !GetCursorPos(&p)) return;
    ClientToScreen(h, &tl);
    p.x += ix; p.y += iy;
    if (p.x < tl.x) p.x = tl.x;
    if (p.y < tl.y) p.y = tl.y;
    if (p.x > tl.x + r.right - 1) p.x = tl.x + r.right - 1;
    if (p.y > tl.y + r.bottom - 1) p.y = tl.y + r.bottom - 1;
    SetCursorPos(p.x, p.y);
    g_lastCur = p;
}

/* ---- reticle snap: sample the game's own pick around the reticle, steer the aim onto the best hit ---- */
static void snap(HWND hwnd)
{
    float pos[3]; RECT rc;
    if (!gc_game_player_pos(pos) || !GetClientRect(hwnd, &rc) || rc.bottom < 64) return;
    float L = sqrtf(g_world.aim[0] * g_world.aim[0] + g_world.aim[2] * g_world.aim[2]);
    float k = 50.0f + 250.0f * L;
    float aimPt[3] = { pos[0] + g_world.aim[0] / (L > 1e-6f ? L : 1) * k, pos[1], pos[2] + g_world.aim[2] / (L > 1e-6f ? L : 1) * k };
    float s = rc.bottom / 1080.0f, r[2] = { 45 * s, 90 * s };
    GcObject o[17]; int n = 0;
    for (int ring = -1; ring < 2 && n < 17; ring++)
        for (int i = 0; i < (ring < 0 ? 1 : 8); i++) {
            float a = 6.2831853f * i / 8, x = g_view.rx + (ring < 0 ? 0 : cosf(a) * r[ring]), y = g_view.ry + (ring < 0 ? 0 : sinf(a) * r[ring]);
            float hit[3]; int kind = gc_game_pick(x, y, hit);
            if (!kind) continue;
            int dup = 0;
            for (int j = 0; j < n && !dup; j++) dup = fabsf(o[j].pos[0] - hit[0]) + fabsf(o[j].pos[2] - hit[2]) < 5;
            if (dup) continue;
            memcpy(o[n].pos, hit, 12); o[n].kind = kind; n++;
        }
    int best = gc_snap_pick(o, n, aimPt, pos, g_gcCfg.snapRadius);
    float aim[3];
    if (best >= 0 && gc_game_aim_for(o[best].pos, aim)) { memcpy(g_world.aim, aim, 12); g_view.snapped = 1; }
}

/* ---- the frame ---- */
static void tick(void)
{
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    float dt = g_last.QuadPart ? (float)(now.QuadPart - g_last.QuadPart) / (float)g_freq.QuadPart : 0;
    g_last = now;
    if (dt < 0) dt = 0;
    if (dt > 0.1f) dt = 0.1f;
    if (InterlockedExchange(&g_bindDirty, 0)) g_bind = g_bindNext;

    XINPUT_STATE s;
    HWND hwnd = gc_game_hwnd();
    int have = !g_steam && read_pad(&s) && hwnd && GetForegroundWindow() == hwnd;
    uint32_t btn = have ? button_bits(&s.Gamepad) : 0;

    /* Back + Start together: pause / resume the controller */
    static int chord;
    const uint32_t CH = (1u << GC_BTN_BACK) | (1u << GC_BTN_START);
    if ((btn & CH) == CH && !chord) {
        g_paused = !g_paused;
        release_all(); gc_pad_reset(&g_pad); g_pad.blocked = btn;
        if (g_notify) g_notify(g_paused ? L"Good Controller paused (Back + Start to resume)" : L"Good Controller on", HEARTH_NOTE_INFO);
    }
    chord = (btn & CH) == CH;

    if (!have || g_paused) {
        if (g_view.active) { release_all(); gc_pad_reset(&g_pad); }
        g_view.active = 0; g_view.reticle = 0; g_view.snapped = 0;
        return;
    }
    g_view.active = 1;

    const XINPUT_GAMEPAD *p = &s.Gamepad;
    float lx = axis(p->sThumbLX), ly = axis(p->sThumbLY), rx = axis(p->sThumbRX), ry = axis(p->sThumbRY);
    gc_radial(&lx, &ly, g_gcCfg.leftDead);
    gc_radial(&rx, &ry, g_gcCfg.rightDead);
    int padUsed = btn || lx || ly || rx || ry;
    track_source(padUsed, dt);

    static uint32_t prevBtn;
    int hearth = (g_menuOpen && g_menuOpen()) || (g_captured && g_captured());
    g_view.hearthMenu = hearth;
    GcModeInputs mi = { hearth, !hearth && gc_game_window_open(), gc_game_combat() };
    GcMode mode = gc_mode_choose(mi);
    g_view.mode = mode;
    GcActions a;
    gc_pad_step(&g_pad, &g_bind, mode, btn, &a);

    if (hearth) {
        for (int i = 0; i < OUT_N; i++) if (i != OUT_HEARTH) set_out(i, 0, 0);
        g_world.valid = 0; g_view.reticle = 0; g_view.snapped = 0;
        if (g_menuNav && !(g_captured && g_captured())) hearth_nav(btn, prevBtn, lx, ly, dt);
        prevBtn = btn;
        return;
    }
    prevBtn = btn;
    set_out(OUT_HEARTH, a.pressed[GC_ACT_HEARTH_MENU] || (g_out[OUT_HEARTH].down && a.active[GC_ACT_HEARTH_MENU]), g_settingsScan);

    if (mode == GC_MENU) {
        g_world.valid = 0; g_view.reticle = 0; g_view.snapped = 0;
        for (int i = OUT_USE; i <= OUT_PAUSE; i++) set_out(i, 0, 0);
        float dx, dy; static float wheel;
        gc_pointer_step(lx, ly, dt, g_gcCfg.pointerSpeed, &dx, &dy);
        move_pointer(dx, dy);
        int n = gc_scroll_step(ry, dt, &wheel);
        if (n && hwnd) {
            POINT c; GetCursorPos(&c);
            PostMessageW(hwnd, WM_MOUSEWHEEL, MAKEWPARAM(0, (WORD)(SHORT)(n * WHEEL_DELTA)), MAKELPARAM(c.x, c.y));
        }
        set_out(OUT_CLICK, a.active[GC_ACT_CLICK], 0x8000 | VK_LBUTTON);
        set_out(OUT_RCLICK, a.active[GC_ACT_RIGHT_CLICK], 0x8000 | VK_RBUTTON);
        set_out(OUT_BACK, a.active[GC_ACT_BACK], SC_ESC);
        return;
    }

    /* Explore / Combat */
    set_out(OUT_CLICK, 0, 0); set_out(OUT_RCLICK, 0, 0); set_out(OUT_BACK, 0, 0);
    float R[3], U[3];
    if (!gc_game_cam_axes(R, U)) { g_world.valid = 0; return; }
    int orbit = a.active[GC_ACT_ORBIT];
    gc_cam_relative(R, U, lx, ly, g_world.move);
    if (orbit) {
        g_world.aim[0] = g_world.aim[1] = g_world.aim[2] = 0;
        static float ox;
        ox += rx * 900.0f * dt;
        int ix = (int)ox; ox -= ix;
        if (ix) { INPUT in; memset(&in, 0, sizeof in); in.type = INPUT_MOUSE; in.mi.dx = ix; in.mi.dwFlags = MOUSEEVENTF_MOVE; SendInput(1, &in, sizeof in); }
    } else gc_cam_relative(R, U, rx, ry, g_world.aim);
    g_world.run = lx * lx + ly * ly > 0.8f;
    g_world.sprint = a.active[GC_ACT_SPRINT];
    g_world.mouse = (a.active[GC_ACT_ATTACK] ? 1u : 0) | (a.active[GC_ACT_BLOCK] ? 2u : 0);
    g_world.keys = (a.active[GC_ACT_ALT_ATTACK] ? 0x80u : 0) | (a.active[GC_ACT_CROUCH] ? 0x10u : 0) |
                   (orbit ? 0x100u : 0) | (a.active[GC_ACT_CURSOR_LOOK] ? 0x200u : 0);
    g_world.valid = 1;

    set_out(OUT_USE, a.active[GC_ACT_USE], gc_game_bind_scan(GC_BIND_INTERACT));
    set_out(OUT_COMBAT, a.active[GC_ACT_TOGGLE_COMBAT], gc_game_bind_scan(GC_BIND_TOGGLE_COMBAT));
    set_out(OUT_SWITCH, a.active[GC_ACT_SWITCH_EQUIPPED], gc_game_bind_scan(GC_BIND_SWITCH_EQUIP));
    set_out(OUT_INVENTORY, a.active[GC_ACT_INVENTORY], gc_game_bind_scan(GC_BIND_INVENTORY));
    set_out(OUT_JOURNAL, a.active[GC_ACT_JOURNAL], gc_game_bind_scan(GC_BIND_JOURNAL));
    set_out(OUT_PAUSE, a.active[GC_ACT_PAUSE], SC_ESC);
    if (a.pressed[GC_ACT_CAMERA_SNAP]) gc_game_camera_snap();

    int x, y;
    g_view.reticle = g_view.source == GC_SRC_PAD && gc_game_reticle(&x, &y);
    if (g_view.reticle) { g_view.rx = x; g_view.ry = y; }
    g_view.snapped = 0;
    if (mode == GC_EXPLORE && !orbit && (rx || ry) && g_view.reticle && g_gcCfg.snapRadius > 0) snap(hwnd);
}

static void my_frame(void)
{
    static int hidden;
    if (gc_input_poll) gc_input_poll();
    tick();
    int hide = g_view.active && !g_view.hearthMenu && g_view.mode != GC_MENU && g_view.source == GC_SRC_PAD;
    if (hide) gc_game_cursor_hidden(1);
    else if (hidden) gc_game_cursor_hidden(0);
    hidden = hide;
    if (gc_input_draw) gc_input_draw();
    g_nextFrame();
}

static void my_poll(void)
{
    float *m = gc_game_move_vec(), *aim = gc_game_aim_vec();
    if (!g_steam) gc_sentinel_fill(m, aim);
    g_nextPoll();
    if (g_steam) return;
    if (gc_steam_wrote(m, aim)) {
        g_steam = 1;
        release_all();
        if (g_notify) g_notify(L"Steam Input is on for Exanima - switch it off in Steam to use Good Controller", HEARTH_NOTE_BAD);
        return;
    }
    static const float zero[3];
    if (g_world.valid && g_view.active && !g_view.hearthMenu && g_view.mode != GC_MENU) {
        gc_game_write_pad(g_world.move, g_world.aim, g_world.run, g_world.sprint);
        gc_game_or_bits(g_world.keys, g_world.mouse);
    } else gc_game_write_pad(zero, zero, 0, 0);
}

int gc_input_start(uint8_t *exe, HMODULE hc, const HearthCallHookApiV1 *calls,
                   GcNotifyFn notify, GcLogFn log, unsigned settingsVk)
{
    g_notify = notify; g_log = log;
    gc_game_init(exe);
    QueryPerformanceFrequency(&g_freq);
    g_menuOpen = (HearthMenuOpenFn)(void *)GetProcAddress(hc, "HearthMenuOpen");
    g_menuNav = (HearthMenuNavFn)(void *)GetProcAddress(hc, "HearthMenuNav");
    g_captured = (HearthInputCapturedFn)(void *)GetProcAddress(hc, "HearthInputCaptured");
    g_settingsScan = MapVirtualKeyW(settingsVk ? settingsVk : VK_F10, MAPVK_VK_TO_VSC);

    HMODULE xi = LoadLibraryW(L"xinput1_4.dll");
    if (!xi) xi = LoadLibraryW(L"xinput1_3.dll");
    if (!xi) xi = LoadLibraryW(L"xinput9_1_0.dll");
    g_xget = xi ? (DWORD (WINAPI *)(DWORD, XINPUT_STATE *))(void *)GetProcAddress(xi, "XInputGetState") : NULL;
    if (!g_xget) { if (log) log(L"[GoodController] No XInput - off."); return -1; }

    HearthHookResult r; memset(&r, 0, sizeof r); r.size = sizeof r;
    int e = calls->Install(L"GoodController", exe + GC_RVA_PADPOLL_SITE, exe + GC_RVA_PADPOLL_FN, (void *)my_poll, (void **)&g_nextPoll, &r);
    if (e) { if (log) log(L"[GoodController] Hearth refused the pad-poll hook (error %d) - off.", e); return -3; }
    memset(&r, 0, sizeof r); r.size = sizeof r;
    e = calls->Install(L"GoodController", exe + GC_RVA_FRAME_SWAP_SITE, exe + GC_RVA_FRAME_SWAP_FN, (void *)my_frame, (void **)&g_nextFrame, &r);
    if (e) { if (log) log(L"[GoodController] Hearth refused the frame hook (error %d) - off.", e); return -4; }
    return 0;
}

void gc_input_set_bindings(const GcBindings *b)
{
    g_bindNext = *b;
    InterlockedExchange(&g_bindDirty, 1);
}

const GcFrameView *gc_input_view(void) { return &g_view; }
const GcBindings *gc_input_bindings(void) { return &g_bind; }
