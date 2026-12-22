/* Better Controls - reads and writes the game (Exanima 0.9.5.2 x64). Call on the game thread. */
#ifndef GC_GAME_H
#define GC_GAME_H
#include <stdint.h>
#include <windows.h>

int  gc_game_init(uint8_t *exe);
HWND gc_game_hwnd(void);
int  gc_game_in_world(void);          /* a character is loaded and the 3D view has the keyboard */
/* What's on screen: GC_WIN_MENU = a window that takes the keyboard or stops play (or no world);
   GC_WIN_WORLD = inventory-like windows over a running world, *closeKey = the key action that closes
   the front one (keys.h index; -1 = Esc); GC_WIN_NONE = just the world. */
enum { GC_WIN_NONE, GC_WIN_MENU, GC_WIN_WORLD };
int  gc_game_window(int *closeKey);
int  gc_game_pointer_on_world(void);  /* the mouse pointer is over the 3D view, not a window */
int  gc_game_key(int action);          /* the game's current key (virtual-key code) for a key action */
void gc_game_set_key(int action, unsigned vk);
int  gc_game_combat(void);            /* combat stance on */
uint32_t gc_game_bind_scan(int idx);  /* the game's current binding (scan code, 0x100 = extended, 0x8000|vk = mouse) */
void gc_game_write_pad(const float move[3], const float aim[3], int run, int sprint);
void gc_game_or_bits(uint32_t keys, uint32_t mouse);
float *gc_game_move_vec(void);
float *gc_game_aim_vec(void);
void gc_game_camera_snap(void);
/* Exanima's camera follow: off while the controller drives the world (your own setting back otherwise) */
void gc_game_camera_follow_off(int off);
int  gc_game_cam_axes(float right[3], float up[3]);
int  gc_game_controller_mode(void);  /* the game's "Controller mode enabled" option */
int  gc_game_reticle(int *x, int *y);  /* where the game aims (client px); 0 if not available */
int  gc_game_player_pos(float p[3]);
int  gc_game_world_to_client(const float p[3], int *x, int *y);
/* The pad aim vector (world xz, length 0..1) that makes the game's pointer land on world point obj. */
int  gc_game_aim_for(const float obj[3], float aim[3]);
void gc_game_cursor_hide(int hide);            /* the Windows cursor, through the game's cursor table */
uintptr_t gc_game_class_of(void *who);
int  gc_game_char_kind(void *who, uintptr_t cls);   /* 0x10 alive, 8 dead...; 0 if who no longer has class cls */
void gc_game_char_pos(void *who, float pos[3]);
int  gc_game_characters(void **out, int *aggro, int cap);   /* living characters near you but you; aggro = in combat stance */
int  gc_game_cursor_shape(void);
typedef struct { int have, x, y, w, h; } GcRect;
typedef struct {
    GcRect invList, charView, lootList;   /* your inventory's item list and character picture; the open chest/body's list */
    int hover;                            /* under the game's pointer: 0 other, 1 your list, 2 your picture, 3 the loot window */
} GcInvLayout;
void gc_game_inv_layout(GcInvLayout *l);   /* client pixels */
int  gc_game_dragging(void);               /* the game's pointer holds an item */
/* the item descriptions that are open (Exanima's cards), front first */
typedef struct { void *form; int type, stamp, x, y, w, h, closing, ours; } GcCard;
int  gc_game_cards(GcCard *out, int cap);
int  gc_game_card_screen(int *W, int *H);
int  gc_game_card_size(void *card, int *w, int *h);
void gc_game_card_move(void *card, int x, int y);
void gc_game_card_close(void *card);
void *gc_game_card_open(int type, int flags, const char *before);   /* our own card for an item; before = put in front of its name */
/* what you hold or wear to compare item with: its type (0 none) and flags, and why (for the log) */
const char *gc_game_equipped_like(int item, int *type, int *flags, int *replaces);
int  gc_game_power_bar(void);              /* the power (spell) bar, or another menu that takes 1-9, shows */
int  gc_game_power_have(int slot);         /* slot 0..8 holds a spell */
int  gc_game_power_picked(void);           /* the picked slot, -1 = none */
void gc_game_power_cycle(int dir);         /* pick the next (+1) / previous (-1) spell, as the game's keys do */
int  gc_game_power_pick(int slot);         /* pick that slot; 1 if it's picked now */
int  gc_game_holding(void);                /* ... or has one to use (a key): the game draws it with its own pointer */
int  gc_game_probe_windows(char *out, int n);   /* the inventory/loot windows' layout, for the log */
int  gc_game_probe_hover(char *out, int n);     /* the window under the game's pointer, up to its parents */
void gc_game_hide_drawn_pointer(int hide);
int  gc_game_aim_smooth(float f[3]);                 /* the game's own blended aim (what you face toward) */
int  gc_game_move_info(char *out, int n);             /* the crouch / alternate attack state, for the log */
int  gc_game_facing(float f[3]);                     /* where you face (xz), or where the camera looks */
float gc_game_ground_y(void);
int  gc_game_camera_dir(float d[2]);                 /* camera's side of you, ground plane x,z (unit) */
void gc_game_camera_turn(const float d[2]);          /* put the camera on that side of you (the game's own turn) */
int  gc_game_steam_input(void);                /* Steam Input is driving the game */
void gc_game_native_pad_off(void);
int  gc_game_close_loot(void);                  /* close the front chest/body window or crate/sack popup; 1 if there was one */
void gc_game_virtual_pointer(int on, int x, int y);   /* the game reads its pointer at client x,y (on), or the OS cursor again */             /* stop Exanima reading the controller itself */
int gc_game_window_names(char *out, int n);    /* shown windows of the active task, for the log */
static inline int gc_kind_item(int k) { return k == 1 || k == 3; }
/* Ray pick at client px; returns the usable kind (0 = nothing usable; never yourself) and the hit point.
   Kinds: 1 item, 3 item with a condition (weapons, armour), 4 chest, crate or sack, 8 dead body, 0x10 character, 0x20 door (pulled, not clicked). */
int  gc_game_pick(float x, float y, float hit[3]);

#endif
