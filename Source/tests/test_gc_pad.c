#include <stdio.h>
#include <string.h>
#include "../mods/GoodController/pad.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL %s:%d: %s\n", __func__, __LINE__, #c); fails++; } } while (0)
#define BIT(b) (1u << (b))

static GcBindings g_b;
static GcPadState s;
static GcActions a;
static void step(GcMode m, uint32_t btn) { gc_pad_step(&s, &g_b, m, btn, &a); }

static void test_mode_order(void)
{
    CHECK(gc_mode_choose((GcModeInputs){ 1, 1, 1 }) == GC_MENU);
    CHECK(gc_mode_choose((GcModeInputs){ 0, 1, 1 }) == GC_MENU);
    CHECK(gc_mode_choose((GcModeInputs){ 0, 0, 1 }) == GC_COMBAT);
    CHECK(gc_mode_choose((GcModeInputs){ 0, 0, 0 }) == GC_EXPLORE);
}

static void test_hold(void)
{
    gc_pad_reset(&s); step(GC_EXPLORE, 0);
    step(GC_EXPLORE, BIT(GC_BTN_RT)); CHECK(a.active[GC_ACT_ATTACK] && a.pressed[GC_ACT_ATTACK]);
    step(GC_EXPLORE, BIT(GC_BTN_RT)); CHECK(a.active[GC_ACT_ATTACK] && !a.pressed[GC_ACT_ATTACK]);
    step(GC_EXPLORE, 0);              CHECK(!a.active[GC_ACT_ATTACK]);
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
    step(GC_EXPLORE, BIT(GC_BTN_B)); CHECK(!a.active[GC_ACT_CROUCH] && !a.pressed[GC_ACT_CROUCH] && !a.active[GC_ACT_BACK]);
    step(GC_EXPLORE, BIT(GC_BTN_B)); CHECK(!a.active[GC_ACT_CROUCH]);
    step(GC_EXPLORE, 0);
    step(GC_EXPLORE, BIT(GC_BTN_B)); CHECK(a.active[GC_ACT_CROUCH] && a.pressed[GC_ACT_CROUCH]);
    /* toggles of the old mode clear */
    gc_pad_reset(&s); step(GC_EXPLORE, 0);
    step(GC_EXPLORE, BIT(GC_BTN_L3)); step(GC_EXPLORE, 0); CHECK(a.active[GC_ACT_SPRINT]);
    step(GC_COMBAT, 0); step(GC_EXPLORE, 0); CHECK(!a.active[GC_ACT_SPRINT]);
}

static void test_release_on_disconnect(void)
{
    gc_pad_reset(&s); step(GC_EXPLORE, 0);
    step(GC_EXPLORE, BIT(GC_BTN_L3)); step(GC_EXPLORE, BIT(GC_BTN_RT));
    CHECK(a.active[GC_ACT_SPRINT] && a.active[GC_ACT_ATTACK]);
    gc_pad_reset(&s); step(GC_EXPLORE, 0);
    for (int i = 0; i < GC_NACT; i++) CHECK(!a.active[i] && !a.pressed[i]);
}

static void test_two_buttons_one_action(void)
{
    gc_pad_reset(&s); step(GC_EXPLORE, 0);
    step(GC_EXPLORE, BIT(GC_BTN_RB)); CHECK(a.active[GC_ACT_SPRINT]);   /* RB hold and L3 toggle both Sprint */
    step(GC_EXPLORE, 0); CHECK(!a.active[GC_ACT_SPRINT]);
}

int main(void)
{
    gc_bindings_default(&g_b);
    test_mode_order(); test_hold(); test_tap_two_polls(); test_toggle_flips();
    test_held_across_mode_change_is_ignored(); test_release_on_disconnect(); test_two_buttons_one_action();
    printf("test_gc_pad: %s\n", fails ? "FAILED" : "all passed");
    return fails != 0;
}
