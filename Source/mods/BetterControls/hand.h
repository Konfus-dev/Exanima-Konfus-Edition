/* Better Controls - the "you can use this" hand: one shape for the drawn pointer and the Windows cursor (pure C). */
#ifndef GC_HAND_H
#define GC_HAND_H
#include <stdint.h>

#define GC_HAND_MAXRECT 12
#define GC_HAND_FILL    0xFFFF8C1Au   /* orange, ARGB - the colour of "usable" (the reticle uses it too) */
#define GC_HAND_OUTLINE 0xFF1A1008u
#define GC_HAND_EDGE    1.5f          /* outline width, in shape units */

/* The hand as rectangles {x0, y0, x1, y1} in units (about a pixel at 1080p), the pointing fingertip
   at (0, 0) - the hotspot - and the hand below it. Returns the count. */
int gc_hand_rects(float r[GC_HAND_MAXRECT][4]);
/* The hand drawn into size*size ARGB pixels (0 = see-through), units * scale = pixels;
   *hx, *hy = the hotspot's pixel. */
void gc_hand_raster(uint32_t *px, int size, float scale, uint32_t fill, uint32_t outline, int *hx, int *hy);

#endif
