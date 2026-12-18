#include <stdio.h>
#include <stdint.h>
#include "../mods/BetterControls/strike.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL %s:%d: %s\n", __func__, __LINE__, #c); fails++; } } while (0)

static GcStrike s;
static uint32_t m, k;
static void poll(int slash, int jab, int over) { gc_strike_step(&s, slash, jab, over, &m, &k); }

static void test_slash_is_the_attack_button(void)
{
    gc_strike_reset(&s);
    poll(0, 0, 0); CHECK(m == 0 && k == 0);
    poll(1, 0, 0); CHECK(m == 1 && k == 0);
    poll(1, 0, 0); CHECK(m == 1 && k == 0);
    poll(0, 0, 0); CHECK(m == 0);
}

static void test_jab_is_alt_plus_attack(void)
{
    gc_strike_reset(&s);
    poll(0, 1, 0); CHECK(m == 1 && k == GC_STRIKE_ALT_BIT);
    poll(0, 1, 0); CHECK(m == 1 && k == GC_STRIKE_ALT_BIT);
    poll(0, 0, 0); CHECK(m == 0 && k == 0);
}

static void test_overhead_is_a_quick_double_press_then_held(void)
{
    gc_strike_reset(&s);
    uint32_t seq[8];
    for (int i = 0; i < 8; i++) { poll(0, 0, 1); seq[i] = m; CHECK(k == 0); }
    /* press 2 polls, let go 2 polls (the game sees two presses inside its 300 ms), then held */
    CHECK(seq[0] == 1 && seq[1] == 1 && seq[2] == 0 && seq[3] == 0 && seq[4] == 1 && seq[7] == 1);
    poll(0, 0, 0); CHECK(m == 0);
}

static void test_overhead_tapped_still_completes(void)
{
    gc_strike_reset(&s);
    poll(0, 0, 1); poll(0, 0, 0); CHECK(m == 1);          /* a quick tap: the double press finishes on its own */
    poll(0, 0, 0); CHECK(m == 0);
    poll(0, 0, 0); CHECK(m == 0);
    poll(0, 0, 0); CHECK(m == 1);                         /* the second press */
    poll(0, 0, 0); CHECK(m == 1);
    poll(0, 0, 0); CHECK(m == 0);                         /* then let go */
}

static void test_overhead_again_needs_a_new_press(void)
{
    gc_strike_reset(&s);
    for (int i = 0; i < 6; i++) poll(0, 0, 1);
    poll(0, 0, 0); CHECK(m == 0);
    poll(0, 0, 1); CHECK(m == 1);
    poll(0, 0, 1); poll(0, 0, 1); CHECK(m == 0);          /* a fresh double press */
}

int main(void)
{
    test_slash_is_the_attack_button(); test_jab_is_alt_plus_attack(); test_overhead_is_a_quick_double_press_then_held();
    test_overhead_tapped_still_completes(); test_overhead_again_needs_a_new_press();
    printf(fails ? "test_gc_strike: FAILED\n" : "test_gc_strike: ok\n");
    return fails != 0;
}
