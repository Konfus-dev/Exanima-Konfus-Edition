#include <stdio.h>
#include <string.h>
#include "../mods/BetterControls/keys.h"
#include "../mods/BetterControls/bindfile.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL %s:%d: %s\n", __func__, __LINE__, #c); fails++; } } while (0)

static void test_action_ids(void)
{
    CHECK(!strcmp(gc_keyact_id(0), "Forward"));
    CHECK(!strcmp(gc_keyact_id(8), "Interact"));
    CHECK(!strcmp(gc_keyact_id(22), "FlipWeapon"));
    CHECK(!strcmp(gc_keyact_id(GC_KEY_LOCK_ON), "LockOn") && gc_keyact_from_id("LockOn") == GC_KEY_LOCK_ON);
    CHECK(gc_keyact_game(GC_KEY_LOCK_ON) == 0 && gc_keyact_game(22) == 1 && gc_keyact_game(21) == 0);
    CHECK(gc_keyact_id(21) == NULL);              /* unused slot in the game's table */
    CHECK(!strcmp(gc_keyact_id(GC_KEY_TRANSFER), "Transfer") && !strcmp(gc_keyact_id(GC_KEY_EQUIP), "Equip"));
    CHECK(gc_keyact_game(GC_KEY_TRANSFER) == 0 && gc_keyact_game(GC_KEY_EQUIP) == 0);
    CHECK(!strcmp(gc_keyact_id(GC_KEY_JAB), "Jab") && !strcmp(gc_keyact_id(GC_KEY_OVERHEAD), "Overhead"));
    CHECK(gc_keyact_game(GC_KEY_JAB) == 0 && gc_keyact_game(GC_KEY_OVERHEAD) == 0);
    /* Better Controls' own keys belong to one mode each; the game's keys to every mode (-1) */
    CHECK(gc_keyact_mode(GC_KEY_LOCK_ON) == 1 && gc_keyact_mode(GC_KEY_JAB) == 1 && gc_keyact_mode(GC_KEY_OVERHEAD) == 1);
    CHECK(gc_keyact_mode(GC_KEY_TRANSFER) == 3 && gc_keyact_mode(GC_KEY_EQUIP) == 3);
    CHECK(gc_keyact_mode(0) == -1 && gc_keyact_mode(22) == -1);
    CHECK(gc_keyact_id(GC_NKEYACT) == NULL);
    for (int i = 0; i < GC_NKEYACT; i++)
        if (gc_keyact_id(i)) { CHECK(gc_keyact_from_id(gc_keyact_id(i)) == i); CHECK(gc_keyact_label(i) != NULL); }
    CHECK(gc_keyact_from_id("Fly") == -1);
}

static void test_key_names(void)
{
    static const struct { unsigned vk; const char *n; } k[] = {
        { 'W', "W" }, { '7', "7" }, { 0x70, "F1" }, { 0x79, "F10" }, { 0x10, "Shift" }, { 0x11, "Ctrl" },
        { 0x12, "Alt" }, { 0x09, "Tab" }, { 0x20, "Space" }, { 0x25, "Left" }, { 0x27, "Right" },
        { 0x01, "Mouse1" }, { 0x02, "Mouse2" }, { 0x04, "Mouse3" }, { 0x05, "Mouse4" }, { 0x06, "Mouse5" },
        { 0x60, "Num0" }, { 0xC0, "VK_C0" } };
    char b[32];
    for (unsigned i = 0; i < sizeof k / sizeof k[0]; i++) {
        CHECK(gc_key_name(k[i].vk, b, sizeof b) > 0 && !strcmp(b, k[i].n));
        CHECK(gc_key_from_name(k[i].n) == (int)k[i].vk);
    }
    CHECK(gc_key_from_name("ctrl") == 0x11);      /* hand-edited files: any case */
    CHECK(gc_key_from_name("Nope") == -1);
    CHECK(gc_key_from_name("") == -1);
}

static void test_keys_in_file(void)
{
    GcBindings b, r; gc_bindings_default(&b);
    for (int m = 0; m < GC_NMODES; m++) for (int i = 0; i < GC_NKEYACT; i++) if (gc_keyact_game(i)) CHECK(b.key[m][i] == 0);   /* default: the game's own keys */
    b.key[GC_COMBAT][8] = 'E'; b.key[GC_EXPLORE][0] = 0x26;
    static char buf[16384];
    int n = gc_bindfile_write(&b, buf, sizeof buf);
    CHECK(n > 0 && strstr(buf, "[Keys.Combat]\r\nInteract=E\r\n") && strstr(buf, "[Keys.Explore]\r\nForward=Up\r\n"));
    CHECK(gc_bindfile_parse(buf, &r, NULL, NULL) == 0 && !memcmp(&b, &r, sizeof b));
    CHECK(gc_bindfile_parse("[Keys.Menu]\nTalk=Mouse4\nFly=W\nJournal=Nope\n", &r, NULL, NULL) == 2);
    CHECK(r.key[GC_MENU][15] == 5);
}

int main(void)
{
    test_action_ids(); test_key_names(); test_keys_in_file();
    printf("test_gc_keys: %s\n", fails ? "FAILED" : "all passed");
    return fails != 0;
}
