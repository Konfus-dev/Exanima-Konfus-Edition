/* A minimal stand-in for HearthCore.dll for tests: pointer hooks, CALL hooks and
 * code patches are applied directly; notify/log print to stdout. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include "hearth_sdk.h"

static int WINAPI dummy(void) { return 0; }
static int InstallPointer(const wchar_t *owner, const HearthPtrHookRequest *rq, HearthHookResult *rs)
{
    (void)owner;
    if ((uintptr_t)rq->slot & 7) return -1;                 /* like Hearth: HK_ERR_ARGS for a misaligned slot */
    if (*rq->slot != rq->expected) return HEARTH_HOOK_ERR_MISMATCH;
    DWORD old; VirtualProtect(rq->slot, 8, PAGE_READWRITE, &old);
    if (rq->next) *rq->next = *rq->slot;
    *rq->slot = rq->replacement;
    VirtualProtect(rq->slot, 8, old, &old);
    static unsigned h; rs->handle = ++h; rs->state = 1;
    printf("fakehearth: pointer hook %p\n", (void *)rq->slot);
    return 0;
}
static int Remove(const wchar_t *o, uint32_t h) { (void)o; (void)h; return 0; }
static int ReleaseOwner(const wchar_t *o, HearthReleaseResult *r) { (void)o; (void)r; return 0; }
static int Query(const wchar_t *o, uint32_t h, HearthHookResult *r) { (void)o; (void)h; (void)r; return 0; }
static HearthHooksApiV1 g_hooks = { sizeof g_hooks, 1, InstallPointer, Remove, ReleaseOwner, Query, (int (*)(void))dummy };
static void Notify(const wchar_t *t, int k) { printf("fakehearth: notify(%d) %ls\n", k, t); }
static HearthNotifyApiV1 g_notify = { sizeof g_notify, 1, Notify };

/* like Hearth: the CALL goes to a jump near the game code, which goes to the replacement */
static uint8_t *near_page(uint8_t *site)
{
    SYSTEM_INFO si; GetSystemInfo(&si);
    uintptr_t g = si.dwAllocationGranularity, a = ((uintptr_t)site & ~(g - 1)) - g;
    for (int i = 0; i < 4096; i++, a -= g) {
        void *p = VirtualAlloc((void *)a, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        if (p) return p;
    }
    return NULL;
}
static int CallInstall(const wchar_t *owner, uint8_t *site, void *expected, void *replacement, void **next, HearthHookResult *res)
{
    (void)owner;
    if (site[0] != 0xE8) return HEARTH_HOOK_ERR_MISMATCH;
    int32_t rel; memcpy(&rel, site + 1, 4);
    if (site + 5 + rel != (uint8_t *)expected) return HEARTH_HOOK_ERR_MISMATCH;
    static uint8_t *page; static int used;
    if (!page || used > 4096 - 14) { page = near_page(site); used = 0; if (!page) return -1; }
    uint8_t *j = page + used; used += 16;
    j[0] = 0xFF; j[1] = 0x25; memset(j + 2, 0, 4); memcpy(j + 6, &replacement, 8);
    *next = expected;
    int32_t nrel = (int32_t)(j - (site + 5));
    DWORD old; VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old);
    memcpy(site + 1, &nrel, 4);
    VirtualProtect(site, 5, old, &old);
    static unsigned h; res->handle = 1000 + ++h; res->state = 1;
    printf("fakehearth: call hook at %p\n", (void *)site);
    return 0;
}
static HearthCallHookApiV1 g_call = { sizeof g_call, 1, CallInstall };

/* game version: FAKEHEARTH_VERSION, or one no mod supports */
static const wchar_t *Version(void)
{
    static wchar_t v[64];
    if (!GetEnvironmentVariableW(L"FAKEHEARTH_VERSION", v, 64)) wcscpy(v, L"EX-00000000-00000000");
    return v;
}
static void *AddrGet(const char *n) { (void)n; return NULL; }
static HearthAddressApiV1 g_addr = { sizeof g_addr, 1, AddrGet, NULL, Version, NULL, NULL };

__declspec(dllexport) const void *HearthGetHooksApi(uint32_t v) { return v == 1 ? &g_hooks : NULL; }
__declspec(dllexport) const void *HearthGetNotifyApi(uint32_t v) { return v == 1 ? &g_notify : NULL; }
__declspec(dllexport) const void *HearthGetCallHookApi(uint32_t v) { return v == 1 ? &g_call : NULL; }
__declspec(dllexport) const void *HearthGetAddressApi(uint32_t v) { return v == 1 ? &g_addr : NULL; }
__declspec(dllexport) int HearthInputCaptured(void) { return 0; }
__declspec(dllexport) int HearthMenuOpen(void) { return 0; }

/* panels: the last one registered can be drawn by a test with its own controls */
static HearthPanelDrawFn g_panelDraw; static void *g_panelUser;
static int RegisterPanel(const wchar_t *id, const wchar_t *title, HearthPanelDrawFn draw, void *user)
{
    printf("fakehearth: panel %ls (%ls)\n", id, title);
    g_panelDraw = draw; g_panelUser = user; return 1;
}
static int PanelOpen(const wchar_t *id) { (void)id; return 0; }
static int PanelIsOpen(const wchar_t *id) { (void)id; return 0; }
static void PanelClose(void) {}
static HearthPanelApiV1 g_panel = { offsetof(HearthPanelApiV1, RegisterScreen), 1, RegisterPanel, PanelOpen, PanelIsOpen, PanelClose, NULL, NULL };
__declspec(dllexport) const void *HearthGetPanelApi(uint32_t v) { return v == 1 ? &g_panel : NULL; }
__declspec(dllexport) int FakeHearthDrawPanel(const HearthUiV1 *ui, HearthUiCtx *c)
{
    if (!g_panelDraw) return 0;
    g_panelDraw(g_panelUser, ui, c); return 1;
}
