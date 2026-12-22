/* Better Controls - what the controller files share (internal; the file map is at the top of input.c). */
#ifndef GC_BCINT_H
#define GC_BCINT_H
#include <math.h>
#include <string.h>
#include <windows.h>
#include <xinput.h>
#include "input.h"
#include "game.h"
#include "gameaddr.h"
#include "config.h"
#include "pad.h"
#include "sticks.h"
#include "keys.h"
#include "snap.h"
#include "strike.h"

typedef struct { int was, kind, on, x, y; DWORD at; } GcOneTrack;
enum { OUT_USE, OUT_COMBAT, OUT_SWITCH, OUT_INVENTORY, OUT_JOURNAL, OUT_PAUSE, OUT_HEARTH,
       OUT_BACK, OUT_CLICK, OUT_RCLICK, OUT_TALK, OUT_SPELL, OUT_N };
enum { QD_IDLE, QD_PLACE, QD_PRESS, QD_NUDGE, QD_MOVE, QD_DROP, QD_CLICK2, QD_END };
#define SC_ESC 0x01u
#define LOCK_RANGE 1500.0f                              /* ~15 m (world units are cm) */

typedef struct { int valid; float move[3], aim[3]; int run, sprint; uint32_t keys, mouse; int slash, jab, over; } GcWorldT;
typedef struct { int down; uint32_t sc; } GcOutT;
typedef struct { DWORD last; int lastKind; float wait; int check, kind, talkFrames; } GcIaT;
typedef struct { int stage, frames, kind, left; DWORD blockUntil; } GcOneT;
typedef struct { void *who; uintptr_t cls; float pos[3]; int on; float flickX; } GcLockT;
typedef struct { int stage, frames, kind, sx, sy, tx, ty, nx, ny, world; } GcQdT;

/* one controller frame, handed from tick() to the jobs */
typedef struct { float dt; GcMode mode; HWND hwnd; int closeKey; uint32_t btn; float lx, ly, rx, ry; GcActions a; } GcTick;
typedef struct { float R[3], U[3]; int orbit, freePtr; } GcWorldFrame;

extern GcNotifyFn g_notify;
extern GcLogFn g_log;
extern DWORD (WINAPI *g_xget)(DWORD, XINPUT_STATE *);
extern HearthMenuOpenFn g_menuOpen;
extern HearthMenuNavFn g_menuNav;
extern HearthInputCapturedFn g_captured;
extern void (*g_nextFrame)(void);
extern void (*g_nextPoll)(void);
extern uint32_t g_settingsScan;
extern GcBindings g_bind, g_bindNext;
extern volatile LONG g_bindDirty;
extern GcPadState g_pad;
extern GcFrameView g_view;
extern int g_steam, g_paused, g_slot;
extern LARGE_INTEGER g_freq, g_last;
extern GcWorldT g_world;
extern volatile int g_kbJab, g_kbOver;   /* keyboard (combat): the jab / overhead keys held */
extern const float g_zero[3];
extern GcOutT g_out[OUT_N];
extern uint8_t g_ownHeld[256];
extern DWORD g_ownUntil[256];
extern int g_navLast;
extern volatile LONG g_rawMove;
extern int g_rawOn;
extern DWORD g_orbitSent;
extern POINT g_lastCur;
extern int g_haveCur;
extern float g_padIdle;
extern float g_vx, g_vy;
extern int g_virt;
extern int g_lastX, g_lastY;
extern DWORD g_lastAt;
extern int g_lockAim, g_lockAimX, g_lockAimY;
extern int g_qdHold, g_qdX, g_qdY;
extern int g_clickHold, g_clickX, g_clickY;
extern WNDPROC g_prevProc;
extern HWND g_subWnd;
extern volatile int g_hideCursor;
extern int g_cursorLogs;
extern uint16_t g_keyBase[GC_NKEYACT], g_keyNow[GC_NKEYACT];
extern int g_keyInit;
extern GcIaT g_ia;
extern GcOneT g_one;
extern GcOneTrack g_oneMouse, g_onePad;
extern int g_combatPulse;
extern GcLockT g_lock;
extern GcQdT g_qd;

int read_pad(XINPUT_STATE *s);
uint32_t button_bits(const XINPUT_GAMEPAD *p);
float axis(SHORT v);
void stop_driving(uint32_t heldNow);
void log_change(GcMode mode, int hearth, int source, int window);
void tick(void);
void my_frame(void);
void check_steam(void);
unsigned sc_vk(uint32_t sc);
void own1(unsigned vk, int down);
void own(unsigned vk, int down);
int owned(unsigned vk);
void send_scan(uint32_t sc, int down);
void set_out(int i, int want, uint32_t sc);
void release_all(void);
int nav_dir(uint32_t now, float lx, float ly);
void hearth_nav(uint32_t now, uint32_t prev, float lx, float ly, float dt, int fresh);
int keyboard_used(void);
void track_source(int padUsed, float dt);
void move_pointer(float dx, float dy);
void virt_sync(void);
int pointer_client(int *x, int *y);
LRESULT CALLBACK cursor_proc(HWND h, UINT msg, WPARAM w, LPARAM l);
void hide_cursor(int hide);
void apply_keys(GcMode m);
uint32_t key_scan(int i);
const wchar_t *kind_name(int k);
void interact_press(int kind, const wchar_t *dev);
int one_kind(int k);
/* down: the button now, x/y: the pointer; use: in a window, a tap is the game's double click */
void one_click(GcOneTrack *s, int down, int x, int y, int kind, int use);
void one_frame(void);
int one_busy(void);
void interact_frame(float dt);
int held_for(GcMode mode, GcAction act, uint32_t btn);
int crouch_on(GcMode mode, uint32_t btn, const GcActions *a);
void combat_hold(GcMode mode, uint32_t btn);
int lock_scan(GcLockCand *c, int cap);
void lock_set(void *who, const char *why);
int lock_acquire(float maxDist, const char *why);
void lock_frame(GcMode mode, int toggle, float flick, float dt);
void mouse_frame(GcMode mode, float dt);
void mouse_away(int held);
int qd_target(int kind, int world, int *x, int *y);
void qd_start(int kind, int x, int y, int held, int world);
void qd_frame(float dt);
void probe(GcMode mode);
void my_poll(void);

void menu_frame(const GcTick *t);
void spell_keys(GcMode mode);                  /* the keyboard: 1-9 pick a spell */
void compare_frame(void);                      /* what you wear or hold, beside an open item description */
int  cards_close(void);              /* closes every open item description; how many */
void spell_buttons(const GcTick *t);           /* the controller: pick and cast */
void move_log(int crouch, int alt, const wchar_t *dev);
int world_sticks(const GcTick *t, GcWorldFrame *wf);
void reticle_frame(const GcTick *t, const GcWorldFrame *wf);
void world_buttons(const GcTick *t);

#endif
