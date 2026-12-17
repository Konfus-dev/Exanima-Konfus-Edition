/* Good Controller - reads and writes the game (Exanima 0.9.5.2 x64). Call on the game thread. */
#ifndef GC_GAME_H
#define GC_GAME_H
#include <stdint.h>
#include <windows.h>

int  gc_game_init(uint8_t *exe);
HWND gc_game_hwnd(void);
int  gc_game_in_world(void);          /* a character is loaded and the 3D view has the keyboard */
int  gc_game_window_open(void);       /* a game window that needs the pointer is showing */
int  gc_game_combat(void);            /* combat stance on */
uint32_t gc_game_bind_scan(int idx);  /* the game's current binding (scan code, 0x100 = extended, 0x8000|vk = mouse) */
void gc_game_write_pad(const float move[3], const float aim[3], int run, int sprint);
void gc_game_or_bits(uint32_t keys, uint32_t mouse);
float *gc_game_move_vec(void);
float *gc_game_aim_vec(void);
void gc_game_camera_snap(void);
int  gc_game_cam_axes(float right[3], float up[3]);
int  gc_game_reticle(int *x, int *y);  /* where the game aims (client px); 0 if not available */
int  gc_game_player_pos(float p[3]);
int  gc_game_world_to_client(const float p[3], int *x, int *y);
/* The pad aim vector (world xz, length 0..1) that makes the game's pointer land on world point obj. */
int  gc_game_aim_for(const float obj[3], float aim[3]);
void gc_game_cursor_hidden(int hide); /* hide: SetCursor(NULL); show: the game's current cursor */
/* Ray pick at client px; returns the usable kind (0 = nothing usable) and the hit point. */
int  gc_game_pick(float x, float y, float hit[3]);

#endif
