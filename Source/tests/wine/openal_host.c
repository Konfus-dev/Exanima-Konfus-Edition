/* Built as Exanima.exe (or Other.exe): loads OpenAL64.dll (our stand-in) from its folder, calls through it
   and prints what reached the real library and how often Hearth started. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void)
{
    wchar_t dir[MAX_PATH], p[MAX_PATH];
    GetModuleFileNameW(NULL, dir, MAX_PATH); *wcsrchr(dir, L'\\') = 0;
    _snwprintf(p, MAX_PATH, L"%ls\\OpenAL64.dll", dir);
    HMODULE m = LoadLibraryW(p);
    if (!m) { printf("openal_host: OpenAL64.dll didn't load (%lu)\n", GetLastError()); return 1; }
    void (*src3f)(unsigned, int, float, float, float) = (void (*)(unsigned, int, float, float, float))(void *)GetProcAddress(m, "alSource3f");
    int (*geterr)(void) = (int (*)(void))(void *)GetProcAddress(m, "alGetError");
    void (*src3i)(unsigned, int, int, int, int) = (void (*)(unsigned, int, int, int, int))(void *)GetProcAddress(m, "alSource3i");
    void (*lis3f)(int, float, float, float) = (void (*)(int, float, float, float))(void *)GetProcAddress(m, "alListener3f");
    void (*sos)(float) = (void (*)(float))(void *)GetProcAddress(m, "alSpeedOfSound");
    if (!src3f || !geterr || !src3i || !lis3f || !sos) { printf("openal_host: missing exports\n"); return 1; }
    /* OAL_FIRST picks the call that goes through the Hearth start (the first-call path); the rest take the
       fast path. Each must arrive whole. */
    const char *first = getenv("OAL_FIRST"); if (!first) first = "src3f";
    for (int pass = 0; pass < 2; pass++) {
        int isFirst = pass == 0;
        #define CALL(name, expr) if ((!strcmp(first, name)) == isFirst) expr
        CALL("src3f", src3f(7, 4100, 0.5f, 2.0f, 3.0f));
        CALL("src3i", src3i(11, 22, 33, 44, 55));
        CALL("lis3f", lis3f(66, 1.5f, 2.5f, 3.5f));
        CALL("sos", sos(343.5f));
        #undef CALL
    }
    printf("err=%x\n", geterr());
    HMODULE real = GetModuleHandleW(L"OpenAL64-real.dll");
    float (*res)(void) = real ? (float (*)(void))(void *)GetProcAddress(real, "fake_result") : NULL;
    printf("result=%.1f\n", res ? res() : -1.0f);
    void (*others)(char *, int) = real ? (void (*)(char *, int))(void *)GetProcAddress(real, "fake_others") : NULL;
    char ob[160] = "none"; if (others) others(ob, sizeof ob);
    printf("others=%s\n", ob);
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
