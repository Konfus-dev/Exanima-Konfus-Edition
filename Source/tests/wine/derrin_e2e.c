/* End-to-end test of FemaleDerrin.dll under Wine: this exe plays Exanima. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "hearth_sdk.h"

/* Like Exanima: the program calls kernel32 through small jump stubs ("call stub; stub: jmp [import]").
 * The mod hooks those calls; everything below goes through them. */
__asm__(".text\n.p2align 4\n"
        "s_CreateFileW: jmp *__imp_CreateFileW(%rip)\n.p2align 4\n"
        "s_ReadFile: jmp *__imp_ReadFile(%rip)\n.p2align 4\n"
        "s_WriteFile: jmp *__imp_WriteFile(%rip)\n.p2align 4\n"
        "s_CloseHandle: jmp *__imp_CloseHandle(%rip)\n");
HANDLE WINAPI s_CreateFileW(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
BOOL WINAPI s_ReadFile(HANDLE, LPVOID, DWORD, LPDWORD, LPOVERLAPPED);
BOOL WINAPI s_WriteFile(HANDLE, LPCVOID, DWORD, LPDWORD, LPOVERLAPPED);
BOOL WINAPI s_CloseHandle(HANDLE);
#define CreateFileW s_CreateFileW
#define ReadFile s_ReadFile
#define WriteFile s_WriteFile
#define CloseHandle s_CloseHandle

static void wlog(const wchar_t *m) { printf("log: %ls\n", m); }
static int g_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); g_fail = 1; } } while (0)

/* write in pieces of `chunk` bytes, each from its own buffer (0 = one write) */
static int put(const wchar_t *path, const void *b, DWORD n, DWORD chunk)
{
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (!chunk) chunk = n;
    BOOL ok = TRUE; DWORD done = 0;
    while (ok && done < n) {
        static unsigned char piece[2][4096]; static int which;
        DWORD k = chunk < n - done ? chunk : n - done, w = 0;
        which ^= 1; memcpy(piece[which], (const char *)b + done, k);
        ok = WriteFile(h, piece[which], k, &w, NULL) && w == k; done += k;
    }
    CloseHandle(h); return ok;
}
static size_t disk_read(const char *path, void *b, size_t cap)   /* CRT read: not hooked */
{
    FILE *f = fopen(path, "rb"); if (!f) return 0; size_t r = fread(b, 1, cap, f); fclose(f); return r;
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

    CHECK(put(L"test001.rsg", rec, (DWORD)n, 0));                    /* a normal save, written */
    CHECK(disk_read("test001.rsg", disk, sizeof disk) == n && memcmp(disk + 0x48, "vi04", 4) == 0);   /* on disk it's male */
    CHECK(get(L"test001.rsg", buf, sizeof buf, 0x50) == n);         /* the game loads it in small reads */
    CHECK(memcmp(buf + 0x48, "HF02", 4) == 0 && buf[0x5C] == 1);    /* ...and sees her */

    CHECK(put(L"test001.rsg", buf, (DWORD)n, 0));                    /* the game saves what it has */
    CHECK(memcmp(buf + 0x48, "HF02", 4) == 0);                       /* its own buffer untouched */
    CHECK(disk_read("test001.rsg", disk, sizeof disk) == n && memcmp(disk, rec, n) == 0);   /* on disk: exactly the original */

    for (DWORD c = 0x40; c <= 0x60; c += 4) {                        /* saved in pieces: a piece ends between body and sex */
        CHECK(get(L"test001.rsg", buf, sizeof buf, 0x50) == n && memcmp(buf + 0x48, "HF02", 4) == 0);
        CHECK(put(L"test001.rsg", buf, (DWORD)n, c));
        if (!(disk_read("test001.rsg", disk, sizeof disk) == n && memcmp(disk, rec, n) == 0)) { printf("FAIL: split save at 0x%lX changed the file\n", (unsigned long)c); g_fail = 1; }
    }

    CHECK(get(L"test001.rsg", buf, sizeof buf, 0x50) == n);         /* Exanima saves its own name for the body */
    memcpy(buf + 0x48, "vi02", 4);
    CHECK(put(L"test001.rsg", buf, (DWORD)n, 0x50));
    CHECK(disk_read("test001.rsg", disk, sizeof disk) == n && memcmp(disk, rec, n) == 0);

    memcpy(buf, rec, n); memcpy(buf + 0x48, "HF01", 4); buf[0x5C] = 1;   /* a save whose Derrin was already female */
    f = fopen("test003.rsg", "wb"); fwrite(buf, 1, n, f); fclose(f);
    CHECK(get(L"test003.rsg", buf, sizeof buf, 0x50) == n && memcmp(buf + 0x48, "HF01", 4) == 0);
    CHECK(put(L"test003.rsg", buf, (DWORD)n, 0x50));
    CHECK(disk_read("test003.rsg", disk, sizeof disk) == n && memcmp(disk + 0x48, "HF01", 4) == 0 && disk[0x5C] == 1);   /* she stays female */

    CHECK(put(L"other.txt", buf, (DWORD)n, 0));                      /* not a save: written as is */
    CHECK(disk_read("other.txt", disk, sizeof disk) == n && memcmp(disk + 0x48, "HF01", 4) == 0);
    printf("derrin_e2e: %s\n", g_fail ? "FAILED" : "all passed");
    return g_fail;
}
