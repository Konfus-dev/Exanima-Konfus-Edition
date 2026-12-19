/* Better Controls - stick maths, menu pointer, scrolling and Steam Input detection (pure C). */
#ifndef GC_STICKS_H
#define GC_STICKS_H

void gc_radial(float *x, float *y, float dead);   /* radial dead zone, rescaled so its edge is 0 and full push is 1 */
/* right/up are the camera's screen-right and screen-up rows: flattened to the ground (y = 0),
   normalised, then out = right*sx + up*sy (y = 0). */
void gc_cam_relative(const float right[3], const float up[3], float sx, float sy, float out[3]);
/* Menu pointer: speed = maxPxPerSec * |stick|^2, screen y grows downward (stick up = dy < 0). */
void gc_pointer_step(float sx, float sy, float dt, float maxPxPerSec, float *dx, float *dy);
/* Wheel notches this poll (8 a second at full push, + = up/away); fractions carry in *accum,
   which is cleared when the stick is released. */
int gc_scroll_step(float sy, float dt, float *accum);

/* A held direction (+1, -1, 0) as steps: one at once, then after 0.3 s about 8 a second (D-pad zoom). */
typedef struct { int dir; float t, next; } GcRepeat;
int gc_repeat_step(GcRepeat *r, int dir, float dt);

#define GC_SENTINEL 12345.0f
void gc_sentinel_fill(float move[3], float aim[3]);
int gc_steam_wrote(const float move[3], const float aim[3]);   /* 1 if any component != GC_SENTINEL */
/* Puts back saved values wherever the sentinel is still there (so it never reaches the game). */
void gc_sentinel_restore(float v[3], const float saved[3]);

#endif
