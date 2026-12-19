/* Built as Exanima.exe (or Other.exe): loads winmm.dll from its own folder (our proxy), calls timeGetTime
   through it and prints what came back, then the proxy's chain log if there is one. */
#include <windows.h>
#include <stdio.h>

int main(void)
{
    wchar_t dir[MAX_PATH], p[MAX_PATH];
    GetModuleFileNameW(NULL, dir, MAX_PATH);
    *wcsrchr(dir, L'\\') = 0;
    _snwprintf(p, MAX_PATH, L"%ls\\winmm.dll", dir);
    HMODULE m = LoadLibraryW(p);
    if (!m) { printf("chain_host: winmm.dll didn't load (%lu)\n", GetLastError()); return 1; }
    wchar_t got[MAX_PATH]; GetModuleFileNameW(m, got, MAX_PATH);
    printf("loaded=%ls\n", got);
    DWORD (WINAPI *t)(void) = (DWORD (WINAPI *)(void))(void *)GetProcAddress(m, "timeGetTime");
    if (!t) { printf("chain_host: no timeGetTime\n"); return 1; }
    printf("time=%lx\n", (unsigned long)t());
    _snwprintf(p, MAX_PATH, L"%ls\\HearthLoader\\Logs\\winmm-chain.log", dir);
    FILE *f = _wfopen(p, L"r");
    if (!f) { printf("log=none\n"); return 0; }
    char line[512];
    while (fgets(line, sizeof line, f)) printf("log=%s", line);
    fclose(f);
    return 0;
}
