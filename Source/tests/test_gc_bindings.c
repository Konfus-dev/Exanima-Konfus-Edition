#include <stdio.h>
#include <string.h>
#include "../mods/BetterControls/bindings.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL %s:%d: %s\n", __func__, __LINE__, #c); fails++; } } while (0)

static void expect(const GcBindings *b, GcMode m, GcButton k, GcAction a, GcStyle s)
{
    if (b->b[m][k].action != a || (a != GC_ACT_NONE && b->b[m][k].style != s)) {
        printf("  FAIL default mode %d button %s: got %s/%d want %s/%d\n", m, gc_button_id(k),
               gc_action_id(b->b[m][k].action), b->b[m][k].style, gc_action_id(a), s);
        fails++;
    }
}

static void test_defaults_match_spec_table(void)
{
    GcBindings b, want; gc_bindings_default(&b);
    gc_bindings_default(&want); memset(want.b, 0, sizeof want.b);   /* GC_ACT_NONE everywhere */
#define W(m, k, a, s) want.b[m][k].action = a, want.b[m][k].style = s
    /* Explore: A or RT interact */
    W(GC_EXPLORE, GC_BTN_A, GC_ACT_USE, GC_HOLD);       W(GC_EXPLORE, GC_BTN_RT, GC_ACT_USE_DRAG, GC_HOLD);
    W(GC_EXPLORE, GC_BTN_X, GC_ACT_SWITCH_EQUIPPED, GC_TAP);
    W(GC_EXPLORE, GC_BTN_Y, GC_ACT_INVENTORY, GC_TAP);  W(GC_EXPLORE, GC_BTN_LB, GC_ACT_ORBIT, GC_HOLD);
    W(GC_EXPLORE, GC_BTN_RB, GC_ACT_SPRINT, GC_HOLD);   W(GC_EXPLORE, GC_BTN_LT, GC_ACT_TOGGLE_COMBAT, GC_TAP);
    W(GC_EXPLORE, GC_BTN_L3, GC_ACT_SPRINT, GC_TOGGLE); W(GC_EXPLORE, GC_BTN_R3, GC_ACT_CAMERA_SNAP, GC_TAP);
    W(GC_EXPLORE, GC_BTN_START, GC_ACT_PAUSE, GC_TAP);  W(GC_EXPLORE, GC_BTN_BACK, GC_ACT_HEARTH_MENU, GC_HOLD);
    W(GC_EXPLORE, GC_BTN_DUP, GC_ACT_ZOOM_IN, GC_HOLD); W(GC_EXPLORE, GC_BTN_DDOWN, GC_ACT_ZOOM_OUT, GC_HOLD);
    W(GC_EXPLORE, GC_BTN_DLEFT, GC_ACT_PREV_SPELL, GC_TAP); W(GC_EXPLORE, GC_BTN_DRIGHT, GC_ACT_NEXT_SPELL, GC_TAP);
    W(GC_EXPLORE, GC_BTN_B, GC_ACT_CAST_SPELL, GC_HOLD);
    /* Combat: only A interacts, RT attacks */
    W(GC_COMBAT, GC_BTN_A, GC_ACT_USE, GC_HOLD);        W(GC_COMBAT, GC_BTN_RT, GC_ACT_ATTACK, GC_HOLD);
    W(GC_COMBAT, GC_BTN_LB, GC_ACT_ALT_ATTACK, GC_HOLD); W(GC_COMBAT, GC_BTN_RB, GC_ACT_OVERHEAD, GC_HOLD);   /* jab, overhead; RT slashes */
    W(GC_COMBAT, GC_BTN_X, GC_ACT_SPRINT, GC_HOLD);   /* B free: the game has no block button (you defend by not attacking) */    W(GC_COMBAT, GC_BTN_LT, GC_ACT_TOGGLE_COMBAT, GC_TAP);
    W(GC_COMBAT, GC_BTN_L3, GC_ACT_CROUCH, GC_TOGGLE);   /* the game crouches only in combat stance */
    W(GC_COMBAT, GC_BTN_R3, GC_ACT_LOCK_ON, GC_TAP); W(GC_COMBAT, GC_BTN_Y, GC_ACT_INVENTORY, GC_TAP);
    W(GC_COMBAT, GC_BTN_START, GC_ACT_PAUSE, GC_TAP);   W(GC_COMBAT, GC_BTN_BACK, GC_ACT_HEARTH_MENU, GC_HOLD);
    W(GC_COMBAT, GC_BTN_DUP, GC_ACT_ZOOM_IN, GC_HOLD); W(GC_COMBAT, GC_BTN_DDOWN, GC_ACT_ZOOM_OUT, GC_HOLD);
    W(GC_COMBAT, GC_BTN_DLEFT, GC_ACT_PREV_SPELL, GC_TAP); W(GC_COMBAT, GC_BTN_DRIGHT, GC_ACT_NEXT_SPELL, GC_TAP);
    W(GC_COMBAT, GC_BTN_B, GC_ACT_CAST_SPELL, GC_HOLD);
    /* Menu: A or RT click, X or LT right click */
    W(GC_MENU, GC_BTN_A, GC_ACT_CLICK, GC_HOLD);        W(GC_MENU, GC_BTN_RT, GC_ACT_CLICK, GC_HOLD);
    W(GC_MENU, GC_BTN_X, GC_ACT_RIGHT_CLICK, GC_HOLD);  W(GC_MENU, GC_BTN_LT, GC_ACT_RIGHT_CLICK, GC_HOLD);
    W(GC_MENU, GC_BTN_B, GC_ACT_BACK, GC_TAP);          W(GC_MENU, GC_BTN_START, GC_ACT_BACK, GC_TAP);
    W(GC_MENU, GC_BTN_BACK, GC_ACT_HEARTH_MENU, GC_HOLD); W(GC_MENU, GC_BTN_LB, GC_ACT_SCROLL_UP, GC_HOLD);
    W(GC_MENU, GC_BTN_RB, GC_ACT_SCROLL_DOWN, GC_HOLD);
    /* Inventory: the same clicks, B closes, Y inventory */
    W(GC_INVENTORY, GC_BTN_A, GC_ACT_CLICK, GC_HOLD);   W(GC_INVENTORY, GC_BTN_RT, GC_ACT_USE_DRAG, GC_HOLD);
    W(GC_INVENTORY, GC_BTN_X, GC_ACT_EQUIP, GC_TAP); W(GC_INVENTORY, GC_BTN_LT, GC_ACT_RIGHT_CLICK, GC_HOLD);
    W(GC_INVENTORY, GC_BTN_B, GC_ACT_BACK, GC_TAP);     W(GC_INVENTORY, GC_BTN_Y, GC_ACT_INVENTORY, GC_TAP); W(GC_INVENTORY, GC_BTN_R3, GC_ACT_TRANSFER, GC_TAP);
    W(GC_INVENTORY, GC_BTN_START, GC_ACT_PAUSE, GC_TAP); W(GC_INVENTORY, GC_BTN_BACK, GC_ACT_HEARTH_MENU, GC_HOLD);
    W(GC_INVENTORY, GC_BTN_LB, GC_ACT_SCROLL_UP, GC_HOLD); W(GC_INVENTORY, GC_BTN_RB, GC_ACT_SCROLL_DOWN, GC_HOLD);
    W(GC_INVENTORY, GC_BTN_L3, GC_ACT_SPRINT, GC_TOGGLE);
#undef W
    for (int m = 0; m < GC_NMODES; m++)
        for (int k = 0; k < GC_NBTN; k++) expect(&b, m, k, want.b[m][k].action, want.b[m][k].style);
}

static void test_ids_roundtrip(void)
{
    for (int a = 0; a < GC_NACT; a++) { CHECK(gc_action_id(a) && gc_action_from_id(gc_action_id(a)) == a); CHECK(gc_action_label(a) != NULL); }
    for (int k = 0; k < GC_NBTN; k++) { CHECK(gc_button_id(k) && gc_button_from_id(gc_button_id(k)) == k); CHECK(gc_button_label(k) != NULL); }
    CHECK(gc_action_from_id("Nope") == -1);
    CHECK(gc_button_from_id("Nope") == -1);
    CHECK(gc_action_from_id(NULL) == -1);
}

static void test_menu_never_allows_game_actions(void)
{
    CHECK(gc_action_allowed(GC_MENU, GC_ACT_ALT_ATTACK) == 0);
    CHECK(gc_action_allowed(GC_MENU, GC_ACT_ATTACK) == 0);
    CHECK(gc_action_allowed(GC_EXPLORE, GC_ACT_BACK) == 0);
    CHECK(gc_action_allowed(GC_COMBAT, GC_ACT_CLICK) == 0);
    CHECK(gc_action_allowed(GC_MENU, GC_ACT_BACK) == 1);
    CHECK(gc_action_allowed(GC_MENU, GC_ACT_HEARTH_MENU) == 1);
    CHECK(gc_action_allowed(GC_EXPLORE, GC_ACT_NONE) == 1);
    GcBindings b; gc_bindings_default(&b);
    for (int m = 0; m < GC_NMODES; m++)
        for (int k = 0; k < GC_NBTN; k++) CHECK(gc_action_allowed(m, b.b[m][k].action));
}

static void test_inventory_mode_rules(void)
{
    CHECK(gc_mode_id(GC_INVENTORY) && !strcmp(gc_mode_id(GC_INVENTORY), "Inventory"));
    CHECK(gc_mode_from_id("Inventory") == GC_INVENTORY);
    CHECK(gc_action_allowed(GC_INVENTORY, GC_ACT_CLICK) == 1);
    CHECK(gc_action_allowed(GC_INVENTORY, GC_ACT_INVENTORY) == 1);
    CHECK(gc_action_allowed(GC_INVENTORY, GC_ACT_SPRINT) == 1);
    CHECK(gc_action_allowed(GC_INVENTORY, GC_ACT_ATTACK) == 0);
    CHECK(gc_action_allowed(GC_INVENTORY, GC_ACT_TOGGLE_COMBAT) == 0);
    CHECK(gc_action_allowed(GC_MENU, GC_ACT_SCROLL_UP) == 1);
    CHECK(gc_action_allowed(GC_EXPLORE, GC_ACT_SCROLL_UP) == 0);
    CHECK(gc_action_allowed(GC_MENU, GC_ACT_INVENTORY) == 0);
    CHECK(gc_action_allowed(GC_INVENTORY, GC_ACT_TRANSFER) && gc_action_allowed(GC_INVENTORY, GC_ACT_EQUIP));
    CHECK(!gc_action_allowed(GC_MENU, GC_ACT_TRANSFER) && !gc_action_allowed(GC_EXPLORE, GC_ACT_EQUIP));
    CHECK(!strcmp(gc_action_id(GC_ACT_TRANSFER), "Transfer") && gc_action_from_id("Equip") == GC_ACT_EQUIP);
    /* camera zoom: the world modes only */
    CHECK(gc_action_allowed(GC_EXPLORE, GC_ACT_ZOOM_IN) && gc_action_allowed(GC_COMBAT, GC_ACT_ZOOM_OUT));
    CHECK(!gc_action_allowed(GC_MENU, GC_ACT_ZOOM_IN) && !gc_action_allowed(GC_INVENTORY, GC_ACT_ZOOM_OUT));
    CHECK(!strcmp(gc_action_id(GC_ACT_ZOOM_IN), "ZoomIn") && gc_action_from_id("ZoomOut") == GC_ACT_ZOOM_OUT);
    /* use (double click): the pointer modes only */
    CHECK(gc_action_allowed(GC_INVENTORY, GC_ACT_DOUBLE_CLICK) && gc_action_allowed(GC_MENU, GC_ACT_DOUBLE_CLICK));
    CHECK(!gc_action_allowed(GC_EXPLORE, GC_ACT_DOUBLE_CLICK) && !gc_action_allowed(GC_COMBAT, GC_ACT_DOUBLE_CLICK));
    CHECK(!strcmp(gc_action_label(GC_ACT_DOUBLE_CLICK), "Use") && gc_action_from_id("DoubleClick") == GC_ACT_DOUBLE_CLICK);
    CHECK(gc_action_allowed(GC_INVENTORY, GC_ACT_USE_DRAG) && gc_action_allowed(GC_EXPLORE, GC_ACT_USE_DRAG) && !gc_action_allowed(GC_COMBAT, GC_ACT_USE_DRAG));
    CHECK(gc_action_from_id("UseDrag") == GC_ACT_USE_DRAG);
    CHECK(gc_action_allowed(GC_COMBAT, GC_ACT_CAST_SPELL) && gc_action_allowed(GC_EXPLORE, GC_ACT_NEXT_SPELL) && !gc_action_allowed(GC_INVENTORY, GC_ACT_PREV_SPELL));
    CHECK(gc_action_from_id("CastSpell") == GC_ACT_CAST_SPELL && !strcmp(gc_action_label(GC_ACT_NEXT_SPELL), "Next spell"));
    GcBindings d; gc_bindings_default(&d);
    CHECK(d.key[GC_INVENTORY][GC_KEY_TRANSFER] == 0x11 && d.key[GC_INVENTORY][GC_KEY_EQUIP] == 0x10);   /* Ctrl, Shift */
}

static void test_bar_labels_menu_mode(void)
{
    GcBindings b; gc_bindings_default(&b);
    const char *l[GC_NBTN];
    gc_bar_labels(&b, GC_MENU, l);
    CHECK(l[GC_BTN_A] && !strcmp(l[GC_BTN_A], "Click"));
    CHECK(l[GC_BTN_B] && !strcmp(l[GC_BTN_B], "Back"));
    CHECK(l[GC_BTN_Y] == NULL);
    CHECK(l[GC_BTN_DUP] == NULL);
    gc_bar_labels(&b, GC_EXPLORE, l);
    CHECK(l[GC_BTN_RT] && !strcmp(l[GC_BTN_RT], "Use / drag") && !strcmp(l[GC_BTN_A], "Interact"));
}

static void test_set_rejects_disallowed(void)
{
    GcBindings b; gc_bindings_default(&b);
    CHECK(gc_bindings_set(&b, GC_MENU, GC_BTN_Y, GC_ACT_ATTACK, GC_TAP) == 0);
    CHECK(b.b[GC_MENU][GC_BTN_Y].action == GC_ACT_NONE);
    CHECK(gc_bindings_set(&b, GC_COMBAT, GC_BTN_Y, GC_ACT_JOURNAL, GC_TOGGLE) == 1);
    CHECK(b.b[GC_COMBAT][GC_BTN_Y].action == GC_ACT_JOURNAL && b.b[GC_COMBAT][GC_BTN_Y].style == GC_TOGGLE);
    CHECK(gc_bindings_set(&b, GC_NMODES, GC_BTN_Y, GC_ACT_NONE, GC_HOLD) == 0);
    CHECK(gc_bindings_set(&b, GC_COMBAT, GC_NBTN, GC_ACT_NONE, GC_HOLD) == 0);
    CHECK(gc_bindings_set(&b, GC_COMBAT, GC_BTN_Y, GC_ACT_USE, (GcStyle)7) == 0);
}

static void test_lock_on(void)
{
    CHECK(!strcmp(gc_action_id(GC_ACT_LOCK_ON), "LockOn") && gc_action_from_id("LockOn") == GC_ACT_LOCK_ON);
    CHECK(gc_action_allowed(GC_COMBAT, GC_ACT_LOCK_ON) && gc_action_allowed(GC_EXPLORE, GC_ACT_LOCK_ON));
    CHECK(!gc_action_allowed(GC_MENU, GC_ACT_LOCK_ON) && !gc_action_allowed(GC_INVENTORY, GC_ACT_LOCK_ON));
    GcBindings d; gc_bindings_default(&d);
    CHECK(d.key[GC_COMBAT][GC_KEY_LOCK_ON] == 4);          /* middle mouse button */
    CHECK(d.key[GC_EXPLORE][GC_KEY_LOCK_ON] == 0);
    CHECK(d.key[GC_COMBAT][GC_KEY_JAB] == 6 && d.key[GC_COMBAT][GC_KEY_OVERHEAD] == 5);   /* Mouse5, Mouse4 */
    CHECK(gc_action_allowed(GC_COMBAT, GC_ACT_OVERHEAD) && !gc_action_allowed(GC_MENU, GC_ACT_OVERHEAD));
    CHECK(!strcmp(gc_action_id(GC_ACT_BLOCK), "Block") && !strcmp(gc_action_label(GC_ACT_BLOCK), "Walk to pointer"));   /* it is the right mouse button */
    CHECK(!strcmp(gc_action_id(GC_ACT_OVERHEAD), "Overhead") && !strcmp(gc_action_label(GC_ACT_ALT_ATTACK), "Jab"));
}

int main(void)
{
    test_lock_on();
    test_set_rejects_disallowed();
    test_bar_labels_menu_mode();
    test_defaults_match_spec_table();
    test_ids_roundtrip();
    test_menu_never_allows_game_actions();
    test_inventory_mode_rules();
    printf("test_gc_bindings: %s\n", fails ? "FAILED" : "all passed");
    return fails != 0;
}
