#include <stdlib.h>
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

int gc_snap_pick_sticky(const GcObject *objs, int n, const float aim[3], const float player[3], float radius,
                        const float last[3], int haveLast)
{
    if (haveLast)
        for (int i = 0; objs && i < n; i++)
            if (dxz(objs[i].pos, last) < 30 && dxz(objs[i].pos, aim) <= 2 * radius) return i;
    return gc_snap_pick(objs, n, aim, player, radius);
}

int gc_snap_group(const GcHit *h, int n, GcObject *out, void **who, int cap)
{
    int m = 0, cnt[64] = { 0 };
    if (cap > 64) cap = 64;
    for (int i = 0; i < n; i++) {
        int j = 0;
        while (j < m && who[j] != h[i].who) j++;
        if (j == m) {
            if (m == cap) continue;
            who[m] = h[i].who; out[m].kind = h[i].kind; out[m].pos[0] = out[m].pos[1] = out[m].pos[2] = 0; m++;
        }
        for (int k = 0; k < 3; k++) out[j].pos[k] += h[i].pos[k];
        cnt[j]++;
    }
    for (int j = 0; j < m; j++) for (int k = 0; k < 3; k++) out[j].pos[k] /= (float)cnt[j];
    return m;
}

GcSource gc_source_step(GcSource cur, int padUsed, int mouseDx, int mouseDy, int mouseClicked)
{
    if (padUsed) return GC_SRC_PAD;
    if (mouseClicked || mouseDx * mouseDx + mouseDy * mouseDy > 16) return GC_SRC_MOUSE;
    return cur;
}

int gc_lock_pick(const GcLockCand *c, int n, const float me[3], const float facing[3], float maxDist)
{
    float fl = sqrtf(facing[0] * facing[0] + facing[2] * facing[2]);
    int best = -1; float bestScore = 0, anyAggro = 0;
    for (int i = 0; i < n; i++) {
        float dx = c[i].pos[0] - me[0], dz = c[i].pos[2] - me[2];
        if (c[i].aggro && dx * dx + dz * dz <= maxDist * maxDist) anyAggro = 1;
    }
    for (int i = 0; i < n; i++) {
        float dx = c[i].pos[0] - me[0], dz = c[i].pos[2] - me[2], d = sqrtf(dx * dx + dz * dz);
        if (d > maxDist || (anyAggro && !c[i].aggro)) continue;
        float ang = 0;
        if (fl > 1e-6f && d > 1e-6f) {
            float cs = (dx * facing[0] + dz * facing[2]) / (d * fl);
            ang = acosf(cs > 1 ? 1 : cs < -1 ? -1 : cs) * 57.29578f;
        }
        float score = d * (1 + ang / 90.0f);
        if (best < 0 || score < bestScore) { best = i; bestScore = score; }
    }
    return best;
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

int gc_snap_screen_pick(const float *sx, const float *sy, const float *on, int n, float restX, float restY, float maxR)
{
    int best = -1; float bd = maxR * maxR;
    for (int i = 0; i < n; i++) {
        if (!on[i]) continue;
        float dx = sx[i] - restX, dy = sy[i] - restY, d = dx * dx + dy * dy;
        if (d <= bd) { bd = d; best = i; }
    }
    return best;
}

void gc_combat_aim_reach(const float camFwd[3], float aim[3])
{
    float L = sqrtf(aim[0] * aim[0] + aim[2] * aim[2]), F = sqrtf(camFwd[0] * camFwd[0] + camFwd[2] * camFwd[2]);
    if (L < 1e-4f || F < 1e-4f) return;
    float d = (aim[0] * camFwd[0] + aim[2] * camFwd[2]) / (L * F);
    float want = 0.15f + 0.45f * (d > 0 ? d : 0);
    aim[0] = aim[0] / L * want; aim[2] = aim[2] / L * want;
}
