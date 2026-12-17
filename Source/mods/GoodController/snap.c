#include <math.h>
#include <stddef.h>
#include "snap.h"

static float dxz(const float a[3], const float b[3])
{
    float x = a[0] - b[0], z = a[2] - b[2];
    return sqrtf(x * x + z * z);
}

int gc_snap_pick(const GcObject *objs, int n, const float aim[3], const float player[3], float radius)
{
    int best = -1; float bd = 0, bp = 0;
    for (int i = 0; objs && i < n; i++) {
        float d = dxz(objs[i].pos, aim);
        if (d > radius) continue;
        float p = dxz(objs[i].pos, player);
        if (best < 0 || d < bd - 0.5f || (fabsf(d - bd) <= 0.5f && p < bp)) { best = i; bd = d; bp = p; }
    }
    return best;
}

GcSource gc_source_step(GcSource cur, int padUsed, int mouseDx, int mouseDy, int mouseClicked)
{
    if (padUsed) return GC_SRC_PAD;
    if (mouseClicked || mouseDx * mouseDx + mouseDy * mouseDy > 16) return GC_SRC_MOUSE;
    return cur;
}
