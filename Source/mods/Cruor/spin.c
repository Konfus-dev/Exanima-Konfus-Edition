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
