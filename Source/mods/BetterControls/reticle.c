/* Better Controls - reticle.c */
#include "bcint.h"

/* ---- reticle snap: sample the game's own pick around the reticle, steer the aim onto the best hit ---- */
/* ---- reticle snap: settle on the middle of a usable thing, and hold it ----
   The anchor is a world point on one object: a living character's is kept relative to them (it
   follows them), anything else stays put. On a character, aiming off the middle moves the anchor to
   the part under the aim (a limb), which then holds in turn. */
GcAncT g_anc;
int g_snapHave;                                  /* an anchor is set */
float g_snapLost;                                /* seconds the anchor went unseen */

int anchor_world(float w[3])
{
    if (!g_snapHave) return 0;
    if (!g_anc.isChar) { memcpy(w, g_anc.p, 12); return 1; }
    if (gc_game_char_kind(g_anc.who, g_anc.cls) != 0x10) return 0;
    float c[3]; gc_game_char_pos(g_anc.who, c);
    for (int k = 0; k < 3; k++) w[k] = c[k] + g_anc.p[k];
    return 1;
}

void anchor_set(void *who, int kind, const float w[3])
{
    g_anc.who = who; g_anc.cls = gc_game_class_of(who); g_anc.isChar = kind == 0x10;
    if (g_anc.isChar) { float c[3]; gc_game_char_pos(who, c); for (int k = 0; k < 3; k++) g_anc.p[k] = w[k] - c[k]; }
    else memcpy(g_anc.p, w, 12);
    g_snapHave = 1;
}


/* the snap (still, right stick left alone): the pointer settles on the middle of the nearest usable thing
   around where it came to rest. Everything is in screen space around that fixed spot, so it can't chase
   itself; once on a thing it stays until the thing leaves (0.3 s unseen) or you move the stick. */
float g_restX, g_restY, g_snapR;
int snap_screen(HWND hwnd, float dt, float *fx, float *fy)
{
    RECT rc;
    if (!GetClientRect(hwnd, &rc) || rc.bottom < 64) return 0;
    float s = rc.bottom / 1080.0f, A[3];
    int ax = 0, ay = 0, haveA = g_snapHave && anchor_world(A) && gc_game_world_to_client(A, &ax, &ay);
    static const float rad[4] = { 30, 70, 120, 180 }; static const int cnt[4] = { 6, 8, 12, 16 };
    GcHit h[48]; int n = 0;
    for (int ring = -2; ring < 4 && n < 48; ring++)
        for (int i = 0; i < (ring < 0 ? 1 : cnt[ring]) && n < 48; i++) {
            float x, y;
            if (ring == -2) { if (!haveA) continue; x = (float)ax; y = (float)ay; }
            else if (ring == -1) { x = g_restX; y = g_restY; }
            else {
                float r = rad[ring] * s;
                if (r > g_snapR) continue;
                float a = 6.2831853f * i / cnt[ring];
                x = g_restX + cosf(a) * r; y = g_restY + sinf(a) * r;
            }
            void *who = NULL;
            int kind = gc_game_pick_who(x, y, h[n].pos, &who);
            if (!kind || !who) continue;
            h[n].kind = kind; h[n].who = who; n++;
        }
    if (haveA) {
        int seen = 0;
        for (int i = 0; i < n && !seen; i++) seen = h[i].who == g_anc.who;
        g_snapLost = seen ? 0 : g_snapLost + dt;
        if (g_snapLost > 0.3f) { g_snapHave = 0; haveA = 0; }
    }
    if (!haveA) {
        GcObject o[48]; void *who[48]; float sx[48], sy[48], on[48];
        int m = gc_snap_group(h, n, o, who, 48);
        for (int i = 0; i < m; i++) {
            int px, py; on[i] = (float)gc_game_world_to_client(o[i].pos, &px, &py); sx[i] = (float)px; sy[i] = (float)py;
        }
        int best = gc_snap_screen_pick(sx, sy, on, m, g_restX, g_restY, g_snapR);
        if (best < 0) return 0;
        anchor_set(who[best], o[best].kind, o[best].pos);
        g_snapLost = 0;
        if (!anchor_world(A) || !gc_game_world_to_client(A, &ax, &ay)) { g_snapHave = 0; return 0; }
    }
    float f = 1.0f - expf(-dt * 14.0f), tx = (float)ax, ty = (float)ay;   /* glide there, then sit exactly on it */
    *fx += (tx - *fx) * f; *fy += (ty - *fy) * f;
    if (fabsf(tx - *fx) < 1.5f && fabsf(ty - *fy) < 1.5f) { *fx = tx; *fy = ty; }
    return 1;
}

/* the reticle: the right stick's pointer, the snap, and what is under it */
void reticle_frame(const GcTick *t, const GcWorldFrame *wf)
{
    float dt = t->dt;
    GcMode mode = t->mode;
    HWND hwnd = t->hwnd;
    float rx = t->rx;
    float ry = t->ry;
    const GcActions a = t->a;
    const float *R = wf->R, *U = wf->U; int orbit = wf->orbit, freePtr = wf->freePtr; float still = wf->still;
    /* the reticle: where the game aims; snap onto nearby usable things; gold when something usable is under it */
    int x, y;
    static int warned;
    g_view.reticle = gc_game_reticle(&x, &y);
    if (!g_view.reticle && !gc_game_controller_mode() && !warned) {
        warned = 1;
        if (g_notify) g_notify(L"Better Controls: turn on \"Controller mode\" in Exanima's options so the right stick can aim", HEARTH_NOTE_BAD);
    }
    g_view.snapped = 0;
    if (g_view.reticle) {
        static int wasFree; static float fx, fy, idle;
        RECT rc; int cw = 1920, ch = 1080;
        if (GetClientRect(hwnd, &rc) && rc.right > 1) { cw = rc.right; ch = rc.bottom; }
        if (freePtr && !wasFree) {                      /* the pointer starts where the game's was (or mid-screen) */
            fx = (float)x; fy = (float)y;
            if (x <= 0 || y <= 0 || x >= cw || y >= ch) { fx = cw / 2.0f; fy = ch / 2.0f; } idle = 1; g_snapHave = 0;
            g_restX = fx; g_restY = fy; g_snapR = g_gcCfg.snapRadius * 1.2f * ch / 1080.0f;
        }
        wasFree = freePtr;
        static int wasCombat;
        if (freePtr) {
            float sx = orbit ? 0 : rx, sy = orbit ? 0 : ry;
            if (sx * sx + sy * sy > 0.0004f) {          /* yours to move: no snap while you steer */
                float dx, dy;
                gc_pointer_step(sx, sy, dt, g_gcCfg.pointerSpeed, &dx, &dy);
                fx += dx; fy += dy; idle = 0; g_snapHave = 0;
                g_restX = fx; g_restY = fy; g_snapR = g_gcCfg.snapRadius * 0.5f * ch / 1080.0f;   /* after steering: only what's close */
            } else idle += dt;
            if (fx < 0) fx = 0;
            if (fy < 0) fy = 0;
            if (fx > cw - 1) fx = (float)(cw - 1);
            if (fy > ch - 1) fy = (float)(ch - 1);
            if (mode == GC_COMBAT) {                    /* pinned to the ground near you, not to the screen: the game faces
                                                           you toward the pointer and its combat camera follows you round, so
                                                           a pointer fixed on screen would chase itself in circles */
                static float off[2]; static int have;
                float me[3], f[3];
                if (!wasCombat || !have) {
                    have = gc_game_facing(f);
                    float fl = sqrtf(f[0] * f[0] + f[2] * f[2]);
                    if (have && fl > 1e-4f) { off[0] = f[0] / fl * 220.0f; off[1] = f[2] / fl * 220.0f; } else have = 0;
                }
                if (have && sx * sx + sy * sy > 0.0004f) {
                    float d[3]; gc_cam_relative(R, U, sx, sy, d);
                    off[0] += d[0] * 700.0f * dt; off[1] += d[2] * 700.0f * dt;
                    float L = sqrtf(off[0] * off[0] + off[1] * off[1]);
                    if (L > 700.0f) { off[0] *= 700.0f / L; off[1] *= 700.0f / L; }
                    if (L < 60.0f && L > 1e-3f) { off[0] *= 60.0f / L; off[1] *= 60.0f / L; }
                }
                int px, py;
                if (have && gc_game_player_pos(me)) {
                    float w[3] = { me[0] + off[0], me[1], me[2] + off[1] };
                    if (gc_game_world_to_client(w, &px, &py)) { fx = (float)px; fy = (float)py; }
                }
            }
            if (mode == GC_EXPLORE && still > 0.3f && !orbit && idle > 0.5f && g_gcCfg.snapRadius > 0 && !a.active[GC_ACT_USE]) g_view.snapped = snap_screen(hwnd, dt, &fx, &fy);
            x = (int)fx; y = (int)fy;
        } else g_snapHave = 0;
        g_view.rx = x; g_view.ry = y;
        wasCombat = freePtr && mode == GC_COMBAT;
        g_view.useKind = gc_game_pick((float)x, (float)y, (float[3]){ 0 });
        g_view.canUse = mode == GC_EXPLORE && (g_view.useKind != 0 || g_view.snapped);
        {   /* the click lands on the reticle through the game's own pointer slot (no OS cursor warp, which
               Wayland can undo). Both taps of a double land on the first tap's spot; a hold drags along. */
            static DWORD lastPress, until; static int cx, cy;
            DWORD now = GetTickCount();
            if (a.pressed[GC_ACT_USE] && (!until || now - lastPress > GetDoubleClickTime())) { cx = x; cy = y; }
            if (a.pressed[GC_ACT_USE]) lastPress = now;
            if (a.active[GC_ACT_USE] && !orbit) {
                if (now - lastPress > 250) { cx = x; cy = y; }
                until = now + GetDoubleClickTime() + 150;
            }
            if (until && now > until) until = 0;
            g_clickHold = until != 0 || mode == GC_EXPLORE || freePtr; g_clickX = until ? cx : x; g_clickY = until ? cy : y;   /* the game's pointer sits on the reticle all along, so it knows what's under it before you press */
        }
        g_view.reticleShown = freePtr && (mode == GC_COMBAT || idle < 3.0f || g_view.canUse || orbit);   /* walking: out of the way */
    } else g_view.canUse = 0;
}
