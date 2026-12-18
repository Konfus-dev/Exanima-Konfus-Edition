/* Better Controls - pointer.c */
#include "bcint.h"

float g_vx, g_vy; int g_virt;
int g_lastX, g_lastY; DWORD g_lastAt;   /* where the reticle last put the game's pointer */

void move_pointer(float dx, float dy)
{
    HWND h = gc_game_hwnd();
    RECT r;
    if (!h || !GetClientRect(h, &r) || r.right < 2 || r.bottom < 2) return;
    if (!g_virt) {                                      /* start where the OS cursor is */
        POINT p;
        if (g_lastAt && GetTickCount() - g_lastAt < 2000) { g_vx = (float)g_lastX; g_vy = (float)g_lastY; }   /* where you were aiming */
        else if (GetCursorPos(&p) && ScreenToClient(h, &p)) { g_vx = (float)p.x; g_vy = (float)p.y; }
        else { g_vx = r.right / 2.0f; g_vy = r.bottom / 2.0f; }
        g_virt = 1;
    }
    g_vx += dx; g_vy += dy;
    if (g_vx < 0) g_vx = 0;
    if (g_vy < 0) g_vy = 0;
    if (g_vx > r.right - 1) g_vx = (float)(r.right - 1);
    if (g_vy > r.bottom - 1) g_vy = (float)(r.bottom - 1);
    g_view.pointer = 1; g_view.px = g_vx; g_view.py = g_vy;
}

/* once a frame: keep the game reading our pointer while it's shown, or give it the OS cursor back */
int g_lockAim, g_lockAimX, g_lockAimY;
int g_qdHold, g_qdX, g_qdY;                      /* the pointer, while a quick move runs */

int g_clickHold, g_clickX, g_clickY;             /* the controller's interact click spot (gameplay) */          /* lock-on with the mouse: the game's pointer sits on the target */
void virt_sync(void)
{
    static int wrote;
    if (g_qdHold && !g_view.hearthMenu) { gc_game_virtual_pointer(1, g_qdX, g_qdY); wrote = 1; return; }
    if (g_view.pointer && g_view.active && !g_view.hearthMenu) { gc_game_virtual_pointer(1, (int)g_vx, (int)g_vy); wrote = 1; return; }
    if (g_virt) { g_virt = 0; g_view.pointer = 0; }
    if (g_clickHold && !g_view.hearthMenu) {
        gc_game_virtual_pointer(1, g_clickX, g_clickY); wrote = 1;
        g_lastX = g_clickX; g_lastY = g_clickY; g_lastAt = GetTickCount();
        return;
    }
    if (g_lockAim && !g_view.hearthMenu) { gc_game_virtual_pointer(1, g_lockAimX, g_lockAimY); wrote = 1; return; }
    if (wrote) { gc_game_virtual_pointer(0, 0, 0); wrote = 0; }
}

/* ---- pointer placement and the hand ---- */

int pointer_client(int *x, int *y)
{
    if (g_virt) { *x = (int)g_vx; *y = (int)g_vy; return 1; }
    HWND h = gc_game_hwnd();
    POINT p;
    if (!h || !GetCursorPos(&p) || !ScreenToClient(h, &p)) return 0;
    *x = p.x; *y = p.y;
    return 1;
}
