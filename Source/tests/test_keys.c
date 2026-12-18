/* Unit tests for mods/BloodGalore/keys.c (host build). */
#include <stdio.h>
#include <string.h>
#include "../mods/BloodGalore/keys.h"

static int g_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __func__, __LINE__, #c); g_fail++; } } while (0)

static int g_down[256];
static short real(int vk) { return g_down[vk & 0xFF] ? (short)0x8000 : 0; }
static void up_all(void) { memset(g_down, 0, sizeof g_down); }
static KeyState st(int test, int menu) { KeyState s = { test, menu, 0, 0 }; return s; }

/* debug spray on = Cruor sees its F10 stream key held (a steady spray); no key involved */
static void test_spray(void)
{
    up_all(); KeyState s = st(0, 0);
    g_down[0x79] = 1; g_down[0x78] = 1;
    CHECK(cruor_map_key(0x79, &s, real) == 0);          /* real F10 / F9 never start it */
    up_all(); s.testStream = 1;
    CHECK(cruor_map_key(0x79, &s, real) != 0);
    s.testStream = 0;
    CHECK(cruor_map_key(0x79, &s, real) == 0);
}

/* clear (F8) and on/off (F5) come only from the F10 buttons: real keys never reach Cruor */
static void test_real_keys_dont_clear_or_switch(void)
{
    up_all(); KeyState s = st(0, 0);
    g_down[0x74] = g_down[0x75] = g_down[0x77] = 1;     /* F5, F6, F8 */
    CHECK(cruor_map_key(0x77, &s, real) == 0);
    CHECK(cruor_map_key(0x74, &s, real) == 0);
    s.clearDown = 1; CHECK(cruor_map_key(0x77, &s, real) != 0);
    s.onOffDown = 1; CHECK(cruor_map_key(0x74, &s, real) != 0);
}

/* a button press works even while the F10 menu is open (that's where the button is) */
static void test_button_press_through_menu(void)
{
    up_all(); KeyState s = st(0, 1); s.clearDown = 1; s.onOffDown = 1;
    CHECK(cruor_map_key(0x77, &s, real) != 0);
    CHECK(cruor_map_key(0x74, &s, real) != 0);
}

static void test_menu_open_silences_real_keys(void)
{
    KeyState s = st(1, 1);
    for (int vk = 0; vk < 256; vk++) g_down[vk] = 1;
    CHECK(cruor_map_key(0x79, &s, real) == 0);
    CHECK(cruor_map_key(0x68, &s, real) == 0);          /* numpad 8 */
}

static void test_passthrough(void)
{
    up_all(); KeyState s = st(0, 0);
    g_down[0x68] = 1; g_down[0x76] = 1;
    CHECK(cruor_map_key(0x68, &s, real) != 0);
    CHECK(cruor_map_key(0x76, &s, real) != 0);
    CHECK(cruor_map_key(0x62, &s, real) == 0);
}

/* one click = Cruor sees the key go down for a few of its checks, then up, so it counts one press */
static void test_pulse_one_press(void)
{
    KeyPulse p; memset(&p, 0, sizeof p);
    CHECK(cruor_pulse_query(&p) == 0);
    cruor_pulse_add(&p, 1);
    int seq[8]; for (int i = 0; i < 8; i++) seq[i] = cruor_pulse_query(&p);
    CHECK(seq[0] && seq[1] && seq[2] && !seq[3] && !seq[4] && !seq[5] && !seq[6] && !seq[7]);
}

static void test_pulse_two_clicks_two_presses(void)
{
    KeyPulse p; memset(&p, 0, sizeof p);
    cruor_pulse_add(&p, 2);
    int edges = 0, prev = 0;
    for (int i = 0; i < 20; i++) { int d = cruor_pulse_query(&p); if (d && !prev) edges++; prev = d; }
    CHECK(edges == 2);
}

int main(void)
{
    test_spray(); test_real_keys_dont_clear_or_switch(); test_button_press_through_menu();
    test_menu_open_silences_real_keys(); test_passthrough(); test_pulse_one_press(); test_pulse_two_clicks_two_presses();
    printf("test_keys: %s\n", g_fail ? "FAILED" : "all passed");
    return g_fail != 0;
}
