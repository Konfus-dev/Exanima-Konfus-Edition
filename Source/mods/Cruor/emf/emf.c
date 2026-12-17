/* emf.c - see emf.h */
#include "emf.h"
#include <stdio.h>
#include <string.h>

static void hook_name(const EmfHook *h, char out[64])
{
    size_t k = h->name.len < 63 ? h->name.len : 63;
    if (h->name.ptr) memcpy(out, h->name.ptr, k);
    out[k] = 0;
}

static EmfBackend g_be;
static int g_have;

void emf_set_backend(const EmfBackend *b) { if (b) { g_be = *b; g_have = 1; } }

static void logf_(const char *fmt, const char *a, const void *p)
{
    if (!g_have || !g_be.log) return;
    char line[256]; snprintf(line, sizeof line, fmt, a, p); g_be.log(line);
}
static void *alloc(size_t n) { return g_have && g_be.alloc ? g_be.alloc(n ? n : 1) : NULL; }

static int hexval(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

/* "48 8B ?? 05": returns the first match, or NULL (also for a malformed signature) */
void *emf_scan(const uint8_t *base, size_t size, const char *sig, size_t sigLen)
{
    uint8_t pat[256]; uint8_t any[256]; size_t n = 0;
    for (size_t i = 0; i < sigLen;) {
        if (sig[i] == ' ') { i++; continue; }
        if (i + 1 >= sigLen || n >= sizeof pat) return NULL;
        if (sig[i] == '?' && sig[i + 1] == '?') { any[n] = 1; pat[n++] = 0; }
        else {
            int h = hexval(sig[i]), l = hexval(sig[i + 1]);
            if (h < 0 || l < 0) return NULL;
            any[n] = 0; pat[n++] = (uint8_t)(h * 16 + l);
        }
        i += 2;
        if (i < sigLen && sig[i] != ' ') return NULL;
    }
    if (!n || !base || size < n) return NULL;
    for (size_t p = 0; p + n <= size; p++) {
        size_t k = 0;
        while (k < n && (any[k] || base[p + k] == pat[k])) k++;
        if (k == n) return (void *)(base + p);
    }
    return NULL;
}

void *scan_memory(EmfVec signature)
{
    if (!g_have) return NULL;
    void *r = emf_scan(g_be.imageBase, g_be.imageSize, (const char *)signature.ptr, signature.len);
    char s[48]; size_t k = signature.len < 40 ? signature.len : 40; memcpy(s, signature.ptr, k); s[k] = 0;
    logf_("[emf] scan %s... -> %p", s, r);
    return r;
}

EmfVec read_bytes(const void *pointer, size_t length)
{
    EmfVec v = { NULL, 0, 0 };
    uint8_t *p = (uint8_t *)alloc(length);
    if (!p) return v;
    if (pointer && length) memcpy(p, pointer, length);
    v.ptr = p; v.len = v.cap = length;
    return v;
}

EmfPatch *patch_new(uint64_t address, EmfVec data)
{
    EmfPatch *p = (EmfPatch *)alloc(sizeof *p);
    if (!p) return NULL;
    memset(p, 0, sizeof *p);
    p->address = (const uint8_t *)(uintptr_t)address;
    p->patchBytes = data;                                   /* Cruor's Vec, kept as-is */
    p->originalBytes.ptr = (uint8_t *)1; p->originalBytes.len = p->originalBytes.cap = 0;   /* Rust's empty Vec */
    return p;
}
bool patch_apply(EmfPatch *p)
{
    if (!p || !g_have || p->applied) return p && p->applied;
    size_t len = p->patchBytes.len;
    if (len == 0 || len > sizeof p->saved) return false;
    if (g_be.patchApply((uint8_t *)p->address, p->patchBytes.ptr, len, p->saved) != 0) { logf_("[emf] patch at %s%p refused", "", p->address); return false; }
    p->applied = true; return true;
}
bool patch_revert(EmfPatch *p)
{
    if (!p || !g_have || !p->applied) return p != NULL;
    if (g_be.patchRevert((uint8_t *)p->address, p->saved, p->patchBytes.len) != 0) return false;
    p->applied = false; return true;
}
bool patch_is_applied(const EmfPatch *p) { return p && p->applied; }

EmfHook *hook_new(EmfVec hookName, void **targetFnPtr, void *replacementFnPtr)
{
    EmfHook *h = (EmfHook *)alloc(sizeof *h);
    if (!h) return NULL;
    memset(h, 0, sizeof *h);
    h->name = hookName;                                     /* Cruor's String, kept as-is */
    h->target = targetFnPtr; h->replacement = replacementFnPtr;
    return h;
}
bool hook_apply(EmfHook *h)
{
    if (!h || !g_have || !h->target) return false;
    if (h->hooked) return true;
    char nm[64]; hook_name(h, nm);
    void *orig = NULL, *target = *h->target;
    int r = g_be.hookInstall(nm, target, h->replacement, &orig);
    if (r != 0) { logf_("[emf] hook %s at %p failed", nm, target); return false; }
    h->first = target; *h->target = orig; h->hooked = true;
    return true;
}
bool hook_revert(EmfHook *h)
{
    if (!h || !g_have) return false;
    if (!h->hooked) return true;
    char nm[64]; hook_name(h, nm);
    if (g_be.hookRemove(nm, h->first) != 0) return false;
    *h->target = h->first; h->hooked = false;
    return true;
}
bool hook_is_applied(const EmfHook *h) { return h && h->hooked; }

EmfSettingBool *get_setting_bool(EmfVec id, EmfVec key)
{
    (void)id;
    EmfSettingBool *r = (EmfSettingBool *)alloc(sizeof *r);
    if (!r) return NULL;
    char k[64]; size_t n = key.len < sizeof k - 1 ? key.len : sizeof k - 1;
    if (key.ptr) memcpy(k, key.ptr, n);
    k[n] = 0;
    int found = 0, v = g_have && g_be.settingBool ? g_be.settingBool(k, &found) : 0;
    r->value = v != 0; r->found = found != 0;
    logf_("[emf] setting %s asked (found=%p)", k, (void *)(uintptr_t)found);
    return r;
}
