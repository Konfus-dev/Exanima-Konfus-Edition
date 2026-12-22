/* Better Controls - what an item is compared with, and where its card goes (pure C). */
#ifndef GC_GEAR_H
#define GC_GEAR_H
#include <stdint.h>

#define GC_NPARTS 20                         /* apparel covers 20 body parts: a mask of areas and layers for each */
/* The worn piece (of n) to compare with: the one it would replace (they share an area and layer; the most
   shared wins), else one on at least half of the same body parts (layers over or under it). -1 none. */
int gc_gear_match(const uint64_t want[GC_NPARTS], const uint64_t (*worn)[GC_NPARTS], int n, int *replaces);

typedef struct { int x, y, w, h; } GcBox;
/* put box b beside a, on a screen of W x H: right, left, below, above; over its right side if nothing fits */
void gc_card_beside(const GcBox *a, GcBox *b, int W, int H, int gap);

#endif
