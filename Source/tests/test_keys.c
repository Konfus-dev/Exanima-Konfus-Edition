/* Unit tests for mods/Cruor/keys.c (host build). */
#include <stdio.h>
#include <string.h>
#include "../mods/Cruor/keys.h"

static int g_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __func__, __LINE__, #c); g_fail++; } } while (0)

static int g_down[256];
static short real(int vk) { return g_down[vk & 0xFF] ? (short)0x8000 : 0; }
static void up_all(void) { memset(g_down, 0, sizeof g_down); }
static KeyState st(int test, int menu) { KeyState s = { test, menu, CRUOR_KEY(0x75, 0), CRUOR_KEY(0x74, 0), CRUOR_KEY(0x78, 0) }; return s; }

/* testing mode on + spray key (F9) held = Cruor sees its F10 stream key; otherwise nothing */
static void test_spray_key_needs_testing_mode(void)
{
    up_all(); KeyState s = st(0, 0);
    g_down[0x79] = 1;
    CHECK(cruor_map_key(0x79, &s, real) == 0);          /* real F10 never reaches Cruor */
    up_all(); g_down[0x78] = 1;
    CHECK(cruor_map_key(0x79, &s, real) == 0);          /* F9 held, testing mode off: nothing */
    s.testStream = 1;
    CHECK(cruor_map_key(0x79, &s, real) != 0);          /* testing mode on, F9 held: spray */
    up_all();
    CHECK(cruor_map_key(0x79, &s, real) == 0);          /* let go: stops */
    s.streamKey = 0; g_down[0x78] = 1;
    CHECK(cruor_map_key(0x79, &s, real) == 0);          /* unbound */
}

static void test_clear_moved_to_f6(void)
{
    up_all(); KeyState s = st(0, 0);
    g_down[0x77] = 1;                                   /* F8 (controller pause) */
    CHECK(cruor_map_key(0x77, &s, real) == 0);
    up_all(); g_down[0x75] = 1;                         /* F6 */
    CHECK(cruor_map_key(0x77, &s, real) != 0);
}

static void test_binding_with_modifier(void)
{
    up_all(); KeyState s = st(0, 0); s.clearKey = CRUOR_KEY(0x75, CRUOR_MOD_SHIFT);
    g_down[0x75] = 1;
    CHECK(cruor_map_key(0x77, &s, real) == 0);
    g_down[0x10] = 1;
    CHECK(cruor_map_key(0x77, &s, real) != 0);
}

static void test_onoff_binding(void)
{
    up_all(); KeyState s = st(0, 0); s.onOffKey = CRUOR_KEY(0x76, 0);   /* moved to F7 */
    g_down[0x74] = 1;
    CHECK(cruor_map_key(0x74, &s, real) == 0);
    up_all(); g_down[0x76] = 1;
    CHECK(cruor_map_key(0x74, &s, real) != 0);
    s.onOffKey = 0;                                     /* unbound */
    CHECK(cruor_map_key(0x74, &s, real) == 0);
}

static void test_menu_open_silences_all(void)
{
    KeyState s = st(1, 1);
    for (int vk = 0; vk < 256; vk++) g_down[vk] = 1;
    CHECK(cruor_map_key(0x79, &s, real) == 0);
    CHECK(cruor_map_key(0x77, &s, real) == 0);
    CHECK(cruor_map_key(0x74, &s, real) == 0);
    CHECK(cruor_map_key(0x68, &s, real) == 0);          /* numpad 8 */
    CHECK(cruor_map_key(0x76, &s, real) == 0);          /* F7 */
}

static void test_passthrough(void)
{
    up_all(); KeyState s = st(0, 0);
    g_down[0x68] = 1; g_down[0x76] = 1;
    CHECK(cruor_map_key(0x68, &s, real) != 0);
    CHECK(cruor_map_key(0x76, &s, real) != 0);
    CHECK(cruor_map_key(0x62, &s, real) == 0);
}

int main(void)
{
    test_spray_key_needs_testing_mode(); test_clear_moved_to_f6(); test_binding_with_modifier();
    test_onoff_binding(); test_menu_open_silences_all(); test_passthrough();
    printf("test_keys: %s\n", g_fail ? "FAILED" : "all passed");
    return g_fail != 0;
}
