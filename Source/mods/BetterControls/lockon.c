/* Better Controls - lockon.c */
#include "bcint.h"

/* ---- lock-on (combat): face a chosen enemy, the camera swinging round behind you ---- */
GcLockT g_lock;

/* living characters around you, from the game's own list */
int lock_scan(GcLockCand *c, int cap)
{
    void *who[64]; int ag[64];
    int n = gc_game_characters(who, ag, cap < 64 ? cap : 64);
    for (int i = 0; i < n; i++) {
        c[i].who = who[i]; c[i].aggro = ag[i];
        gc_game_char_pos(who[i], c[i].pos);
        float head[3] = { c[i].pos[0], c[i].pos[1] + 100.0f, c[i].pos[2] };
        c[i].onScreen = gc_game_world_to_client(head, &c[i].sx, &c[i].sy);
    }
    return n;
}

void lock_set(void *who, const char *why)
{
    g_lock.who = who; g_lock.on = who != NULL;
    g_lock.cls = who ? gc_game_class_of(who) : 0;
    if (who) gc_game_char_pos(who, g_lock.pos);
    if (g_log) g_log(L"[BetterControls] lock-on: %hs", why);
}

int lock_acquire(float maxDist, const char *why)
{
    GcLockCand c[64]; float me[3], f[3];
    int n = lock_scan(c, 64), fighting = 0;
    for (int j = 0; j < n; j++) fighting += c[j].aggro;
    if (g_log) g_log(L"[BetterControls] lock-on: %d alive nearby, %d in combat stance", n, fighting);
    if (!n || !gc_game_player_pos(me) || !gc_game_facing(f)) return 0;
    int i = gc_lock_pick_cone(c, n, me, f, maxDist, 45.0f);   /* roughly in front of you */
    if (i < 0) return 0;
    lock_set(c[i].who, c[i].aggro ? why : "on (nobody fighting you: the nearest)");
    return 1;
}

/* once a frame in combat (either device): keep the target, face it, swing the camera */
void lock_frame(GcMode mode, int toggle, float flick, float dt)
{
    if (mode != GC_COMBAT) { if (g_lock.on) lock_set(NULL, "off (left combat)"); return; }
    if (toggle) {                                        /* R3: centre the camera behind you; lock on to whoever you face */
        gc_game_camera_snap();
        if (g_lock.on) lock_set(NULL, "off");
        else if (!lock_acquire(LOCK_RANGE, "on")) { if (g_log) g_log(L"[BetterControls] lock-on: nobody in front (camera centred)"); }
    }
    if (!g_lock.on) return;
    int kind = gc_game_char_kind(g_lock.who, g_lock.cls);
    float me[3];
    if (kind != 0x10) {                                  /* fell (or gone): the next one close by, if any */
        lock_set(NULL, kind == 8 ? "target down" : "target gone");
        lock_acquire(800.0f, "on (next target)");
        if (!g_lock.on) return;
    }
    gc_game_char_pos(g_lock.who, g_lock.pos);
    if (!gc_game_player_pos(me)) return;
    float dx = g_lock.pos[0] - me[0], dz = g_lock.pos[2] - me[2], d = sqrtf(dx * dx + dz * dz);
    if (d > LOCK_RANGE * 1.15f) { lock_set(NULL, "off (out of reach)"); return; }
    /* switch: flick the right stick left or right */
    if (flick != 0 && g_lock.flickX == 0) {
        GcLockCand c[64]; int n = lock_scan(c, 64), cx, cy;
        float head[3] = { g_lock.pos[0], g_lock.pos[1] + 100.0f, g_lock.pos[2] };
        if (n && gc_game_world_to_client(head, &cx, &cy)) {
            int i = gc_lock_next(c, n, cx, cy, flick > 0 ? 1 : -1);
            if (i >= 0 && c[i].who != g_lock.who) lock_set(c[i].who, flick > 0 ? "next (right)" : "next (left)");
        }
    }
    g_lock.flickX = flick;
    /* locked on: the camera keeps turning so it points past you at the target (otherwise it's yours) */
    if (d > 1e-3f) {
        float cur[2], want[2] = { -dx / d, -dz / d }, out[2];
        if (gc_game_camera_dir(cur) && gc_cam_turn_step(cur, want, 1.3f * dt, 0.35f, out)) gc_game_camera_turn(out);
    }
    /* the marker */
    float head[3] = { g_lock.pos[0], g_lock.pos[1] + 185.0f, g_lock.pos[2] };
    g_view.lock = gc_game_world_to_client(head, &g_view.lx, &g_view.ly);
}
