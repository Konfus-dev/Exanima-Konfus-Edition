/* Save Backups end to end with the fake Hearth: copies appear when a save changes, the Saves tab
   restores one (through scripted controls), the off switch stops copying, old copies are pruned. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include "hearth_sdk.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
static void logf_(const wchar_t *t) { printf("log: %ls\n", t); }

static wchar_t g_save[MAX_PATH], g_backs[MAX_PATH];

static void put(const char *text)
{
    FILE *f = _wfopen(g_save, L"wb"); fputs(text, f); fclose(f);
}
static void get(char *out, int cap)
{
    out[0] = 0; FILE *f = _wfopen(g_save, L"rb"); if (!f) return;
    size_t n = fread(out, 1, cap - 1, f); out[n] = 0; fclose(f);
}
static int copies(char oldest[64])            /* copies of Exanima001.rsg; the oldest one's text */
{
    wchar_t pat[MAX_PATH]; _snwprintf(pat, MAX_PATH, L"%ls\\Exanima001\\*.rsg", g_backs);
    WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW(pat, &d); int n = 0; wchar_t first[MAX_PATH] = L"";
    if (h == INVALID_HANDLE_VALUE) return 0;
    do { n++; if (!first[0] || wcscmp(d.cFileName, first) < 0) wcscpy(first, d.cFileName); } while (FindNextFileW(h, &d));
    FindClose(h);
    if (oldest) {
        wchar_t p[MAX_PATH]; _snwprintf(p, MAX_PATH, L"%ls\\Exanima001\\%ls", g_backs, first);
        oldest[0] = 0; FILE *f = _wfopen(p, L"rb"); if (f) { size_t k = fread(oldest, 1, 63, f); oldest[k] = 0; fclose(f); }
    }
    return n;
}

/* scripted controls: what the next draw does */
static const wchar_t *g_press;   /* the button to press */
static int g_choice = -1, g_listSel = -1;
static void Text(HearthUiCtx *c, const wchar_t *t, int s) { (void)c; (void)t; (void)s; }
static int Button(HearthUiCtx *c, const wchar_t *l, int p, int en) { (void)c; (void)p; return en && g_press && !wcscmp(l, g_press); }
static int Choice(HearthUiCtx *c, const wchar_t *const *o, int n, int *sel) { (void)c; (void)o; (void)n; if (g_choice >= 0 && *sel != g_choice) { *sel = g_choice; return 1; } return 0; }
static int List(HearthUiCtx *c, int rows, HearthRowTextFn fn, void *u, int *sel, int sb)
{
    (void)c; (void)sb;
    for (int i = 0; i < rows; i++) printf("row %d: %ls\n", i, fn(u, i));
    if (g_listSel >= 0) *sel = g_listSel;
    return 0;
}
static void SameLine(HearthUiCtx *c) { (void)c; }
static void Help(HearthUiCtx *c, const wchar_t *t) { (void)c; (void)t; }
static HearthUiV1 g_ui = { offsetof(HearthUiV1, Slider), 1, Text, Button, Choice, NULL, List, SameLine, NULL, Help, NULL, NULL };
static int (*g_draw)(const HearthUiV1 *, HearthUiCtx *);
static void draw(void) { CHECK(g_draw(&g_ui, NULL)); g_press = NULL; g_choice = -1; g_listSel = -1; }

int main(void)
{
    wchar_t cwd[MAX_PATH], app[MAX_PATH], cfg[MAX_PATH], dir[MAX_PATH];
    GetCurrentDirectoryW(MAX_PATH, cwd);
    _snwprintf(app, MAX_PATH, L"%ls\\appdata", cwd); CreateDirectoryW(app, NULL);
    _snwprintf(dir, MAX_PATH, L"%ls\\Exanima", app); CreateDirectoryW(dir, NULL);
    _snwprintf(g_save, MAX_PATH, L"%ls\\Exanima001.rsg", dir);
    _snwprintf(g_backs, MAX_PATH, L"%ls\\Backups", dir);
    _snwprintf(cfg, MAX_PATH, L"%ls\\cfg", cwd); CreateDirectoryW(cfg, NULL);
    wchar_t ini[MAX_PATH]; _snwprintf(ini, MAX_PATH, L"%ls\\SaveBackups.ini", cfg);
    WritePrivateProfileStringW(L"Settings", L"CopiesKept", L"3", ini);
    SetEnvironmentVariableW(L"APPDATA", app);
    put("A");

    HMODULE hc = LoadLibraryW(L"HearthCore.dll");
    g_draw = (int (*)(const HearthUiV1 *, HearthUiCtx *))(void *)GetProcAddress(hc, "FakeHearthDrawPanel");
    HMODULE m = LoadLibraryW(L"SaveBackups.dll");
    if (!hc || !g_draw || !m) { printf("sb_e2e: didn't load\n"); return 1; }
    HearthInitV1 ctx = { sizeof ctx, 1, logf_, cfg, NULL, cwd };
    ((HearthModInitializeFn)(void *)GetProcAddress(m, "HearthModInitialize"))(&ctx);

    char t[64];
    Sleep(5000); CHECK(copies(t) == 1 && !strcmp(t, "A"));                  /* the save there at start */
    Sleep(2500); CHECK(copies(NULL) == 1);                                   /* unchanged: no second copy */
    put("B"); Sleep(5000); CHECK(copies(NULL) == 2);
    draw();                                                                  /* takes the list: newest (B) first */
    g_listSel = 1; g_press = L"Restore this one"; draw();                    /* the older one, A */
    g_press = L"Restore"; draw();
    Sleep(3000); get(t, sizeof t); CHECK(!strcmp(t, "A"));
    CHECK(copies(NULL) == 2);                                                /* B was copied already: no new copy */
    g_choice = 1; draw();                                                    /* backups off */
    Sleep(2500); CHECK(GetPrivateProfileIntW(L"Settings", L"BackUpSaves", 1, ini) == 0);
    put("C"); Sleep(5000); CHECK(copies(NULL) == 2);
    g_choice = 0; draw();                                                    /* on again: C is copied */
    Sleep(5000); CHECK(copies(NULL) == 3);
    put("D"); Sleep(5000); CHECK(copies(t) == 3 && strcmp(t, "A"));          /* 3 kept: the oldest (A) went */
    printf(fails ? "sb_e2e: FAILED\n" : "sb_e2e: all passed\n");
    return fails != 0;
}
