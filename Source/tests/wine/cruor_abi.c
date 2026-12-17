/* Wine test: the real cruor.dll on our emf.dll, against Exanima.exe mapped (not run).
 * Records every hook/patch Cruor asks for and checks them against hookmap.h. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../../mods/BloodGalore/emf/emf.h"
#include "../../mods/BloodGalore/hookmap.h"

static uint8_t *g_img;
static int g_hooks, g_patches, g_bad, g_failOne;
static void *heap(size_t n) { return HeapAlloc(GetProcessHeap(), 0, n); }
static int inst(const char *name, void *target, void *repl, void **orig)
{
    uint32_t rva = (uint32_t)((uint8_t *)target - g_img); int known = 0;
    for (uint32_t i = 0; i < g_cruorHookCount; i++) if (g_cruorHooks[i].target == rva && (g_cruorHooks[i].nCalls || g_cruorHooks[i].nSlots)) known = 1;
    printf("hook %-22s +0x%06X %s\n", name, rva, known ? "in map" : "NOT IN MAP");
    if (!known || !repl) g_bad++;
    g_hooks++;
    if (g_failOne && !strcmp(name, "gl_get_proc")) { printf("  (refusing it on purpose)\n"); return -4; }
    *orig = target; return 0;
}
static int rem(const char *n, void *t) { (void)n; (void)t; return 0; }
static int pat(uint8_t *at, const uint8_t *b, size_t len, uint8_t *saved)
{
    (void)b; memcpy(saved, at, len); printf("patch +0x%06X len %u\n", (unsigned)(at - g_img), (unsigned)len); g_patches++; return 0;   /* not written: image is read-only here */
}
static int unpat(uint8_t *a, const uint8_t *s, size_t l) { (void)a; (void)s; (void)l; return 0; }
static int sb(const char *k, int *f) { printf("setting asked: %s\n", k); *f = 0; return 0; }
static void lg(const char *l) { if (strstr(l, "scan")) return; printf("emf: %s\n", l); }

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    g_failOne = argc > 2 && !strcmp(argv[2], "fail");
    wchar_t exe[MAX_PATH]; MultiByteToWideChar(CP_ACP, 0, argv[1], -1, exe, MAX_PATH);
    g_img = (uint8_t *)LoadLibraryExW(exe, NULL, DONT_RESOLVE_DLL_REFERENCES);
    if (!g_img) { printf("can't map %s (%lu)\n", argv[1], GetLastError()); return 2; }
    IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(g_img + ((IMAGE_DOS_HEADER *)g_img)->e_lfanew);
    HMODULE emf = LoadLibraryW(L"emf.dll");
    void (*set)(const EmfBackend *) = (void (*)(const EmfBackend *))(void *)GetProcAddress(emf, "emf_set_backend");
    EmfBackend be = { g_img, nt->OptionalHeader.SizeOfImage, heap, inst, rem, pat, unpat, sb, lg };
    set(&be);
    HMODULE cr = LoadLibraryW(L"cruor.dll");
    if (!cr) { printf("can't load cruor.dll (%lu)\n", GetLastError()); return 2; }
    bool (*enable)(void) = (bool (*)(void))(void *)GetProcAddress(cr, "enable");
    bool ok = enable();
    printf("enable() = %d, hooks %d, patches %d, bad %d\n", ok, g_hooks, g_patches, g_bad);
    int pass = g_failOne ? (g_hooks >= 1 && g_bad == 0) : (g_hooks == 9 && g_bad == 0);   /* fail mode: reaching here without a crash is the test */
    printf(g_failOne ? "cruor_abi fail-path: %s\n" : "cruor_abi: %s\n", pass ? "all passed" : "FAILED");
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), pass ? 0 : 1);   /* cruor's threads expect a running game: don't wait for them */
    return 0;
}
