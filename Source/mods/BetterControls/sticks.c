#include <math.h>
#include "sticks.h"

void gc_radial(float *x, float *y, float dead)
{
    float m = sqrtf(*x * *x + *y * *y);
    if (m <= dead || m <= 0) { *x = *y = 0; return; }
    float c = m > 1 ? 1 : m;
    float s = (c - dead) / (1 - dead) / m;
    *x *= s; *y *= s;
}

static void flat(const float v[3], float o[2])
{
    float m = sqrtf(v[0] * v[0] + v[2] * v[2]);
    o[0] = m > 1e-6f ? v[0] / m : 0;
    o[1] = m > 1e-6f ? v[2] / m : 0;
}

void gc_cam_relative(const float right[3], const float up[3], float sx, float sy, float out[3])
{
    float r[2], u[2];
    flat(right, r); flat(up, u);
    out[0] = r[0] * sx + u[0] * sy;
    out[1] = 0;
    out[2] = r[1] * sx + u[1] * sy;
}

void gc_pointer_step(float sx, float sy, float dt, float maxPxPerSec, float *dx, float *dy)
{
    float m = sqrtf(sx * sx + sy * sy);
    if (m <= 0) { *dx = *dy = 0; return; }
    float c = m > 1 ? 1 : m;
    float k = maxPxPerSec * c * c * dt / m;   /* speed along the stick's direction */
    *dx = sx * k;
    *dy = -sy * k;
}

int gc_scroll_step(float sy, float dt, float *accum)
{
    if (sy == 0) { *accum = 0; return 0; }
    *accum += 8.0f * sy * dt;
    int n = (int)*accum;   /* toward zero */
    *accum -= (float)n;
    return n;
}

int gc_repeat_step(GcRepeat *r, int dir, float dt)
{
    if (dir != r->dir) { r->dir = dir; r->t = 0; r->next = 0.3f; return dir; }
    if (!dir) return 0;
    r->t += dt;
    int n = 0;
    while (r->t >= r->next && n < 4) { n++; r->next += 0.125f; }
    if (r->t >= r->next) r->next = r->t + 0.125f;   /* a long stall: no backlog */
    return n * dir;
}

void gc_sentinel_fill(float move[3], float aim[3])
{
    for (int i = 0; i < 3; i++) move[i] = aim[i] = GC_SENTINEL;
}

int gc_steam_wrote(const float move[3], const float aim[3])
{
    for (int i = 0; i < 3; i++) if (move[i] != GC_SENTINEL || aim[i] != GC_SENTINEL) return 1;
    return 0;
}

void gc_sentinel_restore(float v[3], const float saved[3])
{
    for (int i = 0; i < 3; i++) if (v[i] == GC_SENTINEL) v[i] = saved[i];
}
