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
 *
 * This file: the hooks and the frame (tick): timing, mode, reading the pad, who's driving.
 * Each job lives in its own file (shared state and calls are in bcint.h):
 *   menu.c       menus and inventory with the controller      world.c    sticks and buttons in Explore/Combat, the pad poll
 *   reticle.c    the right-stick pointer                       lockon.c   lock-on
 *   interact.c   clicks: one-click opening, talking            quickmove.c quick transfer / equip (and its probe)
 *   stance.c     crouch and combat stance (hold / toggle)      mouse.c    the mouse & keyboard frame
 *   out.c        keys and buttons pressed through SendInput    keymap.c   this mode's keys in the game's key table
 *   source.c     controller or mouse/keyboard driving          pointer.c  the menu pointer and pointer position
 *   cursor.c     hiding the Windows cursor                     hearthnav.c the controller in Hearth's F10 menu
 *   spell.c      spells: pick (D-pad, keys 1-9) and cast       compare.c   a card with what you wear beside an item's description
 */
#include "bcint.h"
#include "camera.h"

GcConfig g_gcCfg = GC_CONFIG_DEFAULTS;
void (*gc_input_draw)(void);
void (*gc_input_poll)(void);

GcNotifyFn g_notify;
GcLogFn g_log;
DWORD (WINAPI *g_xget)(DWORD, XINPUT_STATE *);
HearthMenuOpenFn g_menuOpen;
HearthMenuNavFn g_menuNav;
HearthInputCapturedFn g_captured;
void (*g_nextFrame)(void);
void (*g_nextPoll)(void);
uint32_t g_settingsScan;

GcBindings g_bind, g_bindNext;
volatile LONG g_bindDirty;
GcPadState g_pad;
GcFrameView g_view;
int g_steam, g_paused, g_slot;
LARGE_INTEGER g_freq, g_last;

/* world values for the next pad poll */
GcWorldT g_world;

/* ---- controller ---- */
int read_pad(XINPUT_STATE *s)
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

uint32_t button_bits(const XINPUT_GAMEPAD *p)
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

float axis(SHORT v) { float f = v / 32767.0f; return f > 1 ? 1 : f < -1 ? -1 : f; }

/* ---- the frame ---- */
const float g_zero[3];

/* The controller lets go of the game: keys and buttons up, no movement or aim left in the
   game's pad globals (they'd stay there behind a window that stops the pad poll). */
void stop_driving(uint32_t heldNow)
{
    release_all();
    gc_pad_reset(&g_pad); g_pad.blocked = heldNow;
    g_onePad.was = g_onePad.on = 0;
    g_view.reticle = 0;
    if (!g_steam) gc_game_write_pad(g_zero, g_zero, 0, 0);
}

void log_change(GcMode mode, int hearth, int source, int window)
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

void tick(void)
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
    if (!hearth && hwnd && GetForegroundWindow() == hwnd) { spell_keys(mode); compare_frame(); }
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
        g_kbJab = g_kbOver = 0;                         /* set again by mouse_frame while the keys are held */
        if (!hearth && hwnd && GetForegroundWindow() == hwnd) mouse_frame(mode, dt); else mouse_away(1);
        prevBtn = btn; prevHearth = hearth;
        return;
    }
    mouse_away(0);
    g_view.active = 1;

    GcActions a;
    if (hearth != prevHearth) gc_pad_block_held(&g_pad);
    gc_pad_step(&g_pad, &g_bind, mode, btn, &a);

    if (hearth) {
        g_onePad.was = g_onePad.on = 0;
        for (int i = 0; i < OUT_N; i++) if (i != OUT_HEARTH) set_out(i, 0, 0);
        g_world.valid = 0; g_view.reticle = 0;
        if (!g_steam) gc_game_write_pad(g_zero, g_zero, 0, 0);
        if (g_menuNav && !(g_captured && g_captured()))
            hearth_nav(btn & ~g_pad.blocked, prevBtn & ~g_pad.blocked, lx, ly, dt, !prevHearth);
        prevBtn = btn; prevHearth = hearth;
        return;
    }
    prevBtn = btn; prevHearth = hearth;
    set_out(OUT_HEARTH, a.pressed[GC_ACT_HEARTH_MENU] || (g_out[OUT_HEARTH].down && a.active[GC_ACT_HEARTH_MENU]), g_settingsScan);

    GcTick tk = { dt, mode, hwnd, closeKey, btn, lx, ly, rx, ry, a };
    if (mode == GC_MENU || mode == GC_INVENTORY) { menu_frame(&tk); return; }

    GcWorldFrame wf;
    if (!world_sticks(&tk, &wf)) return;
    reticle_frame(&tk, &wf);

    world_buttons(&tk);
}



void my_frame(void)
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
        if (st != last && (g_view.active || g_view.mode == GC_MENU) && g_log && g_cursorLogs < 200) {
            last = st; g_cursorLogs++;
            g_log(L"[BetterControls] cursor: want %ls, Windows shows %ls; reticle %d, controller mode %d, reticle setting %d, game shape %d",
                  g_hideCursor ? L"hidden" : L"shown", showing ? L"it" : L"none", g_view.reticle, gc_game_controller_mode(),
                  g_gcCfg.reticle, gc_game_cursor_shape());
        }
    }
    /* the pointer Exanima draws itself (gameplay and its windows): gone while the controller drives */
    /* our reticle or pointer stands in - but not while the game's pointer carries an item to use or drag:
       the game draws that item with its pointer, and it's the only sign a key is ready */
    {
        int holding = gc_game_holding();
        static int was = -1, lines;
        if (holding != was && g_log && lines++ < 200) g_log(L"[BetterControls] the game's pointer %ls", holding ? L"holds an item: shown" : L"is empty");
        was = holding;
        gc_game_hide_drawn_pointer(g_view.active && g_view.source == GC_SRC_PAD && !g_view.hearthMenu && !holding);
    }
    /* no game camera follow where it would chase the pointer (camera.h) */
    gc_game_camera_follow_off(gc_camera_follow_off(g_view.source == GC_SRC_PAD, g_view.active, g_view.hearthMenu, g_view.mode));
    if (gc_input_draw) gc_input_draw();
    g_nextFrame();
}

void check_steam(void)
{
    if (g_steam || !gc_game_steam_input()) return;
    g_steam = 1;
    release_all();
    if (g_log) g_log(L"[BetterControls] Steam Input is driving the game - the controller part stays off.");
    if (g_notify) g_notify(L"Steam Input is on for Exanima - switch it off in Steam to use Better Controls", HEARTH_NOTE_BAD);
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
