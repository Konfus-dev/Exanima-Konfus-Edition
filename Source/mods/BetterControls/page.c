/* Better Controls - the F10 settings page and the "Buttons" tab for rebinding
 * (usable with the controller through Hearth's menu navigation, or the mouse). */
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "page.h"
#include "bindfile.h"
#include "config.h"
#include "input.h"
#include "keys.h"
#include "gameaddr.h"

int gc_save_bindings(const GcBindings *b);   /* host.c */

enum { S_BAR, S_RETICLE, S_LDEAD, S_RDEAD, S_PTR, S_SNAP, S_RESET, S_N };
static const HearthSettingV1 k_set[S_N] = {
    { sizeof(HearthSettingV1), HEARTH_BOOL, L"ControlsBar", L"Controls bar", NULL,
      L"A strip at the top showing the controller's buttons and what they do now.", L"section:Screen", 1, 0, 1, 1 },
    { sizeof(HearthSettingV1), HEARTH_BOOL, L"Reticle", L"Reticle", NULL,
      L"A small ring where you aim, instead of the mouse pointer.", NULL, 1, 0, 1, 1 },
    { sizeof(HearthSettingV1), HEARTH_FLOAT, L"LeftDeadZone", L"Left stick dead zone", NULL,
      L"How far the left stick moves before it counts.", L"section:Sticks", 0.22, 0, 0.6, 0.01 },
    { sizeof(HearthSettingV1), HEARTH_FLOAT, L"RightDeadZone", L"Right stick dead zone", NULL,
      L"How far the right stick moves before it counts.", NULL, 0.24, 0, 0.6, 0.01 },
    { sizeof(HearthSettingV1), HEARTH_FLOAT, L"PointerSpeed", L"Menu pointer speed", NULL,
      L"How fast the left stick moves the pointer in menus (pixels a second at full push).", NULL, 1400, 200, 4000, 50 },
    { sizeof(HearthSettingV1), HEARTH_FLOAT, L"SnapDistance", L"Reticle snap distance", NULL,
      L"How close to your aim a usable thing must be for the reticle to snap onto it (0 = never).", NULL, 150, 0, 400, 10 },
    { sizeof(HearthSettingV1), HEARTH_BUTTON, L"ResetBindings", L"Reset all buttons and keys", L"Reset",
      L"Puts every controller button and keyboard key of every mode back to the defaults.", L"section:Buttons", 0, 0, 0, 0 },
};

static const HearthSettingsApiV1 *g_set;
static const HearthNotifyApiV1 *g_notify;
static int g_page;
static double g_resetSeen;
static GcBindings g_b;

static void apply_values(const double *v)
{
    g_gcCfg.bar = v[S_BAR] >= 0.5;
    g_gcCfg.reticle = v[S_RETICLE] >= 0.5;
    g_gcCfg.leftDead = (float)v[S_LDEAD];
    g_gcCfg.rightDead = (float)v[S_RDEAD];
    g_gcCfg.pointerSpeed = (float)v[S_PTR];
    g_gcCfg.snapRadius = (float)v[S_SNAP];
}

static void on_apply(void *user, uint32_t page, const double *values, uint32_t count)
{
    (void)user; (void)page;
    if (count >= S_N) apply_values(values);
}

static void store(void)
{
    gc_input_set_bindings(&g_b);
    if (!gc_save_bindings(&g_b) && g_notify) g_notify->Notify(L"Better Controls couldn't save Bindings.ini", HEARTH_NOTE_BAD);
}

/* ---- the Buttons tab: controller buttons, or keyboard & mouse keys, per mode ---- */
static int g_dev, g_mode, g_row, g_picking, g_pickRow, g_style, g_sel, g_armed;
static GcAction g_allowed[GC_NACT]; static int g_nAllowed;
static wchar_t g_rowBuf[32][96];   /* rows: up to GC_NACT actions, GC_NBTN buttons or GC_NKEYACT keys */
_Static_assert((int)GC_NACT <= 32 && (int)GC_NBTN <= 32 && GC_NKEYACT <= 32, "row buffer");
#define KB_ROWS (GC_NKEYACT - 1)                       /* the game's table has one unused slot (21) */
static int kb_action(int row) { return row < 21 ? row : row + 1; }

static const wchar_t *k_styleName[] = { L"hold", L"tap", L"toggle" };
static const wchar_t *k_modes[] = { L"Explore", L"Combat", L"Menu", L"Inventory" };
_Static_assert(GC_NMODES == 4, "mode names");

static void widen(const char *s, wchar_t *out, int n) { MultiByteToWideChar(CP_UTF8, 0, s ? s : "", -1, out, n); }

static const wchar_t *button_row(void *user, int row)
{
    (void)user;
    wchar_t b[32], a[48];
    const GcBinding *x = &g_b.b[g_mode][row];
    widen(gc_button_label((GcButton)row), b, 32);
    widen(gc_action_label(x->action), a, 48);
    if (x->action == GC_ACT_NONE) _snwprintf(g_rowBuf[row], 95, L"%-10ls  -", b);
    else _snwprintf(g_rowBuf[row], 95, L"%-10ls  %ls  (%ls)", b, a, k_styleName[x->style]);
    g_rowBuf[row][95] = 0;
    return g_rowBuf[row];
}

static const wchar_t *key_row(void *user, int row)
{
    (void)user;
    int i = kb_action(row);
    wchar_t l[48], k[24]; char kn[16];
    widen(gc_keyact_label(i), l, 48);
    unsigned vk = g_b.key[g_mode][i];
    gc_key_name(vk ? vk : (unsigned)gc_input_game_key(i), kn, sizeof kn);
    widen(kn[0] ? kn : "-", k, 24);
    if (!gc_keyact_game(i)) _snwprintf(g_rowBuf[row], 95, L"%-22ls  %ls", l, vk ? k : L"none");
    else _snwprintf(g_rowBuf[row], 95, vk ? L"%-22ls  %ls" : L"%-22ls  %ls  (Exanima's)", l, k);
    g_rowBuf[row][95] = 0;
    return g_rowBuf[row];
}

static const wchar_t *action_row(void *user, int row)
{
    (void)user;
    wchar_t a[48];
    widen(row == 0 ? "Nothing" : gc_action_label(g_allowed[row]), a, 48);
    _snwprintf(g_rowBuf[row], 95, L"%ls", a); g_rowBuf[row][95] = 0;
    return g_rowBuf[row];
}

static void start_pick(int row)
{
    g_picking = 1; g_pickRow = row; g_sel = 0; g_armed = 0;
    if (g_dev) return;
    g_nAllowed = 0;
    g_allowed[g_nAllowed++] = GC_ACT_NONE;
    for (int a = 1; a < GC_NACT; a++) if (gc_action_allowed((GcMode)g_mode, (GcAction)a)) g_allowed[g_nAllowed++] = (GcAction)a;
    for (int i = 0; i < g_nAllowed; i++) if (g_allowed[i] == g_b.b[g_mode][row].action) g_sel = i;
    g_style = g_b.b[g_mode][row].style;
}

/* waiting for a key: everything let go first, then the first key or mouse button pressed */
static void pick_key(const HearthUiV1 *ui, HearthUiCtx *c)
{
    int i = kb_action(g_pickRow);
    wchar_t head[160], l[48];
    widen(gc_keyact_label(i), l, 48);
    _snwprintf(head, 159, L"Press a key or mouse button for \"%ls\" in %ls.", l, k_modes[g_mode]); head[159] = 0;
    ui->Text(c, head, HEARTH_TEXT_HEADING);
    ui->Text(c, i <= GC_BIND_INTERACT || i == GC_BIND_ALT_ATTACK || i == GC_KEY_LOCK_ON ? L"Esc cancels. Mouse buttons work too." : L"Esc cancels.", HEARTH_TEXT_DIM);
    if (ui->Button(c, gc_keyact_game(i) ? L"Use Exanima's own key" : L"No key", 0, 1)) { g_b.key[g_mode][i] = 0; store(); g_picking = 0; return; }
    ui->SameLine(c);
    if (ui->Button(c, L"Cancel", 0, 1)) { g_picking = 0; return; }
    static DWORD lastDraw; static int pendingMouse;
    DWORD now = GetTickCount();
    if (now - lastDraw > 200) { g_armed = 0; pendingMouse = 0; }   /* the menu was closed in between: start over */
    lastDraw = now;
    /* a mouse button counts on release, so clicking the buttons above never binds it; only for actions the
       game reads as held (movement, run, crouch, orbit, look, grab, alternate attack) */
    int mouseOk = i <= GC_BIND_INTERACT || i == GC_BIND_ALT_ATTACK || i == GC_KEY_LOCK_ON;
    if (pendingMouse && !(GetAsyncKeyState(pendingMouse) & 0x8000)) {
        g_b.key[g_mode][i] = (uint16_t)pendingMouse; pendingMouse = 0;
        store(); g_picking = 0; return;
    }
    int any = 0, got = 0;
    for (int vk = 1; vk < 255 && !got; vk++) {
        if (vk == VK_CONTROL || vk == VK_SHIFT || vk == VK_MENU) continue;   /* take the left/right ones */
        if (vk == 3 || (int)vk == (int)g_settingsVk) continue;            /* Ctrl+Break, and the mod-menu key */
        if (!(GetAsyncKeyState(vk) & 0x8000)) continue;
        any = 1;
        if (g_armed) got = vk;
    }
    if (!any) g_armed = 1;
    if (!got || pendingMouse) return;
    if (got == VK_ESCAPE) { g_picking = 0; return; }
    if (got <= 6) { if (mouseOk) pendingMouse = got; g_armed = mouseOk; return; }
    if (got == VK_LCONTROL || got == VK_RCONTROL) got = VK_CONTROL;      /* the game checks plain Ctrl/Shift/Alt */
    if (got == VK_LSHIFT || got == VK_RSHIFT) got = VK_SHIFT;
    if (got == VK_LMENU || got == VK_RMENU) got = VK_MENU;
    g_b.key[g_mode][i] = (uint16_t)got;
    store();
    g_picking = 0;
}

static void draw_buttons(void *user, const HearthUiV1 *ui, HearthUiCtx *c)
{
    (void)user;
    static const wchar_t *devs[] = { L"Controller", L"Keyboard & mouse" };
    if (!g_picking) {
        int d = g_dev, m = g_mode;
        if (ui->Choice(c, devs, 2, &d)) { g_dev = d; g_row = 0; }
        if (ui->Choice(c, k_modes, GC_NMODES, &m)) { g_mode = m; g_row = 0; }
        ui->Text(c, g_dev ? L"Pick an action to give it a key in this mode." : L"Pick a button to change what it does in this mode.", HEARTH_TEXT_DIM);
        int rows = g_dev ? KB_ROWS : GC_NBTN;
        int go = ui->List(c, rows, g_dev ? key_row : button_row, NULL, &g_row, 60);
        if (ui->Button(c, g_dev ? L"Change this key" : L"Change this button", 1, g_row >= 0 && g_row < rows)) go = 1;
        if (go && g_row >= 0 && g_row < rows) start_pick(g_row);
        ui->Help(c, g_dev ? L"Keys change with the mode: Better Controls puts each mode's keys into Exanima's own controls. "
                            L"Left click is the one interact: click to use, double-click to open or talk, hold to drag or throw."
                          : L"Hold: works while held. Tap: one press. Toggle: press once for on, again for off. "
                            L"Interact is a left click at the reticle: tap, double or hold like the mouse.");
        return;
    }
    if (g_dev) { pick_key(ui, c); return; }
    wchar_t head[128], b[32];
    widen(gc_button_label((GcButton)g_pickRow), b, 32);
    _snwprintf(head, 127, L"%ls in %ls: choose how it presses, then what it does.", b, k_modes[g_mode]); head[127] = 0;
    ui->Text(c, head, HEARTH_TEXT_HEADING);
    ui->Choice(c, k_styleName, 3, &g_style);
    int done = ui->List(c, g_nAllowed, action_row, NULL, &g_sel, 60);
    if (ui->Button(c, L"Use this", 1, g_sel >= 0 && g_sel < g_nAllowed)) done = 1;
    ui->SameLine(c);
    if (ui->Button(c, L"Cancel", 0, 1)) g_picking = 0;
    if (done && g_sel >= 0 && g_sel < g_nAllowed) {
        if (gc_bindings_set(&g_b, (GcMode)g_mode, (GcButton)g_pickRow, g_allowed[g_sel], (GcStyle)g_style)) store();
        g_picking = 0;
    }
}

void gc_page_init(HMODULE hc, const GcBindings *initial)
{
    g_b = *initial;
    HearthGetApiFn f = (HearthGetApiFn)(void *)GetProcAddress(hc, "HearthGetSettingsApi");
    g_set = f ? (const HearthSettingsApiV1 *)f(1) : NULL;
    f = (HearthGetApiFn)(void *)GetProcAddress(hc, "HearthGetNotifyApi");
    g_notify = f ? (const HearthNotifyApiV1 *)f(1) : NULL;
    if (g_set) {
        static HearthPageV1 page;
        page.size = sizeof page; page.version = 1; page.id = L"BetterControls"; page.title = L"Better Controls";
        page.count = S_N; page.settings = k_set; page.onApply = on_apply;
        g_page = g_set->RegisterPage(&page);
        if (g_page > 0) {
            double v[S_N];
            for (int i = 0; i < S_N; i++) if (g_set->GetValue((uint32_t)g_page, (uint32_t)i, &v[i])) v[i] = k_set[i].defValue;
            apply_values(v);
            g_resetSeen = v[S_RESET];
        }
    }
    f = (HearthGetApiFn)(void *)GetProcAddress(hc, "HearthGetPanelApi");
    const HearthPanelApiV1 *panel = f ? (const HearthPanelApiV1 *)f(1) : NULL;
    if (panel) panel->RegisterPanel(L"BetterControlsButtons", L"Better Controls - Buttons & keys", draw_buttons, NULL);
}

void gc_page_poll(void)
{
    static DWORD last;
    DWORD now = GetTickCount();
    if (!g_set || g_page <= 0 || now - last < 400) return;
    last = now;
    double v;
    if (!g_set->GetValue((uint32_t)g_page, S_RESET, &v) && v > g_resetSeen) {
        g_resetSeen = v;
        gc_bindings_default(&g_b);
        store();
        if (g_notify) g_notify->Notify(L"Better Controls: all buttons reset to the defaults", HEARTH_NOTE_GOOD);
    }
}
