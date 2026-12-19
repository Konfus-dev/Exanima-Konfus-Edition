/*
 * Exanima: Konfus Edition - OpenAL64.dll stand-in that starts Hearth Loader. MIT License.
 *
 * Exanima loads OpenAL64.dll (sound) from its own folder. This file takes its name:
 *   - every OpenAL function goes to the game's real library, renamed OpenAL64-real.dll by our installer;
 *   - in Exanima.exe, the first OpenAL call (made by the game outside the DLL loader lock) loads
 *     HearthLoader\HearthCore.dll and calls HearthStart, once.
 * So Konfus Edition does not need winmm.dll, which the co-op mod uses. What happened is written to
 * HearthLoader\Logs\openal-start.log (new each start).
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "openal_names.h"

void *g_oal_fn[OAL_COUNT];
volatile char g_oal_started;               /* read by oal_common in openal_stubs.S */
static wchar_t g_gameDir[MAX_PATH];
static int g_isGame, g_logged;
static INIT_ONCE g_once = INIT_ONCE_STATIC_INIT;

static void note(const char *s)
{
    if (!g_isGame) return;
    wchar_t p[MAX_PATH];
    _snwprintf(p, MAX_PATH, L"%ls\\HearthLoader\\Logs", g_gameDir); p[MAX_PATH - 1] = 0;
    CreateDirectoryW(p, NULL);
    _snwprintf(p, MAX_PATH, L"%ls\\HearthLoader\\Logs\\openal-start.log", g_gameDir); p[MAX_PATH - 1] = 0;
    HANDLE h = CreateFileW(p, g_logged ? FILE_APPEND_DATA : GENERIC_WRITE, FILE_SHARE_READ, NULL,
                           g_logged ? OPEN_ALWAYS : CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    g_logged = 1;
    DWORD w; WriteFile(h, s, (DWORD)strlen(s), &w, NULL); WriteFile(h, "\r\n", 2, &w, NULL);
    CloseHandle(h);
}

typedef int (*HearthStartFn)(const wchar_t *gameDir);

static BOOL CALLBACK start_hearth(PINIT_ONCE once, PVOID param, PVOID *ctx)
{
    (void)once; (void)param; (void)ctx;
    if (g_isGame) {
        wchar_t core[MAX_PATH];
        _snwprintf(core, MAX_PATH, L"%ls\\HearthLoader\\HearthCore.dll", g_gameDir); core[MAX_PATH - 1] = 0;
        HMODULE h = LoadLibraryW(core);
        HearthStartFn start = h ? (HearthStartFn)(void *)GetProcAddress(h, "HearthStart") : NULL;
        if (start) { note("first OpenAL call: starting Hearth"); start(g_gameDir); note("Hearth started"); }
        else note("HearthLoader\\HearthCore.dll not found: the game starts without mods");
    }
    g_oal_started = 1;
    return TRUE;
}

/* Called by oal_common (openal_stubs.S) until Hearth has started. Other threads wait for the first. */
void oal_first_call(void) { InitOnceExecuteOnce(&g_once, start_hearth, NULL, NULL); }

static UINT WINAPI missing_fn(void) { return 0; }   /* the real library is missing or lacks this function */

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(inst);
    wchar_t exe[MAX_PATH], real[MAX_PATH];
    DWORD n = GetModuleFileNameW(NULL, exe, MAX_PATH);
    wchar_t *slash = (n && n < MAX_PATH) ? wcsrchr(exe, L'\\') : NULL;
    if (slash && !_wcsicmp(slash + 1, L"Exanima.exe")) { *slash = 0; wcsncpy(g_gameDir, exe, MAX_PATH - 1); g_isGame = 1; }
    else g_oal_started = 1;                        /* other programs: pass-through only */
    n = GetModuleFileNameW(inst, real, MAX_PATH);
    slash = (n && n < MAX_PATH) ? wcsrchr(real, L'\\') : NULL;
    if (!slash || _wcsicmp(slash + 1, L"OpenAL64.dll")) {
        /* a copy of us under another name (OpenAL64-real.dll by mistake): loading "the real one" would load
           ourselves again. Pass through to nothing and start nothing - the stand-in in front starts Hearth. */
        g_isGame = 0; g_oal_started = 1;
        for (int i = 0; i < OAL_COUNT; i++) g_oal_fn[i] = (void *)missing_fn;
        return TRUE;
    }
    HMODULE m = NULL;
    if (slash && (size_t)(slash - real) + 20 < MAX_PATH) { wcscpy(slash + 1, L"OpenAL64-real.dll"); m = LoadLibraryW(real); }
    for (int i = 0; i < OAL_COUNT; i++) {
        void *f = m ? (void *)GetProcAddress(m, k_oal_names[i]) : NULL;
        g_oal_fn[i] = f ? f : (void *)missing_fn;
    }
    note(m ? "OpenAL64.dll stand-in loaded" : "OpenAL64-real.dll did not load: no sound");
    return TRUE;
}
