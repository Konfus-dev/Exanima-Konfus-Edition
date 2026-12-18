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

typedef struct { int was, kind; DWORD at; } GcOneTrack;
enum { OUT_USE, OUT_COMBAT, OUT_SWITCH, OUT_INVENTORY, OUT_JOURNAL, OUT_PAUSE, OUT_HEARTH,
       OUT_BACK, OUT_CLICK, OUT_RCLICK, OUT_TALK, OUT_N };
enum { QD_IDLE, QD_PLACE, QD_PRESS, QD_NUDGE, QD_MOVE, QD_DROP, QD_CLICK2, QD_END };
#define HAND_REACH 300.0f   /* the hand shows over usable things this close (xz, game units); further: the game's pointer */
#define SC_ESC 0x01u
#define LOCK_RANGE 1500.0f                              /* ~15 m (world units are cm) */

typedef struct { int valid; float move[3], aim[3]; int run, sprint; uint32_t keys, mouse; int slash, jab, over; } GcWorldT;
typedef struct { int down; uint32_t sc; } GcOutT;
typedef struct { void *who; uintptr_t cls; int isChar; float p[3]; } GcAncT;
typedef struct { DWORD last; int lastKind; float wait; int check, kind, talkFrames; } GcIaT;
typedef struct { int stage, frames, kind, left, retried; DWORD blockUntil; } GcOneT;
typedef struct { void *who; uintptr_t cls; float pos[3]; int on; float flickX; } GcLockT;
typedef struct { int stage, frames, kind, sx, sy, tx, ty, nx, ny, world; } GcQdT;

/* one controller frame, handed from tick() to the jobs */
typedef struct { float dt; GcMode mode; HWND hwnd; int closeKey; uint32_t btn; float lx, ly, rx, ry; GcActions a; } GcTick;
typedef struct { float R[3], U[3]; int orbit, freePtr; float still; } GcWorldFrame;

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
extern volatile int g_hideCursor, g_hand;
extern volatile float g_handX, g_handY;
extern int g_cursorLogs;
extern GcAncT g_anc;
extern int g_snapHave;
extern float g_snapLost;
extern float g_restX, g_restY, g_snapR;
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
int anchor_world(float w[3]);
void anchor_set(void *who, int kind, const float w[3]);
int snap_screen(HWND hwnd, float dt, float *fx, float *fy);
void apply_keys(GcMode m);
uint32_t key_scan(int i);
const wchar_t *kind_name(int k);
void interact_press(int kind, const wchar_t *dev);
int one_kind(int k);
void one_click(GcOneTrack *s, int down, int kind);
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
int qd_target(int kind, int world, int *x, int *y);
void qd_start(int kind, int x, int y, int held, int world);
void qd_frame(float dt);
void probe(GcMode mode);
void my_poll(void);

void menu_frame(const GcTick *t);
void move_log(int crouch, int alt, const wchar_t *dev);
int world_sticks(const GcTick *t, GcWorldFrame *wf);
void reticle_frame(const GcTick *t, const GcWorldFrame *wf);
void world_buttons(const GcTick *t);

#endif
