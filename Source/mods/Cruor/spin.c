/* spin.c - see spin.h */
#include <math.h>
#include "spin.h"

void cruor_spin(float origin[3], float dir[3], double t, double period)
{
    double a = 2 * 3.14159265358979323846 * fmod(t, period) / period;
    float nx = (float)cos(a), nz = (float)sin(a);
    origin[0] += (nx - dir[0]) * 35.0f;
    origin[2] += (nz - dir[2]) * 35.0f;
    dir[0] = nx; dir[2] = nz;
}

int cruor_pos_ok(const float *pos)
{
    if (!pos) return 0;
    for (int i = 0; i < 3; i++) if (!isfinite(pos[i]) || fabsf(pos[i]) > 1e6f) return 0;
    return 1;
}

void cruor_fountain(float origin[3], float dir[3], double t, double period)
{
    double a = 2 * 3.14159265358979323846 * fmod(t, period) / period;
    origin[0] -= dir[0] * 35.0f;            /* back over the player */
    origin[2] -= dir[2] * 35.0f;
    origin[1] += CRUOR_FOUNTAIN_UP;
    const float out = 0.25f;
    float up = sqrtf(1.0f - out * out);
    dir[0] = out * (float)cos(a); dir[1] = up; dir[2] = out * (float)sin(a);
}
