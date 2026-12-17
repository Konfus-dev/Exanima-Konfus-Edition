/* Better Controls - game state glue. Addresses and their evidence: gameaddr.h and
 * docs/reference/exanima-controller-re.md. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "game.h"
#include "gameaddr.h"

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
    case GC_RVA_VMT_SHOP: return -1;
    default: return -2;
    }
}

static int modal_class(uintptr_t v)
{
    return v == GC_RVA_VMT_DIALOGUE || v == GC_RVA_VMT_CONFIRM || v == GC_RVA_VMT_RESETPORTAL ||
           v == GC_RVA_VMT_MESSAGEBOX || v == GC_RVA_VMT_SETTINGS || v == GC_RVA_VMT_READKEY ||
           v == GC_RVA_VMT_CONFIRMDLG2 || v == GC_RVA_VMT_CONFIRMDISMISS || v == GC_RVA_VMT_GAMETIPS ||
           v == GC_RVA_VMT_HELP || v == GC_RVA_VMT_HELP2;
}

int gc_game_window(int *closeKey)
{
    uint8_t *v = viewport();
    if (!ok(v)) return GC_WIN_MENU;                                  /* no 3D view: menus / loading */
    if (*AT(uint8_t *, GC_RVA_GUI_FOCUS) != v) return GC_WIN_MENU;   /* 1: focus off the 3D view */
    uint8_t *dlg = *AT(uint8_t *, GC_RVA_DIALOGUE_FORM);              /* a conversation: its choices hang off the 3D view */
    if (*AT(uint8_t, GC_RVA_DIALOGUE_ON) && ok(dlg) && dlg[GC_OFF_FORM_VISIBLE]) return GC_WIN_MENU;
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
    int n = *(int32_t *)(task + GC_OFF_FORM_NCHILD), world = 0;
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
                if (closeKey) *closeKey = k;
            }
        }
    return world ? GC_WIN_WORLD : GC_WIN_NONE;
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

int gc_game_pick(float x, float y, float hit[3])
{
    uint8_t *v = viewport();
    if (!ok(v)) return 0;
    _Alignas(16) uint8_t h[GC_HIT_SIZE + 8];
    memset(h, 0, sizeof h);
    if (!((PickFn)(void *)(g_exe + GC_RVA_PICK_FN))(v, x, y, h, g_exe + GC_RVA_PICK_FILTER_FN)) return 0;
    void *node = *(void **)(h + GC_OFF_HIT_NODE);
    if (!ok(node)) return 0;
    void *root = ((RootFn)(void *)(g_exe + GC_RVA_NODE_ROOT_FN))(node);
    if (!ok(root)) return 0;
    uint8_t *me = *AT(uint8_t *, GC_RVA_PLAYER);
    if (root == me) return 0;                                    /* yourself */
    const float *hp = (const float *)(h + GC_OFF_HIT_POINT);
    if (ok(me)) {                                                /* what you wear or hold: close to you and off the floor */
        const float *pos = (const float *)(me + GC_OFF_CHAR_POS);
        float dx = hp[0] - pos[0], dz = hp[2] - pos[2], ground = *(const float *)(me + GC_OFF_CHAR_GROUND_Y);
        if (dx * dx + dz * dz < 45.0f * 45.0f && hp[1] > ground + 15.0f) return 0;
    }
    int kind = ((KindFn)(void *)(g_exe + GC_RVA_PICK_CLASSIFY_FN))(root);
    if (kind) memcpy(hit, hp, 12);
    return kind;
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

/* the hand: put it in every slot of the game's own cursor table, so whatever shape the game asks for is the hand */
void gc_game_cursor_hand(int on)
{
    static HCURSOR saved[7]; static int swapped;
    HCURSOR *tab = AT(HCURSOR, GC_RVA_CURSOR_TABLE);
    if (on && !swapped) {
        HCURSOR hand = LoadCursorW(NULL, (LPCWSTR)IDC_HAND);
        for (int i = 0; i < 7; i++) { saved[i] = tab[i]; tab[i] = hand; }
        swapped = 1;
        SetCursor(hand);
    } else if (!on && swapped) {
        for (int i = 0; i < 7; i++) tab[i] = saved[i];
        swapped = 0;
        int i = *AT(int32_t, GC_RVA_CURSOR_SHAPE);
        if (i >= 0 && i < 7) SetCursor(tab[i]);
    }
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

void gc_game_cursor_hidden(int hide)
{
    if (hide) { SetCursor(NULL); return; }
    int i = *AT(int32_t, GC_RVA_CURSOR_SHAPE);
    if (i >= 0 && i < 7) SetCursor(AT(HCURSOR, GC_RVA_CURSOR_TABLE)[i]);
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
int gc_game_close_loot(void)
{
    uint8_t *task = *AT(uint8_t *, GC_RVA_WORLD_TASK);
    if (!ok(task)) return 0;
    int n = *(int32_t *)(task + GC_OFF_FORM_NCHILD);
    uint8_t **kids = *(uint8_t ***)(task + GC_OFF_FORM_CHILDREN);
    if (n <= 0 || n >= 512 || !ok(kids)) return 0;
    for (int i = 0; i < n; i++) {
        uint8_t *f = kids[i];
        if (!ok(f) || !f[GC_OFF_FORM_VISIBLE] || *(uint32_t *)(f + GC_OFF_FORM_TAG) != GC_TAG_LOOT) continue;
        uint8_t *vm = *(uint8_t **)f;
        if (!ok(vm)) return 0;
        void (*close)(void *, int) = *(void (**)(void *, int))(vm + GC_VSLOT_FORM_CLOSE);
        if (!ok((void *)close)) return 0;
        close(f, 0);
        return 1;
    }
    return 0;
}
