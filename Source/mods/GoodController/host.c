/* Good Controller - Hearth entry point: version check, bindings file, hooks. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hearth_sdk.h"
#include "bindfile.h"
#include "gameaddr.h"
#include "input.h"
#include "overlay.h"
#include "bar.h"
#include "page.h"

static HearthLogFn g_log;
static const HearthNotifyApiV1 *g_notifyApi;
static wchar_t g_bindPath[MAX_PATH];

static void logw(const wchar_t *fmt, ...)
{
    wchar_t b[512]; va_list a; va_start(a, fmt); _vsnwprintf(b, 511, fmt, a); va_end(a); b[511] = 0;
    if (g_log) g_log(b);
}
static void notify(const wchar_t *t, int kind)
{
    if (g_notifyApi) g_notifyApi->Notify(t, kind);
    logw(L"[GoodController] %ls", t);
}

static char *read_all(const wchar_t *path)
{
    FILE *f = _wfopen(path, L"rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = (n >= 0 && n < (1 << 20)) ? malloc((size_t)n + 1) : NULL;
    if (b) { size_t got = fread(b, 1, (size_t)n, f); b[got] = 0; }
    fclose(f);
    return b;
}

int gc_save_bindings(const GcBindings *b)   /* also used by the F10 page */
{
    static char buf[16384];
    int n = gc_bindfile_write(b, buf, sizeof buf);
    if (n < 0) return 0;
    FILE *f = _wfopen(g_bindPath, L"wb");
    if (!f) return 0;
    int ok = fwrite(buf, 1, (size_t)n, f) == (size_t)n;
    fclose(f);
    return ok;
}

static void load_bindings(GcBindings *b)
{
    char *text = read_all(g_bindPath);
    int newer = 0, bad = gc_bindfile_parse(text, b, &newer);
    if (!text) { gc_save_bindings(b); logw(L"[GoodController] Wrote default bindings to %ls", g_bindPath); }
    else if (newer) logw(L"[GoodController] Bindings.ini is from a newer version; using what this version understands (file left as it is).");
    else if (bad) {
        wchar_t bak[MAX_PATH + 8]; _snwprintf(bak, MAX_PATH + 7, L"%ls.bad", g_bindPath); bak[MAX_PATH + 7] = 0;
        CopyFileW(g_bindPath, bak, FALSE);
        gc_save_bindings(b);
        notify(L"Good Controller: some bindings weren't understood - reset to defaults", HEARTH_NOTE_BAD);
    }
    free(text);
}

static unsigned settings_vk(const wchar_t *loaderDir)
{
    wchar_t ini[MAX_PATH], v[32];
    _snwprintf(ini, MAX_PATH - 1, L"%ls\\HearthLoader.ini", loaderDir ? loaderDir : L"."); ini[MAX_PATH - 1] = 0;
    GetPrivateProfileStringW(L"UI", L"SettingsKey", L"F10", v, 32, ini);
    int n = 0;
    if ((v[0] == L'F' || v[0] == L'f') && swscanf(v + 1, L"%d", &n) == 1 && n >= 1 && n <= 24) return VK_F1 + n - 1;
    return VK_F10;
}

static const void *api(HMODULE hc, const char *name)
{
    HearthGetApiFn f = (HearthGetApiFn)(void *)GetProcAddress(hc, name);
    return f ? f(1) : NULL;
}

__declspec(dllexport) void HearthModInitialize(const HearthInitV1 *ctx)
{
    g_log = ctx ? ctx->log : NULL;
    HMODULE hc = GetModuleHandleW(L"HearthCore.dll");
    if (!hc) return;
    g_notifyApi = (const HearthNotifyApiV1 *)api(hc, "HearthGetNotifyApi");
    const HearthAddressApiV1 *addr = (const HearthAddressApiV1 *)api(hc, "HearthGetAddressApi");
    const HearthCallHookApiV1 *calls = (const HearthCallHookApiV1 *)api(hc, "HearthGetCallHookApi");
    if (!addr || !calls || !addr->Version) { notify(L"Good Controller needs a newer Hearth Loader - off.", HEARTH_NOTE_BAD); return; }
    if (wcscmp(addr->Version(), GC_GAME_VERSION)) { notify(L"Good Controller: this Exanima version isn't supported - off.", HEARTH_NOTE_BAD); return; }

    _snwprintf(g_bindPath, MAX_PATH - 1, L"%ls\\Bindings.ini", ctx && ctx->configDir ? ctx->configDir : L"."); g_bindPath[MAX_PATH - 1] = 0;
    GcBindings b;
    load_bindings(&b);
    gc_input_set_bindings(&b);

    gc_page_init(hc, &b);
    gc_input_poll = gc_page_poll;
    gc_overlay_init();
    gc_bar_init();
    if (gc_input_start((uint8_t *)GetModuleHandleW(NULL), hc, calls, notify, logw, settings_vk(ctx ? ctx->loaderDir : NULL)) == 0)
        logw(L"[GoodController] Ready: left stick moves, right stick aims.");
}
