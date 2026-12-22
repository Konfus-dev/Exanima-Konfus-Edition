#include "gear.h"

static int bits(uint64_t v) { int n = 0; for (; v; v &= v - 1) n++; return n; }

int gc_gear_match(const uint64_t want[GC_NPARTS], const uint64_t (*worn)[GC_NPARTS], int n, int *replaces)
{
    int best = -1, bestShared = 0, near = -1, nearParts = 0, parts = 0;
    for (int p = 0; p < GC_NPARTS; p++) parts += want[p] != 0;
    for (int i = 0; i < n; i++) {
        int shared = 0, same = 0;
        for (int p = 0; p < GC_NPARTS; p++) { shared += bits(want[p] & worn[i][p]); same += want[p] && worn[i][p]; }
        if (shared > bestShared) { bestShared = shared; best = i; }
        if (same > nearParts && same * 2 >= parts) { nearParts = same; near = i; }
    }
    *replaces = best >= 0;
    return best >= 0 ? best : near;
}

static int clampi(int v, int lo, int hi) { return v > hi ? (hi < lo ? lo : hi) : v < lo ? lo : v; }

void gc_card_beside(const GcBox *a, GcBox *b, int W, int H, int gap)
{
    int x = a->x, y = a->y;
    if (a->x + a->w + gap + b->w <= W) x = a->x + a->w + gap;
    else if (a->x - gap - b->w >= 0) x = a->x - gap - b->w;
    else if (a->y + a->h + gap + b->h <= H) y = a->y + a->h + gap;
    else if (a->y - gap - b->h >= 0) y = a->y - gap - b->h;
    else x = a->x + a->w + gap;
    b->x = clampi(x, 0, W - b->w); b->y = clampi(y, 0, H - b->h);
}
