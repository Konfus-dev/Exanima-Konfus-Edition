/* Better Controls - drawing on the game's frame. */
#ifndef GC_OVERLAY_H
#define GC_OVERLAY_H
#include <stdint.h>

void gc_overlay_init(void);   /* hooks the drawing into the frame hook */
void gc_overlay_draw(void);

/* for the controls bar (inside the GL frame only) */
void gc_ov_quad(float x0, float y0, float x1, float y1, const float c[4]);
void gc_ov_ring(float cx, float cy, float r, float w, const float c[4]);
void gc_ov_text_texture(const uint32_t *rgba, int w, int h);
void gc_ov_text_quad(float x0, float y0, float x1, float y1);
extern void (*gc_ov_bar)(float W, float H, float s);
extern void (*gc_ov_context_lost_hook)(void);   /* the GL context changed: re-upload pictures */
void gc_ov_context_lost(void);

#endif
