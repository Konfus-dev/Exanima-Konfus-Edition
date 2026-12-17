/* Good Controller - reticle snap choice and which input is in use (pure C). */
#ifndef GC_SNAP_H
#define GC_SNAP_H

typedef struct { float pos[3]; int kind; } GcObject;
/* Index of the object nearest (xz distance) to aim within radius, -1 if none.
   Ties (within 0.5 units) go to the one nearer the player. */
int gc_snap_pick(const GcObject *objs, int n, const float aim[3], const float player[3], float radius);

typedef enum { GC_SRC_MOUSE, GC_SRC_PAD } GcSource;
/* pad used (button or stick past dead zone) -> PAD; mouse moved more than 4 px or clicked -> MOUSE; else unchanged */
GcSource gc_source_step(GcSource cur, int padUsed, int mouseDx, int mouseDy, int mouseClicked);

#endif
