/* Loads GoodController.dll with the fake Hearth (whose game version no mod supports):
   the mod must say it's off and install no hook. */
#include <windows.h>
#include <stdio.h>
#include "hearth_sdk.h"

static void logf_(const wchar_t *t) { printf("log: %ls\n", t); }

int main(void)
{
    if (!LoadLibraryW(L"HearthCore.dll")) { printf("gc_load: no fake Hearth\n"); return 1; }
    HMODULE m = LoadLibraryW(L"GoodController.dll");
    if (!m) { printf("gc_load: GoodController.dll didn't load (%lu)\n", GetLastError()); return 1; }
    HearthModInitializeFn init = (HearthModInitializeFn)(void *)GetProcAddress(m, "HearthModInitialize");
    if (!init) { printf("gc_load: no HearthModInitialize\n"); return 1; }
    HearthInitV1 ctx = { sizeof ctx, 1, logf_, L".", NULL, L"." };
    init(&ctx);
    printf("gc_load: done\n");
    return 0;
}
