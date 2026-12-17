/* Good Controller - the F10 settings page and the "Buttons" tab for rebinding
 * (usable with the controller through Hearth's menu navigation, or the mouse). */
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "page.h"
#include "bindfile.h"
#include "config.h"
#include "input.h"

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
    { sizeof(HearthSettingV1), HEARTH_FLOAT, L"SnapRadius", L"Reticle snap distance", NULL,
      L"How close to your aim a usable thing must be for the reticle to snap onto it (0 = never).", NULL, 60, 0, 200, 5 },
    { sizeof(HearthSettingV1), HEARTH_BUTTON, L"ResetBindings", L"Reset all buttons", L"Reset",
      L"Puts every button of every mode back to the default layout.", L"section:Buttons", 0, 0, 0, 0 },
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
    if (!gc_save_bindings(&g_b) && g_notify) g_notify->Notify(L"Good Controller couldn't save Bindings.ini", HEARTH_NOTE_BAD);
}

/* ---- the Buttons tab ---- */
static int g_mode, g_row, g_picking, g_pickRow, g_style;
static GcAction g_allowed[GC_NACT]; static int g_nAllowed;
static wchar_t g_rowBuf[32][96];   /* rows: up to GC_NACT actions or GC_NBTN buttons */
_Static_assert((int)GC_NACT <= 32 && (int)GC_NBTN <= 32, "row buffer");

static const wchar_t *k_styleName[] = { L"hold", L"tap", L"toggle" };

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
    g_picking = 1; g_pickRow = row;
    g_nAllowed = 0;
    g_allowed[g_nAllowed++] = GC_ACT_NONE;
    for (int a = 1; a < GC_NACT; a++) if (gc_action_allowed((GcMode)g_mode, (GcAction)a)) g_allowed[g_nAllowed++] = (GcAction)a;
    g_style = g_b.b[g_mode][row].style;
}

static void draw_buttons(void *user, const HearthUiV1 *ui, HearthUiCtx *c)
{
    (void)user;
    static const wchar_t *modes[] = { L"Explore", L"Combat", L"Menu" };
    if (!g_picking) {
        ui->Text(c, L"Pick a mode, then a button to change what it does.", HEARTH_TEXT_DIM);
        int m = g_mode;
        if (ui->Choice(c, modes, 3, &m)) { g_mode = m; g_row = 0; }
        int go = ui->List(c, GC_NBTN, button_row, NULL, &g_row, 60);
        if (ui->Button(c, L"Change this button", 1, g_row >= 0 && g_row < GC_NBTN)) go = 1;
        if (go && g_row >= 0 && g_row < GC_NBTN) start_pick(g_row);
        ui->Help(c, L"Hold: works while held. Tap: one press. Toggle: press once for on, again for off.");
        return;
    }
    wchar_t head[128], b[32];
    widen(gc_button_label((GcButton)g_pickRow), b, 32);
    _snwprintf(head, 127, L"%ls in %ls: choose how it presses, then what it does.", b, modes[g_mode]); head[127] = 0;
    ui->Text(c, head, HEARTH_TEXT_HEADING);
    ui->Choice(c, k_styleName, 3, &g_style);
    static int sel;
    int done = ui->List(c, g_nAllowed, action_row, NULL, &sel, 60);
    if (ui->Button(c, L"Use this", 1, sel >= 0 && sel < g_nAllowed)) done = 1;
    ui->SameLine(c);
    if (ui->Button(c, L"Cancel", 0, 1)) g_picking = 0;
    if (done && sel >= 0 && sel < g_nAllowed) {
        if (gc_bindings_set(&g_b, (GcMode)g_mode, (GcButton)g_pickRow, g_allowed[sel], (GcStyle)g_style)) store();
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
        page.size = sizeof page; page.version = 1; page.id = L"GoodController"; page.title = L"Good Controller";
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
    if (panel) panel->RegisterPanel(L"GoodControllerButtons", L"Good Controller - Buttons", draw_buttons, NULL);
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
        if (g_notify) g_notify->Notify(L"Good Controller: all buttons reset to the defaults", HEARTH_NOTE_GOOD);
    }
}
