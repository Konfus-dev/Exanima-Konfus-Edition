/* Unit tests for mods/BloodGalore/spin.c (host build). */
#include <stdio.h>
#include <math.h>
#include "../mods/BloodGalore/spin.h"
static int g_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __func__, __LINE__, #c); g_fail++; } } while (0)
#define NEAR(a, b) (fabs((double)(a) - (double)(b)) < 1e-4)

/* Cruor's spew: origin = pos + (dx*35, 30, dz*35), dir = (dx, 0.55, dz) */
static void spew(float pos[3], float dx, float dz, float o[3], float d[3])
{
    o[0] = pos[0] + dx * 35; o[1] = pos[1] + 30; o[2] = pos[2] + dz * 35;
    d[0] = dx; d[1] = 0.55f; d[2] = dz;
}

static void test_turns_around_player(void)
{
    float pos[3] = { 100, 5, -40 }, o[3], d[3];
    spew(pos, 0.6f, 0.8f, o, d);  cruor_spin(o, d, 0.0, 1.5);
    CHECK(NEAR(d[0], 1) && NEAR(d[2], 0) && NEAR(d[1], 0.55));
    CHECK(NEAR(o[0], 135) && NEAR(o[1], 35) && NEAR(o[2], -40));      /* 35 out from the player, same height */
    spew(pos, 0.6f, 0.8f, o, d);  cruor_spin(o, d, 0.375, 1.5);       /* a quarter turn */
    CHECK(NEAR(d[0], 0) && NEAR(d[2], 1));
    CHECK(NEAR(o[0], 100) && NEAR(o[2], -5));
    spew(pos, 1, 0, o, d);        cruor_spin(o, d, 0.75 + 1.5 * 7, 1.5);   /* half a turn, later laps */
    CHECK(NEAR(d[0], -1) && NEAR(d[2], 0) && NEAR(o[0], 65));
}

/* the spray only runs with a real character: same test Cruor makes (finite, within 1e6) */
static void test_pos_ok(void)
{
    float good[3] = { 100, 5, -40 }, nan3[3] = { 0, NAN, 0 }, far3[3] = { 2e6f, 0, 0 }, inf3[3] = { 0, 0, -INFINITY };
    CHECK(cruor_pos_ok(good));
    CHECK(!cruor_pos_ok(NULL));
    CHECK(!cruor_pos_ok(nan3));
    CHECK(!cruor_pos_ok(far3));
    CHECK(!cruor_pos_ok(inf3));
}

/* every other spray: straight up from above the player's head, so it rains back down on them */
static void test_fountain_over_player(void)
{
    float pos[3] = { 100, 5, -40 }, o[3], d[3];
    spew(pos, 0.6f, 0.8f, o, d); cruor_fountain(o, d, 0.0, 1.5);
    CHECK(NEAR(o[0], 100) && NEAR(o[2], -40) && NEAR(o[1], 5 + 30 + CRUOR_FOUNTAIN_UP));
    CHECK(d[1] > 0.95f && NEAR(d[1] * d[1] + d[0] * d[0] + d[2] * d[2], 1));   /* mostly up, a little out */
    CHECK(d[0] > 0.1f);                                                       /* leaning the way the ring points */
}

int main(void)
{
    test_turns_around_player(); test_pos_ok(); test_fountain_over_player();
    printf("test_spin: %s\n", g_fail ? "FAILED" : "all passed");
    return g_fail != 0;
}
