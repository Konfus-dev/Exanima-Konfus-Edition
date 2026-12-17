#include <stdio.h>
#include "../mods/BetterControls/snap.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL %s:%d: %s\n", __func__, __LINE__, #c); fails++; } } while (0)

static const float player[3] = { 0, 0, 0 };

static void test_pick_nearest(void)
{
    GcObject o[3] = { { { 100, 0, 0 }, 1 }, { { 40, 50, 10 }, 2 }, { { 20, 0, 60 }, 3 } };
    float aim[3] = { 45, 0, 0 };
    CHECK(gc_snap_pick(o, 3, aim, player, 60) == 1);   /* xz distance: height ignored */
}

static void test_pick_none_outside_radius(void)
{
    GcObject o[1] = { { { 200, 0, 0 }, 1 } };
    float aim[3] = { 0, 0, 100 };
    CHECK(gc_snap_pick(o, 1, aim, player, 60) == -1);
    CHECK(gc_snap_pick(o, 0, aim, player, 60) == -1);
    CHECK(gc_snap_pick(NULL, 0, aim, player, 60) == -1);
}

static void test_pick_tie_prefers_near_player(void)
{
    GcObject o[2] = { { { 60, 0, 0 }, 1 }, { { 20, 0, 0 }, 2 } };
    float aim[3] = { 40, 0, 0 };
    CHECK(gc_snap_pick(o, 2, aim, player, 60) == 1);
}

static void test_input_source_switch(void)
{
    GcSource s = GC_SRC_PAD;
    s = gc_source_step(s, 0, 3, 0, 0);  CHECK(s == GC_SRC_PAD);     /* jitter */
    s = gc_source_step(s, 0, 3, 4, 0);  CHECK(s == GC_SRC_MOUSE);   /* 5 px */
    s = gc_source_step(s, 1, 0, 0, 0);  CHECK(s == GC_SRC_PAD);
    s = gc_source_step(s, 0, 0, 0, 1);  CHECK(s == GC_SRC_MOUSE);   /* click */
    s = gc_source_step(s, 0, 0, 0, 0);  CHECK(s == GC_SRC_MOUSE);
}

int main(void)
{
    test_pick_nearest(); test_pick_none_outside_radius(); test_pick_tie_prefers_near_player(); test_input_source_switch();
    printf("test_gc_snap: %s\n", fails ? "FAILED" : "all passed");
    return fails != 0;
}
