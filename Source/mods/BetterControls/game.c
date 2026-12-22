/* Better Controls - game state glue. Addresses and their evidence: gameaddr.h and
 * docs/reference/exanima-controller-re.md. */
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "game.h"
#include "gameaddr.h"
#include "gear.h"

static uint8_t *g_exe;

#define AT(T, rva) ((T *)(g_exe + (rva)))

static int ok(const void *p)
{
    uintptr_t v = (uintptr_t)p;
    return v >= 0x10000 && v < 0x7FFFFFFF0000ull && !(v & 7);
}
static uint8_t *ptr_at(const void *base, uint32_t off)
{
    return ok(base) ? *(uint8_t **)((const uint8_t *)base + off) : NULL;
}

int gc_game_init(uint8_t *exe) { g_exe = exe; return exe != NULL; }
HWND gc_game_hwnd(void) { return g_exe ? *AT(HWND, GC_RVA_HWND) : NULL; }

static uint8_t *viewport(void) { return *AT(uint8_t *, GC_RVA_VIEWPORT); }

int gc_game_in_world(void)
{
    uint8_t *v = viewport();
    return ok(v) && ok(*AT(uint8_t *, GC_RVA_PLAYER)) && *AT(uint8_t *, GC_RVA_GUI_FOCUS) == v;
}

static uintptr_t vmt(const uint8_t *form) { return ok(form) ? *(const uintptr_t *)form - (uintptr_t)g_exe : 0; }

/* Windows that leave the world running: the key that closes each (a game binding index, -1 = Esc). */
static int world_class(uintptr_t v)
{
    switch (v) {
    case GC_RVA_VMT_INVENTORY: case GC_RVA_VMT_CHARLOOT: return GC_BIND_INVENTORY;
    case GC_RVA_VMT_JOURNAL: return GC_BIND_JOURNAL;
    case GC_RVA_VMT_SKILLUI: case GC_RVA_VMT_SKILLSELECT: return GC_BIND_SKILLS;
    case GC_RVA_VMT_THAUMTREE: return GC_BIND_POWER_TREE;
    case GC_RVA_VMT_PARCHMENT: return -1;
    case GC_RVA_VMT_POPUPCONTAINER: return -1;   /* closed through its close method (gc_game_close_loot) */
    case GC_RVA_VMT_SHOP: case GC_RVA_VMT_ARSENAL: return -1;
    default: return -2;
    }
}

static int modal_class(uintptr_t v)
{
    return v == GC_RVA_VMT_DIALOGUE || v == GC_RVA_VMT_CONFIRM || v == GC_RVA_VMT_RESETPORTAL ||
           v == GC_RVA_VMT_MESSAGEBOX || v == GC_RVA_VMT_SETTINGS || v == GC_RVA_VMT_READKEY ||
           v == GC_RVA_VMT_CONFIRMDLG2 || v == GC_RVA_VMT_CONFIRMDISMISS || v == GC_RVA_VMT_GAMETIPS ||
           v == GC_RVA_VMT_HELP || v == GC_RVA_VMT_HELP2 || v == GC_RVA_VMT_MANAGE || v == GC_RVA_VMT_MATCHBOARD;
}

static int window_but_talk(int *closeKey)
{
    uint8_t *v = viewport();
    if (!ok(v)) return GC_WIN_MENU;                                  /* no 3D view: menus / loading */
    if (*AT(uint8_t *, GC_RVA_GUI_FOCUS) != v) return GC_WIN_MENU;   /* 1: focus off the 3D view */
    uint8_t *task = *AT(uint8_t *, GC_RVA_GUI_ACTIVE_TASK);
    if (!ok(task)) return GC_WIN_NONE;
    /* 3: the active task isn't the 3D view's own, nor one it sits inside (after alt-tab the game can make
       the outer task active) - then another screen (main menu, loading...) has the game */
    uint8_t *t = v, *own = NULL;
    int inside = 0;
    for (int d = 0; d < 32 && ok(t); d++, t = ptr_at(t, GC_OFF_FORM_OWNER)) {
        if (vmt(t) != GC_RVA_VMT_TGUITASK) continue;
        if (!own) own = t;
        if (t == task) { inside = 1; break; }
    }
    if (own && !inside) return GC_WIN_MENU;
    if (own && own != task) {                                        /* the outer task: anything shown beside the tasks is a menu */
        int m = *(int32_t *)(task + GC_OFF_FORM_NCHILD);
        uint8_t **ks = *(uint8_t ***)(task + GC_OFF_FORM_CHILDREN);
        if (m > 0 && m < 512 && ok(ks))
            for (int i = 0; i < m; i++)
                if (ok(ks[i]) && ks[i][GC_OFF_FORM_VISIBLE] && vmt(ks[i]) != GC_RVA_VMT_TGUITASK) return GC_WIN_MENU;
        task = own;                                                  /* windows over the world live in the 3D view's task */
    }
    int n = *(int32_t *)(task + GC_OFF_FORM_NCHILD), world = 0, key = -1;
    uint8_t **kids = *(uint8_t ***)(task + GC_OFF_FORM_CHILDREN);
    if (n > 0 && n < 512 && ok(kids))                                /* 2: shown windows in the active task, front first */
        for (int i = 0; i < n; i++) {
            uint8_t *f = kids[i];
            if (!ok(f) || !f[GC_OFF_FORM_VISIBLE]) continue;
            uintptr_t c = vmt(f);
            if (modal_class(c)) return GC_WIN_MENU;
            int k = world_class(c);
            if (k > -2 && !world) {
                world = 1;
                key = k;
            }
        }
    *closeKey = key;
    return world ? GC_WIN_WORLD : GC_WIN_NONE;
}

int gc_game_window(int *closeKey)
{
    int key = -1, w = window_but_talk(&key);
    uint8_t *dlg = *AT(uint8_t *, GC_RVA_DIALOGUE_FORM);              /* a conversation: its choices hang off the 3D view */
    if (w != GC_WIN_MENU && *AT(uint8_t, GC_RVA_DIALOGUE_ON) && ok(dlg) && dlg[GC_OFF_FORM_VISIBLE]) {
        if (key < 0) key = GC_BIND_TALK;                             /* only the Talk key ends one (0x120BFD); Esc would open the pause menu */
        w = GC_WIN_MENU;
    }
    if (closeKey) *closeKey = key;
    return w;
}

int gc_game_combat(void)
{
    uint8_t *ctl = *AT(uint8_t *, GC_RVA_CONTROL);
    return ok(ctl) && ctl[GC_OFF_CTL_COMBAT] != 0;
}

uint32_t gc_game_bind_scan(int idx)
{
    if (idx < 0 || idx >= GC_BIND_COUNT) return 0;
    return AT(uint32_t, GC_RVA_BIND_SCAN)[idx];
}

float *gc_game_move_vec(void) { return AT(float, GC_RVA_MOVE_VEC); }
float *gc_game_aim_vec(void) { return AT(float, GC_RVA_AIM_VEC); }

void gc_game_write_pad(const float move[3], const float aim[3], int run, int sprint)
{
    memcpy(AT(float, GC_RVA_MOVE_VEC), move, 12);
    memcpy(AT(float, GC_RVA_AIM_VEC), aim, 12);
    *AT(uint8_t, GC_RVA_RUN_BYTE) = (uint8_t)(run != 0);
    *AT(uint8_t, GC_RVA_SPRINT_BYTE) = (uint8_t)(sprint != 0);
}

void gc_game_or_bits(uint32_t keys, uint32_t mouse)
{
    *AT(uint32_t, GC_RVA_KEY_BITS) |= keys;
    *AT(uint32_t, GC_RVA_MOUSE_BITS) |= mouse;
}

int gc_game_aim_smooth(float f[3])
{
    uint8_t *ch = *AT(uint8_t *, GC_RVA_PLAYER);
    if (!ok(ch)) return 0;
    memcpy(f, ch + GC_OFF_CHAR_AIM_SMOOTH, 12);
    return f[0] * f[0] + f[2] * f[2] > 0.01f;
}

void gc_game_camera_follow_off(int off)
{
    static int forcing; static uint8_t saved;
    uint8_t *f = AT(uint8_t, GC_RVA_CAM_FOLLOW);
    if (off && !forcing) { saved = *f; forcing = 1; }
    if (!forcing) return;
    if (off) *f = 0;
    else { *f = saved; forcing = 0; }
}

void gc_game_camera_snap(void)
{
    uint8_t *ch = *AT(uint8_t *, GC_RVA_PLAYER);
    uint8_t *nav = ptr_at(*AT(uint8_t *, GC_RVA_CONTROL), GC_OFF_CTL_NAV);
    if (!ok(ch) || !ok(nav)) return;
    const float *aim = (const float *)(ch + GC_OFF_CHAR_AIM_SMOOTH);
    float t[3] = { -aim[0], 0, -aim[2] };
    if (t[0] * t[0] + t[2] * t[2] < 1e-6f) return;
    ((void (*)(float *, void *))(void *)(g_exe + GC_RVA_CAMERA_TURN_FN))(t, nav);
}

static uint8_t *camera(void) { return ptr_at(viewport(), GC_OFF_VIEW_CAMERA); }

int gc_game_cam_axes(float right[3], float up[3])
{
    uint8_t *c = camera();
    if (!ok(c)) return 0;
    memcpy(right, c + GC_OFF_CAM_RIGHT, 12);
    memcpy(up, c + GC_OFF_CAM_UP, 12);
    return 1;
}

int gc_game_controller_mode(void) { return *AT(uint8_t, GC_RVA_CONTROLLER_MODE) != 0; }

int gc_game_reticle(int *x, int *y)
{
    if (!*AT(uint8_t, GC_RVA_CONTROLLER_MODE)) return 0;
    *x = *AT(int32_t, GC_RVA_CURSOR_X);
    *y = *AT(int32_t, GC_RVA_CURSOR_Y);
    return 1;
}

int gc_game_player_pos(float p[3])
{
    uint8_t *ch = *AT(uint8_t *, GC_RVA_PLAYER);
    if (!ok(ch)) return 0;
    memcpy(p, ch + GC_OFF_CHAR_POS, 12);
    return 1;
}

static float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

int gc_game_world_to_client(const float p[3], int *x, int *y)
{
    uint8_t *v = viewport(), *c = camera(), *proj = ptr_at(v, GC_OFF_VIEW_PROJ);
    if (!ok(v) || !ok(c) || !ok(proj)) return 0;
    const float *pos = (const float *)(c + GC_OFF_CAM_POS);
    float d[3] = { p[0] - pos[0], p[1] - pos[1], p[2] - pos[2] };
    float vx = dot(d, (const float *)(c + GC_OFF_CAM_RIGHT));
    float vy = dot(d, (const float *)(c + GC_OFF_CAM_UP));
    float vz = dot(d, (const float *)(c + GC_OFF_CAM_BACK));
    if (vz >= -1e-3f) return 0;                                    /* behind the camera */
    int W = *(int32_t *)(v + GC_OFF_VIEW_W), H = *(int32_t *)(v + GC_OFF_VIEW_H);
    float sx = *(float *)(proj + GC_OFF_PROJ_XSCALE), sy = *(float *)(proj + GC_OFF_PROJ_YSCALE);
    *x = (int)(W / 2.0f + sx * W / 2.0f * vx / -vz);
    *y = (int)(H - (H / 2.0f + sy * H / 2.0f * vy / -vz));
    return 1;
}

typedef char (*PickFn)(void *view, float x, float y, void *hit, void *filter);
typedef void *(*RootFn)(void *node);
typedef int (*KindFn)(void *obj);

/* the object under client px the way the game looks for it, by one of its two filters: hover (things to grab,
   doors, characters) or double click (chests, crates and sacks don't move, so hover passes them by) */
static void *pick_root(float x, float y, uintptr_t filter, float at[3])
{
    uint8_t *v = viewport();
    if (!ok(v)) return NULL;
    _Alignas(16) uint8_t h[GC_HIT_SIZE + 8];
    memset(h, 0, sizeof h);
    if (!((PickFn)(void *)(g_exe + GC_RVA_PICK_FN))(v, x, y, h, g_exe + filter)) return NULL;
    void *node = *(void **)(h + GC_OFF_HIT_NODE);
    if (!ok(node)) return NULL;
    memcpy(at, h + GC_OFF_HIT_POINT, 12);
    void *root = ((RootFn)(void *)(g_exe + GC_RVA_NODE_ROOT_FN))(node);
    return ok(root) ? root : NULL;
}

static uint8_t *item_part(int type, uint32_t what);
static int opens_a_window(const uint8_t *o)                      /* the game's own test on a double click (0x11DDAD; it also wants the thing within reach) */
{
    return o && (*(const uint32_t *)(o + GC_OFF_OBJ_FLAGS) & 0x7000) == 0x4000 &&
           !item_part(*(const int *)(o + GC_OFF_OBJ_TYPE), GC_PART_USE) && item_part(*(const int *)(o + GC_OFF_OBJ_TYPE), GC_PART_CONTAINER);
}

int gc_game_pick(float x, float y, float hit[3])
{
    uint8_t *me = *AT(uint8_t *, GC_RVA_PLAYER);
    float hp[3];
    void *root = pick_root(x, y, GC_RVA_PICK_FILTER_FN, hp);
    if (root && root == me) return 0;                            /* yourself */
    int kind = root ? ((KindFn)(void *)(g_exe + GC_RVA_PICK_CLASSIFY_FN))(root) : 0;
    if (kind == 4) kind = 0x20;                                  /* the game's 4 is a door: you pull it */
    if (!kind && opens_a_window(pick_root(x, y, GC_RVA_PICK_FILTER_DBL_FN, hp))) kind = 4;
    if (ok(me) && gc_kind_item(kind)) {                          /* items you wear or hold: close to you and off the floor
                                                                    (chests, bodies and doors near you still count) */
        const float *pos = (const float *)(me + GC_OFF_CHAR_POS);
        float dx = hp[0] - pos[0], dz = hp[2] - pos[2], ground = *(const float *)(me + GC_OFF_CHAR_GROUND_Y);
        if (dx * dx + dz * dz < 80.0f * 80.0f && hp[1] > ground + 15.0f) return 0;
    }
    if (kind) memcpy(hit, hp, 12);
    return kind;
}

/* ---- lock-on: a picked character, followed by pointer. It is checked every frame against the class
   (VMT) it had when locked, so a freed or reused object is dropped instead of read as a character. */
uintptr_t gc_game_class_of(void *who) { return ok(who) ? *(const uintptr_t *)who : 0; }

int gc_game_char_kind(void *who, uintptr_t cls)
{
    if (!ok(who) || !cls || *(const uintptr_t *)who != cls) return 0;
    return ((KindFn)(void *)(g_exe + GC_RVA_PICK_CLASSIFY_FN))(who);
}

/* everyone in the area but you: living characters, from the game's own list */
int gc_game_characters(void **out, int *aggro, int cap)
{
    uint8_t *me = *AT(uint8_t *, GC_RVA_PLAYER), *area = ptr_at(me, GC_OFF_CHAR_AREA);
    if (!ok(me) || !ok(area)) return 0;
    int n = *(int32_t *)(area + GC_OFF_AREA_NCHARS), k = 0;
    uint8_t **arr = *(uint8_t ***)(area + GC_OFF_AREA_CHARS);
    if (n <= 0 || n > 4096 || !ok(arr)) return 0;
    for (int i = 0; i < n && k < cap; i++) {
        uint8_t *c = arr[i];
        if (!ok(c) || c == me || *(const uintptr_t *)c - (uintptr_t)g_exe >= 0x600000) continue;   /* an object of the game's */
        if (((KindFn)(void *)(g_exe + GC_RVA_PICK_CLASSIFY_FN))(c) != 0x10) continue;          /* alive */
        aggro[k] = c[GC_OFF_CHAR_COMBAT] != 0;
        out[k++] = c;
    }
    return k;
}

void gc_game_char_pos(void *who, float pos[3]) { memcpy(pos, (const uint8_t *)who + GC_OFF_CHAR_POS, 12); }

int gc_game_move_info(char *out, int n)
{
    uint8_t *ch = *AT(uint8_t *, GC_RVA_PLAYER);
    if (!ok(ch)) return 0;
    /* crouch counts only if 0x12EA is clear or 0xDF4 has 0x200 (0xC258A); it sets 0x100C. The alternate attack
       counts while an attack is under way and the weapon has one (0x1068 & 0x30, 0xC284B). */
    snprintf(out, n, "key bits %03x, gate 0x12EA %d, 0xDF4&0x200 %d, crouch amount %.2f, weapon alt 0x1068&0x30 %x",
             *AT(uint32_t, GC_RVA_KEY_BITS) & 0x3F0, ch[0x12EA], (*(uint32_t *)(ch + 0xDF4) & 0x200) != 0,
             *(float *)(ch + 0x100C), *(uint32_t *)(ch + 0x1068) & 0x30);
    return 1;
}

int gc_game_facing(float f[3])
{
    uint8_t *ch = *AT(uint8_t *, GC_RVA_PLAYER);
    if (!ok(ch)) return 0;
    memcpy(f, ch + GC_OFF_CHAR_AIM_SMOOTH, 12);
    f[1] = 0;
    if (f[0] * f[0] + f[2] * f[2] > 1e-6f) return 1;
    uint8_t *c = camera();                                        /* standing still: where the camera looks */
    if (!ok(c)) return 0;
    const float *b = (const float *)(c + GC_OFF_CAM_BACK);
    f[0] = -b[0]; f[2] = -b[2];
    return 1;
}

float gc_game_ground_y(void)
{
    uint8_t *ch = *AT(uint8_t *, GC_RVA_PLAYER);
    return ok(ch) ? *(const float *)(ch + GC_OFF_CHAR_GROUND_Y) : 0;
}

/* where the camera sits from you, on the ground plane (x, z) */
int gc_game_camera_dir(float d[2])
{
    uint8_t *c = camera();
    if (!ok(c)) return 0;
    const float *b = (const float *)(c + GC_OFF_CAM_BACK);
    float l = sqrtf(b[0] * b[0] + b[2] * b[2]);
    if (l < 1e-4f) return 0;
    d[0] = b[0] / l; d[1] = b[2] / l;
    return 1;
}

void gc_game_camera_turn(const float d[2])
{
    uint8_t *nav = ptr_at(*AT(uint8_t *, GC_RVA_CONTROL), GC_OFF_CTL_NAV);
    if (!ok(nav)) return;
    float t[3] = { d[0], 0, d[1] };
    ((void (*)(float *, void *))(void *)(g_exe + GC_RVA_CAMERA_TURN_FN))(t, nav);
}

/* The game puts its pointer where the aim point projects: aim point = char pos + aim * (50 + 250 |aim|),
   at height ground + 80. So aim at where the camera ray through obj meets that plane. */
int gc_game_aim_for(const float obj[3], float aim[3])
{
    uint8_t *ch = *AT(uint8_t *, GC_RVA_PLAYER), *c = camera();
    if (!ok(ch) || !ok(c)) return 0;
    const float *cp = (const float *)(c + GC_OFF_CAM_POS), *pos = (const float *)(ch + GC_OFF_CHAR_POS);
    float h = *(const float *)(ch + GC_OFF_CHAR_GROUND_Y) + 80.0f;
    float dy = obj[1] - cp[1];
    if (dy > -1e-3f && dy < 1e-3f) return 0;
    float t = (h - cp[1]) / dy;
    if (t <= 0) return 0;
    float px = cp[0] + t * (obj[0] - cp[0]) - pos[0], pz = cp[2] + t * (obj[2] - cp[2]) - pos[2];
    float d = sqrtf(px * px + pz * pz);
    if (d < 1e-3f) return 0;
    float L = (d - 50.0f) / 250.0f;
    if (L < 0.11f) L = 0.11f;      /* below |aim|^2 = 0.01 the game drops pad aim */
    if (L > 1.0f) L = 1.0f;
    aim[0] = px / d * L; aim[1] = 0; aim[2] = pz / d * L;
    return 1;
}

/* the game's own drawn pointer (gameplay and its windows): skipped while hidden */
static int g_drawnHidden;
static void (*g_cursorDraw)(void);
static void cursor_draw(void)
{
    if (g_drawnHidden || !g_cursorDraw) return;
    g_cursorDraw();
}
void gc_game_hide_drawn_pointer(int hide)
{
    void **slot = AT(void *, GC_RVA_CURSOR_DRAW_PTR), *orig = g_exe + GC_RVA_CURSOR_DRAW_FN;
    if (*slot == orig) { g_cursorDraw = (void (*)(void))orig; *slot = (void *)cursor_draw; }
    g_drawnHidden = hide;
}

int gc_game_cursor_shape(void) { return *AT(int32_t, GC_RVA_CURSOR_SHAPE); }

/* the Windows cursor, hidden through the game's own cursor table (every SetCursor the game makes uses it) */
void gc_game_cursor_hide(int hide)
{
    static HCURSOR saved[7]; static int cur;
    HCURSOR *tab = AT(HCURSOR, GC_RVA_CURSOR_TABLE);
    hide = hide != 0;
    if (hide == cur) { if (hide) SetCursor(NULL); return; }
    if (hide) for (int i = 0; i < 7; i++) saved[i] = tab[i];
    /* never hand back an empty entry: one saved before the game loaded its cursors would leave the pointer
       invisible in its menus (which use the Windows cursor; gameplay draws its own) */
    for (int i = 0; i < 7; i++) tab[i] = hide ? NULL : saved[i] ? saved[i] : LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    cur = hide;
    int i = *AT(int32_t, GC_RVA_CURSOR_SHAPE);
    SetCursor(!hide && i >= 0 && i < 7 ? tab[i] : NULL);
}

/* names of the shown windows in the active task, front first (for the log) */
int gc_game_window_names(char *out, int n)
{
    int len = 0; out[0] = 0;
    uint8_t *task = *AT(uint8_t *, GC_RVA_GUI_ACTIVE_TASK);
    if (!ok(task)) return 0;
    int k = *(int32_t *)(task + GC_OFF_FORM_NCHILD);
    uint8_t **kids = *(uint8_t ***)(task + GC_OFF_FORM_CHILDREN);
    if (k <= 0 || k >= 512 || !ok(kids)) return 0;
    for (int i = 0; i < k && len < n - 40; i++) {
        uint8_t *f = kids[i];
        if (!ok(f) || !f[GC_OFF_FORM_VISIBLE]) continue;
        uint8_t *vm = *(uint8_t **)f, *nm = ok(vm) ? *(uint8_t **)(vm + GC_OFF_VMT_CLASSNAME) : NULL;
        if (!ok(nm)) continue;
        int l = nm[0] < 32 ? nm[0] : 32;
        len += snprintf(out + len, n - len, "%s%.*s", len ? " " : "", l, (const char *)nm + 1);
    }
    return len;
}

int gc_game_pointer_on_world(void)
{
    uint8_t *cur = *AT(uint8_t *, GC_RVA_GUI_CURSOR), *v = viewport();
    return ok(cur) && ok(v) && ptr_at(cur, GC_OFF_CURSOR_OVER_FORM) == v;
}

/* the game's VK variable for each key action (keys.h order) */
static const uint32_t k_vkVar[GC_BIND_COUNT] = {
    GC_RVA_VK_FORWARD, GC_RVA_VK_BACK, GC_RVA_VK_LEFT, GC_RVA_VK_RIGHT, GC_RVA_VK_RUN, GC_RVA_VK_CROUCH,
    GC_RVA_VK_ORBIT, GC_RVA_VK_CURSOR_LOOK, GC_RVA_VK_INTERACT, GC_RVA_VK_TOGGLE_COMBAT, GC_RVA_VK_INVENTORY,
    GC_RVA_VK_SKILLS, GC_RVA_VK_JOURNAL, GC_RVA_VK_ALT_ATTACK, GC_RVA_VK_SWITCH_EQUIP, GC_RVA_VK_TALK,
    GC_RVA_VK_POWER_BAR, GC_RVA_VK_POWER_TREE, GC_RVA_VK_PREV_POWER, GC_RVA_VK_NEXT_POWER, GC_RVA_VK_USE_POWER,
    0, GC_RVA_VK_FLIP_WEAPON };

int gc_game_key(int i) { return i >= 0 && i < GC_BIND_COUNT && k_vkVar[i] ? *AT(uint16_t, k_vkVar[i]) : 0; }
void gc_game_set_key(int i, unsigned vk) { if (i >= 0 && i < GC_BIND_COUNT && k_vkVar[i] && vk) *AT(uint16_t, k_vkVar[i]) = (uint16_t)vk; }

/* Steam Input really on (its handle), and Exanima's own XInput reading switched off so only we read the pad
   (the poll is also called from the menu loop at 0x90592, which we don't hook) */
int gc_game_steam_input(void) { return *AT(void *, GC_RVA_STEAM_INPUT) != NULL; }
void gc_game_native_pad_off(void) { *AT(uint8_t, GC_RVA_NATIVE_PAD_ON) = 0; }

/* the controller's pointer in menus, without moving the OS cursor (warping it flickers under Wayland) */
void gc_game_virtual_pointer(int on, int x, int y)
{
    if (!on) { if (*AT(int32_t, GC_RVA_VPTR_COUNT) > 0) *AT(int32_t, GC_RVA_VPTR_COUNT) = 0; return; }
    *AT(int32_t, GC_RVA_VPTR_X) = x; *AT(int32_t, GC_RVA_VPTR_Y) = y;
    *AT(int32_t, GC_RVA_VPTR_COUNT) = 4;
}

/* B in Inventory: close the front loot window (chest, body) the way the game does; 1 if one was closed */
/* ---- probe (quick transfer / equip): the inventory windows' layout, for the log ---- */
static int form_line(uint8_t *f, int depth, char *out, int n)
{
    uint8_t *vm = *(uint8_t **)f, *nm = ok(vm) ? *(uint8_t **)(vm + GC_OFF_VMT_CLASSNAME) : NULL;
    const int32_t *r = (const int32_t *)(f + 0x20);
    return snprintf(out, n, "%*s%.*s tag %08x vis %d rect %d,%d %dx%d kids %d\n", depth * 2, "",
                    ok(nm) ? (nm[0] < 40 ? nm[0] : 40) : 1, ok(nm) ? (const char *)nm + 1 : "?",
                    *(uint32_t *)(f + GC_OFF_FORM_TAG), f[GC_OFF_FORM_VISIBLE], r[0], r[1], r[2], r[3],
                    *(int32_t *)(f + GC_OFF_FORM_NCHILD));
}

static int form_tree(uint8_t *f, int depth, char *out, int n)
{
    if (!ok(f) || n < 120 || depth > 4) return 0;
    int len = form_line(f, depth, out, n);
    int k = *(int32_t *)(f + GC_OFF_FORM_NCHILD);
    uint8_t **kids = *(uint8_t ***)(f + GC_OFF_FORM_CHILDREN);
    if (k <= 0 || k >= 256 || !ok(kids)) return len;
    for (int i = 0; i < k && len < n - 120; i++)
        if (ok(kids[i]) && kids[i][GC_OFF_FORM_VISIBLE]) len += form_tree(kids[i], depth + 1, out + len, n - len);
    return len;
}

static void child_rect(uint8_t *win, uint8_t *kid, GcRect *r)
{
    const int32_t *a = (const int32_t *)(win + 0x20), *b = (const int32_t *)(kid + 0x20);
    if (a[0] < -100000 || a[1] < -100000 || b[2] <= 0 || b[3] <= 0) return;   /* not laid out yet */
    r->have = 1; r->x = a[0] + b[0]; r->y = a[1] + b[1]; r->w = b[2]; r->h = b[3];
}

void gc_game_inv_layout(GcInvLayout *l)
{
    memset(l, 0, sizeof *l);
    uint8_t *task = *AT(uint8_t *, GC_RVA_WORLD_TASK), *cur = *AT(uint8_t *, GC_RVA_GUI_CURSOR), *hov = ptr_at(cur, 0x30);
    if (!ok(task)) return;
    int k = *(int32_t *)(task + GC_OFF_FORM_NCHILD);
    uint8_t **wins = *(uint8_t ***)(task + GC_OFF_FORM_CHILDREN);
    if (k <= 0 || k >= 512 || !ok(wins)) return;
    for (int i = 0; i < k; i++) {
        uint8_t *w = wins[i];
        if (!ok(w) || !w[GC_OFF_FORM_VISIBLE]) continue;
        uint32_t tag = *(uint32_t *)(w + GC_OFF_FORM_TAG);
        if (tag != GC_TAG_LOOT && tag != GC_TAG_INVENTORY) continue;
        int n = *(int32_t *)(w + GC_OFF_FORM_NCHILD);
        uint8_t **kids = *(uint8_t ***)(w + GC_OFF_FORM_CHILDREN);
        if (n <= 0 || n >= 64 || !ok(kids)) continue;
        for (int j = 0; j < n; j++) {
            uint8_t *c = kids[j];
            if (!ok(c) || !c[GC_OFF_FORM_VISIBLE]) continue;
            uintptr_t v = vmt(c);
            if (tag == GC_TAG_INVENTORY && v == GC_RVA_VMT_ITEMCONTAINER) { child_rect(w, c, &l->invList); if (c == hov) l->hover = 1; }
            else if (tag == GC_TAG_INVENTORY && v == GC_RVA_VMT_CHARVIEW) { child_rect(w, c, &l->charView); if (c == hov) l->hover = 2; }
            else if (tag == GC_TAG_LOOT && v == GC_RVA_VMT_ITEMCONTAINER) {
                GcRect r = { 0, 0, 0, 0, 0 };
                child_rect(w, c, &r);                        /* a loot window has two lists: items show in the top one */
                if (r.have && (!l->lootList.have || r.y < l->lootList.y)) l->lootList = r;
                if (c == hov) l->hover = 3;
            }
        }
    }
}

/* ---- item description cards (TPopUpDesc) and what you wear or hold ---- */
/* our card's title: Pascal strings the game never counts or frees (count -1). A few in turn, so a card on
   its way out keeps its own; a card is ours if its title is one of these. */
static struct { uint16_t page, elem; uint32_t pad; int64_t refs, len; char s[232]; } g_title[8];
_Static_assert(offsetof(__typeof__(g_title[0]), s) == 24 && sizeof g_title[0] == 256, "Pascal string header");

static int is_card(uint8_t *d) { return ok(d) && vmt(d) == GC_RVA_VMT_POPUPDESC && *(uint32_t *)(d + GC_OFF_FORM_TAG) == GC_TAG_DESC; }
static int our_title(const char *t)
{
    for (int i = 0; i < 8; i++) if (t == g_title[i].s) return 1;
    return 0;
}

int gc_game_cards(GcCard *out, int cap)
{
    uint8_t *g = *AT(uint8_t *, GC_RVA_GUI_POPUPS);
    if (!ok(g)) return 0;
    int n = *(int32_t *)(g + GC_OFF_FORM_NCHILD), m = 0;
    uint8_t **k = *(uint8_t ***)(g + GC_OFF_FORM_CHILDREN);
    if (n <= 0 || n > 512 || !ok(k)) return 0;
    for (int i = 0; i < n && m < cap; i++) {
        uint8_t *d = k[i];
        if (!is_card(d)) continue;
        const int32_t *r = (const int32_t *)(d + GC_OFF_FORM_X);
        out[m++] = (GcCard){ d, *(int32_t *)(d + GC_OFF_DESC_TYPE), *(int32_t *)(d + GC_OFF_DESC_STAMP), r[0], r[1], r[2], r[3],
                             d[GC_OFF_FORM_FADE] == 2, our_title(*(char **)(d + GC_OFF_FORM_CAPTION)) };
    }
    return m;
}

int gc_game_card_screen(int *W, int *H)
{
    uint8_t *root = *AT(uint8_t *, GC_RVA_GUI_ROOT);
    if (!ok(root)) return 0;
    *W = *(int32_t *)(root + GC_OFF_FORM_X + 8); *H = *(int32_t *)(root + GC_OFF_FORM_X + 12);
    return *W > 0 && *H > 0;
}
int gc_game_card_size(void *card, int *w, int *h)
{
    if (!is_card(card)) return 0;
    *w = *(int32_t *)((uint8_t *)card + GC_OFF_FORM_X + 8); *h = *(int32_t *)((uint8_t *)card + GC_OFF_FORM_X + 12);
    return 1;
}
void gc_game_card_move(void *card, int x, int y)
{
    if (!is_card(card)) return;
    int32_t *r = (int32_t *)((uint8_t *)card + GC_OFF_FORM_X);
    r[0] = x; r[1] = y;
}
void gc_game_card_close(void *card)
{
    if (is_card(card)) ((void (*)(void *, int))(void *)(*(uintptr_t *)(*(uint8_t **)card + GC_VSLOT_FORM_CLOSE)))(card, 0);
}
void *gc_game_card_open(int type, int flags, const char *before)
{
    uint8_t *d = ((uint8_t *(*)(int, int))(void *)(g_exe + GC_RVA_DESC_NOW_FN))(type, flags);
    if (!is_card(d)) return NULL;
    static int next;
    int i = next++ & 7;
    const char *name = *(char **)(d + GC_OFF_FORM_CAPTION);
    int64_t l = name ? *(const int64_t *)(name - 8) : 0;
    if (l < 0 || l > 180) l = l < 0 ? 0 : 180;
    g_title[i].elem = 1; g_title[i].refs = -1;
    g_title[i].page = name ? *(const uint16_t *)(name - 24) : 0;
    g_title[i].len = snprintf(g_title[i].s, sizeof g_title[i].s, "%s%.*s", before, (int)l, name ? name : "");
    ((void (*)(void *, const char *))(void *)(g_exe + GC_RVA_ANSISTR_ASSIGN_FN))(d + GC_OFF_FORM_CAPTION, g_title[i].s);
    return d;
}

/* item types: a plain number, or one with a top bit set for an item the game made up itself (then it's negative here) */
static uint8_t *item_part(int type, uint32_t what)       /* an item type's data block of one kind, NULL if it has none */
{
    uint8_t *c = type ? ((uint8_t *(*)(int, uint32_t))(void *)(g_exe + GC_RVA_ITEM_PART_FN))(type, what) : NULL;
    return c ? c + 8 : NULL;
}
static int shows_stats(int type, uint32_t what)          /* a weapon or shield whose card has figures (0x10DE60) */
{
    uint8_t *c = item_part(type, what);
    return c && !(*(uint32_t *)c & 0x1000000);
}

const char *gc_game_equipped_like(int item, int *type, int *flags, int *replaces)
{
    *type = *flags = 0; *replaces = 1;
    uint8_t *me = *AT(uint8_t *, GC_RVA_PLAYER), *rec = ptr_at(me, GC_OFF_CHAR_GEAR);
    if (!ok(rec)) return "no character";
    const int32_t *hand = (const int32_t *)(rec + GC_OFF_GEAR_HANDS);
    int n = *(int32_t *)(rec + GC_OFF_GEAR_NWORN);
    const int32_t *worn = *(const int32_t **)(rec + GC_OFF_GEAR_WORN);
    if (n < 0 || n > 256 || !ok(worn)) n = 0;
    for (int i = 0; i < 2; i++) if (hand[i * 2] == item) return "you hold it";
    for (int i = 0; i < n; i++) if (worn[i * 2] == item) return "you wear it";
    static const uint32_t held[2] = { GC_PART_WEAPON, GC_PART_SHIELD };
    for (int k = 0; k < 2; k++) {
        if (!shows_stats(item, held[k])) continue;
        for (int i = 0; i < 2; i++)
            if (shows_stats(hand[i * 2], held[k])) { *type = hand[i * 2]; *flags = hand[i * 2 + 1]; return "in your hand"; }
        return k ? "no shield in your hands" : "no weapon in your hands";
    }
    uint8_t *a = item_part(item, GC_PART_APPAREL);
    if (!a) return "not a weapon, shield or clothing";
    uint64_t want[GC_NPARTS], cover[64][GC_NPARTS]; int at[64], m = 0;
    memcpy(want, a + GC_OFF_APPAREL_COVER, sizeof want);
    for (int i = 0; i < n && m < 64; i++) {
        uint8_t *w = item_part(worn[i * 2], GC_PART_APPAREL);
        if (!w) continue;
        memcpy(cover[m], w + GC_OFF_APPAREL_COVER, sizeof cover[m]); at[m++] = i;
    }
    int b = gc_gear_match(want, (const uint64_t (*)[GC_NPARTS])cover, m, replaces);
    if (b < 0) return "you wear nothing there";
    *type = worn[at[b] * 2]; *flags = worn[at[b] * 2 + 1];
    return *replaces ? "it would replace that" : "on the same body parts";
}

/* ---- spells ---- */
int gc_game_power_bar(void) { return *AT(uint8_t, GC_RVA_POWER_BAR_ON) != 0 || *AT(uint8_t, GC_RVA_NUMBER_MENU_ON) != 0; }
int gc_game_power_have(int i) { return i >= 0 && i < 9 && AT(uint32_t, GC_RVA_POWER_SLOTS + 4)[i * 5] != 0; }
int gc_game_power_picked(void)
{
    for (int i = 0; i < 9; i++) if (AT(uint32_t, GC_RVA_POWER_SLOTS + 4)[i * 5] & 0x100000) return i;
    return -1;
}
/* the game's own next/previous (as its keys do with the power bar open); needs the player */
void gc_game_power_cycle(int dir)
{
    if (!ok(*AT(uint8_t *, GC_RVA_PLAYER))) return;
    ((void (*)(int))(void *)(g_exe + GC_RVA_POWER_CYCLE_FN))(dir < 0 ? -1 : 1);
}
int gc_game_power_pick(int i)
{
    if (!gc_game_power_have(i) || !ok(*AT(uint8_t *, GC_RVA_PLAYER))) return 0;
    for (int n = 0; n < 9; n++) {                         /* step there the game's way: it skips empty slots */
        int cur = gc_game_power_picked();
        if (cur == i) return 1;
        gc_game_power_cycle(cur < 0 || cur < i ? 1 : -1);
        if (gc_game_power_picked() == cur) break;         /* didn't move */
    }
    return gc_game_power_picked() == i;
}

/* the game's pointer holds an item: one you use (a double-clicked key) or drag. The game draws it as part of its
   own pointer (0x13E9C0 takes [cursor+0x48] first), so that pointer must stay visible then. */
int gc_game_holding(void)
{
    uint8_t *cur = *AT(uint8_t *, GC_RVA_GUI_CURSOR);
    return ok(cur) && ok(ptr_at(cur, 0x48));
}

int gc_game_dragging(void)                       /* the pointer's drag (set by 0x105260): 0xFB01/0xFB02 at +0x70 */
{
    uint8_t *cur = *AT(uint8_t *, GC_RVA_GUI_CURSOR);
    if (!ok(cur)) return 0;
    uint32_t op = *(uint32_t *)(cur + 0x70);
    return op == 0xFB01 || op == 0xFB02;
}

int gc_game_probe_windows(char *out, int n)
{
    uint8_t *task = *AT(uint8_t *, GC_RVA_WORLD_TASK);
    out[0] = 0;
    if (!ok(task)) return 0;
    int len = 0, k = *(int32_t *)(task + GC_OFF_FORM_NCHILD);
    uint8_t **kids = *(uint8_t ***)(task + GC_OFF_FORM_CHILDREN);
    if (k <= 0 || k >= 512 || !ok(kids)) return 0;
    for (int i = 0; i < k && len < n - 120; i++) {
        uint8_t *f = kids[i];
        if (!ok(f) || !f[GC_OFF_FORM_VISIBLE]) continue;
        uint32_t tag = *(uint32_t *)(f + GC_OFF_FORM_TAG);
        if (tag != GC_TAG_LOOT && tag != GC_TAG_INVENTORY) continue;
        len += form_tree(f, 0, out + len, n - len);
    }
    return len;
}

int gc_game_probe_hover(char *out, int n)
{
    uint8_t *cur = *AT(uint8_t *, GC_RVA_GUI_CURSOR), *f = ptr_at(cur, 0x30), *drag = ptr_at(cur, 0x48);
    out[0] = 0;
    if (!ok(f)) return 0;
    int len = snprintf(out, n, "dragging %p; under the pointer: ", (void *)drag);
    for (int d = 0; d < 6 && ok(f) && len < n - 120; d++, f = ptr_at(f, GC_OFF_FORM_PARENT))
        len += form_line(f, d, out + len, n - len);
    return len;
}

/* the front shown chest/body window, crate/sack popup or companion's inventory among a task's windows, closed
   the game's way (the Inventory key only opens and closes your own) */
static int close_loot_in(uint8_t *task)
{
    if (!ok(task)) return 0;
    int n = *(int32_t *)(task + GC_OFF_FORM_NCHILD);
    uint8_t **kids = *(uint8_t ***)(task + GC_OFF_FORM_CHILDREN);
    if (n <= 0 || n >= 512 || !ok(kids)) return 0;
    for (int i = 0; i < n; i++) {
        uint8_t *f = kids[i];
        if (!ok(f) || !f[GC_OFF_FORM_VISIBLE]) continue;
        int theirs = vmt(f) == GC_RVA_VMT_INVENTORY && *(uint8_t **)(f + GC_OFF_INVENTORY_CHAR) != *AT(uint8_t *, GC_RVA_PLAYER);
        if (*(uint32_t *)(f + GC_OFF_FORM_TAG) != GC_TAG_LOOT && vmt(f) != GC_RVA_VMT_POPUPCONTAINER && !theirs) continue;
        uint8_t *vm = *(uint8_t **)f;
        if (!ok(vm)) return 0;
        void (*close)(void *, int) = *(void (**)(void *, int))(vm + GC_VSLOT_FORM_CLOSE);
        if (!ok((void *)close)) return 0;
        close(f, 0);
        return 1;
    }
    return 0;
}

int gc_game_close_loot(void)
{
    uint8_t *world = *AT(uint8_t *, GC_RVA_WORLD_TASK), *active = *AT(uint8_t *, GC_RVA_GUI_ACTIVE_TASK);
    return close_loot_in(world) || (active != world && close_loot_in(active));   /* popups may sit in the active task */
}
