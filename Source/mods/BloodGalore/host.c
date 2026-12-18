/*
 * Cruor on Hearth - the Hearth Loader mod that runs Cruor 1.0.1 (cruor.dll, unchanged).
 *
 * Cruor was made for the Exanima Modding Toolkit (EMTK). This mod loads our stand-in
 * for EMTK's framework (Mods\Cruor\emf.dll), gives it a backend that makes every game
 * change through Hearth (CALL hooks at each place the game calls a hooked function,
 * a pointer hook for the one reached through a class table, and Hearth code patches),
 * then loads cruor.dll and enables it.
 *
 * Cruor's keys and files are redirected in cruor.dll's own import table (not game code):
 * F10 (Cruor's stream) = held while the debug Spray is on; F8 (clear) and F5 (on/off) = the F10 page's debug buttons,
 * and its settings and log files live in HearthLoader\Config\Cruor.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "hearth_sdk.h"
#include "emf/emf.h"
#include "hookmap.h"
#include "keys.h"
#include "settings.h"
#include "spin.h"

#define OWNER L"BloodGalore"

static HearthLogFn g_log;
static const HearthNotifyApiV1 *g_notify;
static const HearthHooksApiV1 *g_hooks;
static const HearthCallHookApiV1 *g_calls;
static const HearthPatchApiV1 *g_patch;
static HearthInputCapturedFn g_inputCaptured;
static HearthMenuOpenFn g_menuOpen;
static uint8_t *g_exe;
static wchar_t g_cfg[MAX_PATH];

static void logw(const wchar_t *fmt, ...)
{
    wchar_t b[512]; va_list a; va_start(a, fmt); _vsnwprintf(b, 511, fmt, a); va_end(a); b[511] = 0;
    if (g_log) g_log(b);
}
static void loga(const char *line) { logw(L"[BloodGalore] %hs", line); }
static void notify(const wchar_t *t, int kind) { if (g_notify) g_notify->Notify(t, kind); logw(L"[BloodGalore] %ls", t); }

/* ---- backend: hooks through Hearth ---- */
#define MAX_SITES 512
static void *g_next[MAX_SITES];          /* Hearth's "call on" variable for each installed site */
static struct { uint32_t target, handle; } g_inst[MAX_SITES];
static int g_nInst;

static void *heap_alloc(size_t n) { return HeapAlloc(GetProcessHeap(), 0, n); }

static const CruorHookSite *site_for(uint32_t rva)
{
    for (uint32_t i = 0; i < g_cruorHookCount; i++) if (g_cruorHooks[i].target == rva) return &g_cruorHooks[i];
    return NULL;
}

static int be_hook_install(const char *name, void *target, void *replacement, void **original)
{
    uint32_t rva = (uint32_t)((uint8_t *)target - g_exe);
    const CruorHookSite *s = site_for(rva);
    if (!s || (!s->nCalls && !s->nSlots)) { logw(L"[BloodGalore] Hook %hs at +0x%X isn't in the map for this game version - skipped.", name, rva); return -20; }
    int first = g_nInst, shared = 0;
    void *orig = target;
    for (uint32_t i = 0; i < s->nCalls; i++) {
        if (g_nInst >= MAX_SITES) goto undo;
        HearthHookResult r; memset(&r, 0, sizeof r); r.size = sizeof r;
        int e = g_calls->Install(OWNER, g_exe + s->calls[i], target, replacement, &g_next[g_nInst], &r);
        if (e != 0) { logw(L"[BloodGalore] Hook %hs: Hearth refused the call at +0x%X (error %d).", name, s->calls[i], e); goto undo; }
        if (r.flags & 4) shared++;
        g_inst[g_nInst].target = rva; g_inst[g_nInst].handle = r.handle; g_nInst++;
    }
    for (uint32_t i = 0; i < s->nSlots; i++) {
        if (g_nInst >= MAX_SITES) goto undo;
        HearthPtrHookRequest q; memset(&q, 0, sizeof q);
        q.size = sizeof q; q.version = 1; q.slot = (void **)(g_exe + s->slots[i]); q.expected = target;
        q.replacement = replacement; q.next = &g_next[g_nInst];
        HearthHookResult r; memset(&r, 0, sizeof r); r.size = sizeof r;
        int e = g_hooks->InstallPointer(OWNER, &q, &r);
        if (e != 0) { logw(L"[BloodGalore] Hook %hs: Hearth refused the table slot at +0x%X (error %d).", name, s->slots[i], e); goto undo; }
        if (r.flags & 4) { shared++; orig = g_next[g_nInst]; }   /* another mod is below us: call on through it */
        g_inst[g_nInst].target = rva; g_inst[g_nInst].handle = r.handle; g_nInst++;
    }
    *original = orig;
    logw(L"[BloodGalore] Hooked %hs (+0x%X) at %u call%ls and %u table slot%ls through Hearth%ls.", name, rva,
         s->nCalls, s->nCalls == 1 ? L"" : L"s", s->nSlots, s->nSlots == 1 ? L"" : L"s", shared ? L" (shared with another mod)" : L"");
    return 0;
undo:
    while (g_nInst > first) { g_nInst--; g_hooks->Remove(OWNER, g_inst[g_nInst].handle); }
    return -1;
}
static int be_hook_remove(const char *name, void *target)
{
    (void)name;
    uint32_t rva = (uint32_t)((uint8_t *)target - g_exe);
    int rc = 0;
    for (int i = 0; i < g_nInst; i++)
        if (g_inst[i].target == rva && g_inst[i].handle) { if (g_hooks->Remove(OWNER, g_inst[i].handle) != 0) rc = -1; g_inst[i].handle = 0; }
    return rc;
}

#define MAX_PATCHES 16
static struct { uint8_t *at; uint32_t handle; } g_patches[MAX_PATCHES];
static int be_patch_apply(uint8_t *at, const uint8_t *bytes, size_t len, uint8_t *saved)
{
    if (!g_patch) { logw(L"[BloodGalore] This Hearth Loader has no code patch service - patch skipped."); return -1; }
    memcpy(saved, at, len);
    HearthHookResult r; memset(&r, 0, sizeof r); r.size = sizeof r;
    int e = g_patch->Patch(OWNER, at, saved, (uint32_t)len, 0, bytes, (uint32_t)len, &r);
    if (e != 0) { logw(L"[BloodGalore] Hearth refused the patch at +0x%X (error %d).", (unsigned)(at - g_exe), e); return e; }
    for (int i = 0; i < MAX_PATCHES; i++) if (!g_patches[i].at) { g_patches[i].at = at; g_patches[i].handle = r.handle; break; }
    logw(L"[BloodGalore] Patched %u bytes at +0x%X through Hearth.", (unsigned)len, (unsigned)(at - g_exe));
    return 0;
}
static int be_patch_revert(uint8_t *at, const uint8_t *saved, size_t len)
{
    (void)saved; (void)len;
    for (int i = 0; i < MAX_PATCHES; i++)
        if (g_patches[i].at == at) { int e = g_hooks->Remove(OWNER, g_patches[i].handle); g_patches[i].at = NULL; return e; }
    return -1;
}
static int be_setting_bool(const char *key, int *found) { (void)key; *found = 0; return 0; }

/* ---- cruor.dll's imports: keys and files ---- */
typedef SHORT (WINAPI *GetAsyncKeyState_t)(int);
typedef HANDLE (WINAPI *CreateFileW_t)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
typedef BOOL (WINAPI *CreateDirectoryW_t)(LPCWSTR, LPSECURITY_ATTRIBUTES);
typedef HANDLE (WINAPI *FindFirstFileExW_t)(LPCWSTR, FINDEX_INFO_LEVELS, LPVOID, FINDEX_SEARCH_OPS, LPVOID, DWORD);
static GetAsyncKeyState_t g_realKey;
static CreateFileW_t g_realCreate;
static CreateDirectoryW_t g_realMkdir;
static FindFirstFileExW_t g_realFind;

/* Is the player's character in the world? (Exanima 0.9.5.2: player pointer at +0x4F0830,
 * position at +0x240 - what Cruor itself reads.) Keeps Testing mode quiet at menus and loading. */
static int player_ready(void)
{
    uint8_t *ch = *(uint8_t *volatile *)(g_exe + 0x4F0830);
    if (!ch) return 0;
    MEMORY_BASIC_INFORMATION m;
    if (!VirtualQuery(ch + 0x240, &m, sizeof m) || m.State != MEM_COMMIT || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD))
        || ch + 0x24C > (uint8_t *)m.BaseAddress + m.RegionSize) return 0;
    return cruor_pos_ok((const float *)(ch + 0x240));
}

static short real_key(int vk) { return g_realKey(vk); }
static SHORT WINAPI my_GetAsyncKeyState(int vk)
{
    KeyState s;
    s.testStream = vk == 0x79 && cruor_settings_test_stream() && player_ready();
    s.menuOpen = (g_menuOpen && g_menuOpen()) || (g_inputCaptured && g_inputCaptured());
    static KeyPulse clear, onoff;              /* F10 button clicks, as presses Cruor notices */
    s.clearDown = s.onOffDown = 0;
    if (vk == 0x77) { cruor_pulse_add(&clear, cruor_settings_take_clicks(0)); s.clearDown = cruor_pulse_query(&clear); }
    if (vk == 0x74) { cruor_pulse_add(&onoff, cruor_settings_take_clicks(1)); s.onOffDown = cruor_pulse_query(&onoff); }
    return cruor_map_key(vk, &s, real_key);
}

/* Cruor's paths -> HearthLoader\Config\Cruor: "...mods\Cruor\<file>", "...\Cruor-log.txt", "...\mods\Cruor", "...\mods" */
static const wchar_t *redirect(const wchar_t *p, wchar_t *out)
{
    if (!p) return p;
    static const wchar_t *const files[] = { L"Cruor-settings.txt", L"Cruor-log.txt", L"blood-log.txt" };
    size_t n = wcslen(p);
    const wchar_t *base = p + n;
    while (base > p && base[-1] != L'\\' && base[-1] != L'/') base--;
    for (int i = 0; i < 3; i++)
        if (!_wcsicmp(base, files[i])) { _snwprintf(out, MAX_PATH - 1, L"%ls\\%ls", g_cfg, files[i]); out[MAX_PATH - 1] = 0; return out; }
    if (n >= 10 && !_wcsicmp(p + n - 10, L"mods\\Cruor") && (n == 10 || p[n - 11] == L'\\' || p[n - 11] == L'/')) return g_cfg;
    return p;
}
static HANDLE WINAPI my_CreateFileW(LPCWSTR p, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES sa, DWORD c, DWORD f, HANDLE t)
{
    wchar_t b[MAX_PATH]; return g_realCreate(redirect(p, b), a, s, sa, c, f, t);
}
static BOOL WINAPI my_CreateDirectoryW(LPCWSTR p, LPSECURITY_ATTRIBUTES sa)
{
    wchar_t b[MAX_PATH]; const wchar_t *r = redirect(p, b);
    if (r == g_cfg) { SetLastError(ERROR_ALREADY_EXISTS); return FALSE; }
    size_t n = p ? wcslen(p) : 0;     /* "...\mods" on its own: don't make a mods folder in the game folder */
    if (n >= 4 && !_wcsicmp(p + n - 4, L"mods") && (n == 4 || p[n - 5] == L'\\' || p[n - 5] == L'/')) { SetLastError(ERROR_ALREADY_EXISTS); return FALSE; }
    return g_realMkdir(r, sa);
}
static HANDLE WINAPI my_FindFirstFileExW(LPCWSTR p, FINDEX_INFO_LEVELS l, LPVOID d, FINDEX_SEARCH_OPS o, LPVOID f, DWORD fl)
{
    wchar_t b[MAX_PATH]; return g_realFind(redirect(p, b), l, d, o, f, fl);
}

/* ---- Testing mode: Cruor's test spray turns around the player ----
 * In cruor.dll 1.0.1 the spray is one call to its own emitter (+0x4D520) at +0x2D904,
 * at most every 120 ms (+0x2D710). Our own module, not the game: the call goes through
 * a jump in cruor's unused code padding (+0xA8590) to my_emit, which turns the direction. */
#define SPIN_PERIOD 1.5          /* seconds per full turn */
typedef void (*Emit_t)(float *origin, float *dir, float amount, float floorY, float k);
static Emit_t g_emit;
static void my_emit(float *origin, float *dir, float amount, float floorY, float k)
{
    static unsigned n;
    if (cruor_settings_test_stream()) {
        double now = (double)GetTickCount64() / 1000.0;
        if (n++ & 1) cruor_fountain(origin, dir, now, SPIN_PERIOD);   /* every other spray rains back onto you */
        else cruor_spin(origin, dir, now, SPIN_PERIOD);
    }
    g_emit(origin, dir, amount, floorY, k);
}
static int write_code(uint8_t *at, const void *bytes, size_t n)
{
    DWORD old;
    if (!VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &old)) return 0;
    memcpy(at, bytes, n);
    VirtualProtect(at, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, n);
    return 1;
}
static void spin_patch(uint8_t *cr)
{
    static const uint8_t call[5] = { 0xE8, 0x17, 0xFC, 0x01, 0x00 };
    static const uint8_t rate[6] = { 0x41, 0xB9, 0x00, 0x0E, 0x27, 0x07 };    /* mov r9d, 120 ms */
    static const uint8_t zero[14] = { 0 };
    uint8_t *site = cr + 0x2D904, *pad = cr + 0xA8590, *lim = cr + 0x2D70E;
    if (memcmp(site, call, 5) || memcmp(lim, rate, 6) || memcmp(pad, zero, 14)) {
        logw(L"[BloodGalore] This cruor.dll isn't the one the spinning test spray was made for - the spray won't turn.");
        return;
    }
    g_emit = (Emit_t)(void *)(cr + 0x4D520);
    uint8_t jmp[14] = { 0xFF, 0x25, 0, 0, 0, 0 };
    void *dst = (void *)my_emit; memcpy(jmp + 6, &dst, 8);
    int32_t rel = (int32_t)(pad - (site + 5));
    uint32_t ns = 30000000;                                                   /* 30 ms: a smooth ring */
    if (!write_code(pad, jmp, 14) || !write_code(site + 1, &rel, 4) || !write_code(lim + 2, &ns, 4)) {
        logw(L"[BloodGalore] Couldn't set up the spinning test spray (Windows error %u).", GetLastError());
        return;
    }
    logw(L"[BloodGalore] Testing mode spray turns around the player and rains back onto them (a full turn every %.1f s).", SPIN_PERIOD);
}

/* Blood on characters (you, Darrinette, everyone): Cruor 1.0.1 walks the game's character
 * list (+0x68) but takes its length from the next list (+0x70), so in Exanima 0.9.5.2 it
 * finds no characters, or too few. One byte in cruor.dll: mov eax,[rdi+0x70] -> [rdi+0x60]. */
static void body_list_patch(uint8_t *cr)
{
    static const uint8_t was[10] = { 0x8B, 0x47, 0x70, 0x31, 0xC9, 0x85, 0xC0, 0x0F, 0x4F, 0xC8 };
    uint8_t *at = cr + 0x2441F;
    if (memcmp(at, was, sizeof was)) { logw(L"[BloodGalore] This cruor.dll isn't the one the blood-on-characters fix was made for - left as is."); return; }
    uint8_t b = 0x60;
    if (!write_code(at + 2, &b, 1)) { logw(L"[BloodGalore] Couldn't apply the blood-on-characters fix (Windows error %u).", GetLastError()); return; }
    logw(L"[BloodGalore] Blood can land on characters (character list fix for Exanima 0.9.5.2).");
}

/* replace one import of `mod` (by name); returns the old function or NULL */
static void *patch_import(HMODULE mod, const char *dll, const char *fn, void *mine)
{
    uint8_t *base = (uint8_t *)mod;
    IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_DATA_DIRECTORY dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    for (IMAGE_IMPORT_DESCRIPTOR *im = (IMAGE_IMPORT_DESCRIPTOR *)(base + dir.VirtualAddress); dir.VirtualAddress && im->Name; im++) {
        if (_stricmp((const char *)(base + im->Name), dll)) continue;
        IMAGE_THUNK_DATA64 *names = (IMAGE_THUNK_DATA64 *)(base + (im->OriginalFirstThunk ? im->OriginalFirstThunk : im->FirstThunk));
        void **slots = (void **)(base + im->FirstThunk);
        for (int i = 0; names[i].u1.AddressOfData; i++) {
            if (IMAGE_SNAP_BY_ORDINAL64(names[i].u1.Ordinal)) continue;
            if (strcmp((const char *)((IMAGE_IMPORT_BY_NAME *)(base + names[i].u1.AddressOfData))->Name, fn)) continue;
            DWORD old; void *prev = slots[i];
            if (!VirtualProtect(&slots[i], sizeof(void *), PAGE_READWRITE, &old)) return NULL;
            slots[i] = mine;
            VirtualProtect(&slots[i], sizeof(void *), old, &old);
            return prev;
        }
    }
    return NULL;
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
    if (!hc || !ctx) return;
    g_notify = (const HearthNotifyApiV1 *)api(hc, "HearthGetNotifyApi");
    g_hooks = (const HearthHooksApiV1 *)api(hc, "HearthGetHooksApi");
    g_calls = (const HearthCallHookApiV1 *)api(hc, "HearthGetCallHookApi");
    g_patch = (const HearthPatchApiV1 *)api(hc, "HearthGetPatchApi");
    const HearthSettingsApiV1 *settings = (const HearthSettingsApiV1 *)api(hc, "HearthGetSettingsApi");
    const HearthAddressApiV1 *addr = (const HearthAddressApiV1 *)api(hc, "HearthGetAddressApi");
    g_inputCaptured = (HearthInputCapturedFn)(void *)GetProcAddress(hc, "HearthInputCaptured");
    g_menuOpen = (HearthMenuOpenFn)(void *)GetProcAddress(hc, "HearthMenuOpen");
    g_exe = (uint8_t *)GetModuleHandleW(NULL);
    logw(L"[BloodGalore] Blood Galore starting (Cruor 1.0.1 blood engine).");

    if (!g_hooks || !g_calls || !settings) { notify(L"Blood Galore needs a newer Hearth Loader - not started.", HEARTH_NOTE_BAD); return; }
    const wchar_t *ver = addr && addr->Version ? addr->Version() : L"?";
    if (wcscmp(ver, CRUOR_MAP_GAME) != 0) {
        logw(L"[BloodGalore] Game version %ls, but this build is for %ls.", ver, CRUOR_MAP_GAME);
        notify(L"Blood Galore: this Exanima version isn't supported - blood is the game's own.", HEARTH_NOTE_BAD);
        return;
    }

    wcsncpy(g_cfg, ctx->configDir, MAX_PATH - 1);
    {   /* carry Cruor's settings over (its F10 page and its own settings file) */
        static const wchar_t *const from[] = { L"Cruor\\Cruor.ini", L"Cruor\\Cruor-settings.txt" };
        static const wchar_t *const to[] = { L"BloodGalore.ini", L"Cruor-settings.txt" };
        for (int i = 0; i < 2; i++) {
            wchar_t a[MAX_PATH], b[MAX_PATH];
            _snwprintf(a, MAX_PATH - 1, L"%ls\\..\\%ls", g_cfg, from[i]); a[MAX_PATH - 1] = 0;
            _snwprintf(b, MAX_PATH - 1, L"%ls\\%ls", g_cfg, to[i]); b[MAX_PATH - 1] = 0;
            CreateDirectoryW(g_cfg, NULL);
            if (CopyFileW(a, b, TRUE)) logw(L"[BloodGalore] Took over Cruor's %ls.", to[i]);
        }
    }
    CreateDirectoryW(g_cfg, NULL);
    wchar_t path[MAX_PATH];
    _snwprintf(path, MAX_PATH - 1, L"%ls\\Cruor-settings.txt", g_cfg); path[MAX_PATH - 1] = 0;
    cruor_settings_register(settings, path, g_log);

    _snwprintf(path, MAX_PATH - 1, L"%ls\\Mods\\BloodGalore\\emf.dll", ctx->loaderDir); path[MAX_PATH - 1] = 0;
    HMODULE emf = LoadLibraryExW(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    void (*setBackend)(const EmfBackend *) = emf ? (void (*)(const EmfBackend *))(void *)GetProcAddress(emf, "emf_set_backend") : NULL;
    if (!setBackend) { logw(L"[BloodGalore] Couldn't load %ls (Windows error %u).", path, GetLastError()); notify(L"Blood Galore couldn't start - see the Hearth log.", HEARTH_NOTE_BAD); return; }
    IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(g_exe + ((IMAGE_DOS_HEADER *)g_exe)->e_lfanew);
    EmfBackend be = { g_exe, nt->OptionalHeader.SizeOfImage, heap_alloc, be_hook_install, be_hook_remove,
                      be_patch_apply, be_patch_revert, be_setting_bool, loga };
    setBackend(&be);

    _snwprintf(path, MAX_PATH - 1, L"%ls\\Mods\\BloodGalore\\cruor.dll", ctx->loaderDir); path[MAX_PATH - 1] = 0;
    HMODULE cruor = LoadLibraryExW(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!cruor) {
        logw(L"[BloodGalore] Couldn't load %ls (Windows error %u). On Windows, it needs the Microsoft Visual C++ runtime (2015-2022, x64).", path, GetLastError());
        notify(L"Blood Galore couldn't start - see the Hearth log.", HEARTH_NOTE_BAD); return;
    }
    g_realKey = (GetAsyncKeyState_t)patch_import(cruor, "USER32.dll", "GetAsyncKeyState", (void *)my_GetAsyncKeyState);
    g_realCreate = (CreateFileW_t)patch_import(cruor, "KERNEL32.dll", "CreateFileW", (void *)my_CreateFileW);
    g_realMkdir = (CreateDirectoryW_t)patch_import(cruor, "KERNEL32.dll", "CreateDirectoryW", (void *)my_CreateDirectoryW);
    g_realFind = (FindFirstFileExW_t)patch_import(cruor, "KERNEL32.dll", "FindFirstFileExW", (void *)my_FindFirstFileExW);
    if (!g_realKey) logw(L"[BloodGalore] cruor.dll's GetAsyncKeyState import wasn't found - its keys are not remapped.");
    if (!g_realCreate || !g_realMkdir || !g_realFind) logw(L"[BloodGalore] Some of cruor.dll's file imports weren't found - its files may land in the game folder.");

    spin_patch((uint8_t *)cruor);
    body_list_patch((uint8_t *)cruor);

    bool (*enable)(void) = (bool (*)(void))(void *)GetProcAddress(cruor, "enable");
    if (!enable) { notify(L"Blood Galore couldn't start: cruor.dll has no enable().", HEARTH_NOTE_BAD); return; }
    bool ok = enable();
    logw(L"[BloodGalore] enable() returned %ls; %d game hooks in place through Hearth.", ok ? L"true" : L"false", g_nInst);
    if (!ok) notify(L"Blood Galore didn't start - see the Hearth log.", HEARTH_NOTE_BAD);
    else notify(L"Blood Galore: on", HEARTH_NOTE_INFO);
}
