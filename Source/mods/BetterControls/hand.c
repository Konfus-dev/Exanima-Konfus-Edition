/* Better Controls - the hand (see hand.h). */
#include <string.h>
#include "hand.h"

static const float k_rects[][4] = {
    { -2.5f,  0.0f,  2.5f, 13.0f },   /* the pointing finger */
    {  2.5f,  7.0f,  5.8f, 13.0f },   /* the folded fingers' knuckles */
    {  5.8f,  8.0f,  9.0f, 13.0f },
    {  9.0f,  9.5f, 11.5f, 13.0f },
    { -2.5f, 12.0f, 11.5f, 21.0f },   /* palm */
    { -6.5f, 12.5f, -2.5f, 17.0f },   /* thumb */
    { -0.5f, 21.0f, 10.0f, 25.0f },   /* wrist */
};
#define N ((int)(sizeof k_rects / sizeof k_rects[0]))

int gc_hand_rects(float r[GC_HAND_MAXRECT][4]) { memcpy(r, k_rects, sizeof k_rects); return N; }

static int inside(float x, float y, float grow)
{
    for (int i = 0; i < N; i++)
        if (x >= k_rects[i][0] - grow && x < k_rects[i][2] + grow && y >= k_rects[i][1] - grow && y < k_rects[i][3] + grow) return 1;
    return 0;
}

void gc_hand_raster(uint32_t *px, int size, float scale, uint32_t fill, uint32_t outline, int *hx, int *hy)
{
    /* the shape spans x -6.5..11.5, y 0..25: put it inside with the outline */
    float ox = (6.5f + GC_HAND_EDGE) * scale + 0.5f, oy = GC_HAND_EDGE * scale + 0.5f;
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float ux = (x + 0.5f - ox) / scale, uy = (y + 0.5f - oy) / scale;
            px[y * size + x] = inside(ux, uy, 0) ? fill : inside(ux, uy, GC_HAND_EDGE) ? outline : 0;
        }
    *hx = (int)ox; *hy = (int)oy;
}
