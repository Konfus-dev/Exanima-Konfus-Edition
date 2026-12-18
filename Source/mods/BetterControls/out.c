/* Better Controls - out.c */
#include "bcint.h"

/* ---- outputs held down through SendInput ---- */
GcOutT g_out[OUT_N];
/* keys and mouse buttons we press ourselves: held, or let go less than 0.5 s ago - never "the player used the keyboard/mouse" */
uint8_t g_ownHeld[256];
DWORD g_ownUntil[256];

unsigned sc_vk(uint32_t sc)
{
    if (sc & 0x8000) return sc & 0xFF;
    return MapVirtualKeyW((sc & 0xFF) | ((sc & 0x100) ? 0xE000 : 0), MAPVK_VSC_TO_VK_EX) & 0xFF;
}

void own1(unsigned vk, int down)
{
    g_ownHeld[vk & 0xFF] = (uint8_t)down;
    if (!down) g_ownUntil[vk & 0xFF] = GetTickCount() + 500;
}

void own(unsigned vk, int down)
{
    static const uint8_t mods[3][3] = { { VK_LCONTROL, VK_RCONTROL, VK_CONTROL }, { VK_LSHIFT, VK_RSHIFT, VK_SHIFT }, { VK_LMENU, VK_RMENU, VK_MENU } };
    for (int i = 0; i < 3; i++)                           /* Ctrl/Shift/Alt also show up as their left/right and plain keys */
        if (vk == mods[i][0] || vk == mods[i][1] || vk == mods[i][2]) { for (int j = 0; j < 3; j++) own1(mods[i][j], down); return; }
    if (vk) own1(vk, down);
}

int owned(unsigned vk) { return g_ownHeld[vk & 0xFF] || (int)(g_ownUntil[vk & 0xFF] - GetTickCount()) > 0; }

void send_scan(uint32_t sc, int down)
{
    INPUT in; memset(&in, 0, sizeof in);
    if (sc & 0x8000) {                                   /* a mouse button binding: 0x8000 | VK */
        static const DWORD dn[] = { 0, MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_RIGHTDOWN, 0, MOUSEEVENTF_MIDDLEDOWN, MOUSEEVENTF_XDOWN, MOUSEEVENTF_XDOWN };
        static const DWORD up[] = { 0, MOUSEEVENTF_LEFTUP, MOUSEEVENTF_RIGHTUP, 0, MOUSEEVENTF_MIDDLEUP, MOUSEEVENTF_XUP, MOUSEEVENTF_XUP };
        unsigned vk = sc & 0x3FFF;
        if (vk >= 7 || !dn[vk]) return;
        in.type = INPUT_MOUSE;
        in.mi.dwFlags = down ? dn[vk] : up[vk];
        if (vk >= 5) in.mi.mouseData = vk == 5 ? XBUTTON1 : XBUTTON2;
    } else {
        if (!(sc & 0xFF)) return;
        in.type = INPUT_KEYBOARD;
        in.ki.wScan = (WORD)(sc & 0xFF);
        in.ki.dwFlags = KEYEVENTF_SCANCODE | ((sc & 0x100) ? KEYEVENTF_EXTENDEDKEY : 0) | (down ? 0 : KEYEVENTF_KEYUP);
    }
    own(sc_vk(sc), down);                                 /* marked before the game or our own checks can see it */
    SendInput(1, &in, sizeof in);
}

void set_out(int i, int want, uint32_t sc)
{
    if (want && !g_out[i].down && sc) { send_scan(sc, 1); g_out[i].down = 1; g_out[i].sc = sc; }
    else if (!want && g_out[i].down) { send_scan(g_out[i].sc, 0); g_out[i].down = 0; }
}

void release_all(void)
{
    for (int i = 0; i < OUT_N; i++) set_out(i, 0, 0);
    g_world.valid = 0;
}
