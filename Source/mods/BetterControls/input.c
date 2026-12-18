/*
 * Better Controls - the controller each frame.
 *
 * Two Hearth CALL hooks (see docs/reference/exanima-controller-re.md):
 *  - frame hook (0x2699B -> swap wrapper): every drawn frame, on the window thread. Reads
 *    the controller, chooses the mode, turns buttons into actions, drives menus (pointer,
 *    clicks, wheel, Esc) and Hearth's F10 menu, and works out the world values.
 *  - pad-poll hook (0xAA225 -> pad poller): only while the 3D view has the keyboard. Writes
 *    the world values into the game's built-in pad path (move/aim/run/sprint + state bits).
 *    Exanima's own XInput reading (flag 0x4F32F0) is kept off so only this mod reads the pad;
 *    when Steam Input is driving the game (handle 0x5B26A0) this mod steps back.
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
#include "keys.h"
#include "snap.h"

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
       OUT_BACK, OUT_CLICK, OUT_RCLICK, OUT_TALK, OUT_N };
static struct { int down; uint32_t sc; } g_out[OUT_N];
/* keys and mouse buttons we press ourselves: held, or let go less than 0.5 s ago - never "the player used the keyboard/mouse" */
static uint8_t g_ownHeld[256];
static DWORD g_ownUntil[256];
#define SC_ESC 0x01u

static unsigned sc_vk(uint32_t sc)
{
    if (sc & 0x8000) return sc & 0xFF;
    return MapVirtualKeyW((sc & 0xFF) | ((sc & 0x100) ? 0xE000 : 0), MAPVK_VSC_TO_VK_EX) & 0xFF;
}

static void own1(unsigned vk, int down)
{
    g_ownHeld[vk & 0xFF] = (uint8_t)down;
    if (!down) g_ownUntil[vk & 0xFF] = GetTickCount() + 500;
}

static void own(unsigned vk, int down)
{
    static const uint8_t mods[3][3] = { { VK_LCONTROL, VK_RCONTROL, VK_CONTROL }, { VK_LSHIFT, VK_RSHIFT, VK_SHIFT }, { VK_LMENU, VK_RMENU, VK_MENU } };
    for (int i = 0; i < 3; i++)                           /* Ctrl/Shift/Alt also show up as their left/right and plain keys */
        if (vk == mods[i][0] || vk == mods[i][1] || vk == mods[i][2]) { for (int j = 0; j < 3; j++) own1(mods[i][j], down); return; }
    if (vk) own1(vk, down);
}

static int owned(unsigned vk) { return g_ownHeld[vk & 0xFF] || (int)(g_ownUntil[vk & 0xFF] - GetTickCount()) > 0; }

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
    own(sc_vk(sc), down);                                 /* marked before the game or our own checks can see it */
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
    static DWORD lastScan; static int connected = 1;
    DWORD now = GetTickCount();
    if (connected && g_xget(g_slot, s) == ERROR_SUCCESS) return 1;
    connected = 0;
    if (now - lastScan < 1000) return 0;                 /* nothing plugged in: look again once a second (polling an empty slot is slow) */
    lastScan = now;
    for (int i = 0; i < 4; i++) if (g_xget(i, s) == ERROR_SUCCESS) { g_slot = i; connected = 1; return 1; }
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
static int nav_dir(uint32_t now, float lx, float ly)
{
    if ((now >> GC_BTN_DUP) & 1 || ly > 0.5f) return HEARTH_NAV_UP;
    if ((now >> GC_BTN_DDOWN) & 1 || ly < -0.5f) return HEARTH_NAV_DOWN;
    if ((now >> GC_BTN_DLEFT) & 1 || lx < -0.5f) return HEARTH_NAV_LEFT;
    if ((now >> GC_BTN_DRIGHT) & 1 || lx > 0.5f) return HEARTH_NAV_RIGHT;
    return -1;
}

static int g_navLast = -1;
/* now = buttons not held over from before the menu opened; fresh = the menu just opened */
static void hearth_nav(uint32_t now, uint32_t prev, float lx, float ly, float dt, int fresh)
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

/* ---- who's driving: the controller, or the mouse and keyboard ---- */
/* real mouse movement, from raw input: pointer warps (ours, the game's, Wayland bouncing them back) never show up here */
static volatile LONG g_rawMove; static int g_rawOn; static DWORD g_orbitSent;
static POINT g_lastCur; static int g_haveCur; static float g_padIdle;

static int keyboard_used(void)
{
    static uint8_t prev[256];
    int used = 0;
    for (int vk = 8; vk < 255; vk++) {
        int down = (GetAsyncKeyState(vk) & 0x8000) != 0;
        if (down && !prev[vk] && !owned(vk)) used = 1;   /* a new press that isn't one of ours */
        prev[vk] = (uint8_t)down;
    }
    return used;
}

static void track_source(int padUsed, float dt)
{
    POINT p; GetCursorPos(&p);
    int dx = g_haveCur ? p.x - g_lastCur.x : 0, dy = g_haveCur ? p.y - g_lastCur.y : 0;
    g_lastCur = p; g_haveCur = 1;
    g_padIdle = padUsed ? 0 : g_padIdle + dt;
    static int lPrev, rPrev;
    int l = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0, r = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
    int clicked = (l && !lPrev && !owned(VK_LBUTTON)) || (r && !rPrev && !owned(VK_RBUTTON));   /* new presses only, not ours */
    lPrev = l; rPrev = r;
    int keys = keyboard_used();
    if (g_rawOn) { dx = (int)InterlockedExchange(&g_rawMove, 0); dy = 0; if (dx <= 6) dx = 0; }
    else if (g_padIdle < 0.3f && !clicked) dx = dy = 0;   /* the game and we move the pointer too */
    g_view.source = gc_source_step(g_view.source, padUsed, dx, dy, clicked || keys);
}

/* the controller's pointer in menus: ours, drawn by the overlay and handed to the game (no OS cursor warps) */
static float g_vx, g_vy; static int g_virt;
static int g_lastX, g_lastY; static DWORD g_lastAt;   /* where the reticle last put the game's pointer */

static void move_pointer(float dx, float dy)
{
    HWND h = gc_game_hwnd();
    RECT r;
    if (!h || !GetClientRect(h, &r) || r.right < 2 || r.bottom < 2) return;
    if (!g_virt) {                                      /* start where the OS cursor is */
        POINT p;
        if (g_lastAt && GetTickCount() - g_lastAt < 2000) { g_vx = (float)g_lastX; g_vy = (float)g_lastY; }   /* where you were aiming */
        else if (GetCursorPos(&p) && ScreenToClient(h, &p)) { g_vx = (float)p.x; g_vy = (float)p.y; }
        else { g_vx = r.right / 2.0f; g_vy = r.bottom / 2.0f; }
        g_virt = 1;
    }
    g_vx += dx; g_vy += dy;
    if (g_vx < 0) g_vx = 0;
    if (g_vy < 0) g_vy = 0;
    if (g_vx > r.right - 1) g_vx = (float)(r.right - 1);
    if (g_vy > r.bottom - 1) g_vy = (float)(r.bottom - 1);
    g_view.pointer = 1; g_view.px = g_vx; g_view.py = g_vy;
}

/* once a frame: keep the game reading our pointer while it's shown, or give it the OS cursor back */
static int g_lockAim, g_lockAimX, g_lockAimY;
static int g_qdHold, g_qdX, g_qdY;                      /* the pointer, while a quick move runs */
static void qd_start(int kind, int x, int y, int held, int world);
static int g_clickHold, g_clickX, g_clickY;             /* the controller's interact click spot (gameplay) */          /* lock-on with the mouse: the game's pointer sits on the target */
static void virt_sync(void)
{
    static int wrote;
    if (g_qdHold && !g_view.hearthMenu) { gc_game_virtual_pointer(1, g_qdX, g_qdY); wrote = 1; return; }
    if (g_view.pointer && g_view.active && !g_view.hearthMenu) { gc_game_virtual_pointer(1, (int)g_vx, (int)g_vy); wrote = 1; return; }
    if (g_virt) { g_virt = 0; g_view.pointer = 0; }
    if (g_clickHold && !g_view.hearthMenu) {
        gc_game_virtual_pointer(1, g_clickX, g_clickY); wrote = 1;
        g_lastX = g_clickX; g_lastY = g_clickY; g_lastAt = GetTickCount();
        return;
    }
    if (g_lockAim && !g_view.hearthMenu) { gc_game_virtual_pointer(1, g_lockAimX, g_lockAimY); wrote = 1; return; }
    if (wrote) { gc_game_virtual_pointer(0, 0, 0); wrote = 0; }
}

/* ---- the pointer: hidden by answering the window's WM_SETCURSOR ourselves ---- */
static WNDPROC g_prevProc; static HWND g_subWnd;
static volatile int g_hideCursor, g_hand;

static LRESULT CALLBACK cursor_proc(HWND h, UINT msg, WPARAM w, LPARAM l)
{
    if (msg == WM_SETCURSOR && LOWORD(l) == HTCLIENT && g_hideCursor) { SetCursor(NULL); return TRUE; }
    if (msg == WM_INPUT) {
        RAWINPUT ri; UINT sz = sizeof ri;
        if (GetRawInputData((HRAWINPUT)l, RID_INPUT, &ri, &sz, sizeof(RAWINPUTHEADER)) != (UINT)-1 &&
            ri.header.dwType == RIM_TYPEMOUSE && !(ri.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) &&
            GetTickCount() - g_orbitSent > 150)               /* not our own orbit moves */
            InterlockedExchangeAdd(&g_rawMove, labs(ri.data.mouse.lLastX) + labs(ri.data.mouse.lLastY));
    }
    return CallWindowProcW(g_prevProc, h, msg, w, l);
}

static int g_cursorLogs;
static void hide_cursor(int hide)
{
    HWND h = gc_game_hwnd();
    if (h && h != g_subWnd) {                           /* new game window (or the first): hook it */
        g_prevProc = (WNDPROC)SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)cursor_proc);
        g_subWnd = h;
        RAWINPUTDEVICE rid = { 1, 2, 0, h };              /* generic desktop / mouse, while the game has focus */
        g_rawOn = RegisterRawInputDevices(&rid, 1, sizeof rid) != 0;
        if (g_log) g_log(L"[BetterControls] Mouse movement from raw input: %ls", g_rawOn ? L"yes" : L"no (pointer position instead)");
    }
    g_hideCursor = hide;
    gc_game_cursor_look(hide ? 2 : g_hand ? 1 : 0);
}

/* ---- reticle snap: sample the game's own pick around the reticle, steer the aim onto the best hit ---- */
/* ---- reticle snap: settle on the middle of a usable thing, and hold it ----
   The anchor is a world point on one object: a living character's is kept relative to them (it
   follows them), anything else stays put. On a character, aiming off the middle moves the anchor to
   the part under the aim (a limb), which then holds in turn. */
static struct { void *who; uintptr_t cls; int isChar; float p[3]; } g_anc;
static int g_snapHave;                                  /* an anchor is set */
static int g_combatLogs;
static float g_snapLost;                                /* seconds the anchor went unseen */

static int anchor_world(float w[3])
{
    if (!g_snapHave) return 0;
    if (!g_anc.isChar) { memcpy(w, g_anc.p, 12); return 1; }
    if (gc_game_char_kind(g_anc.who, g_anc.cls) != 0x10) return 0;
    float c[3]; gc_game_char_pos(g_anc.who, c);
    for (int k = 0; k < 3; k++) w[k] = c[k] + g_anc.p[k];
    return 1;
}

static void anchor_set(void *who, int kind, const float w[3])
{
    g_anc.who = who; g_anc.cls = gc_game_class_of(who); g_anc.isChar = kind == 0x10;
    if (g_anc.isChar) { float c[3]; gc_game_char_pos(who, c); for (int k = 0; k < 3; k++) g_anc.p[k] = w[k] - c[k]; }
    else memcpy(g_anc.p, w, 12);
    g_snapHave = 1;
}


/* the snap (still, right stick left alone): the pointer settles on the middle of the nearest usable thing
   around where it came to rest. Everything is in screen space around that fixed spot, so it can't chase
   itself; once on a thing it stays until the thing leaves (0.3 s unseen) or you move the stick. */
static float g_restX, g_restY, g_snapR;
static int snap_screen(HWND hwnd, float dt, float *fx, float *fy)
{
    RECT rc;
    if (!GetClientRect(hwnd, &rc) || rc.bottom < 64) return 0;
    float s = rc.bottom / 1080.0f, A[3];
    int ax = 0, ay = 0, haveA = g_snapHave && anchor_world(A) && gc_game_world_to_client(A, &ax, &ay);
    static const float rad[4] = { 30, 70, 120, 180 }; static const int cnt[4] = { 6, 8, 12, 16 };
    GcHit h[48]; int n = 0;
    for (int ring = -2; ring < 4 && n < 48; ring++)
        for (int i = 0; i < (ring < 0 ? 1 : cnt[ring]) && n < 48; i++) {
            float x, y;
            if (ring == -2) { if (!haveA) continue; x = (float)ax; y = (float)ay; }
            else if (ring == -1) { x = g_restX; y = g_restY; }
            else {
                float r = rad[ring] * s;
                if (r > g_snapR) continue;
                float a = 6.2831853f * i / cnt[ring];
                x = g_restX + cosf(a) * r; y = g_restY + sinf(a) * r;
            }
            void *who = NULL;
            int kind = gc_game_pick_who(x, y, h[n].pos, &who);
            if (!kind || !who) continue;
            h[n].kind = kind; h[n].who = who; n++;
        }
    if (haveA) {
        int seen = 0;
        for (int i = 0; i < n && !seen; i++) seen = h[i].who == g_anc.who;
        g_snapLost = seen ? 0 : g_snapLost + dt;
        if (g_snapLost > 0.3f) { g_snapHave = 0; haveA = 0; }
    }
    if (!haveA) {
        GcObject o[48]; void *who[48]; float sx[48], sy[48], on[48];
        int m = gc_snap_group(h, n, o, who, 48);
        for (int i = 0; i < m; i++) {
            int px, py; on[i] = (float)gc_game_world_to_client(o[i].pos, &px, &py); sx[i] = (float)px; sy[i] = (float)py;
        }
        int best = gc_snap_screen_pick(sx, sy, on, m, g_restX, g_restY, g_snapR);
        if (best < 0) return 0;
        anchor_set(who[best], o[best].kind, o[best].pos);
        g_snapLost = 0;
        if (!anchor_world(A) || !gc_game_world_to_client(A, &ax, &ay)) { g_snapHave = 0; return 0; }
    }
    float f = 1.0f - expf(-dt * 14.0f), tx = (float)ax, ty = (float)ay;   /* glide there, then sit exactly on it */
    *fx += (tx - *fx) * f; *fy += (ty - *fy) * f;
    if (fabsf(tx - *fx) < 1.5f && fabsf(ty - *fy) < 1.5f) { *fx = tx; *fy = ty; }
    return 1;
}

/* ---- keyboard & mouse: this mode's keys go into the game's own key table ---- */
static uint16_t g_keyBase[GC_NKEYACT], g_keyNow[GC_NKEYACT];
static int g_keyInit;

static void apply_keys(GcMode m)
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
static uint32_t key_scan(int i)
{
    unsigned vk = g_keyInit ? g_keyNow[i] : (unsigned)gc_game_key(i);
    if (!vk) return 0;
    if (vk <= 6) return 0x8000 | vk;
    UINT sc = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC_EX);
    return (sc & 0xFF) | ((sc & 0xFF00) == 0xE000 ? 0x100u : 0);
}

/* ---- interact: logged, and a double-click on a living character also talks ---- */
static struct { DWORD last; int lastKind; float wait; int check, kind, talkFrames; } g_ia;
static const wchar_t *kind_name(int k)
{
    switch (k) {
    case 0: return L"nothing"; case 1: return L"item"; case 3: return L"lever/part"; case 4: return L"container";
    case 8: return L"body"; case 0x10: return L"character"; case 0x20: return L"door"; default: return L"other";
    }
}

static void interact_press(int kind, const wchar_t *dev)
{
    DWORD now = GetTickCount();
    int dbl = g_ia.last && now - g_ia.last <= GetDoubleClickTime() && kind == g_ia.lastKind;
    if (g_log) g_log(L"[BetterControls] interact (%ls): %ls on %ls (kind 0x%x)", dev, dbl ? L"double" : L"press", kind_name(kind), kind);
    if (dbl) { g_ia.check = 1; g_ia.wait = 0.35f; g_ia.kind = kind; }
    g_ia.last = dbl ? 0 : now; g_ia.lastKind = kind;
}

/* one click opens: a short click on a chest, body, person or item gets the game's double click from us
   (the second click right after yours, on the same spot); a longer press is left alone (drag / move / throw) */
typedef struct { int was, kind; DWORD at; } GcOneTrack;
static struct { int stage, frames, kind, left, retried; DWORD blockUntil; } g_one;
static GcOneTrack g_oneMouse, g_onePad;
static int one_kind(int k) { return k == 1 || k == 4 || k == 8 || k == 0x10; }
static void one_click(GcOneTrack *s, int down, int kind)
{
    DWORD now = GetTickCount();
    if (down && !s->was) { s->at = now; s->kind = kind; }
    if (!down && s->was && !g_one.stage && now - s->at < 300 && one_kind(s->kind)) { g_one.stage = 1; g_one.frames = 0; g_one.kind = s->kind; g_one.left = 1; g_one.retried = 0; }
    s->was = down;
}
static void one_frame(void)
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
static int one_busy(void) { return g_one.stage != 0 || (int)(g_one.blockUntil - GetTickCount()) > 0; }

/* buttons bound to an action in a mode, as pressed right now (ignoring tap/hold/toggle and mode-switch blocking) */
static int held_for(GcMode mode, GcAction act, uint32_t btn)
{
    for (int k = 0; k < GC_NBTN; k++)
        if (g_bind.b[mode][k].action == act && (btn & (1u << k))) return 1;
    return 0;
}
/* crouch: press on/off (the setting's default) or hold */
static int crouch_on(GcMode mode, uint32_t btn, const GcActions *a)
{
    static int latched;
    if (a->pressed[GC_ACT_CROUCH]) latched = !latched;
    return g_gcCfg.crouchToggle ? latched : held_for(mode, GC_ACT_CROUCH, btn);
}
/* combat on a hold (the setting's default): press -> fight, let go -> guard down, through the game's own toggle key.
   The raw button is read in both modes, since the mode switch would otherwise swallow the held button. */
static int g_combatPulse;
static void combat_hold(GcMode mode, uint32_t btn)
{
    static int was;
    if (mode != GC_EXPLORE && mode != GC_COMBAT) { was = 0; return; }
    int held = held_for(GC_EXPLORE, GC_ACT_TOGGLE_COMBAT, btn) || held_for(GC_COMBAT, GC_ACT_TOGGLE_COMBAT, btn);
    if (held != was && !g_combatPulse && held != gc_game_combat()) g_combatPulse = 3;
    was = held;
}

static void interact_frame(float dt)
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

/* ---- pointer placement and the hand ---- */

static int pointer_client(int *x, int *y)
{
    if (g_virt) { *x = (int)g_vx; *y = (int)g_vy; return 1; }
    HWND h = gc_game_hwnd();
    POINT p;
    if (!h || !GetCursorPos(&p) || !ScreenToClient(h, &p)) return 0;
    *x = p.x; *y = p.y;
    return 1;
}

/* ---- lock-on (combat): face a chosen enemy, the camera swinging round behind you ---- */
#define LOCK_RANGE 1500.0f                              /* ~15 m (world units are cm) */
static struct { void *who; uintptr_t cls; float pos[3]; int on; float flickX; } g_lock;

/* living characters around you, from the game's own list */
static int lock_scan(GcLockCand *c, int cap)
{
    void *who[64]; int ag[64];
    int n = gc_game_characters(who, ag, cap < 64 ? cap : 64);
    for (int i = 0; i < n; i++) {
        c[i].who = who[i]; c[i].aggro = ag[i];
        gc_game_char_pos(who[i], c[i].pos);
        float head[3] = { c[i].pos[0], c[i].pos[1] + 100.0f, c[i].pos[2] };
        c[i].onScreen = gc_game_world_to_client(head, &c[i].sx, &c[i].sy);
    }
    return n;
}

static void lock_set(void *who, const char *why)
{
    g_lock.who = who; g_lock.on = who != NULL;
    g_lock.cls = who ? gc_game_class_of(who) : 0;
    if (who) gc_game_char_pos(who, g_lock.pos);
    if (g_log) g_log(L"[BetterControls] lock-on: %hs", why);
}

static int lock_acquire(float maxDist, const char *why)
{
    GcLockCand c[64]; float me[3], f[3];
    int n = lock_scan(c, 64), fighting = 0;
    for (int j = 0; j < n; j++) fighting += c[j].aggro;
    if (g_log) g_log(L"[BetterControls] lock-on: %d alive nearby, %d in combat stance", n, fighting);
    if (!n || !gc_game_player_pos(me) || !gc_game_facing(f)) return 0;
    int i = gc_lock_pick_cone(c, n, me, f, maxDist, 45.0f);   /* roughly in front of you */
    if (i < 0) return 0;
    lock_set(c[i].who, c[i].aggro ? why : "on (nobody fighting you: the nearest)");
    return 1;
}

/* once a frame in combat (either device): keep the target, face it, swing the camera */
static void lock_frame(GcMode mode, int toggle, float flick, float dt)
{
    if (mode != GC_COMBAT) { if (g_lock.on) lock_set(NULL, "off (left combat)"); return; }
    if (toggle) {                                        /* R3: centre the camera behind you; lock on to whoever you face */
        gc_game_camera_snap();
        if (g_lock.on) lock_set(NULL, "off");
        else if (!lock_acquire(LOCK_RANGE, "on")) { if (g_log) g_log(L"[BetterControls] lock-on: nobody in front (camera centred)"); }
    }
    if (!g_lock.on) return;
    int kind = gc_game_char_kind(g_lock.who, g_lock.cls);
    float me[3];
    if (kind != 0x10) {                                  /* fell (or gone): the next one close by, if any */
        lock_set(NULL, kind == 8 ? "target down" : "target gone");
        lock_acquire(800.0f, "on (next target)");
        if (!g_lock.on) return;
    }
    gc_game_char_pos(g_lock.who, g_lock.pos);
    if (!gc_game_player_pos(me)) return;
    float dx = g_lock.pos[0] - me[0], dz = g_lock.pos[2] - me[2], d = sqrtf(dx * dx + dz * dz);
    if (d > LOCK_RANGE * 1.15f) { lock_set(NULL, "off (out of reach)"); return; }
    /* switch: flick the right stick left or right */
    if (flick != 0 && g_lock.flickX == 0) {
        GcLockCand c[64]; int n = lock_scan(c, 64), cx, cy;
        float head[3] = { g_lock.pos[0], g_lock.pos[1] + 100.0f, g_lock.pos[2] };
        if (n && gc_game_world_to_client(head, &cx, &cy)) {
            int i = gc_lock_next(c, n, cx, cy, flick > 0 ? 1 : -1);
            if (i >= 0 && c[i].who != g_lock.who) lock_set(c[i].who, flick > 0 ? "next (right)" : "next (left)");
        }
    }
    g_lock.flickX = flick;
    /* locked on: the camera keeps turning so it points past you at the target (otherwise it's yours) */
    if (d > 1e-3f) {
        float cur[2], want[2] = { -dx / d, -dz / d }, out[2];
        if (gc_game_camera_dir(cur) && gc_cam_turn_step(cur, want, 1.3f * dt, 0.35f, out)) gc_game_camera_turn(out);
    }
    /* the marker */
    float head[3] = { g_lock.pos[0], g_lock.pos[1] + 185.0f, g_lock.pos[2] };
    g_view.lock = gc_game_world_to_client(head, &g_view.lx, &g_view.ly);
}

/* ---- the frame ---- */
static const float g_zero[3];

/* The controller lets go of the game: keys and buttons up, no movement or aim left in the
   game's pad globals (they'd stay there behind a window that stops the pad poll). */
static void stop_driving(uint32_t heldNow)
{
    release_all();
    gc_pad_reset(&g_pad); g_pad.blocked = heldNow;
    g_view.reticle = 0; g_view.snapped = 0; g_view.canUse = 0;
    if (!g_steam) gc_game_write_pad(g_zero, g_zero, 0, 0);
}

static void log_change(GcMode mode, int hearth, int source, int window)
{
    static int last = -1, lines;
    int now = (int)mode | hearth << 4 | source << 5 | window << 8;
    if (now == last || lines >= 300) return;
    last = now; lines++;
    static const wchar_t *mn[] = { L"Explore", L"Combat", L"Menu", L"Inventory" };
    static const wchar_t *wn[] = { L"none", L"menu", L"world" };
    if (g_log) g_log(L"[BetterControls] %ls%ls, %ls driving, game window: %ls", mn[mode], hearth ? L" (Hearth menu)" : L"",
                     source == GC_SRC_PAD ? L"controller" : L"mouse/keyboard", wn[window]);
}

/* the mouse & keyboard drive: the hand over usable things, interact logging and the talk assist */
static void mouse_frame(GcMode mode, float dt)
{
    static int wasDown, lockWas;
    unsigned lk = g_bind.key[GC_COMBAT][GC_KEY_LOCK_ON];
    int lockDown = lk && (GetAsyncKeyState((int)lk) & 0x8000) && !owned(lk);
    lock_frame(mode, lockDown && !lockWas, 0, dt);
    lockWas = lockDown;
    if (g_lock.on) {                                     /* face the target: the game's pointer sits on it */
        float p[3] = { g_lock.pos[0], gc_game_ground_y() + 80.0f, g_lock.pos[2] };
        g_lockAim = gc_game_world_to_client(p, &g_lockAimX, &g_lockAimY);
    }
    int down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) && !owned(VK_LBUTTON), x, y, kind = 0;
    if ((mode == GC_EXPLORE || mode == GC_INVENTORY) && gc_game_pointer_on_world() && pointer_client(&x, &y))
        kind = gc_game_pick((float)x, (float)y, (float[3]){ 0 });
    g_hand = kind != 0;
    if (down && !wasDown && (mode == GC_EXPLORE || mode == GC_INVENTORY) && gc_game_pointer_on_world()) interact_press(kind, L"mouse");
    /* Shift / Ctrl + click (by default) on an item in an inventory window or in the world: quick transfer / equip */
    static int quickKind = -1, qx, qy, qWorld;
    if (mode == GC_INVENTORY && down && !wasDown) {
        unsigned kt = g_bind.key[GC_INVENTORY][GC_KEY_TRANSFER], ke = g_bind.key[GC_INVENTORY][GC_KEY_EQUIP];
        quickKind = ke && (GetAsyncKeyState((int)ke) & 0x8000) ? 1 : kt && (GetAsyncKeyState((int)kt) & 0x8000) ? 0 : -1;
        qWorld = gc_game_pointer_on_world();
        if (quickKind >= 0 && qWorld && kind != 1) quickKind = -1;   /* in the world only items */
        if (!pointer_client(&qx, &qy)) quickKind = -1;
    }
    one_click(&g_oneMouse, down && (mode == GC_EXPLORE || mode == GC_INVENTORY) && quickKind < 0, kind);
    if (!down && wasDown && quickKind >= 0) {             /* on letting go: from where you clicked */
        qd_start(quickKind, qx, qy, gc_game_dragging(), qWorld);
        quickKind = -1;
    }
    wasDown = down;
}

/* ---- quick transfer / equip: a drag the game does itself (its own weight / slot checks) ----
   Press on the item, check the game picked it up, move the game's pointer to the target, let go; if
   the game still holds it (click-to-place), click once more there. */
enum { QD_IDLE, QD_PLACE, QD_PRESS, QD_NUDGE, QD_MOVE, QD_DROP, QD_CLICK2, QD_END };
static struct { int stage, frames, kind, sx, sy, tx, ty, nx, ny, world; } g_qd;   /* kind 0 transfer, 1 equip */

static int qd_target(int kind, int world, int *x, int *y)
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

static void qd_start(int kind, int x, int y, int held, int world)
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
static void qd_frame(float dt)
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
static void probe(GcMode mode)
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

static void tick(void)
{
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    float dt = g_last.QuadPart ? (float)(now.QuadPart - g_last.QuadPart) / (float)g_freq.QuadPart : 0;
    g_last = now;
    if (dt < 0) dt = 0;
    if (dt > 0.1f) dt = 0.1f;
    if (InterlockedExchange(&g_bindDirty, 0)) g_bind = g_bindNext;

    /* where the game is: the same modes for both devices */
    int hearth = (g_menuOpen && g_menuOpen()) || (g_captured && g_captured());
    int closeKey = -1;
    int gwin = gc_game_window(&closeKey);
    GcModeInputs gi = { 0, gwin == GC_WIN_MENU, gc_game_combat(), gwin == GC_WIN_WORLD, !gc_game_in_world() };
    GcMode gameMode = gc_mode_choose(gi);
    apply_keys(gameMode);
    interact_frame(dt);
    int win = hearth ? GC_WIN_MENU : gwin;
    GcModeInputs mi = { hearth, win == GC_WIN_MENU, gi.combat, win == GC_WIN_WORLD, gi.outOfWorld };
    GcMode mode = gc_mode_choose(mi);
    g_view.mode = mode; g_view.hearthMenu = hearth;
    probe(mode);
    if (mode != GC_INVENTORY && g_qd.stage != QD_IDLE && g_qd.stage < QD_NUDGE) g_qd.stage = QD_IDLE;   /* window gone */
    qd_frame(dt);
    one_frame();
    g_view.pointer = 0;                                 /* set again below while the controller steers a menu pointer */
    g_view.lock = 0; g_lockAim = 0; g_clickHold = 0;

    XINPUT_STATE s;
    HWND hwnd = gc_game_hwnd();
    int have = !g_steam && read_pad(&s) && hwnd && GetForegroundWindow() == hwnd;
    uint32_t raw = have ? button_bits(&s.Gamepad) : 0;
    static GcChord chord;
    static uint32_t prevBtn;
    static int prevHearth;
    int toggled;
    uint32_t btn = gc_chord_filter(&chord, raw, dt, &toggled);   /* Back + Start: pause / resume the controller */
    if (toggled) {
        g_paused = !g_paused;
        stop_driving(raw);
        if (g_notify) g_notify(g_paused ? L"Better Controls: controller paused (Back + Start to resume)" : L"Better Controls: controller on", HEARTH_NOTE_INFO);
    }

    float lx = 0, ly = 0, rx = 0, ry = 0;
    if (have) {
        const XINPUT_GAMEPAD *p = &s.Gamepad;
        lx = axis(p->sThumbLX); ly = axis(p->sThumbLY); rx = axis(p->sThumbRX); ry = axis(p->sThumbRY);
        gc_radial(&lx, &ly, g_gcCfg.leftDead);
        gc_radial(&rx, &ry, g_gcCfg.rightDead);
    }
    int was = g_view.source;
    track_source(have && !g_paused && (raw || lx || ly || rx || ry), dt);
    log_change(mode, hearth, g_view.source, win);
    {   /* which game windows are up, when that changes - to find windows we don't know yet */
        static char last[256]; static int lines;
        char now[256];
        gc_game_window_names(now, sizeof now);
        if (strcmp(now, last) && lines < 200) {
            memcpy(last, now, sizeof last); lines++;
            if (g_log) g_log(L"[BetterControls] windows: %hs", now[0] ? now : "-");
        }
    }

    if (!have || g_paused || g_view.source != GC_SRC_PAD) {   /* the mouse & keyboard drive: the controller steps right back */
        if (g_view.active || was == GC_SRC_PAD) stop_driving(raw);
        g_view.active = 0;
        if (!hearth && hwnd && GetForegroundWindow() == hwnd) mouse_frame(mode, dt); else g_hand = 0;
        prevBtn = btn; prevHearth = hearth;
        return;
    }
    g_hand = 0;
    g_view.active = 1;

    GcActions a;
    if (hearth != prevHearth) gc_pad_block_held(&g_pad);
    gc_pad_step(&g_pad, &g_bind, mode, btn, &a);

    if (hearth) {
        for (int i = 0; i < OUT_N; i++) if (i != OUT_HEARTH) set_out(i, 0, 0);
        g_world.valid = 0; g_view.reticle = 0; g_view.snapped = 0; g_view.canUse = 0;
        if (!g_steam) gc_game_write_pad(g_zero, g_zero, 0, 0);
        if (g_menuNav && !(g_captured && g_captured()))
            hearth_nav(btn & ~g_pad.blocked, prevBtn & ~g_pad.blocked, lx, ly, dt, !prevHearth);
        prevBtn = btn; prevHearth = hearth;
        return;
    }
    prevBtn = btn; prevHearth = hearth;
    set_out(OUT_HEARTH, a.pressed[GC_ACT_HEARTH_MENU] || (g_out[OUT_HEARTH].down && a.active[GC_ACT_HEARTH_MENU]), g_settingsScan);

    if (mode == GC_MENU || mode == GC_INVENTORY) {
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
        return;
    }

    /* Explore / Combat */
    set_out(OUT_CLICK, 0, 0); set_out(OUT_RCLICK, 0, 0); set_out(OUT_BACK, 0, 0);
    float R[3], U[3];
    if (!gc_game_cam_axes(R, U)) { g_world.valid = 0; return; }
    {   /* combat: the camera follows where you face, so camera-relative sticks would chase themselves (turn
           -> camera turns -> "right" moves on -> turn again). Hold the camera's directions still while a
           stick is in use; take them fresh once both are let go. */
        static float lr[3], lu[3]; static int latched;
        int using = lx * lx + ly * ly > 0.01f || rx * rx + ry * ry > 0.01f;
        if (mode != GC_COMBAT || !using || !latched) { memcpy(lr, R, 12); memcpy(lu, U, 12); latched = mode == GC_COMBAT && using; }
        if (latched) { memcpy(R, lr, 12); memcpy(U, lu, 12); }
    }
    int orbit = a.active[GC_ACT_ORBIT];
    gc_cam_relative(R, U, lx, ly, g_world.move);
    if (orbit) {
        g_world.aim[0] = g_world.aim[1] = g_world.aim[2] = 0;
        static float ox;
        ox += rx * 900.0f * dt;
        int ix = (int)ox; ox -= ix;
        if (ix) { INPUT in; memset(&in, 0, sizeof in); in.type = INPUT_MOUSE; in.mi.dx = ix; in.mi.dwFlags = MOUSEEVENTF_MOVE; g_orbitSent = GetTickCount(); SendInput(1, &in, sizeof in); }
    }
    static float still;                                 /* seconds since you last walked briskly */
    float m = sqrtf(g_world.move[0] * g_world.move[0] + g_world.move[2] * g_world.move[2]);
    still = m > 0.35f ? 0 : still + dt;
    /* Explore, standing (or orbiting): the right stick moves a free pointer like a mouse, and you keep facing
       where you were. Walking (and in combat): it says where you face, like holding the right mouse button. */
    /* Combat (not locked on): the same free pointer and no controller aim at all - you face the pointer like
       with the mouse, and the game doesn't swing the camera (it does that for controller aim in combat). */
    int freePtr = mode == GC_EXPLORE || (mode == GC_COMBAT && !g_lock.on);   /* Explore: always (user: the game fights stick aiming) */
    if (!orbit && !freePtr) gc_cam_relative(R, U, rx, ry, g_world.aim);
    {   /* the right stick untouched: aim ahead of you, the way you walk (and keep it when you stop) */
        static float last[3];
        if (freePtr) g_world.aim[0] = g_world.aim[1] = g_world.aim[2] = 0;
        else if (orbit || freePtr) { if (!orbit) memcpy(g_world.aim, last, 12); }
        else if (rx * rx + ry * ry > 0.0001f) memcpy(last, g_world.aim, 12);
        else if (m > 0.15f && mode == GC_EXPLORE) {     /* combat: you keep looking where you were */
            g_world.aim[0] = g_world.move[0] / m * 0.6f; g_world.aim[1] = 0; g_world.aim[2] = g_world.move[2] / m * 0.6f;
            memcpy(last, g_world.aim, 12);
        } else memcpy(g_world.aim, last, 12);
    }
    {   /* lock-on: R3 (by default) locks and unlocks, a right-stick flick switches; you face the target */
        float flick = !g_lock.on ? 0 : rx > 0.75f ? 1.0f : rx < -0.75f ? -1.0f : 0;
        lock_frame(mode, a.pressed[GC_ACT_LOCK_ON], flick, dt);
        float aim[3];
        if (g_lock.on && gc_game_aim_for(g_lock.pos, aim)) memcpy(g_world.aim, aim, 12);
    }
    g_world.run = lx * lx + ly * ly > 0.8f;
    g_world.sprint = a.active[GC_ACT_SPRINT];
    g_world.mouse = (a.active[GC_ACT_ATTACK] ? 1u : 0) | (a.active[GC_ACT_BLOCK] ? 2u : 0);
    g_world.keys = (a.active[GC_ACT_ALT_ATTACK] ? 0x80u : 0) | (crouch_on(mode, btn, &a) ? 0x10u : 0) |
                   (orbit ? 0x100u : 0) | (a.active[GC_ACT_CURSOR_LOOK] ? 0x200u : 0);
    g_world.valid = 1;

    /* the reticle: where the game aims; snap onto nearby usable things; gold when something usable is under it */
    int x, y;
    static int warned;
    g_view.reticle = gc_game_reticle(&x, &y);
    if (!g_view.reticle && !gc_game_controller_mode() && !warned) {
        warned = 1;
        if (g_notify) g_notify(L"Better Controls: turn on \"Controller mode\" in Exanima's options so the right stick can aim", HEARTH_NOTE_BAD);
    }
    g_view.snapped = 0;
    if (g_view.reticle) {
        static int wasFree; static float fx, fy, idle;
        RECT rc; int cw = 1920, ch = 1080;
        if (GetClientRect(hwnd, &rc) && rc.right > 1) { cw = rc.right; ch = rc.bottom; }
        if (freePtr && !wasFree) {                      /* the pointer starts where the game's was (or mid-screen) */
            fx = (float)x; fy = (float)y;
            if (x <= 0 || y <= 0 || x >= cw || y >= ch) { fx = cw / 2.0f; fy = ch / 2.0f; } idle = 1; g_snapHave = 0;
            g_restX = fx; g_restY = fy; g_snapR = g_gcCfg.snapRadius * 1.2f * ch / 1080.0f;
        }
        wasFree = freePtr;
        static int wasCombat;
        if (freePtr) {
            float sx = orbit ? 0 : rx, sy = orbit ? 0 : ry;
            if (sx * sx + sy * sy > 0.0004f) {          /* yours to move: no snap while you steer */
                float dx, dy;
                gc_pointer_step(sx, sy, dt, g_gcCfg.pointerSpeed, &dx, &dy);
                fx += dx; fy += dy; idle = 0; g_snapHave = 0;
                g_restX = fx; g_restY = fy; g_snapR = g_gcCfg.snapRadius * 0.5f * ch / 1080.0f;   /* after steering: only what's close */
            } else idle += dt;
            if (fx < 0) fx = 0;
            if (fy < 0) fy = 0;
            if (fx > cw - 1) fx = (float)(cw - 1);
            if (fy > ch - 1) fy = (float)(ch - 1);
            if (mode == GC_COMBAT) {                    /* pinned to the ground near you, not to the screen: the game faces
                                                           you toward the pointer and its combat camera follows you round, so
                                                           a pointer fixed on screen would chase itself in circles */
                static float off[2]; static int have;
                float me[3], f[3];
                if (!wasCombat || !have) {
                    have = gc_game_facing(f);
                    float fl = sqrtf(f[0] * f[0] + f[2] * f[2]);
                    if (have && fl > 1e-4f) { off[0] = f[0] / fl * 220.0f; off[1] = f[2] / fl * 220.0f; } else have = 0;
                }
                if (have && sx * sx + sy * sy > 0.0004f) {
                    float d[3]; gc_cam_relative(R, U, sx, sy, d);
                    off[0] += d[0] * 700.0f * dt; off[1] += d[2] * 700.0f * dt;
                    float L = sqrtf(off[0] * off[0] + off[1] * off[1]);
                    if (L > 700.0f) { off[0] *= 700.0f / L; off[1] *= 700.0f / L; }
                    if (L < 60.0f && L > 1e-3f) { off[0] *= 60.0f / L; off[1] *= 60.0f / L; }
                }
                int px, py;
                if (have && gc_game_player_pos(me)) {
                    float w[3] = { me[0] + off[0], me[1], me[2] + off[1] };
                    if (gc_game_world_to_client(w, &px, &py)) { fx = (float)px; fy = (float)py; }
                }
            }
            if (mode == GC_EXPLORE && still > 0.3f && !orbit && idle > 0.5f && g_gcCfg.snapRadius > 0 && !a.active[GC_ACT_USE]) g_view.snapped = snap_screen(hwnd, dt, &fx, &fy);
            x = (int)fx; y = (int)fy;
        } else g_snapHave = 0;
        g_view.rx = x; g_view.ry = y;
        wasCombat = freePtr && mode == GC_COMBAT;
        if (mode == GC_COMBAT && freePtr && g_log && g_combatLogs < 300) {   /* does facing follow the pointer? */
            static DWORD at; DWORD now = GetTickCount();
            float f[3] = { 0 }, R[3], U[3];
            if (now - at > 300 && (rx * rx + ry * ry > 0.01f || now - at < 1200)) {
                at = now; g_combatLogs++;
                int hf = gc_game_facing(f), hc = gc_game_cam_axes(R, U);
                g_log(L"[BetterControls] combat pointer %d,%d: facing %d, camera right %d", x, y,
                      hf ? (int)(atan2f(f[0], f[2]) * 57.3f) : 999, hc ? (int)(atan2f(R[0], R[2]) * 57.3f) : 999);
            }
        }
        g_view.useKind = gc_game_pick((float)x, (float)y, (float[3]){ 0 });
        g_view.canUse = mode == GC_EXPLORE && (g_view.useKind != 0 || g_view.snapped);
        {   /* the click lands on the reticle through the game's own pointer slot (no OS cursor warp, which
               Wayland can undo). Both taps of a double land on the first tap's spot; a hold drags along. */
            static DWORD lastPress, until; static int cx, cy;
            DWORD now = GetTickCount();
            if (a.pressed[GC_ACT_USE] && (!until || now - lastPress > GetDoubleClickTime())) { cx = x; cy = y; }
            if (a.pressed[GC_ACT_USE]) lastPress = now;
            if (a.active[GC_ACT_USE] && !orbit) {
                if (now - lastPress > 250) { cx = x; cy = y; }
                until = now + GetDoubleClickTime() + 150;
            }
            if (until && now > until) until = 0;
            g_clickHold = until != 0 || mode == GC_EXPLORE || freePtr; g_clickX = until ? cx : x; g_clickY = until ? cy : y;   /* the game's pointer sits on the reticle all along, so it knows what's under it before you press */
        }
        g_view.reticleShown = freePtr && (mode == GC_COMBAT || idle < 3.0f || g_view.canUse || orbit);   /* walking: out of the way */
    } else g_view.canUse = 0;

    /* interact: a real left click at the reticle, held as long as the button (tap / double / hold like the mouse).
       In combat the left button attacks, so there it is Exanima's interact key instead. */
    if (a.pressed[GC_ACT_USE] && !one_busy()) interact_press(g_view.reticle ? g_view.useKind : 0, L"controller");
    one_click(&g_onePad, a.active[GC_ACT_USE] && mode == GC_EXPLORE && !one_busy(), g_view.reticle ? g_view.useKind : 0);
    if (g_out[OUT_USE].down && (g_out[OUT_USE].sc == (0x8000 | VK_LBUTTON)) != (mode != GC_COMBAT)) set_out(OUT_USE, 0, 0);
    set_out(OUT_USE, a.active[GC_ACT_USE] && (mode != GC_COMBAT || g_view.reticle) && (mode == GC_COMBAT || !one_busy() || g_out[OUT_USE].down),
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
}

static void check_steam(void);

static void my_frame(void)
{
    check_steam();
    if (!g_steam) gc_game_native_pad_off();
    if (gc_input_poll) gc_input_poll();
    tick();
    virt_sync();
    /* the pointer hides only while the reticle stands in for it */
    hide_cursor((g_view.active && !g_view.hearthMenu &&
                 (g_view.pointer || ((g_view.mode == GC_EXPLORE || g_view.mode == GC_COMBAT) && g_view.reticle && g_gcCfg.reticle)))
                || (g_view.lock && !g_view.hearthMenu)
                || (g_view.active && g_view.hearthMenu && g_view.source == GC_SRC_PAD));   /* Hearth's highlight is the pointer */
    {   /* the log: whether the pointer is hidden when it should be (and why not) */
        static int last = -1;
        CURSORINFO ci; memset(&ci, 0, sizeof ci); ci.cbSize = sizeof ci;
        int showing = GetCursorInfo(&ci) && (ci.flags & CURSOR_SHOWING) && ci.hCursor;
        int st = g_hideCursor | showing << 1 | g_view.reticle << 2 | gc_game_controller_mode() << 3 |
                 g_gcCfg.reticle << 4 | (gc_game_cursor_shape() + 1) << 5 | (int)g_view.mode << 10 | g_view.pointer << 13;
        if (st != last && g_view.active && g_log && g_cursorLogs < 200) {
            last = st; g_cursorLogs++;
            g_log(L"[BetterControls] cursor: want %ls, Windows shows %ls; reticle %d, controller mode %d, reticle setting %d, game shape %d",
                  g_hideCursor ? L"hidden" : L"shown", showing ? L"it" : L"none", g_view.reticle, gc_game_controller_mode(),
                  g_gcCfg.reticle, gc_game_cursor_shape());
        }
    }
    /* the pointer Exanima draws itself (gameplay and its windows): gone while the controller drives */
    gc_game_hide_drawn_pointer(g_view.active && g_view.source == GC_SRC_PAD && !g_view.hearthMenu);   /* our reticle or pointer stands in */
    gc_game_drawn_pointer_use(g_hand && g_view.source != GC_SRC_PAD);   /* the mouse over something usable */
    if (gc_input_draw) gc_input_draw();
    g_nextFrame();
}

static void check_steam(void)
{
    if (g_steam || !gc_game_steam_input()) return;
    g_steam = 1;
    release_all();
    if (g_log) g_log(L"[BetterControls] Steam Input is driving the game - the controller part stays off.");
    if (g_notify) g_notify(L"Steam Input is on for Exanima - switch it off in Steam to use Better Controls", HEARTH_NOTE_BAD);
}

static void my_poll(void)
{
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
        if (g_view.mode == GC_COMBAT && g_log && g_combatLogs < 300 && aim[0] * aim[0] + aim[2] * aim[2] > 0.01f) {
            static DWORD logAt;
            if (now - logAt > 250) {                    /* what turning does in combat, a few times a second */
                logAt = now; g_combatLogs++;
                float R[3], U[3], f[3] = { 0 };
                int hc = gc_game_cam_axes(R, U), hs = gc_game_aim_smooth(cur), hf = gc_game_facing(f);
                g_log(L"[BetterControls] turn: want %d, send %d, game blend %d, facing %d, camera right %d",
                      (int)(atan2f(g_world.aim[0], g_world.aim[2]) * 57.3f), (int)(atan2f(aim[0], aim[2]) * 57.3f),
                      hs ? (int)(atan2f(cur[0], cur[2]) * 57.3f) : 999, hf ? (int)(atan2f(f[0], f[2]) * 57.3f) : 999,
                      hc ? (int)(atan2f(R[0], R[2]) * 57.3f) : 999);
            }
        }
        gc_game_write_pad(g_world.move, aim, g_world.run, g_world.sprint);
        gc_game_or_bits(g_world.keys, g_world.mouse);
    } else gc_game_write_pad(g_zero, g_zero, 0, 0);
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
    g_settingsVk = settingsVk ? settingsVk : VK_F10;
    g_settingsScan = MapVirtualKeyW(g_settingsVk, MAPVK_VK_TO_VSC);

    HMODULE xi = LoadLibraryW(L"xinput1_4.dll");
    if (!xi) xi = LoadLibraryW(L"xinput1_3.dll");
    if (!xi) xi = LoadLibraryW(L"xinput9_1_0.dll");
    g_xget = xi ? (DWORD (WINAPI *)(DWORD, XINPUT_STATE *))(void *)GetProcAddress(xi, "XInputGetState") : NULL;
    if (!g_xget) { if (log) log(L"[BetterControls] No XInput - off."); return -1; }

    HearthHookResult r; memset(&r, 0, sizeof r); r.size = sizeof r;
    int e = calls->Install(L"BetterControls", exe + GC_RVA_PADPOLL_SITE, exe + GC_RVA_PADPOLL_FN, (void *)my_poll, (void **)&g_nextPoll, &r);
    if (e) { if (log) log(L"[BetterControls] Hearth refused the pad-poll hook (error %d) - off.", e); return -3; }
    memset(&r, 0, sizeof r); r.size = sizeof r;
    e = calls->Install(L"BetterControls", exe + GC_RVA_FRAME_SWAP_SITE, exe + GC_RVA_FRAME_SWAP_FN, (void *)my_frame, (void **)&g_nextFrame, &r);
    if (e) { if (log) log(L"[BetterControls] Hearth refused the frame hook (error %d) - off.", e); return -4; }
    return 0;
}

void gc_input_set_bindings(const GcBindings *b)
{
    g_bindNext = *b;
    InterlockedExchange(&g_bindDirty, 1);
}

const GcFrameView *gc_input_view(void) { return &g_view; }
const GcBindings *gc_input_bindings(void) { return &g_bind; }

unsigned g_settingsVk = VK_F10;
int gc_input_game_key(int i) { return i >= 0 && i < GC_NKEYACT ? (g_keyInit ? g_keyBase[i] : gc_game_key(i)) : 0; }
