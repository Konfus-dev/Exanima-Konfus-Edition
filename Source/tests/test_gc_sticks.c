#include <string.h>
#include <math.h>
#include <stdio.h>
#include "../mods/BetterControls/sticks.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL %s:%d: %s\n", __func__, __LINE__, #c); fails++; } } while (0)
#define NEAR(a, b) (fabsf((a) - (b)) < 1e-3f)

static void test_radial(void)
{
    float x = 0.1f, y = 0.1f; gc_radial(&x, &y, 0.22f); CHECK(x == 0 && y == 0);
    x = 1; y = 0; gc_radial(&x, &y, 0.22f); CHECK(NEAR(x, 1) && NEAR(y, 0));
    x = 1; y = 1; gc_radial(&x, &y, 0.22f); CHECK(NEAR(sqrtf(x * x + y * y), 1));   /* corner clamps to 1 */
    x = 0.61f; y = 0; gc_radial(&x, &y, 0.22f); CHECK(NEAR(x, 0.5f));               /* halfway past the dead zone */
}

static void test_cam_relative(void)
{
    float r[3] = { 1, 0, 0 }, u[3] = { 0, 0.7f, 0.7f }, o[3];
    gc_cam_relative(r, u, 0, 1, o);  CHECK(NEAR(o[0], 0) && o[1] == 0 && NEAR(o[2], 1));
    gc_cam_relative(r, u, 1, 0, o);  CHECK(NEAR(o[0], 1) && NEAR(o[2], 0));
    float r2[3] = { 0, 0, 2 }, u2[3] = { -3, 1, 0 };
    gc_cam_relative(r2, u2, 0.5f, 0.5f, o); CHECK(NEAR(o[0], -0.5f) && NEAR(o[2], 0.5f) && o[1] == 0);
}

static void test_pointer(void)
{
    float dx, dy;
    gc_pointer_step(1, 0, 0.1f, 1400, &dx, &dy);  CHECK(NEAR(dx, 140) && NEAR(dy, 0));
    gc_pointer_step(0, 1, 0.1f, 1400, &dx, &dy);  CHECK(NEAR(dx, 0) && NEAR(dy, -140));   /* stick up = screen up */
    gc_pointer_step(0.5f, 0, 0.1f, 1400, &dx, &dy); CHECK(NEAR(dx, 35.0f));              /* 1400 * 0.5^2 = 350 px/s, * 0.1 s */
}

static void test_scroll(void)
{
    float acc = 0;
    CHECK(gc_scroll_step(1, 0.05f, &acc) == 0);
    CHECK(gc_scroll_step(1, 0.05f, &acc) == 0);
    CHECK(gc_scroll_step(1, 0.05f, &acc) == 1);
    acc = 0;
    CHECK(gc_scroll_step(-1, 0.15f, &acc) == -1);
    CHECK(gc_scroll_step(0, 0.15f, &acc) == 0 && acc == 0);   /* released: leftovers dropped */
}

static void test_repeat(void)
{
    GcRepeat r = { 0, 0, 0 };
    CHECK(gc_repeat_step(&r, 1, 0.016f) == 1);      /* a press: one step at once */
    CHECK(gc_repeat_step(&r, 1, 0.2f) == 0);        /* then a pause */
    CHECK(gc_repeat_step(&r, 1, 0.2f) == 1);        /* held past 0.3 s: repeats */
    CHECK(gc_repeat_step(&r, 1, 0.25f) == 2);       /* 8 a second */
    CHECK(gc_repeat_step(&r, 0, 0.016f) == 0);
    CHECK(gc_repeat_step(&r, -1, 0.016f) == -1);    /* the other way: at once */
    CHECK(gc_repeat_step(&r, 1, 0.016f) == 1);      /* straight back: at once too */
    CHECK(gc_repeat_step(&r, 1, 5.0f) <= 4);        /* a long stall never floods */
}

static void test_sentinel(void)
{
    float m[3], a[3];
    gc_sentinel_fill(m, a); CHECK(gc_steam_wrote(m, a) == 0);
    a[2] = 0;               CHECK(gc_steam_wrote(m, a) == 1);
    gc_sentinel_fill(m, a); m[0] = 0.3f; CHECK(gc_steam_wrote(m, a) == 1);
}

int main(void)
{
    test_repeat(); { float m[3] = { 1, 2, 3 }, a2[3] = { 4, 5, 6 }, sm[3], sa[3];
      memcpy(sm, m, 12); memcpy(sa, a2, 12);
      gc_sentinel_fill(m, a2); m[0] = 0.5f;                 /* Steam wrote move x only */
      gc_sentinel_restore(m, sm); gc_sentinel_restore(a2, sa);
      CHECK(m[0] == 0.5f && m[1] == 2 && m[2] == 3 && a2[0] == 4 && a2[2] == 6); }
    test_radial(); test_cam_relative(); test_pointer(); test_scroll(); test_sentinel();
    printf("test_gc_sticks: %s\n", fails ? "FAILED" : "all passed");
    return fails != 0;
}
