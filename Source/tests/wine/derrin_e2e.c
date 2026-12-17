/* End-to-end test of FemaleDerrin.dll under Wine: this exe plays Exanima. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "hearth_sdk.h"

static void wlog(const wchar_t *m) { printf("log: %ls\n", m); }
static int g_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); g_fail = 1; } } while (0)

static int put(const wchar_t *path, const void *b, DWORD n)
{
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD w = 0; BOOL ok = WriteFile(h, b, n, &w, NULL); CloseHandle(h); return ok && w == n;
}
static DWORD get(const wchar_t *path, void *b, DWORD cap, DWORD chunk)
{
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD total = 0, r = 0;
    while (total < cap && ReadFile(h, (char *)b + total, chunk < cap - total ? chunk : cap - total, &r, NULL) && r) total += r;
    CloseHandle(h); return total;
}

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    static unsigned char rec[1200], buf[1200], disk[1200];
    FILE *f = fopen(argv[1], "rb"); if (!f) return 2; size_t n = fread(rec, 1, sizeof rec, f); fclose(f);

    LoadLibraryW(L"HearthCore.dll");
    HMODULE m = LoadLibraryW(L"FemaleDerrin.dll"); CHECK(m != NULL);
    HearthModInitializeFn init = (HearthModInitializeFn)(void *)GetProcAddress(m, "HearthModInitialize"); CHECK(init != NULL);
    HearthInitV1 ctx = { sizeof ctx, 1, wlog, L".", NULL, L"." };
    init(&ctx);

    CHECK(put(L"test001.rsg", rec, (DWORD)n));                       /* a normal save, written */
    f = fopen("test001.rsg", "rb"); size_t m1 = fread(disk, 1, sizeof disk, f); fclose(f);   /* CRT read: not hooked */
    CHECK(m1 == n && memcmp(disk + 0x48, "vi04", 4) == 0);         /* on disk it's male */
    CHECK(get(L"test001.rsg", buf, sizeof buf, 0x50) == n);         /* the game loads it in small reads */
    CHECK(memcmp(buf + 0x48, "HF02", 4) == 0 && buf[0x5C] == 1);    /* ...and sees her */
    CHECK(put(L"test002.rsg", buf, (DWORD)n));                       /* the game saves what it has */
    CHECK(memcmp(buf + 0x48, "HF02", 4) == 0);                       /* its own buffer untouched */
    f = fopen("test002.rsg", "rb"); size_t m2 = fread(disk, 1, sizeof disk, f); fclose(f);   /* CRT read: not hooked */
    CHECK(m2 == n && memcmp(disk, rec, n) == 0);                     /* on disk: exactly the original */
    CHECK(put(L"other.txt", buf, (DWORD)n));                          /* not a save: written as is */
    f = fopen("other.txt", "rb"); fread(disk, 1, sizeof disk, f); fclose(f);
    CHECK(memcmp(disk + 0x48, "HF02", 4) == 0);
    printf("derrin_e2e: %s\n", g_fail ? "FAILED" : "all passed");
    return g_fail;
}
