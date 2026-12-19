/* Built as Exanima.exe (or Other.exe): loads OpenAL64.dll (our stand-in) from its folder, calls through it
   and prints what reached the real library and how often Hearth started. */
#include <windows.h>
#include <stdio.h>

int main(void)
{
    wchar_t dir[MAX_PATH], p[MAX_PATH];
    GetModuleFileNameW(NULL, dir, MAX_PATH); *wcsrchr(dir, L'\\') = 0;
    _snwprintf(p, MAX_PATH, L"%ls\\OpenAL64.dll", dir);
    HMODULE m = LoadLibraryW(p);
    if (!m) { printf("openal_host: OpenAL64.dll didn't load (%lu)\n", GetLastError()); return 1; }
    void (*src3f)(unsigned, int, float, float, float) = (void (*)(unsigned, int, float, float, float))(void *)GetProcAddress(m, "alSource3f");
    int (*geterr)(void) = (int (*)(void))(void *)GetProcAddress(m, "alGetError");
    if (!src3f || !geterr) { printf("openal_host: missing exports\n"); return 1; }
    src3f(7, 4100, 0.5f, 2.0f, 3.0f);   /* the first call: goes through the Hearth start */
    printf("err=%x\n", geterr());
    HMODULE real = GetModuleHandleW(L"OpenAL64-real.dll");
    float (*res)(void) = real ? (float (*)(void))(void *)GetProcAddress(real, "fake_result") : NULL;
    printf("result=%.1f\n", res ? res() : -1.0f);
    HMODULE core = GetModuleHandleW(L"HearthCore.dll");
    int (*starts)(void) = core ? (int (*)(void))(void *)GetProcAddress(core, "fake_starts") : NULL;
    printf("starts=%d\n", starts ? starts() : 0);
    _snwprintf(p, MAX_PATH, L"%ls\\HearthLoader\\Logs\\openal-start.log", dir);
    FILE *f = _wfopen(p, L"r");
    if (!f) { printf("log=none\n"); return 0; }
    char line[256];
    while (fgets(line, sizeof line, f)) printf("log=%s", line);
    fclose(f);
    return 0;
}
