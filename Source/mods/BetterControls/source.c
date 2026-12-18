/* Better Controls - source.c */
#include "bcint.h"

/* ---- who's driving: the controller, or the mouse and keyboard ---- */
/* real mouse movement, from raw input: pointer warps (ours, the game's, Wayland bouncing them back) never show up here */
volatile LONG g_rawMove; int g_rawOn; DWORD g_orbitSent;
POINT g_lastCur; int g_haveCur; float g_padIdle;

int keyboard_used(void)
{
    static uint8_t prev[256];
    int used = 0;
    for (int vk = 8; vk < 255; vk++) {
        int down = (GetAsyncKeyState(vk) & 0x8000) != 0;
        if (down && !prev[vk] && !owned(vk)) used = 1;   /* a new press that isn't one of ours */
        prev[vk] = (uint8_t)down;
    }
    return used;
}

void track_source(int padUsed, float dt)
{
    POINT p; GetCursorPos(&p);
    int dx = g_haveCur ? p.x - g_lastCur.x : 0, dy = g_haveCur ? p.y - g_lastCur.y : 0;
    g_lastCur = p; g_haveCur = 1;
    g_padIdle = padUsed ? 0 : g_padIdle + dt;
    static int lPrev, rPrev;
    int l = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0, r = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
    int clicked = (l && !lPrev && !owned(VK_LBUTTON)) || (r && !rPrev && !owned(VK_RBUTTON));   /* new presses only, not ours */
    lPrev = l; rPrev = r;
    int keys = keyboard_used();
    if (g_rawOn) { dx = (int)InterlockedExchange(&g_rawMove, 0); dy = 0; if (dx <= 6) dx = 0; }
    else if (g_padIdle < 0.3f && !clicked) dx = dy = 0;   /* the game and we move the pointer too */
    g_view.source = gc_source_step(g_view.source, padUsed, dx, dy, clicked || keys);
}

/* the controller's pointer in menus: ours, drawn by the overlay and handed to the game (no OS cursor warps) */
