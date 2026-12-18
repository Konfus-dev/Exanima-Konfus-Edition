/* Better Controls - the hand (see hand.h). */
#include "hand.h"
#include "hand_img.h"

const uint32_t *gc_hand_image(int *w, int *h, int *hx, int *hy)
{
    *w = GC_HAND_IMG_W; *h = GC_HAND_IMG_H; *hx = GC_HAND_IMG_HOTX; *hy = GC_HAND_IMG_HOTY;
    return (const uint32_t *)k_hand_img;
}

void gc_hand_raster(uint32_t *px, int size, int *hx, int *hy)
{
    /* box filter: each cursor pixel averages the picture pixels under it (colour weighted by alpha) */
    float k = (float)GC_HAND_IMG_H / (float)size;          /* the picture is taller than wide: fit the height */
    int used = (int)(GC_HAND_IMG_W / k + 0.999f);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float a = 0, r = 0, g = 0, b = 0; int n = 0;
            int y0 = (int)(y * k), y1 = (int)((y + 1) * k), x0 = (int)(x * k), x1 = (int)((x + 1) * k);
            if (y1 <= y0) y1 = y0 + 1;                      /* enlarging: at least the one picture pixel under it */
            if (x1 <= x0) x1 = x0 + 1;
            if (x < used)
                for (int sy = y0; sy < y1 && sy < GC_HAND_IMG_H; sy++)
                    for (int sx = x0; sx < x1 && sx < GC_HAND_IMG_W; sx++) {
                        uint32_t p = k_hand_img[sy * GC_HAND_IMG_W + sx];
                        float pa = (float)(p >> 24) / 255.0f;
                        a += pa; r += pa * ((p >> 16) & 0xFF); g += pa * ((p >> 8) & 0xFF); b += pa * (p & 0xFF); n++;
                    }
            if (!n || a < 0.02f * n) { px[y * size + x] = 0; continue; }
            px[y * size + x] = ((uint32_t)(a / n * 255.0f + 0.5f) << 24) | ((uint32_t)(r / a + 0.5f) << 16) |
                               ((uint32_t)(g / a + 0.5f) << 8) | (uint32_t)(b / a + 0.5f);
        }
    *hx = (int)(GC_HAND_IMG_HOTX / k); *hy = (int)(GC_HAND_IMG_HOTY / k);
}
