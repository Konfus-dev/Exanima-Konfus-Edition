#include <stdio.h>
#include <string.h>
#include "../mods/BetterControls/pad.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL %s:%d: %s\n", __func__, __LINE__, #c); fails++; } } while (0)
#define BIT(b) (1u << (b))

static GcBindings g_b;
static GcPadState s;
static GcActions a;
static void step(GcMode m, uint32_t btn) { gc_pad_step(&s, &g_b, m, btn, &a); }

static void test_mode_order(void)
{
    CHECK(gc_mode_choose((GcModeInputs){ 1, 1, 1, 0, 0 }) == GC_MENU);
    CHECK(gc_mode_choose((GcModeInputs){ 0, 1, 1, 0, 0 }) == GC_MENU);
    CHECK(gc_mode_choose((GcModeInputs){ 0, 0, 1, 0, 0 }) == GC_COMBAT);
    CHECK(gc_mode_choose((GcModeInputs){ 0, 0, 0, 0, 0 }) == GC_EXPLORE);
    CHECK(gc_mode_choose((GcModeInputs){ 0, 0, 1, 1, 0 }) == GC_INVENTORY);
    CHECK(gc_mode_choose((GcModeInputs){ 0, 1, 0, 1, 0 }) == GC_MENU);
    CHECK(gc_mode_choose((GcModeInputs){ 1, 0, 0, 1, 0 }) == GC_MENU);
    CHECK(gc_mode_choose((GcModeInputs){ 0, 0, 0, 0, 1 }) == GC_MENU);   /* not in the world: main menu, loading */
}

static void test_hold(void)
{
    gc_pad_reset(&s); step(GC_COMBAT, 0);
    step(GC_COMBAT, BIT(GC_BTN_RT)); CHECK(a.active[GC_ACT_ATTACK] && a.pressed[GC_ACT_ATTACK]);
    step(GC_COMBAT, BIT(GC_BTN_RT)); CHECK(a.active[GC_ACT_ATTACK] && !a.pressed[GC_ACT_ATTACK]);
    step(GC_COMBAT, 0);              CHECK(!a.active[GC_ACT_ATTACK]);
}

static void test_tap_two_polls(void)
{
    gc_pad_reset(&s); step(GC_EXPLORE, 0);
    step(GC_EXPLORE, BIT(GC_BTN_Y)); CHECK(a.active[GC_ACT_INVENTORY] && a.pressed[GC_ACT_INVENTORY]);
    step(GC_EXPLORE, BIT(GC_BTN_Y)); CHECK(a.active[GC_ACT_INVENTORY] && !a.pressed[GC_ACT_INVENTORY]);
    step(GC_EXPLORE, BIT(GC_BTN_Y)); CHECK(!a.active[GC_ACT_INVENTORY]);   /* still held: over */
    step(GC_EXPLORE, 0);
    step(GC_EXPLORE, BIT(GC_BTN_Y)); step(GC_EXPLORE, 0); CHECK(a.active[GC_ACT_INVENTORY]);   /* quick tap still lasts 2 polls */
    step(GC_EXPLORE, 0); CHECK(!a.active[GC_ACT_INVENTORY]);
}

static void test_toggle_flips(void)
{
    gc_pad_reset(&s); step(GC_EXPLORE, 0);
    step(GC_EXPLORE, BIT(GC_BTN_L3)); step(GC_EXPLORE, 0); CHECK(a.active[GC_ACT_SPRINT]);
    step(GC_EXPLORE, 0); CHECK(a.active[GC_ACT_SPRINT]);
    step(GC_EXPLORE, BIT(GC_BTN_L3)); CHECK(!a.active[GC_ACT_SPRINT]);
}

static void test_held_across_mode_change_is_ignored(void)
{
    gc_pad_reset(&s); step(GC_MENU, 0);
    step(GC_MENU, BIT(GC_BTN_B));    CHECK(a.active[GC_ACT_BACK]);
    step(GC_COMBAT, BIT(GC_BTN_B)); CHECK(!a.active[GC_ACT_ALT_ATTACK] && !a.pressed[GC_ACT_ALT_ATTACK] && !a.active[GC_ACT_BACK]);
    step(GC_COMBAT, BIT(GC_BTN_B)); CHECK(!a.active[GC_ACT_ALT_ATTACK]);
    step(GC_COMBAT, 0);
    step(GC_COMBAT, BIT(GC_BTN_B)); CHECK(a.active[GC_ACT_ALT_ATTACK] && a.pressed[GC_ACT_ALT_ATTACK]);
    /* toggles of the old mode clear */
    gc_pad_reset(&s); step(GC_EXPLORE, 0);
    step(GC_EXPLORE, BIT(GC_BTN_L3)); step(GC_EXPLORE, 0); CHECK(a.active[GC_ACT_SPRINT]);
    step(GC_COMBAT, 0); step(GC_EXPLORE, 0); CHECK(!a.active[GC_ACT_SPRINT]);
}

static void test_release_on_disconnect(void)
{
    gc_pad_reset(&s); step(GC_EXPLORE, 0);
    step(GC_EXPLORE, BIT(GC_BTN_L3)); step(GC_EXPLORE, BIT(GC_BTN_RT));
    CHECK(a.active[GC_ACT_SPRINT] && a.active[GC_ACT_USE]);
    gc_pad_reset(&s); step(GC_EXPLORE, 0);
    for (int i = 0; i < GC_NACT; i++) CHECK(!a.active[i] && !a.pressed[i]);
}

static void test_two_buttons_one_action(void)
{
    gc_pad_reset(&s); step(GC_EXPLORE, 0);
    step(GC_EXPLORE, BIT(GC_BTN_RB)); CHECK(a.active[GC_ACT_SPRINT]);   /* RB hold and L3 toggle both Sprint */
    step(GC_EXPLORE, 0); CHECK(!a.active[GC_ACT_SPRINT]);
}

static void test_block_held(void)
{
    /* Hearth's menu closing over a game window: same mode, but a held A must not click */
    gc_pad_reset(&s); step(GC_MENU, 0);
    step(GC_MENU, BIT(GC_BTN_A)); CHECK(a.active[GC_ACT_CLICK]);
    gc_pad_block_held(&s);
    step(GC_MENU, BIT(GC_BTN_A)); CHECK(!a.active[GC_ACT_CLICK]);
    step(GC_MENU, 0);
    step(GC_MENU, BIT(GC_BTN_A)); CHECK(a.active[GC_ACT_CLICK] && a.pressed[GC_ACT_CLICK]);
}

static void test_chord(void)
{
    const uint32_t ST = BIT(GC_BTN_START), BK = BIT(GC_BTN_BACK);
    GcChord c; memset(&c, 0, sizeof c); int tog;
    /* Start then Back 40 ms later: the chord, and neither button gets through */
    CHECK(gc_chord_filter(&c, ST, 0.016f, &tog) == 0 && !tog);
    CHECK(gc_chord_filter(&c, ST, 0.024f, &tog) == 0 && !tog);
    CHECK(gc_chord_filter(&c, ST | BK, 0.016f, &tog) == 0 && tog == 1);
    CHECK(gc_chord_filter(&c, ST | BK, 0.5f, &tog) == 0 && !tog);
    CHECK(gc_chord_filter(&c, BK, 0.016f, &tog) == 0 && !tog);      /* still swallowed until let go */
    CHECK(gc_chord_filter(&c, 0, 0.016f, &tog) == 0);
    /* Start held alone: comes through after the wait */
    CHECK(gc_chord_filter(&c, ST, 0.016f, &tog) == 0);
    CHECK(gc_chord_filter(&c, ST, 0.05f, &tog) == 0);
    CHECK(gc_chord_filter(&c, ST, 0.05f, &tog) == ST && !tog);
    CHECK(gc_chord_filter(&c, 0, 0.016f, &tog) == 0);
    /* a quick tap released inside the wait still comes through once */
    CHECK(gc_chord_filter(&c, BK, 0.016f, &tog) == 0);
    CHECK(gc_chord_filter(&c, 0, 0.016f, &tog) == BK);
    CHECK(gc_chord_filter(&c, 0, 0.016f, &tog) == 0);
    /* other buttons are never held back */
    CHECK(gc_chord_filter(&c, BIT(GC_BTN_A) | ST, 0.016f, &tog) == BIT(GC_BTN_A));
}

int main(void)
{
    gc_bindings_default(&g_b);
    test_mode_order(); test_hold(); test_tap_two_polls(); test_toggle_flips();
    test_held_across_mode_change_is_ignored(); test_release_on_disconnect(); test_two_buttons_one_action();
    test_block_held(); test_chord();
    printf("test_gc_pad: %s\n", fails ? "FAILED" : "all passed");
    return fails != 0;
}
