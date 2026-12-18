/* Better Controls - the "you can use this" hand: a gold gauntlet line drawing (art/hand.webp, turned into
 * pixels by Source/tools/make_hand_image.sh). The lines are nearly solid; the fill is faint and clears
 * towards the centre. One picture for the drawn pointer and the Windows cursor (pure C).
 * Gold is the colour of "usable" (the controller's target uses it too). */
#ifndef GC_HAND_H
#define GC_HAND_H
#include <stdint.h>

#define GC_HAND_FILL   0xFFC48C40u   /* the amber of the lines, ARGB (the controller's target) */
#define GC_HAND_HEIGHT 44.0f         /* drawn height at 1080p, in pixels */

/* The picture: w*h ARGB pixels (straight alpha), the pointing fingertip at (*hx, *hy). */
const uint32_t *gc_hand_image(int *w, int *h, int *hx, int *hy);
/* The picture shrunk to fit size*size ARGB pixels (0 = see-through); *hx, *hy = the fingertip there. */
void gc_hand_raster(uint32_t *px, int size, int *hx, int *hy);

#endif
