/* spin.h - turn Cruor's test spray around the player. Pure C. */
#pragma once
/* Cruor's spew arguments: origin = player + (dx*35, 30, dz*35), dir = (dx, 0.55, dz); y is up.
 * Points them at angle 2*pi*t/period (x then z), keeping the 35 offset and the upward tilt. */
void cruor_spin(float origin[3], float dir[3], double t, double period);
/* A character position Cruor would accept: present, finite, within 1e6 on every axis. */
int cruor_pos_ok(const float *pos);
