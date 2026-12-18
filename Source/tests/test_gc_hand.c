#include <stdio.h>
#include <stdint.h>
#include "../mods/BetterControls/hand.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL %s:%d: %s\n", __func__, __LINE__, #c); fails++; } } while (0)

static void test_shape_points_up_from_the_hotspot(void)
{
    float r[GC_HAND_MAXRECT][4]; int n = gc_hand_rects(r);
    CHECK(n >= 5 && n <= GC_HAND_MAXRECT);
    int tip = 0;
    for (int i = 0; i < n; i++) {
        CHECK(r[i][0] < r[i][2] && r[i][1] < r[i][3]);
        CHECK(r[i][1] >= 0);                                   /* nothing above the fingertip */
        if (r[i][0] <= 0 && r[i][2] >= 0 && r[i][1] == 0) tip = 1;   /* the fingertip is the hotspot */
    }
    CHECK(tip);
}

static void test_raster(void)
{
    uint32_t px[32 * 32]; int hx = -1, hy = -1;
    gc_hand_raster(px, 32, 1.0f, GC_HAND_FILL, GC_HAND_OUTLINE, &hx, &hy);
    CHECK(hx > 0 && hx < 32 && hy >= 0 && hy < 4);
    CHECK(px[(hy + 3) * 32 + hx] == GC_HAND_FILL);              /* inside the finger */
    CHECK(px[(hy + 3) * 32 + hx - 4] == GC_HAND_OUTLINE);       /* its edge */
    CHECK(px[0] == 0 && px[31] == 0);                           /* corners see-through */
    int fill = 0; for (int i = 0; i < 32 * 32; i++) fill += px[i] == GC_HAND_FILL;
    CHECK(fill > 120);
    CHECK((GC_HAND_FILL >> 24) == 0xFF && ((GC_HAND_FILL >> 16) & 0xFF) > 0xE0 && ((GC_HAND_FILL >> 8) & 0xFF) < 0xA0 && (GC_HAND_FILL & 0xFF) < 0x40);   /* opaque orange (ARGB) */
}

int main(void)
{
    test_shape_points_up_from_the_hotspot(); test_raster();
    printf(fails ? "test_gc_hand: FAILED\n" : "test_gc_hand: ok\n");
    return fails != 0;
}
