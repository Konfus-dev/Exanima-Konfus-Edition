#include <stdio.h>
#include <stdint.h>
#include "../mods/BetterControls/hand.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL %s:%d: %s\n", __func__, __LINE__, #c); fails++; } } while (0)
#define A(c) ((c) >> 24)

static void test_image(void)
{
    int w, h, hx, hy; const uint32_t *p = gc_hand_image(&w, &h, &hx, &hy);
    CHECK(p && w > 32 && h > 32 && h > w);
    CHECK(hx >= 0 && hx < w / 3 && hy >= 0 && hy < 4);                 /* fingertip at the top left */
    int tip = 0;
    for (int y = 0; y < 4; y++) for (int x = hx - 3; x <= hx + 3; x++) if (x >= 0 && A(p[y * w + x]) > 0x80) tip = 1;
    CHECK(tip);
    CHECK(A(p[0]) == 0 && A(p[w - 1]) == 0 && A(p[(h - 1) * w + w - 1]) == 0);   /* black is see-through */
    int solid = 0, faint = 0, full = 0;
    for (int i = 0; i < w * h; i++) { unsigned a = A(p[i]); solid += a > 0xC0; faint += a > 0 && a < 0x60; full += a == 0xFF; }
    CHECK(solid > 200 && faint > 200 && full == 0);                     /* lines, a faint fill, nothing fully solid */
}

static void test_raster(void)
{
    static uint32_t px[32 * 32]; int hx = -1, hy = -1;
    gc_hand_raster(px, 32, &hx, &hy);
    CHECK(hx >= 0 && hx < 12 && hy >= 0 && hy < 3);
    CHECK(A(px[0]) == 0 && A(px[32 * 32 - 1]) == 0);
    int lit = 0; for (int i = 0; i < 32 * 32; i++) lit += A(px[i]) > 0x60;
    CHECK(lit > 60);
}

static void test_raster_larger_than_the_picture(void)
{
    static uint32_t px[128 * 128]; int hx, hy, w, h, ihx, ihy;
    const uint32_t *p = gc_hand_image(&w, &h, &ihx, &ihy);
    gc_hand_raster(px, 128, &hx, &hy);
    int lit = 0, src = 0;
    for (int i = 0; i < 128 * 128; i++) lit += A(px[i]) > 0x60;
    for (int i = 0; i < w * h; i++) src += A(p[i]) > 0x60;
    CHECK(lit > src);                                       /* enlarged, no holes */
    CHECK(hx >= ihx && hy >= ihy && hy < 6);
}

int main(void)
{
    test_image(); test_raster(); test_raster_larger_than_the_picture();
    printf(fails ? "test_gc_hand: FAILED\n" : "test_gc_hand: ok\n");
    return fails != 0;
}
