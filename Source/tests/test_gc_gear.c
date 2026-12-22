#include <stdio.h>
#include "../mods/BetterControls/gear.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL %s:%d: %s\n", __func__, __LINE__, #c); fails++; } } while (0)

static void test_match(void)
{
    int r = -1;
    uint64_t gloves[GC_NPARTS] = { 0 }, worn[3][GC_NPARTS] = { { 0 } };
    gloves[4] = 0x3; gloves[5] = 0x8000000000000001ull;
    CHECK(gc_gear_match(gloves, worn, 0, &r) == -1 && !r);      /* nothing on */
    worn[0][10] = 0xFF;                                         /* boots */
    CHECK(gc_gear_match(gloves, worn, 1, &r) == -1 && !r);
    worn[1][4] = 0x10; worn[1][5] = 0x10;                       /* another layer on the hands */
    CHECK(gc_gear_match(gloves, worn, 2, &r) == 1 && !r);
    worn[2][5] = 0x8000000000000000ull;                         /* the same layer: it would be replaced */
    CHECK(gc_gear_match(gloves, worn, 3, &r) == 2 && r);
    worn[0][4] = 0x3;                                           /* the most shared wins */
    CHECK(gc_gear_match(gloves, worn, 3, &r) == 0 && r);
}

static void test_half_the_parts(void)
{
    int r = -1;
    uint64_t robe[GC_NPARTS] = { 1, 1, 1, 1 }, belt[1][GC_NPARTS] = { { 2 } };
    CHECK(gc_gear_match(robe, belt, 1, &r) == -1);             /* one part of four: not the same kind of thing */
    belt[0][1] = 2;
    CHECK(gc_gear_match(robe, belt, 1, &r) == 0 && !r);
}

static void test_beside(void)
{
    GcBox a = { 100, 50, 400, 600 }, b = { 0, 0, 400, 500 };
    gc_card_beside(&a, &b, 1920, 1080, 10); CHECK(b.x == 510 && b.y == 50);        /* right */
    a.x = 1500; gc_card_beside(&a, &b, 1920, 1080, 10); CHECK(b.x == 1090 && b.y == 50);   /* left */
    a.y = 900; gc_card_beside(&a, &b, 1920, 1080, 10); CHECK(b.y == 580);          /* kept on screen */
    a = (GcBox){ 100, 20, 400, 300 }; gc_card_beside(&a, &b, 640, 1080, 10); CHECK(b.x == 100 && b.y == 330);   /* below */
    a.y = 700; gc_card_beside(&a, &b, 640, 1080, 10); CHECK(b.x == 100 && b.y == 190);   /* above */
    a.y = 300; gc_card_beside(&a, &b, 640, 800, 10); CHECK(b.x == 240 && b.y == 300);    /* no room: over its right side */
    b.w = 700; gc_card_beside(&a, &b, 640, 800, 10); CHECK(b.x == 0);
}

int main(void)
{
    test_match(); test_half_the_parts(); test_beside();
    printf("test_gc_gear: %s\n", fails ? "FAILED" : "all passed");
    return fails != 0;
}
