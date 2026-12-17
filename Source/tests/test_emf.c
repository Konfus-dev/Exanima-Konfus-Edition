/* Unit tests for the EMTK stand-in (mods/BloodGalore/emf/emf.c), host build with a fake backend. */
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>
#include "../mods/BloodGalore/emf/emf.h"

static int g_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __func__, __LINE__, #c); g_fail++; } } while (0)

static uint8_t g_img[64] = { 0x10, 0x20, 0x48, 0x8B, 0x05, 0x99, 0x48, 0x77, 0x05, 0x01 };
static int g_hookErr, g_installs, g_removes;
static void *g_lastTarget;
static void *fake_alloc(size_t n) { return malloc(n); }
static int fake_install(const char *name, void *target, void *replacement, void **original)
{
    (void)name; (void)replacement; g_installs++; g_lastTarget = target;
    if (g_hookErr) return g_hookErr;
    *original = (void *)0x1234; return 0;
}
static int fake_remove(const char *name, void *target) { (void)name; (void)target; g_removes++; return 0; }
static int fake_patch(uint8_t *at, const uint8_t *bytes, size_t len, uint8_t *saved) { memcpy(saved, at, len); memcpy(at, bytes, len); return 0; }
static int fake_unpatch(uint8_t *at, const uint8_t *saved, size_t len) { memcpy(at, saved, len); return 0; }
static int fake_setting(const char *key, int *found) { (void)key; *found = 0; return 0; }
static void fake_log(const char *l) { (void)l; }
static EmfBackend g_be = { g_img, sizeof g_img, fake_alloc, fake_install, fake_remove, fake_patch, fake_unpatch, fake_setting, fake_log };

static EmfVec str(const char *s) { EmfVec v = { (uint8_t *)s, strlen(s), strlen(s) }; return v; }

static void test_scan_exact(void)     { CHECK(scan_memory(str("48 8B 05")) == g_img + 2); }
static void test_scan_wildcards(void) { CHECK(scan_memory(str("48 ?? 05 01")) == g_img + 6); }
static void test_scan_none(void)      { CHECK(scan_memory(str("48 8B 06")) == NULL); }
static void test_scan_bad_sig(void)   { CHECK(scan_memory(str("4G 8B")) == NULL); CHECK(scan_memory(str("")) == NULL); }

static void test_hook_apply_sets_original(void)
{
    void *var = (void *)0x5000; g_hookErr = 0;
    EmfHook *h = hook_new(str("x"), &var, (void *)0x6000);
    CHECK(h != NULL);
    CHECK(!hook_is_applied(h));
    CHECK(hook_apply(h));
    CHECK(g_lastTarget == (void *)0x5000);
    CHECK(var == (void *)0x1234);
    CHECK(hook_is_applied(h));
    CHECK(hook_revert(h));
    CHECK(var == (void *)0x5000);
    CHECK(!hook_is_applied(h));
    CHECK(g_removes == 1);
}

static void test_hook_apply_fail(void)
{
    void *var = (void *)0x5000; g_hookErr = -4;
    EmfHook *h = hook_new(str("y"), &var, (void *)0x6000);
    CHECK(!hook_apply(h));
    CHECK(var == (void *)0x5000);
    CHECK(!hook_is_applied(h));
    g_hookErr = 0;
}

static void test_patch_roundtrip(void)
{
    uint8_t mem[4] = { 1, 2, 3, 4 };
    uint8_t *data = malloc(2); data[0] = 0xAA; data[1] = 0xBB;
    EmfVec v = { data, 2, 2 };
    EmfPatch *p = patch_new((uint64_t)(uintptr_t)(mem + 1), v);
    CHECK(!patch_is_applied(p));
    CHECK(patch_apply(p));
    CHECK(mem[1] == 0xAA && mem[2] == 0xBB && mem[0] == 1 && mem[3] == 4);
    CHECK(patch_is_applied(p));
    CHECK(patch_revert(p));
    CHECK(mem[1] == 2 && mem[2] == 3);
    CHECK(!patch_is_applied(p));
}

static void test_read_bytes(void)
{
    EmfVec v = read_bytes(g_img + 2, 3);
    CHECK(v.len == 3 && v.cap == 3 && v.ptr && memcmp(v.ptr, g_img + 2, 3) == 0);
}

static void test_setting_bool_not_found(void)
{
    EmfSettingBool *r = get_setting_bool(str("com.penni.cruor"), str("enabled"));
    CHECK(r && r->found == 0);
}

/* cruor.dll owns Box<Hook>/Box<Patch> and may drop them: our objects must begin with
 * EMTK's Rust layout (hook.rs: String name, *mut target, *mut repl, bool hooked;
 * patch.rs: *const u8 address, Vec patch_bytes, Vec original_bytes). */
static void test_layout_matches_rust(void)
{
    CHECK(offsetof(EmfHook, name) == 0);
    CHECK(offsetof(EmfHook, target) == 24);
    CHECK(offsetof(EmfHook, replacement) == 32);
    CHECK(offsetof(EmfHook, hooked) == 40);
    CHECK(offsetof(EmfPatch, address) == 0);
    CHECK(offsetof(EmfPatch, patchBytes) == 8);
    CHECK(offsetof(EmfPatch, originalBytes) == 32);
}

/* the name and patch data Cruor hands over are kept as-is (Rust frees them on drop) */
static void test_owned_vecs_kept(void)
{
    static char nm[] = "abc";
    EmfVec n = { (uint8_t *)nm, 3, 8 };
    void *var = 0;
    EmfHook *h = hook_new(n, &var, 0);
    CHECK(h->name.ptr == (uint8_t *)nm && h->name.len == 3 && h->name.cap == 8);
    uint8_t *d = malloc(4); EmfVec v = { d, 4, 4 };
    EmfPatch *p = patch_new(0x1000, v);
    CHECK(p->patchBytes.ptr == d && p->patchBytes.cap == 4);
    CHECK(p->originalBytes.len == 0 && p->originalBytes.cap == 0 && p->originalBytes.ptr != NULL);
}

int main(void)
{
    emf_set_backend(&g_be);
    test_scan_exact(); test_scan_wildcards(); test_scan_none(); test_scan_bad_sig();
    test_hook_apply_sets_original(); test_hook_apply_fail(); test_patch_roundtrip();
    test_read_bytes(); test_setting_bool_not_found(); test_layout_matches_rust(); test_owned_vecs_kept();
    printf("test_emf: %s\n", g_fail ? "FAILED" : "all passed");
    return g_fail != 0;
}
