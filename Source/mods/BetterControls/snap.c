#include <stdlib.h>
#include <math.h>
#include <stddef.h>
#include "snap.h"

GcSource gc_source_step(GcSource cur, int padUsed, int mouseDx, int mouseDy, int mouseClicked)
{
    if (padUsed) return GC_SRC_PAD;
    if (mouseClicked || mouseDx * mouseDx + mouseDy * mouseDy > 16) return GC_SRC_MOUSE;
    return cur;
}

static float lock_angle(const GcLockCand *c, const float me[3], const float facing[3], float *dist)
{
    float fl = sqrtf(facing[0] * facing[0] + facing[2] * facing[2]);
    float dx = c->pos[0] - me[0], dz = c->pos[2] - me[2], d = sqrtf(dx * dx + dz * dz);
    *dist = d;
    if (fl < 1e-6f || d < 1e-6f) return 0;
    float cs = (dx * facing[0] + dz * facing[2]) / (d * fl);
    return acosf(cs > 1 ? 1 : cs < -1 ? -1 : cs) * 57.29578f;
}

int gc_lock_pick_cone(const GcLockCand *c, int n, const float me[3], const float facing[3], float maxDist, float maxAng)
{
    int best = -1, anyAggro = 0; float bestScore = 0, d;
    for (int i = 0; i < n; i++)
        if (c[i].aggro && lock_angle(&c[i], me, facing, &d) <= maxAng && d <= maxDist) anyAggro = 1;
    for (int i = 0; i < n; i++) {
        float ang = lock_angle(&c[i], me, facing, &d);
        if (d > maxDist || ang > maxAng || (anyAggro && !c[i].aggro)) continue;
        float score = d * (1 + ang / 90.0f);
        if (best < 0 || score < bestScore) { best = i; bestScore = score; }
    }
    return best;
}

int gc_lock_pick(const GcLockCand *c, int n, const float me[3], const float facing[3], float maxDist)
{
    return gc_lock_pick_cone(c, n, me, facing, maxDist, 181.0f);
}

int gc_lock_next(const GcLockCand *c, int n, int cx, int cy, int dir)
{
    int best = -1; float bestD = 0;
    for (int i = 0; i < n; i++) {
        if (!c[i].onScreen) continue;
        int dx = c[i].sx - cx;
        if (dx * dir <= 10) continue;                    /* must be clearly on that side */
        float d = (float)abs(dx) + 0.5f * (float)abs(c[i].sy - cy);
        if (best < 0 || d < bestD) { best = i; bestD = d; }
    }
    return best;
}

int gc_cam_turn_step(const float cur[2], const float want[2], float maxStep, float dead, float out[2])
{
    float a = atan2f(cur[0], cur[1]), b = atan2f(want[0], want[1]), d = b - a;
    while (d > 3.14159265f) d -= 6.2831853f;
    while (d < -3.14159265f) d += 6.2831853f;
    if (fabsf(d) <= dead) return 0;
    float s = d > maxStep ? maxStep : d < -maxStep ? -maxStep : d;
    out[0] = sinf(a + s); out[1] = cosf(a + s);
    return 1;
}

void gc_aim_limit(const float cur[3], float aim[3], float maxStep)
{
    float L = sqrtf(aim[0] * aim[0] + aim[2] * aim[2]);
    if (L < 1e-4f || cur[0] * cur[0] + cur[2] * cur[2] < 1e-4f) return;
    float c[2] = { cur[0], cur[2] }, w[2] = { aim[0], aim[2] }, o[2];
    if (gc_cam_turn_step(c, w, maxStep, 0, o)) { aim[0] = o[0] * L; aim[2] = o[1] * L; }
}

