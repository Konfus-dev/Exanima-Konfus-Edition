/*
 * Save Backups - a Hearth Loader mod (Exanima 0.9.5.2 x64), Exanima: Konfus Edition.
 *
 * Exanima keeps one save per character (%APPDATA%\Exanima\ExanimaNNN.rsg, its checkpoint .rcp)
 * and deletes the save when you die. This mod copies each save and checkpoint whenever the game
 * writes it, to %APPDATA%\Exanima\Backups\ExanimaNNN\, keeping the newest few per file. The
 * "Saves" tab in the F10 menu lists the copies and puts one back, and switches the copying off.
 *
 * It only reads and writes files, on its own thread, and changes nothing in the game. To tell
 * whether a game is loaded (a restore then would be overwritten when the game saves on quitting)
 * it reads the game's player pointer.
 */
#include <windows.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hearth_sdk.h"
#include "sbcore.h"

#define MOD_VER L"1.0.0"
/* TSGCharacter* the player: set while a game is loaded, cleared when it unloads (0x1244F4, 0x1259F7,
   0x1704F8) - the same address Better Controls uses (its gameaddr.h, GC_RVA_PLAYER) */
#define RVA_PLAYER 0x4F0830
#define GAME_VERSION L"EX-00602000-F12F27F3"   /* Exanima 0.9.5.2, as Hearth's address library names it */
#define POLL_MS 2000
#define MAXB 1024
#define MAXF 64

static HearthLogFn g_log;
static const HearthNotifyApiV1 *g_notify;
static wchar_t g_saveDir[MAX_PATH], g_backDir[MAX_PATH], g_cfg[MAX_PATH];
static uint8_t *g_exe;                     /* NULL on another game version: then we can't tell if a game is loaded */

static volatile LONG g_enabled = 1, g_keep = 20, g_cfgDirty;
enum { REQ_NONE, REQ_NOW, REQ_RESTORE };
static volatile LONG g_req;
static SbEntry g_reqEntry;                 /* the copy to put back (set before g_req) */
static volatile LONG g_busy;               /* the worker is restoring */
static HANDLE g_wake;

/* the copies on disk, newest first: written by the worker, read by the panel (under g_lock) */
static CRITICAL_SECTION g_lock;
static SbEntry g_list[MAXB];
static int g_n;
static volatile LONG g_gen;                /* goes up each time the list changes */

/* the save files as last seen, to copy each once it has stopped changing */
typedef struct { char name[48]; int64_t size; FILETIME at; int64_t doneSize; FILETIME doneAt; int seen; } Watch;
static Watch g_w[MAXF];

static void logf_(const wchar_t *fmt, ...)
{
    wchar_t b[512]; va_list a; va_start(a, fmt); _vsnwprintf(b, 511, fmt, a); va_end(a); b[511] = 0;
    if (g_log) g_log(b);
}
static void notify(const wchar_t *t, int kind) { if (g_notify) g_notify->Notify(t, kind); else logf_(L"%ls", t); }

static int in_game(void)
{
    return g_exe && *(void *volatile *)(g_exe + RVA_PLAYER) != NULL;
}

/* ---- settings: HearthLoader\Config\SaveBackups\SaveBackups.ini ---- */
static void load_settings(void)
{
    g_enabled = GetPrivateProfileIntW(L"Settings", L"BackUpSaves", 1, g_cfg) != 0;
    g_keep = sb_clamp_keep((int)GetPrivateProfileIntW(L"Settings", L"CopiesKept", 20, g_cfg));
}
static void save_settings(void)
{
    wchar_t v[16];
    WritePrivateProfileStringW(L"Settings", L"BackUpSaves", g_enabled ? L"1" : L"0", g_cfg);
    _snwprintf(v, 15, L"%ld", (long)g_keep); v[15] = 0;
    WritePrivateProfileStringW(L"Settings", L"CopiesKept", v, g_cfg);
}

/* ---- files ---- */
static void widen(const char *s, wchar_t *out, int cap) { MultiByteToWideChar(CP_UTF8, 0, s, -1, out, cap); }

static void save_path(const char *stem, int kind, wchar_t out[MAX_PATH])
{
    wchar_t s[32]; widen(stem, s, 32);
    _snwprintf(out, MAX_PATH - 1, L"%ls\\%ls%hs", g_saveDir, s, sb_ext(kind)); out[MAX_PATH - 1] = 0;
}
static void copy_path(const SbEntry *e, wchar_t out[MAX_PATH])
{
    wchar_t s[32], f[40]; widen(e->stem, s, 32); widen(e->file, f, 40);
    _snwprintf(out, MAX_PATH - 1, L"%ls\\%ls\\%ls", g_backDir, s, f); out[MAX_PATH - 1] = 0;
}

static int file_hash(const wchar_t *path, uint64_t *h, int64_t *size)
{
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    static unsigned char buf[1 << 16];
    uint64_t x = SB_HASH_START; int64_t n = 0; DWORD got;
    while (ReadFile(f, buf, sizeof buf, &got, NULL) && got) { x = sb_hash(buf, got, x); n += got; }
    CloseHandle(f);
    *h = x; if (size) *size = n;
    return 1;
}

/* copy src to dst through dst.tmp, so dst is never half written */
static int copy_over(const wchar_t *src, const wchar_t *dst)
{
    wchar_t tmp[MAX_PATH + 8];
    _snwprintf(tmp, MAX_PATH + 7, L"%ls.tmp", dst); tmp[MAX_PATH + 7] = 0;
    if (!CopyFileW(src, tmp, FALSE)) return 0;
    if (!MoveFileExW(tmp, dst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) { DeleteFileW(tmp); return 0; }
    return 1;
}

/* the copies on disk, read again (worker thread) */
static void refresh(void)
{
    static SbEntry v[MAXB];
    int n = 0;
    wchar_t pat[MAX_PATH];
    _snwprintf(pat, MAX_PATH - 1, L"%ls\\Exanima*", g_backDir); pat[MAX_PATH - 1] = 0;
    WIN32_FIND_DATAW d;
    HANDLE h = FindFirstFileW(pat, &d);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
            char stem[32];
            if (!WideCharToMultiByte(CP_UTF8, 0, d.cFileName, -1, stem, sizeof stem, NULL, NULL) || !sb_slot(stem)) continue;
            wchar_t p2[MAX_PATH];
            _snwprintf(p2, MAX_PATH - 1, L"%ls\\%ls\\*", g_backDir, d.cFileName); p2[MAX_PATH - 1] = 0;
            WIN32_FIND_DATAW f;
            HANDLE h2 = FindFirstFileW(p2, &f);
            if (h2 == INVALID_HANDLE_VALUE) continue;
            do {
                char name[64];
                if (n >= MAXB || (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
                if (!WideCharToMultiByte(CP_UTF8, 0, f.cFileName, -1, name, sizeof name, NULL, NULL)) continue;
                SbEntry e; memset(&e, 0, sizeof e);
                if (!sb_parse_name(name, &e)) continue;
                strcpy(e.stem, stem);
                e.size = (int64_t)f.nFileSizeHigh << 32 | f.nFileSizeLow;
                v[n++] = e;
            } while (FindNextFileW(h2, &f));
            FindClose(h2);
        } while (FindNextFileW(h, &d));
        FindClose(h);
    }
    qsort(v, n, sizeof v[0], sb_newer_first);
    EnterCriticalSection(&g_lock);
    memcpy(g_list, v, n * sizeof v[0]); g_n = n;
    LeaveCriticalSection(&g_lock);
    InterlockedIncrement(&g_gen);
}

/* the newest copy of stem/kind (worker thread; g_list is only written here) */
static const SbEntry *newest(const char *stem, int kind)
{
    for (int i = 0; i < g_n; i++) if (g_list[i].kind == kind && !strcmp(g_list[i].stem, stem)) return &g_list[i];
    return NULL;
}

/* keep the newest g_keep copies of stem/kind */
static void prune(const char *stem, int kind)
{
    int have = 0, keep = sb_clamp_keep(g_keep), gone = 0;
    for (int i = 0; i < g_n; i++) {
        if (g_list[i].kind != kind || strcmp(g_list[i].stem, stem)) continue;
        if (++have <= keep) continue;
        wchar_t p[MAX_PATH]; copy_path(&g_list[i], p);
        if (DeleteFileW(p)) gone++;
    }
    if (gone) { logf_(L"[SaveBackups] %hs%hs: %d old copies removed (keeping %d)", stem, sb_ext(kind), gone, keep); refresh(); }
}

/* copy the save file stem/kind unless the newest copy already holds the same; 1 = it's backed up */
static int back_up(const char *stem, int kind, const wchar_t *src, int why)
{
    uint64_t h, h2; int64_t size;
    if (!file_hash(src, &h, &size) || !size) return 0;
    const SbEntry *last = newest(stem, kind);
    if (last) {
        wchar_t p[MAX_PATH]; copy_path(last, p);
        if (file_hash(p, &h2, NULL) && h2 == h) return 1;           /* nothing new */
    }
    wchar_t dir[MAX_PATH], s[32]; widen(stem, s, 32);
    CreateDirectoryW(g_backDir, NULL);
    _snwprintf(dir, MAX_PATH - 1, L"%ls\\%ls", g_backDir, s); dir[MAX_PATH - 1] = 0;
    CreateDirectoryW(dir, NULL);
    SYSTEMTIME t; GetLocalTime(&t);
    SbEntry e; memset(&e, 0, sizeof e); strcpy(e.stem, stem);
    wchar_t dst[MAX_PATH];
    for (int seq = 1; seq < 100; seq++) {
        char name[40];
        sb_make_name(t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, seq, kind, name);
        sb_parse_name(name, &e);
        copy_path(&e, dst);
        if (GetFileAttributesW(dst) == INVALID_FILE_ATTRIBUTES) break;
    }
    if (!copy_over(src, dst) || !file_hash(dst, &h2, NULL) || h2 != h) {
        logf_(L"[SaveBackups] couldn't copy %ls (error %lu) - trying again later", src, GetLastError());
        DeleteFileW(dst);
        return 0;
    }
    static const wchar_t *whyText[] = { L"the game saved", L"asked for", L"before a restore" };
    logf_(L"[SaveBackups] %hs%hs copied to %hs (%ls)", stem, sb_ext(kind), e.file, whyText[why]);
    refresh();
    prune(stem, kind);
    return 1;
}

static Watch *watch_for(const char *name)
{
    Watch *free_ = NULL;
    for (int i = 0; i < MAXF; i++) {
        if (g_w[i].seen && !strcmp(g_w[i].name, name)) return &g_w[i];
        if (!g_w[i].seen && !free_) free_ = &g_w[i];
    }
    if (free_) { memset(free_, 0, sizeof *free_); strcpy(free_->name, name); free_->seen = 1; free_->doneSize = -1; }
    return free_;
}

/* the save folder: copy each save file that changed and has stayed the same since the last look */
static void scan(int now)
{
    wchar_t pat[MAX_PATH];
    _snwprintf(pat, MAX_PATH - 1, L"%ls\\Exanima*", g_saveDir); pat[MAX_PATH - 1] = 0;
    WIN32_FIND_DATAW d;
    HANDLE h = FindFirstFileW(pat, &d);
    if (h == INVALID_HANDLE_VALUE) return;
    int copied = 0;
    do {
        char name[48], stem[32]; int kind;
        if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (!WideCharToMultiByte(CP_UTF8, 0, d.cFileName, -1, name, sizeof name, NULL, NULL) || !sb_save_file(name, stem, &kind)) continue;
        Watch *w = watch_for(name);
        if (!w) continue;
        int64_t size = (int64_t)d.nFileSizeHigh << 32 | d.nFileSizeLow;
        int same = size == w->size && !CompareFileTime(&d.ftLastWriteTime, &w->at);
        w->size = size; w->at = d.ftLastWriteTime;
        if (!same && !now) continue;                                  /* still being written: next look */
        if (size == w->doneSize && !CompareFileTime(&d.ftLastWriteTime, &w->doneAt)) { copied += now; continue; }   /* done already */
        if (!g_enabled && !now) continue;
        wchar_t src[MAX_PATH]; save_path(stem, kind, src);
        if (back_up(stem, kind, src, now ? 1 : 0)) { w->doneSize = size; w->doneAt = d.ftLastWriteTime; copied++; }
    } while (FindNextFileW(h, &d));
    FindClose(h);
    if (now) notify(copied ? L"Save Backups: your saves are backed up" : L"Save Backups: no save files found to back up", copied ? HEARTH_NOTE_GOOD : HEARTH_NOTE_INFO);
}

static void restore(const SbEntry *e)
{
    char what[96]; wchar_t ww[96];
    sb_describe(e, what, sizeof what); widen(what, ww, 96);
    if (in_game()) { notify(L"Save Backups: quit to the main menu first, then restore", HEARTH_NOTE_BAD); return; }
    wchar_t src[MAX_PATH], dst[MAX_PATH], msg[200];
    copy_path(e, src); save_path(e->stem, e->kind, dst);
    if (GetFileAttributesW(src) == INVALID_FILE_ATTRIBUTES) { notify(L"Save Backups: that copy is gone - pick another", HEARTH_NOTE_BAD); refresh(); return; }
    /* what's there now is kept first, so a restore can be undone */
    if (GetFileAttributesW(dst) != INVALID_FILE_ATTRIBUTES && !back_up(e->stem, e->kind, dst, 2)) {
        notify(L"Save Backups: couldn't back up your current save first - nothing changed", HEARTH_NOTE_BAD); return;
    }
    if (!copy_over(src, dst)) {
        logf_(L"[SaveBackups] restore of %ls to %ls failed (error %lu)", src, dst, GetLastError());
        notify(L"Save Backups: the restore failed - nothing changed", HEARTH_NOTE_BAD); return;
    }
    /* the restored file is a copy already: don't copy it again */
    char name[48]; snprintf(name, sizeof name, "%s%s", e->stem, sb_ext(e->kind));
    WIN32_FILE_ATTRIBUTE_DATA a;
    Watch *w = watch_for(name);
    if (w && GetFileAttributesExW(dst, GetFileExInfoStandard, &a)) {
        w->size = w->doneSize = (int64_t)a.nFileSizeHigh << 32 | a.nFileSizeLow;
        w->at = w->doneAt = a.ftLastWriteTime;
    }
    logf_(L"[SaveBackups] restored %hs to %ls", e->file, dst);
    _snwprintf(msg, 199, L"Save Backups: %ls is back - Continue to play it", ww); msg[199] = 0;
    notify(msg, HEARTH_NOTE_GOOD);
}

static DWORD WINAPI worker(void *p)
{
    (void)p;
    refresh();
    for (;;) {
        WaitForSingleObject(g_wake, POLL_MS);
        if (InterlockedExchange(&g_cfgDirty, 0)) save_settings();
        LONG req = InterlockedExchange(&g_req, REQ_NONE);
        if (req == REQ_RESTORE) { SbEntry e = g_reqEntry; restore(&e); InterlockedExchange(&g_busy, 0); }
        scan(req == REQ_NOW);
    }
    return 0;
}

/* ---- the Saves tab ---- */
static SbEntry g_view[MAXB];
static int g_vn, g_sel = 0, g_confirm;
static LONG g_viewGen = -1;
static SbEntry g_pick;
static wchar_t g_rowText[MAXB][96];

static const wchar_t *row_text(void *user, int row) { (void)user; return row >= 0 && row < g_vn ? g_rowText[row] : L""; }

static void draw(void *user, const HearthUiV1 *ui, HearthUiCtx *c)
{
    (void)user;
    if (g_viewGen != g_gen) {                  /* the list changed: take a copy for this tab */
        EnterCriticalSection(&g_lock);
        g_viewGen = g_gen; g_vn = g_n; memcpy(g_view, g_list, g_n * sizeof g_list[0]);
        LeaveCriticalSection(&g_lock);
        for (int i = 0; i < g_vn; i++) { char t[96]; sb_row_text(&g_view[i], t, sizeof t); widen(t, g_rowText[i], 96); }
        if (g_sel >= g_vn) g_sel = g_vn - 1;
    }
    int playing = in_game(), busy = g_busy || g_req == REQ_RESTORE;

    static const wchar_t *onoff[] = { L"Back up saves: on", L"Off" };
    int sel = g_enabled ? 0 : 1;
    if (ui->Choice(c, onoff, 2, &sel)) { g_enabled = sel == 0; g_cfgDirty = 1; if (g_enabled) SetEvent(g_wake); }
    if (ui->size >= offsetof(HearthUiV1, Slider) + sizeof ui->Slider && ui->Slider) {
        double k = g_keep;
        if (ui->Slider(c, L"Copies kept of each save", &k, 3, 100, 1, L"%.0f")) { g_keep = sb_clamp_keep((int)(k + 0.5)); g_cfgDirty = 1; }
    }

    if (g_confirm) {
        char d[96]; wchar_t w[96], t[256];
        sb_describe(&g_pick, d, sizeof d); widen(d, w, 96);
        _snwprintf(t, 255, L"Put back the %ls? What's there now is backed up first, so you can undo this.", w); t[255] = 0;
        ui->Text(c, t, HEARTH_TEXT_HEADING);
        if (playing) ui->Text(c, L"A game is loaded: quit to the main menu first. The game writes your save when you quit and would overwrite it.", HEARTH_TEXT_WARNING);
        if (ui->Button(c, L"Restore", 1, !playing && !busy)) {
            g_reqEntry = g_pick; InterlockedExchange(&g_busy, 1); InterlockedExchange(&g_req, REQ_RESTORE); SetEvent(g_wake);
            g_confirm = 0;
        }
        ui->SameLine(c);
        if (ui->Button(c, L"Cancel", 0, 1)) g_confirm = 0;
        return;
    }

    ui->Text(c, g_enabled ? L"A copy of your save and checkpoint is made each time the game writes them (when you quit to the menu, and at checkpoints)."
                          : L"Backups are off: no new copies are made. The ones below stay.", HEARTH_TEXT_DIM);
    if (playing) ui->Text(c, L"To restore, quit to the main menu first.", HEARTH_TEXT_ACCENT);
    else if (!g_exe) ui->Text(c, L"Restore only from the main menu: the game overwrites your save when you quit.", HEARTH_TEXT_ACCENT);
    if (!g_vn) ui->Text(c, L"No backups yet.", HEARTH_TEXT_NORMAL);
    int go = ui->List(c, g_vn, row_text, NULL, &g_sel, 60);
    if (ui->Button(c, L"Restore this one", 1, g_sel >= 0 && g_sel < g_vn && !busy)) go = 1;
    if (go && g_sel >= 0 && g_sel < g_vn) { g_pick = g_view[g_sel]; g_confirm = 1; }
    ui->SameLine(c);
    if (ui->Button(c, L"Back up now", 0, !busy)) { InterlockedExchange(&g_req, REQ_NOW); SetEvent(g_wake); }
    ui->Help(c, L"Exanima deletes your save when you die. Pick a copy and restore it from the main menu, then Continue. "
                L"Copies are in %APPDATA%\\Exanima\\Backups. Save = where you quit; checkpoint = where you go back to after dying.");
}

__declspec(dllexport) void HearthModInitialize(const HearthInitV1 *ctx)
{
    g_log = ctx ? ctx->log : NULL;
    HearthGetApiFn f;
    InitializeCriticalSection(&g_lock);
    HMODULE hc = GetModuleHandleW(L"HearthCore.dll");
    f = hc ? (HearthGetApiFn)(void *)GetProcAddress(hc, "HearthGetAddressApi") : NULL;
    const HearthAddressApiV1 *addr = f ? (const HearthAddressApiV1 *)f(1) : NULL;
    if (addr && addr->Version && !wcscmp(addr->Version(), GAME_VERSION)) g_exe = (uint8_t *)GetModuleHandleW(NULL);
    else logf_(L"[SaveBackups] Not Exanima 0.9.5.2: backups work, but restore can't tell whether a game is loaded.");
    f = hc ? (HearthGetApiFn)(void *)GetProcAddress(hc, "HearthGetNotifyApi") : NULL;
    g_notify = f ? (const HearthNotifyApiV1 *)f(1) : NULL;
    f = hc ? (HearthGetApiFn)(void *)GetProcAddress(hc, "HearthGetPanelApi") : NULL;
    const HearthPanelApiV1 *panel = f ? (const HearthPanelApiV1 *)f(1) : NULL;

    wchar_t app[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"APPDATA", app, MAX_PATH);
    if (!n || n >= MAX_PATH) { logf_(L"[SaveBackups] No APPDATA folder - off."); return; }
    _snwprintf(g_saveDir, MAX_PATH - 1, L"%ls\\Exanima", app);
    _snwprintf(g_backDir, MAX_PATH - 1, L"%ls\\Backups", g_saveDir);
    _snwprintf(g_cfg, MAX_PATH - 1, L"%ls\\SaveBackups.ini", ctx && ctx->configDir ? ctx->configDir : L".");
    if (ctx && ctx->configDir) CreateDirectoryW(ctx->configDir, NULL);
    load_settings();

    g_wake = CreateEventW(NULL, FALSE, FALSE, NULL);
    HANDLE t = g_wake ? CreateThread(NULL, 0, worker, NULL, 0, NULL) : NULL;
    if (!t) { logf_(L"[SaveBackups] Couldn't start - off."); return; }
    CloseHandle(t);
    if (!panel || panel->RegisterPanel(L"SaveBackups", L"Saves", draw, NULL) <= 0)
        logf_(L"[SaveBackups] No F10 tab (this Hearth Loader has no panels) - backups still run.");
    logf_(L"[SaveBackups] %ls: backups %ls, %ld copies kept, in %ls", MOD_VER, g_enabled ? L"on" : L"off", (long)g_keep, g_backDir);
}
