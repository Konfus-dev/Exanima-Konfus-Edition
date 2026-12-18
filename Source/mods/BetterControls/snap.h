/* Better Controls - reticle snap choice and which input is in use (pure C). */
#ifndef GC_SNAP_H
#define GC_SNAP_H

typedef struct { float pos[3]; int kind; } GcObject;
/* Index of the object nearest (xz distance) to aim within radius, -1 if none.
   Ties (within 0.5 units) go to the one nearer the player. */
int gc_snap_pick(const GcObject *objs, int n, const float aim[3], const float player[3], float radius);

/* As gc_snap_pick, but once on something (last, within 30 units) it holds on while the aim stays
   within twice the radius of it. */
int gc_snap_pick_sticky(const GcObject *objs, int n, const float aim[3], const float player[3], float radius,
                        const float last[3], int haveLast);

/* A pick sample: where it hit, the kind, and the object hit. gc_snap_group makes one entry per
   object, at the middle of its hits (first-seen order); returns how many (at most cap). */
typedef struct { float pos[3]; int kind; void *who; } GcHit;
int gc_snap_group(const GcHit *h, int n, GcObject *out, void **who, int cap);

typedef enum { GC_SRC_MOUSE, GC_SRC_PAD } GcSource;
/* pad used (button or stick past dead zone) -> PAD; mouse moved more than 4 px or clicked -> MOUSE; else unchanged */
GcSource gc_source_step(GcSource cur, int padUsed, int mouseDx, int mouseDy, int mouseClicked);

/* Lock-on (combat). A candidate: a living character, its position, where it is on screen. */
typedef struct { float pos[3]; int sx, sy, onScreen; void *who; int aggro; } GcLockCand;
/* The one to lock onto: if any in reach is aggro (fighting), only those count; then the lowest xz distance * (1 + angle off facing / 90 deg), within maxDist; -1 if none. */
int gc_lock_pick(const GcLockCand *c, int n, const float me[3], const float facing[3], float maxDist);
/* the same, only within maxAng degrees of where you face (fighting you first, then the nearest) */
int gc_lock_pick_cone(const GcLockCand *c, int n, const float me[3], const float facing[3], float maxDist, float maxAng);
/* Switch target: the nearest on-screen candidate to the left (dir -1) or right (+1) of the current
   one's screen position (cx, cy); -1 if none. */
int gc_lock_next(const GcLockCand *c, int n, int cx, int cy, int dir);
/* Gentle camera turn on the ground plane: rotate cur (xz) toward want by at most maxStep radians, the
   short way round, once they differ by more than dead radians. Returns 1 if out is a new direction. */
int gc_cam_turn_step(const float cur[2], const float want[2], float maxStep, float dead, float out[2]);
/* turn aim (xz, any length) at most maxStep radians away from cur, the short way round; the game blends its
   facing toward the aim, and a blend toward something nearly behind you can swing the long way */
void gc_aim_limit(const float cur[3], float aim[3], float maxStep);
/* the thing (screen point sx/sy, on[i] != 0 if it is on screen) nearest to rest, within maxR pixels; -1 none */
int gc_snap_screen_pick(const float *sx, const float *sy, const float *on, int n, float restX, float restY, float maxR);

#endif
