/* Better Controls - game state glue. Addresses and their evidence: gameaddr.h and
 * docs/reference/exanima-controller-re.md. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "game.h"
#include "hand.h"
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
    case GC_RVA_VMT_POPUPCONTAINER: return -1;   /* closed through its close method (gc_game_close_loot) */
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

int gc_game_pick(float x, float y, float hit[3]) { return gc_game_pick_who(x, y, hit, NULL); }

int gc_game_pick_who(float x, float y, float hit[3], void **who)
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
    int kind = ((KindFn)(void *)(g_exe + GC_RVA_PICK_CLASSIFY_FN))(root);
    if (ok(me) && kind == 1) {                                   /* items you wear or hold: close to you and off the floor
                                                                    (chests, bodies and doors near you still count) */
        const float *pos = (const float *)(me + GC_OFF_CHAR_POS);
        float dx = hp[0] - pos[0], dz = hp[2] - pos[2], ground = *(const float *)(me + GC_OFF_CHAR_GROUND_Y);
        if (dx * dx + dz * dz < 80.0f * 80.0f && hp[1] > ground + 15.0f) return 0;
    }
    if (kind) memcpy(hit, hp, 12);
    if (who) *who = root;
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

/* the pointer's look, through the game's own cursor table (every SetCursor the game makes uses it):
   0 the game's own, 1 the hand (something usable), 2 hidden (the reticle or our drawn pointer stands in) */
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

/* the hand (hand.c) as a Windows cursor, for the screens that use the Windows cursor */
static HCURSOR hand_cursor(void)
{
    /* as big as the drawn hand: GC_HAND_HEIGHT at 1080p, scaled with the window (as overlay.c) */
    static HCURSOR h; static int made;
    RECT rc; float s = 1;
    HWND w = gc_game_hwnd();
    if (w && GetClientRect(w, &rc) && rc.bottom > 64) s = (float)rc.bottom / 1080.0f;
    s = s < 0.7f ? 0.7f : s > 2.2f ? 2.2f : s;
    int size = (int)(GC_HAND_HEIGHT * s + 0.5f);
    if (size < 32) size = 32;
    if (h && size == made) return h;
    if (h) DestroyIcon(h);
    h = NULL; made = size;
    uint32_t *px; int hx, hy;
    BITMAPV5HEADER bi; memset(&bi, 0, sizeof bi);
    bi.bV5Size = sizeof bi; bi.bV5Width = size; bi.bV5Height = -size; bi.bV5Planes = 1; bi.bV5BitCount = 32;
    bi.bV5Compression = BI_BITFIELDS; bi.bV5RedMask = 0xFF0000; bi.bV5GreenMask = 0xFF00; bi.bV5BlueMask = 0xFF; bi.bV5AlphaMask = 0xFF000000;
    HDC dc = GetDC(NULL);
    HBITMAP color = CreateDIBSection(dc, (BITMAPINFO *)&bi, DIB_RGB_COLORS, (void **)&px, NULL, 0);
    ReleaseDC(NULL, dc);
    HBITMAP mask = CreateBitmap(size, size, 1, 1, NULL);
    if (color && mask) {
        gc_hand_raster(px, size, &hx, &hy);
        ICONINFO ii = { FALSE, (DWORD)hx, (DWORD)hy, mask, color };
        h = CreateIconIndirect(&ii);
    }
    if (color) DeleteObject(color);
    if (mask) DeleteObject(mask);
    if (!h) { made = 0; return LoadCursorW(NULL, (LPCWSTR)IDC_HAND); }
    return h;
}

void gc_game_cursor_look(int look)
{
    static HCURSOR saved[7]; static int cur;
    HCURSOR *tab = AT(HCURSOR, GC_RVA_CURSOR_TABLE);
    if (look == cur) { if (look == 2) SetCursor(NULL); return; }
    if (!cur) for (int i = 0; i < 7; i++) saved[i] = tab[i];
    HCURSOR c = look == 1 ? hand_cursor() : NULL;
    /* never hand back an empty entry: one saved before the game loaded its cursors would leave the pointer
       invisible in its menus (which use the Windows cursor; gameplay draws its own) */
    for (int i = 0; i < 7; i++) tab[i] = look ? c : saved[i] ? saved[i] : LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    cur = look;
    int i = *AT(int32_t, GC_RVA_CURSOR_SHAPE);
    SetCursor(look ? c : (i >= 0 && i < 7 ? tab[i] : NULL));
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

/* the game's pointer record +0x38: what part of the window under it the pointer is on - a menu button, an
   item slot, a window's button - or -1 for nothing (0x80000000 while a button is held) */
int gc_game_gui_hover(void)
{
    uint8_t *cur = *AT(uint8_t *, GC_RVA_GUI_CURSOR);
    if (!ok(cur) || !ok(ptr_at(cur, 0x30))) return 0;
    int32_t v = *(int32_t *)(cur + 0x38);
    return v != -1 && v != INT32_MIN;
}

/* the pointer is on the character picture (the inventory's TCharacterView: items can be dragged off it) */
int gc_game_over_character(void)
{
    uint8_t *cur = *AT(uint8_t *, GC_RVA_GUI_CURSOR), *f = ptr_at(cur, 0x30);
    uint8_t *vm = ok(f) ? *(uint8_t **)f : NULL, *nm = ok(vm) ? *(uint8_t **)(vm + GC_OFF_VMT_CLASSNAME) : NULL;
    static const char want[] = "TCharacterView";
    return ok(nm) && nm[0] == sizeof want - 1 && !memcmp(nm + 1, want, sizeof want - 1);
}

/* the front shown chest/body window or crate/sack popup among a task's windows, closed the game's way */
static int close_loot_in(uint8_t *task)
{
    if (!ok(task)) return 0;
    int n = *(int32_t *)(task + GC_OFF_FORM_NCHILD);
    uint8_t **kids = *(uint8_t ***)(task + GC_OFF_FORM_CHILDREN);
    if (n <= 0 || n >= 512 || !ok(kids)) return 0;
    for (int i = 0; i < n; i++) {
        uint8_t *f = kids[i];
        if (!ok(f) || !f[GC_OFF_FORM_VISIBLE]) continue;
        if (*(uint32_t *)(f + GC_OFF_FORM_TAG) != GC_TAG_LOOT && vmt(f) != GC_RVA_VMT_POPUPCONTAINER) continue;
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
