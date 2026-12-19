#include <stdio.h>
#include <string.h>
#include "../mods/BetterControls/bindfile.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL %s:%d: %s\n", __func__, __LINE__, #c); fails++; } } while (0)

static void test_roundtrip_defaults(void)
{
    GcBindings d, b; gc_bindings_default(&d);
    char buf[8192]; int n = gc_bindfile_write(&d, buf, sizeof buf);
    CHECK(n > 0 && (int)strlen(buf) == n);
    CHECK(strstr(buf, "[BetterControls]\r\nVersion=10\r\n") == buf);
    CHECK(strstr(buf, "[Explore]\r\n") && strstr(buf, "A=Use,hold\r\n") && strstr(buf, "RB=Sprint,hold\r\n"));
    int newer = 9; memset(&b, 0x55, sizeof b);
    CHECK(gc_bindfile_parse(buf, &b, &newer, NULL) == 0);
    CHECK(newer == 0);
    CHECK(!memcmp(&b, &d, sizeof b));
}

static void test_rebind_one(void)
{
    GcBindings d, b; gc_bindings_default(&d);
    CHECK(gc_bindfile_parse("[BetterControls]\nVersion=1\n[Combat]\nB=Crouch,toggle\n", &b, NULL, NULL) == 0);
    CHECK(b.b[GC_COMBAT][GC_BTN_B].action == GC_ACT_CROUCH && b.b[GC_COMBAT][GC_BTN_B].style == GC_TOGGLE);
    d.b[GC_COMBAT][GC_BTN_B] = b.b[GC_COMBAT][GC_BTN_B];
    CHECK(!memcmp(&b, &d, sizeof b));
    /* unbinding, CRLF, comments, spaces and a missing style */
    CHECK(gc_bindfile_parse("; mine\r\n[Explore]\r\n A = \r\nB=None\r\nY = Journal\r\n", &b, NULL, NULL) == 0);
    CHECK(b.b[GC_EXPLORE][GC_BTN_A].action == GC_ACT_NONE);
    CHECK(b.b[GC_EXPLORE][GC_BTN_B].action == GC_ACT_NONE);
    CHECK(b.b[GC_EXPLORE][GC_BTN_Y].action == GC_ACT_JOURNAL && b.b[GC_EXPLORE][GC_BTN_Y].style == GC_HOLD);
}

static void test_bad_lines_counted(void)
{
    GcBindings d, b; gc_bindings_default(&d);
    const char *t = "[Explore]\nZ=Use,tap\nA=Fly,tap\nB=Crouch,sometimes\nX=Click,tap\n[Nowhere]\nA=Use\nnonsense\n";
    CHECK(gc_bindfile_parse(t, &b, NULL, NULL) == 7);   /* Z, Fly, sometimes, Click in Explore, [Nowhere], its A, nonsense */
    CHECK(!memcmp(&b, &d, sizeof b));
}

static void test_version1_file_upgraded(void)
{
    /* a file written by 1.0.0: Combat Start unbound, Menu LB/RB on the old tab actions, a player's own change kept */
    GcBindings b, d; int up = 0; gc_bindings_default(&d);
    const char *t = "[GoodController]\r\nVersion=1\r\n[Explore]\r\nA=Use,tap\r\nRT=Attack,hold\r\nX=Journal,tap\r\n"
                    "[Combat]\r\nStart=None\r\nB=Crouch,tap\r\n[Menu]\r\nLB=TabPrev,tap\r\nRB=TabNext,tap\r\n";
    CHECK(gc_bindfile_parse(t, &b, NULL, &up) == 0);
    CHECK(up == 1);
    CHECK(b.b[GC_COMBAT][GC_BTN_START].action == GC_ACT_PAUSE);
    CHECK(b.b[GC_EXPLORE][GC_BTN_A].action == GC_ACT_USE && b.b[GC_EXPLORE][GC_BTN_A].style == GC_HOLD);   /* old default -> new */
    CHECK(b.b[GC_EXPLORE][GC_BTN_RT].action == GC_ACT_USE);
    CHECK(b.b[GC_EXPLORE][GC_BTN_X].action == GC_ACT_JOURNAL);   /* the player's own change kept */
    CHECK(b.b[GC_COMBAT][GC_BTN_B].action == GC_ACT_CROUCH);
    CHECK(b.b[GC_MENU][GC_BTN_LB].action == GC_ACT_SCROLL_UP && b.b[GC_MENU][GC_BTN_RB].action == GC_ACT_SCROLL_DOWN);
    CHECK(!memcmp(b.b[GC_INVENTORY], d.b[GC_INVENTORY], sizeof d.b[GC_INVENTORY]));
    up = 9; CHECK(gc_bindfile_parse("[BetterControls]\nVersion=2\n[Combat]\nStart=None\n", &b, NULL, &up) == 0);
    CHECK(up == 0 && b.b[GC_COMBAT][GC_BTN_START].action == GC_ACT_NONE);   /* a v2 None is the player's choice */
}

static void test_version2_gets_lock_on(void)
{
    GcBindings b; int up = 9;
    CHECK(gc_bindfile_parse("[BetterControls]\nVersion=2\n[Combat]\nR3=CameraSnap,tap\n", &b, NULL, &up) == 0);
    CHECK(up == 1 && b.b[GC_COMBAT][GC_BTN_R3].action == GC_ACT_LOCK_ON && b.b[GC_COMBAT][GC_BTN_R3].style == GC_TAP);
    CHECK(b.key[GC_COMBAT][GC_KEY_LOCK_ON] == 4);
    up = 9; CHECK(gc_bindfile_parse("[BetterControls]\nVersion=2\n[Combat]\nR3=Journal,tap\n", &b, NULL, &up) == 0);
    CHECK(up == 0 && b.b[GC_COMBAT][GC_BTN_R3].action == GC_ACT_JOURNAL);   /* the player's own choice kept */
}

static void test_cleared_default_key_kept(void)
{
    GcBindings d, b; gc_bindings_default(&d);
    d.key[GC_COMBAT][GC_KEY_LOCK_ON] = 0;                  /* the player took the lock-on key away */
    char buf[8192]; CHECK(gc_bindfile_write(&d, buf, sizeof buf) > 0);
    CHECK(strstr(buf, "LockOn=Game\r\n") != NULL);
    CHECK(gc_bindfile_parse(buf, &b, NULL, NULL) == 0 && b.key[GC_COMBAT][GC_KEY_LOCK_ON] == 0);
}

static void test_version3_gets_transfer_equip(void)
{
    GcBindings b; int up = 9;
    CHECK(gc_bindfile_parse("[BetterControls]\nVersion=3\n[Inventory]\nY=Inventory,tap\nX=RightClick,hold\n", &b, NULL, &up) == 0);
    CHECK(up == 1 && b.b[GC_INVENTORY][GC_BTN_Y].action == GC_ACT_INVENTORY && b.b[GC_INVENTORY][GC_BTN_X].action == GC_ACT_EQUIP);
    CHECK(b.b[GC_INVENTORY][GC_BTN_R3].action == GC_ACT_TRANSFER);
    up = 9; CHECK(gc_bindfile_parse("[BetterControls]\nVersion=4\n[Inventory]\nY=Transfer,tap\nR3=None\n", &b, NULL, &up) == 0);
    CHECK(up == 1 && b.b[GC_INVENTORY][GC_BTN_Y].action == GC_ACT_INVENTORY && b.b[GC_INVENTORY][GC_BTN_R3].action == GC_ACT_TRANSFER);
    up = 9; CHECK(gc_bindfile_parse("[BetterControls]\nVersion=3\n[Inventory]\nY=Journal,tap\nX=RightClick,hold\n", &b, NULL, &up) == 0);
    CHECK(b.b[GC_INVENTORY][GC_BTN_Y].action == GC_ACT_JOURNAL && b.b[GC_INVENTORY][GC_BTN_X].action == GC_ACT_EQUIP);   /* own choice kept */
}

static void test_version5_crouch_toggles(void)
{
    GcBindings b; int up = 9;
    CHECK(gc_bindfile_parse("[BetterControls]\nVersion=5\n[Inventory]\nB=Crouch,tap\n", &b, NULL, &up) == 0);
    CHECK(up == 1 && b.b[GC_INVENTORY][GC_BTN_B].action == GC_ACT_CROUCH && b.b[GC_INVENTORY][GC_BTN_B].style == GC_TOGGLE);
}

static void test_version6_crouch_to_combat_l3(void)
{
    GcBindings b; int up = 9;
    CHECK(gc_bindfile_parse("[BetterControls]\nVersion=6\n[Explore]\nB=Crouch,toggle\n[Combat]\nL3=None,hold\n", &b, NULL, &up) == 0);
    CHECK(up == 1 && b.b[GC_EXPLORE][GC_BTN_B].action == GC_ACT_NONE);
    CHECK(b.b[GC_COMBAT][GC_BTN_L3].action == GC_ACT_CROUCH && b.b[GC_COMBAT][GC_BTN_L3].style == GC_TOGGLE);
    up = 9; CHECK(gc_bindfile_parse("[BetterControls]\nVersion=6\n[Combat]\nL3=Journal,tap\n", &b, NULL, &up) == 0);
    CHECK(b.b[GC_COMBAT][GC_BTN_L3].action == GC_ACT_JOURNAL);   /* the player's own choice kept */
}

static void test_version7_strike_buttons(void)
{
    GcBindings b; int up = 9;
    CHECK(gc_bindfile_parse("[BetterControls]\nVersion=7\n[Combat]\nB=AltAttack,hold\nLB=Block,hold\nRB=Sprint,hold\nX=None,hold\n", &b, NULL, &up) == 0);
    CHECK(up == 1);
    CHECK(b.b[GC_COMBAT][GC_BTN_LB].action == GC_ACT_ALT_ATTACK && b.b[GC_COMBAT][GC_BTN_RB].action == GC_ACT_OVERHEAD);
    CHECK(b.b[GC_COMBAT][GC_BTN_B].action == GC_ACT_NONE && b.b[GC_COMBAT][GC_BTN_X].action == GC_ACT_SPRINT);   /* v9: B freed */
    up = 9; CHECK(gc_bindfile_parse("[BetterControls]\nVersion=7\n[Combat]\nLB=Journal,tap\n", &b, NULL, &up) == 0);
    CHECK(b.b[GC_COMBAT][GC_BTN_LB].action == GC_ACT_JOURNAL);   /* the player's own choice kept */
}

static void test_version8_frees_combat_b(void)
{
    GcBindings b; int up = 9;
    CHECK(gc_bindfile_parse("[BetterControls]\nVersion=8\n[Combat]\nB=Block,hold\n", &b, NULL, &up) == 0);
    CHECK(up == 1 && b.b[GC_COMBAT][GC_BTN_B].action == GC_ACT_NONE);
    up = 9; CHECK(gc_bindfile_parse("[BetterControls]\nVersion=8\n[Combat]\nY=Block,hold\n", &b, NULL, &up) == 0);
    CHECK(b.b[GC_COMBAT][GC_BTN_Y].action == GC_ACT_BLOCK);   /* the player's own choice kept */
}

/* own keys saved under another mode's tab (the settings page once allowed it) go to their own mode */
static void test_own_keys_move_to_their_mode(void)
{
    GcBindings b; int up = 0;
    CHECK(gc_bindfile_parse("[BetterControls]\nVersion=9\n[Keys.Explore]\nLockOn=Q\nTransfer=Shift\nJab=Mouse4\n", &b, NULL, &up) == 0);
    CHECK(b.key[GC_COMBAT][GC_KEY_LOCK_ON] == 'Q' && b.key[GC_INVENTORY][GC_KEY_TRANSFER] == 0x10 && b.key[GC_COMBAT][GC_KEY_JAB] == 5);
    CHECK(b.key[GC_EXPLORE][GC_KEY_LOCK_ON] == 0 && b.key[GC_EXPLORE][GC_KEY_TRANSFER] == 0 && b.key[GC_EXPLORE][GC_KEY_JAB] == 0);
    CHECK(up == 1);
    /* the own mode's value wins over one under another tab */
    CHECK(gc_bindfile_parse("[BetterControls]\nVersion=9\n[Keys.Explore]\nLockOn=Q\n[Keys.Combat]\nLockOn=R\n", &b, NULL, NULL) == 0);
    CHECK(b.key[GC_COMBAT][GC_KEY_LOCK_ON] == 'R' && b.key[GC_EXPLORE][GC_KEY_LOCK_ON] == 0);
}

static void test_utf8_bom_ignored(void)
{
    GcBindings b;
    CHECK(gc_bindfile_parse("\xEF\xBB\xBF[BetterControls]\r\nVersion=2\r\n", &b, NULL, NULL) == 0);
}

static void test_newer_version_flag(void)
{
    GcBindings b; int newer = 0;
    CHECK(gc_bindfile_parse("[BetterControls]\nVersion=99\n[Menu]\nY=Back,tap\n", &b, &newer, NULL) == 0);
    CHECK(newer == 1);
    CHECK(b.b[GC_MENU][GC_BTN_Y].action == GC_ACT_BACK);
}

static void test_version9_select_opens_mods_menu(void)
{
    GcBindings b; int up = 0;
    /* still on 9's defaults: Back (Select) opens the mods menu, D-pad down the journal, left/right zoom */
    CHECK(gc_bindfile_parse("[BetterControls]\nVersion=9\n[Explore]\nBack=Journal,tap\nDDown=HearthMenu,hold\nDLeft=None\nDRight=None\n"
                            "[Menu]\nBack=Back,tap\nDDown=HearthMenu,hold\n", &b, NULL, &up) == 0);
    CHECK(up == 1);
    CHECK(b.b[GC_EXPLORE][GC_BTN_BACK].action == GC_ACT_HEARTH_MENU && b.b[GC_EXPLORE][GC_BTN_DDOWN].action == GC_ACT_JOURNAL);
    CHECK(b.b[GC_EXPLORE][GC_BTN_DLEFT].action == GC_ACT_ZOOM_OUT && b.b[GC_EXPLORE][GC_BTN_DRIGHT].action == GC_ACT_ZOOM_IN);
    CHECK(b.b[GC_MENU][GC_BTN_BACK].action == GC_ACT_HEARTH_MENU && b.b[GC_MENU][GC_BTN_DDOWN].action == GC_ACT_NONE);
    /* changed by the player: kept as they are */
    up = 0;
    CHECK(gc_bindfile_parse("[BetterControls]\nVersion=9\n[Combat]\nBack=Pause,tap\nDDown=HearthMenu,hold\nDLeft=Journal,tap\n", &b, NULL, &up) == 0);
    CHECK(b.b[GC_COMBAT][GC_BTN_BACK].action == GC_ACT_PAUSE && b.b[GC_COMBAT][GC_BTN_DDOWN].action == GC_ACT_HEARTH_MENU);
    CHECK(b.b[GC_COMBAT][GC_BTN_DLEFT].action == GC_ACT_JOURNAL && b.b[GC_COMBAT][GC_BTN_DRIGHT].action == GC_ACT_ZOOM_IN);
}

static void test_empty_text_is_defaults(void)
{
    GcBindings d, b; gc_bindings_default(&d);
    CHECK(gc_bindfile_parse("", &b, NULL, NULL) == 0 && !memcmp(&b, &d, sizeof b));
    CHECK(gc_bindfile_parse(NULL, &b, NULL, NULL) == 0 && !memcmp(&b, &d, sizeof b));
}

static void test_small_buffer_returns_minus1(void)
{
    GcBindings d; gc_bindings_default(&d);
    char buf[64];
    CHECK(gc_bindfile_write(&d, buf, sizeof buf) == -1);
}

int main(void)
{
    test_roundtrip_defaults(); test_rebind_one(); test_bad_lines_counted();
    test_version2_gets_lock_on(); test_version5_crouch_toggles(); test_version6_crouch_to_combat_l3(); test_version7_strike_buttons(); test_version8_frees_combat_b(); test_version3_gets_transfer_equip(); test_cleared_default_key_kept();
    test_newer_version_flag(); test_version9_select_opens_mods_menu(); test_version1_file_upgraded(); test_own_keys_move_to_their_mode(); test_utf8_bom_ignored(); test_empty_text_is_defaults(); test_small_buffer_returns_minus1();
    printf("test_gc_bindfile: %s\n", fails ? "FAILED" : "all passed");
    return fails != 0;
}
