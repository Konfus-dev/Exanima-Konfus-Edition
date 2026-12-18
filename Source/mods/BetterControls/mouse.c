/* Better Controls - mouse.c */
#include "bcint.h"

/* the mouse & keyboard drive: the hand over usable things, interact logging and the talk assist */
void mouse_frame(GcMode mode, float dt)
{
    static int wasDown, lockWas;
    unsigned lk = g_bind.key[GC_COMBAT][GC_KEY_LOCK_ON];
    int lockDown = lk && (GetAsyncKeyState((int)lk) & 0x8000) && !owned(lk);
    lock_frame(mode, lockDown && !lockWas, 0, dt);
    lockWas = lockDown;
    if (g_lock.on) {                                     /* face the target: the game's pointer sits on it */
        float p[3] = { g_lock.pos[0], gc_game_ground_y() + 80.0f, g_lock.pos[2] };
        g_lockAim = gc_game_world_to_client(p, &g_lockAimX, &g_lockAimY);
    }
    int down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) && !owned(VK_LBUTTON), x, y, kind = 0;
    if ((mode == GC_EXPLORE || mode == GC_INVENTORY) && gc_game_pointer_on_world() && pointer_client(&x, &y))
        kind = gc_game_pick((float)x, (float)y, (float[3]){ 0 });
    if (kind) { g_handX = (float)x; g_handY = (float)y; }
    g_hand = kind != 0;
    if (down && !wasDown && (mode == GC_EXPLORE || mode == GC_INVENTORY) && gc_game_pointer_on_world()) interact_press(kind, L"mouse");
    {   /* combat: the jab / overhead keys (E / Z by default) - my_poll turns them into the game's attack */
        unsigned kj = g_bind.key[GC_COMBAT][GC_KEY_JAB], ko = g_bind.key[GC_COMBAT][GC_KEY_OVERHEAD];
        g_kbJab = mode == GC_COMBAT && kj && (GetAsyncKeyState((int)kj) & 0x8000) && !owned(kj);
        g_kbOver = mode == GC_COMBAT && ko && (GetAsyncKeyState((int)ko) & 0x8000) && !owned(ko);
    }
    {   /* the game's own crouch / alternate attack keys: what the game makes of them (the log) */
        int ck = gc_game_key(GC_BIND_CROUCH), ak = gc_game_key(GC_BIND_ALT_ATTACK);
        move_log(ck && (GetAsyncKeyState(ck) & 0x8000), ak && (GetAsyncKeyState(ak) & 0x8000), L"keyboard");
    }
    /* Shift / Ctrl + click (by default) on an item in an inventory window or in the world: quick transfer / equip */
    static int quickKind = -1, qx, qy, qWorld;
    if (mode == GC_INVENTORY && down && !wasDown) {
        unsigned kt = g_bind.key[GC_INVENTORY][GC_KEY_TRANSFER], ke = g_bind.key[GC_INVENTORY][GC_KEY_EQUIP];
        quickKind = ke && (GetAsyncKeyState((int)ke) & 0x8000) ? 1 : kt && (GetAsyncKeyState((int)kt) & 0x8000) ? 0 : -1;
        qWorld = gc_game_pointer_on_world();
        if (quickKind >= 0 && qWorld && kind != 1) quickKind = -1;   /* in the world only items */
        if (!pointer_client(&qx, &qy)) quickKind = -1;
    }
    one_click(&g_oneMouse, down && (mode == GC_EXPLORE || mode == GC_INVENTORY) && quickKind < 0, kind);
    if (!down && wasDown && quickKind >= 0) {             /* on letting go: from where you clicked */
        qd_start(quickKind, qx, qy, gc_game_dragging(), qWorld);
        quickKind = -1;
    }
    wasDown = down;
}
