/* Better Controls - cursor.c */
#include "bcint.h"

/* ---- the pointer: hidden by answering the window's WM_SETCURSOR ourselves ---- */
WNDPROC g_prevProc; HWND g_subWnd;
volatile int g_hideCursor, g_hand;
volatile float g_handX, g_handY;   /* where the mouse is (client px) while g_hand */

LRESULT CALLBACK cursor_proc(HWND h, UINT msg, WPARAM w, LPARAM l)
{
    if (msg == WM_SETCURSOR && LOWORD(l) == HTCLIENT && g_hideCursor) { SetCursor(NULL); return TRUE; }
    if (msg == WM_INPUT) {
        RAWINPUT ri; UINT sz = sizeof ri;
        if (GetRawInputData((HRAWINPUT)l, RID_INPUT, &ri, &sz, sizeof(RAWINPUTHEADER)) != (UINT)-1 &&
            ri.header.dwType == RIM_TYPEMOUSE && !(ri.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) &&
            GetTickCount() - g_orbitSent > 150)               /* not our own orbit moves */
            InterlockedExchangeAdd(&g_rawMove, labs(ri.data.mouse.lLastX) + labs(ri.data.mouse.lLastY));
    }
    return CallWindowProcW(g_prevProc, h, msg, w, l);
}

int g_cursorLogs;
void hide_cursor(int hide)
{
    HWND h = gc_game_hwnd();
    if (h && h != g_subWnd) {                           /* new game window (or the first): hook it */
        g_prevProc = (WNDPROC)SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)cursor_proc);
        g_subWnd = h;
        RAWINPUTDEVICE rid = { 1, 2, 0, h };              /* generic desktop / mouse, while the game has focus */
        g_rawOn = RegisterRawInputDevices(&rid, 1, sizeof rid) != 0;
        if (g_log) g_log(L"[BetterControls] Mouse movement from raw input: %ls", g_rawOn ? L"yes" : L"no (pointer position instead)");
    }
    g_hideCursor = hide;
    gc_game_cursor_look(hide ? 2 : g_hand ? 1 : 0);
}
