/*
 * Twin-stick trial (throwaway spike) - Exanima 0.9.5.2 x64, Hearth Loader.
 *
 * Exanima has a twin-stick path for Steam Input: once a frame its input poll calls a pad
 * poller (CALL at +0xAA225 -> +0x22EC60) that fills a camera-relative move vector
 * (+0x5B29F0), aim vector (+0x5B2A00), run (+0x5B2A10) and sprint (+0x5B2A20) bytes.
 * With Steam Input off nothing fills them. We hook that CALL through Hearth, let the
 * original run, then write the controller's sticks there. The game does the rest:
 * walk where the left stick points, face/aim where the right stick points.
 * Mouse buttons are OR-ed into the game's mouse state (+0x49CDD0) for the triggers;
 * other buttons press keys. R3 snaps the camera behind where you're facing (+0x90460).
 */
#include <windows.h>
#include <xinput.h>
#include <math.h>
#include <string.h>
#include "hearth_sdk.h"

#define OWNER L"TwinStickSpike"
#define GAME  L"EX-00602000-F12F27F3"

static HearthLogFn g_log;
static uint8_t *g_exe;
static HearthMenuOpenFn g_menuOpen;
static DWORD (WINAPI *g_getState)(DWORD, XINPUT_STATE *);
static void (*g_next)(void);

static void logw(const wchar_t *fmt, ...)
{
    wchar_t b[400]; va_list a; va_start(a, fmt); _vsnwprintf(b, 399, fmt, a); va_end(a); b[399] = 0;
    if (g_log) g_log(b);
}

#define P(T, off) ((T *)(g_exe + (off)))

static float stick(SHORT v)
{
    float f = v / 32767.0f;
    return f > 1 ? 1 : f < -1 ? -1 : f;
}
/* radial dead zone, rescaled so the edge of the dead zone is 0 */
static void radial(float *x, float *y, float dead)
{
    float m = sqrtf(*x * *x + *y * *y);
    if (m < dead) { *x = *y = 0; return; }
    float s = (m > 1 ? 1 : m);
    s = (s - dead) / (1 - dead) / m;
    *x *= s; *y *= s;
}

/* keys pressed for the other buttons (scan codes) */
typedef struct { WORD btn; WORD scan; int ext; int down; } KeyMap;
static KeyMap g_keys[] = {
    { XINPUT_GAMEPAD_A, 0x12, 0, 0 },              /* E: use / pick up */
    { XINPUT_GAMEPAD_B, 0x39, 0, 0 },              /* Space */
    { XINPUT_GAMEPAD_X, 0x0F, 0, 0 },              /* Tab */
    { XINPUT_GAMEPAD_Y, 0x17, 0, 0 },              /* I: inventory */
    { XINPUT_GAMEPAD_START, 0x01, 0, 0 },          /* Esc */
    { XINPUT_GAMEPAD_BACK, 0x24, 0, 0 },           /* J */
    { XINPUT_GAMEPAD_LEFT_SHOULDER, 0x1D, 0, 0 },  /* Left Ctrl */
    { XINPUT_GAMEPAD_DPAD_UP, 0x10, 0, 0 },        /* Q */
    { XINPUT_GAMEPAD_DPAD_LEFT, 0x4B, 1, 0 },      /* Left arrow */
    { XINPUT_GAMEPAD_DPAD_RIGHT, 0x4D, 1, 0 },     /* Right arrow */
    { XINPUT_GAMEPAD_DPAD_DOWN, 0x30, 0, 0 },      /* B */
};
static void key(KeyMap *k, int down)
{
    if (k->down == down) return;
    INPUT in; memset(&in, 0, sizeof in);
    in.type = INPUT_KEYBOARD; in.ki.wScan = k->scan;
    in.ki.dwFlags = KEYEVENTF_SCANCODE | (k->ext ? KEYEVENTF_EXTENDEDKEY : 0) | (down ? 0 : KEYEVENTF_KEYUP);
    SendInput(1, &in, sizeof in);
    k->down = down;
}
static void release_all(void) { for (unsigned i = 0; i < sizeof g_keys / sizeof g_keys[0]; i++) key(&g_keys[i], 0); }

static int read_pad(XINPUT_STATE *s)
{
    static DWORD slot = 0;
    if (g_getState(slot, s) == ERROR_SUCCESS) return 1;
    for (DWORD i = 0; i < 4; i++) if (g_getState(i, s) == ERROR_SUCCESS) { slot = i; return 1; }
    return 0;
}

static void norm_xz(const float *v, float out[3])
{
    float m = sqrtf(v[0] * v[0] + v[2] * v[2]);
    out[0] = m > 1e-6f ? v[0] / m : 0; out[1] = 0; out[2] = m > 1e-6f ? v[2] / m : 0;
}

static void snap_camera(void)
{
    uint8_t *ch = *P(uint8_t *, 0x4F0830);
    uint8_t *g = *P(uint8_t *, 0x4EFD70);
    uint8_t *nav = g ? *(uint8_t **)(g + 0x48) : NULL;
    if (!ch || !nav) return;
    const float *aim = (const float *)(ch + 0xCB0);
    float t[3] = { -aim[0], 0, -aim[2] };
    if (t[0] * t[0] + t[2] * t[2] < 1e-6f) return;
    ((void (*)(float *, void *))(void *)(g_exe + 0x90460))(t, nav);
}

static void my_poll(void)
{
    g_next();
    static int wasActive, logged;
    XINPUT_STATE s;
    int active = !(g_menuOpen && g_menuOpen()) && read_pad(&s);
    if (!active) { if (wasActive) release_all(); wasActive = 0; return; }
    wasActive = 1;
    const XINPUT_GAMEPAD *p = &s.Gamepad;

    uint8_t *glcam = *P(uint8_t *, 0x4EFC90);
    uint8_t *cam = glcam ? *(uint8_t **)(glcam + 0x1C0) : NULL;
    if (!cam) return;
    float R[3], U[3];
    norm_xz((const float *)(cam + 0x40), R);   /* screen right on the ground */
    norm_xz((const float *)(cam + 0x4C), U);   /* screen up on the ground */

    float lx = stick(p->sThumbLX), ly = stick(p->sThumbLY);
    float rx = stick(p->sThumbRX), ry = stick(p->sThumbRY);
    radial(&lx, &ly, 0.22f); radial(&rx, &ry, 0.24f);

    float *move = P(float, 0x5B29F0), *aim = P(float, 0x5B2A00);
    move[0] = R[0] * lx + U[0] * ly; move[1] = 0; move[2] = R[2] * lx + U[2] * ly;
    aim[0] = R[0] * rx + U[0] * ry;  aim[1] = 0;  aim[2] = R[2] * rx + U[2] * ry;
    *P(uint8_t, 0x5B2A10) = lx * lx + ly * ly > 0.8f;                           /* run when pushed far */
    *P(uint8_t, 0x5B2A20) = (p->wButtons & XINPUT_GAMEPAD_LEFT_THUMB) != 0;     /* L3: sprint */

    uint32_t *mouse = P(uint32_t, 0x49CDD0), *keys = P(uint32_t, 0x49CDC0);
    if (p->bRightTrigger > 60) *mouse |= 1;                                     /* RT: left mouse (attack) */
    if (p->bLeftTrigger > 60) *mouse |= 2;                                      /* LT: right mouse */
    if (p->wButtons & XINPUT_GAMEPAD_RIGHT_SHOULDER) *keys |= 0x20;             /* RB: Shift */

    for (unsigned i = 0; i < sizeof g_keys / sizeof g_keys[0]; i++) key(&g_keys[i], (p->wButtons & g_keys[i].btn) != 0);

    static int r3;
    int r3now = (p->wButtons & XINPUT_GAMEPAD_RIGHT_THUMB) != 0;
    if (r3now && !r3) snap_camera();                                            /* R3: camera behind you */
    r3 = r3now;

    if (!logged++) logw(L"[TwinStick] Controller active: left stick moves, right stick aims.");
}

__declspec(dllexport) void HearthModInitialize(const HearthInitV1 *ctx)
{
    g_log = ctx ? ctx->log : NULL;
    HMODULE hc = GetModuleHandleW(L"HearthCore.dll");
    if (!hc) return;
    HearthGetApiFn ga = (HearthGetApiFn)(void *)GetProcAddress(hc, "HearthGetAddressApi");
    HearthGetApiFn gc = (HearthGetApiFn)(void *)GetProcAddress(hc, "HearthGetCallHookApi");
    const HearthAddressApiV1 *addr = ga ? (const HearthAddressApiV1 *)ga(1) : NULL;
    const HearthCallHookApiV1 *calls = gc ? (const HearthCallHookApiV1 *)gc(1) : NULL;
    g_menuOpen = (HearthMenuOpenFn)(void *)GetProcAddress(hc, "HearthMenuOpen");
    if (!addr || !calls || !addr->Version || wcscmp(addr->Version(), GAME)) { logw(L"[TwinStick] Wrong game version or Hearth - off."); return; }

    HMODULE xi = LoadLibraryW(L"xinput1_4.dll");
    if (!xi) xi = LoadLibraryW(L"xinput1_3.dll");
    if (!xi) xi = LoadLibraryW(L"xinput9_1_0.dll");
    g_getState = xi ? (DWORD (WINAPI *)(DWORD, XINPUT_STATE *))(void *)GetProcAddress(xi, "XInputGetState") : NULL;
    if (!g_getState) { logw(L"[TwinStick] No XInput - off."); return; }

    g_exe = (uint8_t *)GetModuleHandleW(NULL);
    HearthHookResult r; memset(&r, 0, sizeof r); r.size = sizeof r;
    int e = calls->Install(OWNER, g_exe + 0xAA225, g_exe + 0x22EC60, (void *)my_poll, (void **)&g_next, &r);
    if (e) { logw(L"[TwinStick] Hearth refused the pad hook (error %d) - off.", e); return; }
    logw(L"[TwinStick] Ready (trial). Switch the Controller mod off while trying this.");
}
