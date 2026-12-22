#include <math.h>
#include <stdio.h>
#include "../mods/BetterControls/snap.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL %s:%d: %s\n", __func__, __LINE__, #c); fails++; } } while (0)

static void test_input_source_switch(void)
{
    GcSource s = GC_SRC_PAD;
    s = gc_source_step(s, 0, 3, 0, 0);  CHECK(s == GC_SRC_PAD);     /* jitter */
    s = gc_source_step(s, 0, 3, 4, 0);  CHECK(s == GC_SRC_MOUSE);   /* 5 px */
    s = gc_source_step(s, 1, 0, 0, 0);  CHECK(s == GC_SRC_PAD);
    s = gc_source_step(s, 0, 0, 0, 1);  CHECK(s == GC_SRC_MOUSE);   /* click */
    s = gc_source_step(s, 0, 0, 0, 0);  CHECK(s == GC_SRC_MOUSE);
}

static void test_lock_pick_prefers_front_and_near(void)
{
    float me[3] = { 0, 0, 0 }, face[3] = { 0, 0, 1 };
    GcLockCand c[4] = { { { 0, 0, -300 }, 0, 0, 0, 0, 0 }, { { 0, 0, 600 }, 0, 0, 0, 0, 0 }, { { 0, 0, 2000 }, 0, 0, 0, 0, 0 }, { { 350, 0, 350 }, 0, 0, 0, 0, 0 } };
    CHECK(gc_lock_pick(c, 4, me, face, 1500) == 1);          /* 600 straight ahead beats 495 at 45 deg and 300 behind */
    CHECK(gc_lock_pick(c, 1, me, face, 1500) == 0);          /* behind you, but the only one */
    CHECK(gc_lock_pick(c + 2, 1, me, face, 1500) == -1);     /* too far */
    CHECK(gc_lock_pick(c, 0, me, face, 1500) == -1);
}

static void test_lock_pick_prefers_aggro(void)
{
    float me[3] = { 0, 0, 0 }, face[3] = { 0, 0, 1 };
    GcLockCand c[3] = { { { 0, 0, 300 }, 0, 0, 0, 0, 0 }, { { 0, 0, -1200 }, 0, 0, 0, 0, 1 }, { { 0, 0, 1700 }, 0, 0, 0, 0, 1 } };
    CHECK(gc_lock_pick(c, 3, me, face, 1500) == 1);          /* the one fighting you, though behind and further */
    c[1].aggro = 0;
    CHECK(gc_lock_pick(c, 3, me, face, 1500) == 0);          /* nobody fighting you in reach: the nearest */
}

static void test_lock_pick_cone(void)
{
    float me[3] = { 0, 0, 0 }, face[3] = { 0, 0, 1 };
    GcLockCand c[3] = { { { 0, 0, -300 }, 0, 0, 0, 0, 1 }, { { 300, 0, 600 }, 0, 0, 0, 0, 0 }, { { -200, 0, 900 }, 0, 0, 0, 0, 1 } };
    CHECK(gc_lock_pick_cone(c, 3, me, face, 1500, 45) == 2);   /* in front and fighting you; the one behind doesn't count */
    c[2].aggro = 0;
    CHECK(gc_lock_pick_cone(c, 3, me, face, 1500, 45) == 1);   /* nobody in front fighting you: the nearest in front */
    c[1].pos[0] = 900; c[2].pos[0] = -1200;
    CHECK(gc_lock_pick_cone(c, 3, me, face, 1500, 45) == -1);  /* nobody in front at all */
}

static void test_lock_next_by_side(void)
{
    GcLockCand c[4] = { { { 0, 0, 0 }, 500, 300, 1, 0, 0 }, { { 0, 0, 0 }, 700, 320, 1, 0, 0 }, { { 0, 0, 0 }, 300, 310, 1, 0, 0 }, { { 0, 0, 0 }, 900, 300, 0, 0, 0 } };
    CHECK(gc_lock_next(c, 4, 500, 300, +1) == 1);           /* the nearest one to the right */
    CHECK(gc_lock_next(c, 4, 500, 300, -1) == 2);
    CHECK(gc_lock_next(c, 4, 700, 320, +1) == -1);          /* the one further right is off screen */
}

static void test_cam_turn_step(void)
{
    float cur[2] = { 0, 1 }, want[2] = { 1, 0 }, out[2];
    CHECK(gc_cam_turn_step(cur, want, 0.1f, 0.3f, out) == 1);
    CHECK(fabsf(atan2f(out[0], out[1]) - 0.1f) < 1e-3f);      /* turned 0.1 rad toward it */
    float near[2] = { sinf(0.2f), cosf(0.2f) };
    CHECK(gc_cam_turn_step(cur, near, 0.1f, 0.3f, out) == 0); /* inside the dead zone: no turn */
    float left[2] = { -1, 0 };
    CHECK(gc_cam_turn_step(cur, left, 0.1f, 0.3f, out) == 1 && atan2f(out[0], out[1]) < 0);   /* the short way round */
}

static void test_aim_limit_short_way(void)
{
    float cur[3] = { 0, 0, 1 }, aim[3] = { -0.1f, 0, -0.8f };      /* nearly behind you, a touch to the left */
    gc_aim_limit(cur, aim, 1.0f);
    float L = sqrtf(aim[0] * aim[0] + aim[2] * aim[2]), turn = atan2f(aim[0], aim[2]);
    CHECK(fabsf(L - sqrtf(0.01f + 0.64f)) < 1e-3f);                 /* as strong as asked */
    CHECK(turn < 0 && turn > -1.01f);                                  /* left, at most one step */
    float a2[3] = { 0.3f, 0, 0.3f }; gc_aim_limit(cur, a2, 1.0f);     /* within a step: unchanged */
    CHECK(fabsf(a2[0] - 0.3f) < 1e-4f && fabsf(a2[2] - 0.3f) < 1e-4f);
    float z[3] = { 0, 0, 0 }; gc_aim_limit(cur, z, 1.0f); CHECK(z[0] == 0 && z[2] == 0);
}

int main(void)
{
    test_aim_limit_short_way();
    test_lock_pick_cone(); test_lock_pick_prefers_front_and_near(); test_lock_pick_prefers_aggro(); test_lock_next_by_side(); test_cam_turn_step();
    test_input_source_switch();
    printf("test_gc_snap: %s\n", fails ? "FAILED" : "all passed");
    return fails != 0;
}
