/* Better Controls - reticle.c */
#include "bcint.h"

/* the reticle: the right stick's pointer, free like a mouse, and what is under it */
void reticle_frame(const GcTick *t, const GcWorldFrame *wf)
{
    float dt = t->dt;
    GcMode mode = t->mode;
    HWND hwnd = t->hwnd;
    float rx = t->rx;
    float ry = t->ry;
    const GcActions a = t->a;
    const float *R = wf->R, *U = wf->U; int orbit = wf->orbit, freePtr = wf->freePtr;
    /* the reticle: where the game aims; it goes only where the stick puts it and always looks the same */
    int x, y;
    static int warned;
    g_view.reticle = gc_game_reticle(&x, &y);
    if (!g_view.reticle && !gc_game_controller_mode() && !warned) {
        warned = 1;
        if (g_notify) g_notify(L"Better Controls: turn on \"Controller mode\" in Exanima's options so the right stick can aim", HEARTH_NOTE_BAD);
    }
    if (g_view.reticle) {
        static int wasFree; static float fx, fy;
        RECT rc; int cw = 1920, ch = 1080;
        if (GetClientRect(hwnd, &rc) && rc.right > 1) { cw = rc.right; ch = rc.bottom; }
        if (freePtr && !wasFree) {                      /* the pointer starts where the game's was (or mid-screen) */
            fx = (float)x; fy = (float)y;
            if (x <= 0 || y <= 0 || x >= cw || y >= ch) { fx = cw / 2.0f; fy = ch / 2.0f; }
        }
        wasFree = freePtr;
        static int wasCombat;
        if (freePtr) {
            float sx = orbit ? 0 : rx, sy = orbit ? 0 : ry;
            if (sx * sx + sy * sy > 0.0004f) {          /* yours to move */
                float dx, dy;
                gc_pointer_step(sx, sy, dt, g_gcCfg.pointerSpeed, &dx, &dy);
                fx += dx; fy += dy;
            }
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
            x = (int)fx; y = (int)fy;
        }
        g_view.rx = x; g_view.ry = y;
        wasCombat = freePtr && mode == GC_COMBAT;
        g_view.useKind = gc_game_pick((float)x, (float)y, (float[3]){ 0 });
        {   /* the click lands on the reticle through the game's own pointer slot (no OS cursor warp, which
               Wayland can undo). Both taps of a double land on the first tap's spot; a hold drags along. */
            static DWORD lastPress, until; static int cx, cy;
            DWORD now = GetTickCount();
            int pressed = a.pressed[GC_ACT_USE] || a.pressed[GC_ACT_USE_DRAG], held = a.active[GC_ACT_USE] || a.active[GC_ACT_USE_DRAG];
            if (pressed && (!until || now - lastPress > GetDoubleClickTime())) { cx = x; cy = y; }
            if (pressed) lastPress = now;
            if (held && !orbit) {
                if (now - lastPress > 250) { cx = x; cy = y; }
                until = now + GetDoubleClickTime() + 150;
            }
            if (until && now > until) until = 0;
            g_clickHold = until != 0 || mode == GC_EXPLORE || freePtr; g_clickX = until ? cx : x; g_clickY = until ? cy : y;   /* the game's pointer sits on the reticle all along, so it knows what's under it before you press */
        }
        g_view.reticleShown = freePtr;
    }
}
