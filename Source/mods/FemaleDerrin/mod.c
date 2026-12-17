/*
 * Darrinette (female Derrin) - a Hearth Loader mod (Exanima 0.9.5.2 x64).
 * While on, Derrin uses the female body on your existing save. The change is made
 * as the game reads its save file and undone as the game writes it, so the save
 * on disk always keeps normal Derrin: switch the mod off and he's back.
 *
 * Game changes go through Hearth's CALL hooks only. Exanima calls kernel32's
 * CreateFileW/A, ReadFile, WriteFile and CloseHandle through small jump stubs
 * ("jmp [import]"); every CALL to those stubs is redirected through Hearth.
 * (Its import table entries aren't 8-byte aligned, so Hearth won't pointer-hook them.)
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hearth_sdk.h"
#include "derrin.h"

#define MOD_ID  L"FemaleDerrin"
#define MOD_VER L"1.0.0"

static HearthLogFn g_log;
static const HearthNotifyApiV1 *g_notify;
static void logf_(const wchar_t *fmt, ...)
{
    wchar_t b[512]; va_list a; va_start(a, fmt); _vsnwprintf(b, 511, fmt, a); va_end(a); b[511] = 0;
    if (g_log) g_log(b);
}
static void notify(const wchar_t *t, int kind) { if (g_notify) g_notify->Notify(t, kind); else logf_(L"%ls", t); }

/* ---- save-file handles ---- */
#define MAXH 64
typedef struct { HANDLE h; FdStream rd, wr; int any; wchar_t path[MAX_PATH]; } Track;
static Track g_t[MAXH];
static volatile LONG g_count;           /* tracked handles; 0 = fast path */
static CRITICAL_SECTION g_lock;
static volatile LONG g_announced;

static int is_save_w(const wchar_t *p)
{
    size_t n = p ? wcslen(p) : 0;
    return n > 4 && (!_wcsicmp(p + n - 4, L".rsg") || !_wcsicmp(p + n - 4, L".rcp"));
}
static int is_save_a(const char *p)
{
    size_t n = p ? strlen(p) : 0;
    return n > 4 && (!_stricmp(p + n - 4, ".rsg") || !_stricmp(p + n - 4, ".rcp"));
}
static void track_add(HANDLE h, const wchar_t *path)
{
    wchar_t full[MAX_PATH];
    if (!GetFullPathNameW(path, MAX_PATH, full, NULL)) wcsncpy(full, path, MAX_PATH - 1), full[MAX_PATH - 1] = 0;
    EnterCriticalSection(&g_lock);
    for (int i = 0; i < MAXH; i++)
        if (!g_t[i].h) {
            memset(&g_t[i], 0, sizeof g_t[i]); g_t[i].h = h; wcscpy(g_t[i].path, full);
            fd_stream_reset(&g_t[i].rd); fd_stream_reset(&g_t[i].wr);
            InterlockedIncrement(&g_count); break;
        }
    LeaveCriticalSection(&g_lock);
}
static Track *track_find(HANDLE h)      /* call with g_lock held */
{
    for (int i = 0; i < MAXH; i++) if (g_t[i].h == h) return &g_t[i];
    return NULL;
}

/* What Derrin was in each save before we changed him, by file: a save is only ever
 * put back to its own originals, and one we never changed is written as it is. */
#define MAXSAVES 32
static struct { wchar_t path[MAX_PATH]; FdStream orig; } g_saves[MAXSAVES];
static int g_nSaves;
static const FdStream *originals(const wchar_t *path)      /* call with g_lock held */
{
    for (int i = 0; i < g_nSaves; i++) if (!_wcsicmp(g_saves[i].path, path)) return &g_saves[i].orig;
    return NULL;
}
static void remember(const wchar_t *path, const FdStream *rd)
{
    for (int i = 0; i < g_nSaves; i++) if (!_wcsicmp(g_saves[i].path, path)) { g_saves[i].orig = *rd; return; }
    int i = g_nSaves < MAXSAVES ? g_nSaves++ : MAXSAVES - 1;
    wcscpy(g_saves[i].path, path); g_saves[i].orig = *rd;
}

/* ---- hooks ---- */
typedef HANDLE (WINAPI *CreateFileW_t)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
typedef HANDLE (WINAPI *CreateFileA_t)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
typedef BOOL (WINAPI *ReadFile_t)(HANDLE, LPVOID, DWORD, LPDWORD, LPOVERLAPPED);
typedef BOOL (WINAPI *WriteFile_t)(HANDLE, LPCVOID, DWORD, LPDWORD, LPOVERLAPPED);
typedef BOOL (WINAPI *CloseHandle_t)(HANDLE);
static CreateFileW_t g_nCreateW; static CreateFileA_t g_nCreateA;
static ReadFile_t g_nRead; static WriteFile_t g_nWrite; static CloseHandle_t g_nClose;

static HANDLE WINAPI my_CreateFileW(LPCWSTR p, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES sa, DWORD c, DWORD f, HANDLE t)
{
    HANDLE h = g_nCreateW(p, a, s, sa, c, f, t);
    if (h != INVALID_HANDLE_VALUE && is_save_w(p)) track_add(h, p);
    return h;
}
static HANDLE WINAPI my_CreateFileA(LPCSTR p, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES sa, DWORD c, DWORD f, HANDLE t)
{
    HANDLE h = g_nCreateA(p, a, s, sa, c, f, t);
    if (h != INVALID_HANDLE_VALUE && is_save_a(p)) {
        wchar_t w[MAX_PATH];
        if (MultiByteToWideChar(CP_ACP, 0, p, -1, w, MAX_PATH)) track_add(h, w);
    }
    return h;
}
static BOOL WINAPI my_ReadFile(HANDLE h, LPVOID buf, DWORD n, LPDWORD got, LPOVERLAPPED ov)
{
    BOOL ok = g_nRead(h, buf, n, got, ov);
    if (!g_count || !ok || ov || !got || !*got) return ok;
    int changed = 0;
    EnterCriticalSection(&g_lock);
    Track *t = track_find(h);
    if (t) {
        t->any = 1;
        changed = fd_patch_read(&t->rd, (uint8_t *)buf, *got);
        if (changed && t->rd.haveOrig) remember(t->path, &t->rd);
    }
    LeaveCriticalSection(&g_lock);
    if (changed) {
        logf_(L"[FemaleDerrin] Derrin switched to the female body as the save loaded.");
        if (!InterlockedExchange(&g_announced, 1)) notify(L"Darrinette: on", HEARTH_NOTE_INFO);
    }
    return ok;
}
static BOOL WINAPI my_WriteFile(HANDLE h, LPCVOID buf, DWORD n, LPDWORD put, LPOVERLAPPED ov)
{
    if (!g_count || !buf || !n || ov) return g_nWrite(h, buf, n, put, ov);   /* the game saves synchronously */
    uint8_t *copy = NULL;
    struct { uint32_t back; uint8_t val; } fix[FD_HDR];
    int nFix = 0;
    LARGE_INTEGER at = { 0 };
    EnterCriticalSection(&g_lock);
    Track *t = track_find(h);
    if (t && (copy = (uint8_t *)malloc(n)) != NULL) {
        memcpy(copy, buf, n);
        if (fd_restore_write(&t->wr, originals(t->path), copy, n))
            logf_(L"[FemaleDerrin] Derrin saved as he was (the save file stays unchanged).");
        nFix = t->wr.nFix;
        for (int k = 0; k < nFix; k++) { fix[k].back = t->wr.fix[k].back; fix[k].val = t->wr.fix[k].val; }
        if (nFix && !SetFilePointerEx(h, at, &at, FILE_CURRENT)) nFix = -1;
    }
    LeaveCriticalSection(&g_lock);
    BOOL ok = g_nWrite(h, copy ? copy : buf, n, put, ov);
    free(copy);
    /* Derrin's record was split across this write and the last: put back the bytes the last one wrote */
    if (ok && nFix > 0) {
        LARGE_INTEGER end = { 0 }, pos;
        SetFilePointerEx(h, end, &end, FILE_CURRENT);
        for (int k = 0; k < nFix; k++) {
            DWORD w = 0;
            pos.QuadPart = at.QuadPart - fix[k].back;
            if (!SetFilePointerEx(h, pos, NULL, FILE_BEGIN) || !WriteFile(h, &fix[k].val, 1, &w, NULL) || w != 1) nFix = -1;
        }
        SetFilePointerEx(h, end, NULL, FILE_BEGIN);
    }
    if (nFix < 0) logf_(L"[FemaleDerrin] Couldn't finish putting Derrin back in a save split across two writes - check the save.");
    return ok;
}
static BOOL WINAPI my_CloseHandle(HANDLE h)
{
    if (g_count) {
        EnterCriticalSection(&g_lock);
        Track *t = track_find(h);
        if (t) {
            if (t->any && !t->rd.patched && !t->rd.haveOrig)
                logf_(L"[FemaleDerrin] A save was read without Derrin in it (fine for a new game or the arena).");
            t->h = NULL; InterlockedDecrement(&g_count);
        }
        LeaveCriticalSection(&g_lock);
    }
    return g_nClose(h);
}

/* ---- Exanima.exe's kernel32 import slots ---- */
static void **import_slot(uint8_t *base, const char *dll, const char *fn)
{
    IMAGE_DOS_HEADER *d = (IMAGE_DOS_HEADER *)base;
    IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(base + d->e_lfanew);
    IMAGE_DATA_DIRECTORY dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return NULL;
    for (IMAGE_IMPORT_DESCRIPTOR *im = (IMAGE_IMPORT_DESCRIPTOR *)(base + dir.VirtualAddress); im->Name; im++) {
        if (_stricmp((const char *)(base + im->Name), dll)) continue;
        IMAGE_THUNK_DATA64 *names = (IMAGE_THUNK_DATA64 *)(base + (im->OriginalFirstThunk ? im->OriginalFirstThunk : im->FirstThunk));
        void **slots = (void **)(base + im->FirstThunk);
        for (int i = 0; names[i].u1.AddressOfData; i++) {
            if (IMAGE_SNAP_BY_ORDINAL64(names[i].u1.Ordinal)) continue;
            IMAGE_IMPORT_BY_NAME *ib = (IMAGE_IMPORT_BY_NAME *)(base + names[i].u1.AddressOfData);
            if (!strcmp((const char *)ib->Name, fn)) return &slots[i];
        }
    }
    return NULL;
}

/* the "jmp [slot]" stub in the game's code, or NULL */
static uint8_t *find_stub(uint8_t *base, void **slot)
{
    IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, s++) {
        if (!(s->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        uint8_t *a = base + s->VirtualAddress, *e = a + s->Misc.VirtualSize - 6;
        for (uint8_t *p = a; p < e; p++)
            if (p[0] == 0xFF && p[1] == 0x25) { int32_t r; memcpy(&r, p + 2, 4); if (p + 6 + r == (uint8_t *)slot) return p; }
    }
    return NULL;
}

#define MAXSITES 256
static void *g_siteNext[MAXSITES];
static int g_nSites;

/* every CALL to `stub` -> `mine`; returns calls hooked, -1 on a refusal */
static int hook_calls(const HearthCallHookApiV1 *calls, uint8_t *base, uint8_t *stub, void *mine, const char *name)
{
    IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
    int n = 0, shared = 0;
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, s++) {
        if (!(s->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        uint8_t *a = base + s->VirtualAddress, *e = a + s->Misc.VirtualSize - 5;
        for (uint8_t *p = a; p < e; p++) {
            if (p[0] != 0xE8) continue;
            int32_t r; memcpy(&r, p + 1, 4);
            if (p + 5 + r != stub) continue;
            if (g_nSites >= MAXSITES) { logf_(L"[FemaleDerrin] Too many calls to %hs.", name); return -1; }
            HearthHookResult rs; memset(&rs, 0, sizeof rs); rs.size = sizeof rs;
            int e2 = calls->Install(MOD_ID, p, stub, mine, &g_siteNext[g_nSites++], &rs);
            if (e2 != 0) { logf_(L"[FemaleDerrin] Hearth refused the call to %hs at +0x%X (error %d).", name, (unsigned)(p - base), e2); return -1; }
            if (rs.flags & 4) shared++;
            n++;
        }
    }
    logf_(L"[FemaleDerrin] Hooked %hs: %d call%ls through Hearth%ls.", name, n, n == 1 ? L"" : L"s",
          shared ? L" (some shared with another mod - it is skipped for these calls)" : L"");
    return n;
}

typedef struct { const char *name; void *mine; void **next; int required; } HookDef;

__declspec(dllexport) void HearthModInitialize(const HearthInitV1 *ctx)
{
    g_log = ctx ? ctx->log : NULL;
    InitializeCriticalSection(&g_lock);
    HMODULE hc = GetModuleHandleW(L"HearthCore.dll");
    HearthGetApiFn getHooks = hc ? (HearthGetApiFn)(void *)GetProcAddress(hc, "HearthGetHooksApi") : NULL;
    HearthGetApiFn getCalls = hc ? (HearthGetApiFn)(void *)GetProcAddress(hc, "HearthGetCallHookApi") : NULL;
    HearthGetApiFn getNotify = hc ? (HearthGetApiFn)(void *)GetProcAddress(hc, "HearthGetNotifyApi") : NULL;
    const HearthHooksApiV1 *hooks = getHooks ? (const HearthHooksApiV1 *)getHooks(1) : NULL;
    const HearthCallHookApiV1 *calls = getCalls ? (const HearthCallHookApiV1 *)getCalls(1) : NULL;
    g_notify = getNotify ? (const HearthNotifyApiV1 *)getNotify(1) : NULL;
    logf_(L"[FemaleDerrin] %ls starting.", MOD_VER);
    if (!hooks || !calls) { notify(L"Darrinette: this Hearth Loader has no hook service - not started.", HEARTH_NOTE_BAD); return; }

    uint8_t *exe = (uint8_t *)GetModuleHandleW(NULL);
    HookDef defs[] = {
        { "CreateFileW", (void *)my_CreateFileW, (void **)&g_nCreateW, 0 },
        { "CreateFileA", (void *)my_CreateFileA, (void **)&g_nCreateA, 0 },
        { "ReadFile",    (void *)my_ReadFile,    (void **)&g_nRead, 1 },
        { "WriteFile",   (void *)my_WriteFile,   (void **)&g_nWrite, 1 },
        { "CloseHandle", (void *)my_CloseHandle, (void **)&g_nClose, 1 },
    };
    int opened = 0;
    /* first: where each call should go on to (kernel32's own function, as the stub would) */
    for (unsigned i = 0; i < sizeof defs / sizeof defs[0]; i++) {
        void **slot = import_slot(exe, "kernel32.dll", defs[i].name);
        *defs[i].next = slot ? *slot : NULL;
        if (!*defs[i].next && defs[i].required) { logf_(L"[FemaleDerrin] Exanima.exe doesn't import %hs.", defs[i].name); goto fail; }
    }
    for (unsigned i = 0; i < sizeof defs / sizeof defs[0]; i++) {
        if (!*defs[i].next) continue;
        uint8_t *stub = find_stub(exe, import_slot(exe, "kernel32.dll", defs[i].name));
        if (!stub) { logf_(L"[FemaleDerrin] No call stub for %hs in this game version.", defs[i].name); if (defs[i].required) goto fail; continue; }
        int n = hook_calls(calls, exe, stub, defs[i].mine, defs[i].name);
        if (n < 0 || (n == 0 && defs[i].required)) goto fail;
        if (i < 2) opened += n;
    }
    if (!opened) { logf_(L"[FemaleDerrin] No calls that open files were found."); goto fail; }
    logf_(L"[FemaleDerrin] Ready: Derrin will be female when a save loads.");
    return;
fail:
    { HearthReleaseResult rr; memset(&rr, 0, sizeof rr); rr.size = sizeof rr; hooks->ReleaseOwner(MOD_ID, &rr); }
    InterlockedExchange(&g_count, 0);
    notify(L"Darrinette couldn't start - see the Hearth log. Your save is untouched.", HEARTH_NOTE_BAD);
}
