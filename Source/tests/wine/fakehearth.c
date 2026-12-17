/* A minimal stand-in for HearthCore.dll for tests: pointer hooks, CALL hooks and
 * code patches are applied directly; notify/log print to stdout. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "hearth_sdk.h"

static int WINAPI dummy(void) { return 0; }
static int InstallPointer(const wchar_t *owner, const HearthPtrHookRequest *rq, HearthHookResult *rs)
{
    (void)owner;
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

static int CallInstall(const wchar_t *owner, uint8_t *site, void *expected, void *replacement, void **next, HearthHookResult *res)
{
    (void)owner; (void)res;
    if (site[0] != 0xE8) return HEARTH_HOOK_ERR_MISMATCH;
    int32_t rel; memcpy(&rel, site + 1, 4);
    if (site + 5 + rel != (uint8_t *)expected) return HEARTH_HOOK_ERR_MISMATCH;
    *next = expected;
    (void)replacement; /* a real jump stub isn't needed by the tests that use this */
    return 0;
}
static HearthCallHookApiV1 g_call = { sizeof g_call, 1, CallInstall };

__declspec(dllexport) const void *HearthGetHooksApi(uint32_t v) { return v == 1 ? &g_hooks : NULL; }
__declspec(dllexport) const void *HearthGetNotifyApi(uint32_t v) { return v == 1 ? &g_notify : NULL; }
__declspec(dllexport) const void *HearthGetCallHookApi(uint32_t v) { return v == 1 ? &g_call : NULL; }
__declspec(dllexport) int HearthInputCaptured(void) { return 0; }
__declspec(dllexport) int HearthMenuOpen(void) { return 0; }
