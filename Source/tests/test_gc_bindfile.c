#include <stdio.h>
#include <string.h>
#include "../mods/GoodController/bindfile.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL %s:%d: %s\n", __func__, __LINE__, #c); fails++; } } while (0)

static void test_roundtrip_defaults(void)
{
    GcBindings d, b; gc_bindings_default(&d);
    char buf[8192]; int n = gc_bindfile_write(&d, buf, sizeof buf);
    CHECK(n > 0 && (int)strlen(buf) == n);
    CHECK(strstr(buf, "[GoodController]\r\nVersion=1\r\n") == buf);
    CHECK(strstr(buf, "[Explore]\r\n") && strstr(buf, "A=Use,tap\r\n") && strstr(buf, "RB=Sprint,hold\r\n"));
    int newer = 9; memset(&b, 0x55, sizeof b);
    CHECK(gc_bindfile_parse(buf, &b, &newer) == 0);
    CHECK(newer == 0);
    CHECK(!memcmp(&b, &d, sizeof b));
}

static void test_rebind_one(void)
{
    GcBindings d, b; gc_bindings_default(&d);
    CHECK(gc_bindfile_parse("[GoodController]\nVersion=1\n[Combat]\nB=Crouch,toggle\n", &b, NULL) == 0);
    CHECK(b.b[GC_COMBAT][GC_BTN_B].action == GC_ACT_CROUCH && b.b[GC_COMBAT][GC_BTN_B].style == GC_TOGGLE);
    d.b[GC_COMBAT][GC_BTN_B] = b.b[GC_COMBAT][GC_BTN_B];
    CHECK(!memcmp(&b, &d, sizeof b));
    /* unbinding, CRLF, comments, spaces and a missing style */
    CHECK(gc_bindfile_parse("; mine\r\n[Explore]\r\n A = \r\nB=None\r\nY = Journal\r\n", &b, NULL) == 0);
    CHECK(b.b[GC_EXPLORE][GC_BTN_A].action == GC_ACT_NONE);
    CHECK(b.b[GC_EXPLORE][GC_BTN_B].action == GC_ACT_NONE);
    CHECK(b.b[GC_EXPLORE][GC_BTN_Y].action == GC_ACT_JOURNAL && b.b[GC_EXPLORE][GC_BTN_Y].style == GC_HOLD);
}

static void test_bad_lines_counted(void)
{
    GcBindings d, b; gc_bindings_default(&d);
    const char *t = "[Explore]\nZ=Use,tap\nA=Fly,tap\nB=Crouch,sometimes\nX=Click,tap\n[Nowhere]\nA=Use\nnonsense\n";
    CHECK(gc_bindfile_parse(t, &b, NULL) == 7);   /* Z, Fly, sometimes, Click in Explore, [Nowhere], its A, nonsense */
    CHECK(!memcmp(&b, &d, sizeof b));
}

static void test_newer_version_flag(void)
{
    GcBindings b; int newer = 0;
    CHECK(gc_bindfile_parse("[GoodController]\nVersion=2\n[Menu]\nY=Back,tap\n", &b, &newer) == 0);
    CHECK(newer == 1);
    CHECK(b.b[GC_MENU][GC_BTN_Y].action == GC_ACT_BACK);
}

static void test_empty_text_is_defaults(void)
{
    GcBindings d, b; gc_bindings_default(&d);
    CHECK(gc_bindfile_parse("", &b, NULL) == 0 && !memcmp(&b, &d, sizeof b));
    CHECK(gc_bindfile_parse(NULL, &b, NULL) == 0 && !memcmp(&b, &d, sizeof b));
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
    test_newer_version_flag(); test_empty_text_is_defaults(); test_small_buffer_returns_minus1();
    printf("test_gc_bindfile: %s\n", fails ? "FAILED" : "all passed");
    return fails != 0;
}
