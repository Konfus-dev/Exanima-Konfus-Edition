/* settings.c - see settings.h
 *
 * Page "Cruor": Cruor's 13 settings, a "Test blood stream" switch and two key
 * bindings. Cruor-settings.txt is the source of truth, because Cruor itself
 * rewrites it when the player tunes with the numpad: on start its values are
 * shown on the page; Apply writes the page's values to it (Cruor reloads it);
 * a watcher shows numpad changes on the page within a second. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "settings.h"
#include "settings_file.h"
#include "keys.h"

#define IDX_TEST  CRUOR_NSET
#define IDX_CLEAR (CRUOR_NSET + 1)
#define IDX_ONOFF (CRUOR_NSET + 2)
#define IDX_SPRAY (CRUOR_NSET + 3)
#define NALL      (CRUOR_NSET + 4)

static const HearthSettingsApiV1 *g_api;
static int g_page;
static wchar_t g_path[MAX_PATH];
static HearthLogFn g_log;
static volatile LONG g_test;
static volatile LONG g_keys[3];
static FILETIME g_lastWrite;      /* the file's time when we last read or wrote it */

static const wchar_t *const k_labels[CRUOR_NSET] = {
    L"Amount", L"Force", L"Spread", L"Drop size", L"Splat size", L"Gravity", L"Stickiness",
    L"Drip time (seconds)", L"Darkness", L"Drip amount", L"Hit impact", L"Cast-off", L"Cast-off string" };
static const wchar_t *const k_help[CRUOR_NSET] = {
    L"How much blood a wound lets out.", L"How hard blood sprays from a wound.", L"How widely the spray spreads.",
    L"Size of each drop.", L"Size of the stains drops leave.", L"How fast blood falls.",
    L"How much blood sticks to walls and runs down them.", L"How long wounds keep dripping.",
    L"How dark the blood is.", L"How much wounds drip.", L"How much blood a hit knocks out.",
    L"Blood flung off bloody weapons when swung (0 = off).",
    L"How much flung blood holds together as a string (0 = loose drops)." };
static const wchar_t *const k_ids[NALL] = {
    L"amount", L"force", L"spread", L"drop_size", L"splat_size", L"gravity", L"stickiness",
    L"drip_seconds", L"darkness", L"drip_amount", L"hit_impact", L"cast_off", L"cast_off_string",
    L"TestingMode", L"ClearBlood", L"BloodOnOff", L"SprayBlood" };
static HearthSettingV1 g_set[NALL];

static void logf_(const wchar_t *fmt, ...)
{
    wchar_t b[400]; va_list a; va_start(a, fmt); _vsnwprintf(b, 399, fmt, a); va_end(a); b[399] = 0;
    if (g_log) g_log(b);
}

static int file_time(FILETIME *t)
{
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExW(g_path, GetFileExInfoStandard, &d)) return 0;
    *t = d.ftLastWriteTime; return 1;
}
static int read_file(double v[CRUOR_NSET])
{
    HANDLE h = CreateFileW(g_path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return -1;
    char buf[4096]; DWORD n = 0; ReadFile(h, buf, sizeof buf - 1, &n, NULL); CloseHandle(h); buf[n] = 0;
    return cruor_parse(buf, v);
}
static int write_file(const double v[CRUOR_NSET])
{
    char buf[2048]; size_t n = cruor_format(v, buf, sizeof buf);
    if (!n) return 0;
    HANDLE h = CreateFileW(g_path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) { logf_(L"[Cruor] Couldn't write %ls (Windows error %u).", g_path, GetLastError()); return 0; }
    DWORD w = 0; WriteFile(h, buf, (DWORD)n, &w, NULL); CloseHandle(h);
    file_time(&g_lastWrite);
    return w == n;
}
static void page_values(double all[NALL])
{
    for (int i = 0; i < NALL; i++) if (g_api->GetValue((uint32_t)g_page, (uint32_t)i, &all[i]) != 0) all[i] = g_set[i].defValue;
}
static void show_file_values(const double v[CRUOR_NSET])
{
    double all[NALL]; page_values(all);
    for (int i = 0; i < CRUOR_NSET; i++) all[i] = v[i];
    g_api->Commit((uint32_t)g_page, all, NALL);
}

static void on_apply(void *user, uint32_t page, const double *values, uint32_t count)
{
    (void)user; (void)page;
    if (count < CRUOR_NSET) return;
    write_file(values);
    logf_(L"[Cruor] Settings applied.");
}

static DWORD WINAPI watcher(void *arg)
{
    (void)arg;
    for (int tick = 0;; tick++) {
        double v;
        if (g_api->GetValue((uint32_t)g_page, IDX_TEST, &v) == 0) InterlockedExchange(&g_test, v != 0);
        if (g_api->GetValue((uint32_t)g_page, IDX_CLEAR, &v) == 0) InterlockedExchange(&g_keys[0], (LONG)v);
        if (g_api->GetValue((uint32_t)g_page, IDX_ONOFF, &v) == 0) InterlockedExchange(&g_keys[1], (LONG)v);
        if (g_api->GetValue((uint32_t)g_page, IDX_SPRAY, &v) == 0) InterlockedExchange(&g_keys[2], (LONG)v);
        if (tick % 10 == 0) {                 /* once a second: did Cruor rewrite its file (numpad)? */
            FILETIME t;
            if (file_time(&t) && CompareFileTime(&t, &g_lastWrite) != 0) {
                double fv[CRUOR_NSET]; double all[NALL]; page_values(all);
                memcpy(fv, all, sizeof fv);
                if (read_file(fv) > 0) show_file_values(fv);
                g_lastWrite = t;
            }
        }
        Sleep(100);
    }
    return 0;
}

int cruor_settings_register(const HearthSettingsApiV1 *api, const wchar_t *settingsPath, HearthLogFn log)
{
    g_api = api; g_log = log;
    wcsncpy(g_path, settingsPath, MAX_PATH - 1);
    for (int i = 0; i < NALL; i++) {
        HearthSettingV1 *s = &g_set[i]; memset(s, 0, sizeof *s);
        s->size = sizeof *s; s->id = k_ids[i];
        if (i < CRUOR_NSET) {
            double d = g_cruorDefaults[i];
            s->type = HEARTH_FLOAT; s->label = k_labels[i]; s->help = k_help[i];
            s->defValue = d; s->minValue = 0; s->maxValue = d * 3 > 1 ? d * 3 : 1; s->step = 0.01;
            if (i == 7) { s->maxValue = 60; s->step = 0.5; }
            if (i == 0) s->help2 = L"section:Blood";
        }
    }
    HearthSettingV1 *t = &g_set[IDX_TEST];
    t->type = HEARTH_BOOL; t->label = L"Testing mode"; t->defValue = 0; t->maxValue = 1; t->step = 1;
    t->help = L"While on, hold the spray key (F9 unless changed) to make your character spray blood - no health lost. For trying settings out.";
    t->help2 = L"section:Testing";
    HearthSettingV1 *c = &g_set[IDX_CLEAR];
    c->type = HEARTH_KEY; c->label = L"Cruor: clear all blood"; c->defValue = HEARTH_KEY_VALUE(VK_F6, 0);
    c->help = L"Removes all blood from the level.";
    HearthSettingV1 *o = &g_set[IDX_ONOFF];
    o->type = HEARTH_KEY; o->label = L"Cruor: blood on / off"; o->defValue = HEARTH_KEY_VALUE(VK_F5, 0);
    o->help = L"Switches Cruor's blood off (the game's own blood) and on again.";
    HearthSettingV1 *sp = &g_set[IDX_SPRAY];
    sp->type = HEARTH_KEY; sp->label = L"Cruor: spray blood (testing mode)"; sp->defValue = HEARTH_KEY_VALUE(VK_F9, 0);
    sp->help = L"Hold to make your character spray blood without losing health. Works only while Testing mode is on.";

    static HearthPageV1 page;
    memset(&page, 0, sizeof page);
    page.size = sizeof page; page.version = 1; page.id = L"Cruor"; page.title = L"Cruor";
    page.count = NALL; page.settings = g_set; page.onApply = on_apply; page.modVersion = L"1.0.1-hearth.1";
    g_page = api->RegisterPage(&page);
    if (g_page <= 0) { logf_(L"[Cruor] Settings page not registered (%d).", g_page); return 0; }

    double all[NALL]; page_values(all);
    double fv[CRUOR_NSET]; memcpy(fv, all, sizeof fv);
    if (read_file(fv) > 0) memcpy(all, fv, sizeof fv);     /* the file wins: numpad edits */
    else write_file(fv);                                   /* first start: write the page's values */
    api->Commit((uint32_t)g_page, all, NALL);
    file_time(&g_lastWrite);
    InterlockedExchange(&g_keys[0], (LONG)all[IDX_CLEAR]);
    InterlockedExchange(&g_keys[1], (LONG)all[IDX_ONOFF]);
    InterlockedExchange(&g_keys[2], (LONG)all[IDX_SPRAY]);
    InterlockedExchange(&g_test, all[IDX_TEST] != 0);
    CloseHandle(CreateThread(NULL, 0, watcher, NULL, 0, NULL));
    return 1;
}

int cruor_settings_test_stream(void) { return (int)g_test; }
unsigned cruor_settings_key(int which) { return (unsigned)g_keys[which >= 0 && which < 3 ? which : 0]; }
