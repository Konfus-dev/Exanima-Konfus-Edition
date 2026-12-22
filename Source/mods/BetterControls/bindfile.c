#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bindfile.h"
#include "keys.h"

static const char *const k_style[] = { "hold", "tap", "toggle" };
const char *gc_style_id(GcStyle s) { return (unsigned)s < 3 ? k_style[s] : NULL; }
int gc_style_from_id(const char *id)
{
    for (int i = 0; id && i < 3; i++) if (!strcmp(id, k_style[i])) return i;
    return -1;
}

static char *trim(char *s)
{
    while (*s == ' ' || *s == '\t') s++;
    char *e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r')) *--e = 0;
    return s;
}

enum { SEC_NONE = -3, SEC_HEADER = -2, SEC_BAD = -1, SEC_KEYS = 100 };   /* 0..: a mode's buttons; SEC_KEYS+mode: its keys */

static int parse_line(char *l, int *sec, GcBindings *out, int *version)
{
    l = trim(l);
    if (!*l || *l == ';' || *l == '#') return 0;
    if (*l == '[') {
        char *e = strchr(l, ']');
        if (!e) { *sec = SEC_BAD; return 1; }
        *e = 0;
        if (!strcmp(l + 1, "BetterControls") || !strcmp(l + 1, "GoodController")) { *sec = SEC_HEADER; return 0; }
        int m = !strncmp(l + 1, "Keys.", 5) ? gc_mode_from_id(l + 6) : gc_mode_from_id(l + 1);
        if (m < 0) { *sec = SEC_BAD; return 1; }
        *sec = !strncmp(l + 1, "Keys.", 5) ? SEC_KEYS + m : m;
        return 0;
    }
    char *eq = strchr(l, '=');
    if (!eq) return 1;
    *eq = 0;
    char *key = trim(l), *val = trim(eq + 1);
    if (*sec == SEC_HEADER) {
        if (!strcmp(key, "Version")) { *version = atoi(val); return 0; }
        return 0;   /* unknown header keys: from a later version, ignore */
    }
    if (*sec < 0) return 1;
    if (*sec >= SEC_KEYS) {
        int a = gc_keyact_from_id(key), vk = !strcmp(val, "Game") ? 0 : gc_key_from_name(val);
        if (a < 0 || vk < 0) return 1;
        out->key[*sec - SEC_KEYS][a] = (uint16_t)vk;
        return 0;
    }
    int btn = gc_button_from_id(key);
    if (btn < 0) return 1;
    char *comma = strchr(val, ',');
    const char *style = "hold";
    if (comma) { *comma = 0; style = trim(comma + 1); }
    val = trim(val);
    int act = (!*val || !strcmp(val, "None")) ? GC_ACT_NONE : gc_action_from_id(val);
    if (*version < 2 && (!strcmp(val, "TabPrev") || !strcmp(val, "TabNext"))) act = GC_ACT_NONE;   /* 1.0.0's dead tab actions */
    int st = gc_style_from_id(style);
    if (act < 0 || st < 0 || !gc_action_allowed((GcMode)*sec, (GcAction)act)) return 1;
    out->b[*sec][btn].action = (GcAction)act;
    out->b[*sec][btn].style = act == GC_ACT_NONE ? GC_HOLD : (GcStyle)st;
    return 0;
}

/* Good Controller 1.0.0's defaults (file version 1), for upgrading: a button still on it moves to today's default. */
#define V(a, s) { GC_ACT_##a, GC_##s }
#define N { GC_ACT_NONE, GC_HOLD }
static const GcBinding k_v1[3][GC_NBTN] = {
    /* A, B, X, Y, LB, RB, LT, RT, L3, R3, Start, Back, DUp, DDown, DLeft, DRight */
    { V(USE, TAP), V(CROUCH, TAP), V(SWITCH_EQUIPPED, TAP), V(INVENTORY, TAP), V(ORBIT, HOLD), V(SPRINT, HOLD),
      V(TOGGLE_COMBAT, TAP), V(ATTACK, HOLD), V(SPRINT, TOGGLE), V(CAMERA_SNAP, TAP), V(PAUSE, TAP), V(JOURNAL, TAP),
      N, V(HEARTH_MENU, HOLD), N, N },
    { V(USE, TAP), V(ALT_ATTACK, HOLD), N, N, V(BLOCK, HOLD), N, V(TOGGLE_COMBAT, TAP), V(ATTACK, HOLD), N,
      V(CAMERA_SNAP, TAP), N, N, N, N, N, N },
    { V(CLICK, HOLD), V(BACK, TAP), V(RIGHT_CLICK, HOLD), N, V(NONE, TAP), V(NONE, TAP), N, N, N, N, V(BACK, TAP),
      V(BACK, TAP), N, V(HEARTH_MENU, HOLD), N, N } };
#undef V
#undef N

int gc_bindfile_parse(const char *text, GcBindings *out, int *newer, int *upgraded)
{
    gc_bindings_default(out);
    if (newer) *newer = 0;
    if (upgraded) *upgraded = 0;
    if (!text) return 0;
    if (!strncmp(text, "\xEF\xBB\xBF", 3)) text += 3;   /* UTF-8 mark from a text editor */
    int bad = 0, sec = SEC_NONE, version = GC_BINDFILE_VERSION;   /* no Version line: hand-written, take it as is */
    char line[512];
    while (*text) {
        size_t n = strcspn(text, "\n");
        size_t c = n < sizeof line - 1 ? n : sizeof line - 1;
        memcpy(line, text, c); line[c] = 0;
        bad += n >= sizeof line ? 1 : parse_line(line, &sec, out, &version);
        text += n; if (*text == '\n') text++;
    }
    if (newer && version > GC_BINDFILE_VERSION) *newer = 1;
    {   /* our own keys work in one mode; one saved under another tab moves there (unless that mode has its own) */
        GcBindings d; gc_bindings_default(&d);
        for (int k = 0; k < GC_NKEYACT; k++) {
            int own = gc_keyact_mode(k);
            if (own < 0) continue;
            for (int m = 0; m < GC_NMODES; m++) {
                if (m == own || !out->key[m][k]) continue;
                if (out->key[own][k] == d.key[own][k]) out->key[own][k] = out->key[m][k];
                out->key[m][k] = 0;
                if (upgraded) *upgraded = 1;
            }
        }
    }
    if (version < 2) {
        GcBindings d; gc_bindings_default(&d);
        for (int m = 0; m < GC_NMODES; m++)
            for (int k = 0; k < GC_NBTN; k++)
                if (m >= 3 || (out->b[m][k].action == k_v1[m][k].action &&
                               (out->b[m][k].action == GC_ACT_NONE || out->b[m][k].style == k_v1[m][k].style)))
                    out->b[m][k] = d.b[m][k];
        if (upgraded) *upgraded = 1;
    }
    if (version < 3) {                                   /* 1.0: R3 in combat locks on instead of turning the camera */
        GcBinding *r3 = &out->b[GC_COMBAT][GC_BTN_R3];
        if (r3->action == GC_ACT_CAMERA_SNAP && r3->style == GC_TAP) {
            r3->action = GC_ACT_LOCK_ON;
            if (upgraded) *upgraded = 1;
        }
    }
    if (version < 4) {                                   /* inventory quick equip (X) */
        GcBinding *x = &out->b[GC_INVENTORY][GC_BTN_X];
        if (x->action == GC_ACT_RIGHT_CLICK && x->style == GC_HOLD) { x->action = GC_ACT_EQUIP; x->style = GC_TAP; if (upgraded) *upgraded = 1; }
    }
    if (version < 12) {                                  /* Inventory: RT taps use and holds drag; RB scrolls again */
        GcBinding *rt = &out->b[GC_INVENTORY][GC_BTN_RT], *rb = &out->b[GC_INVENTORY][GC_BTN_RB];
        if (rt->action == GC_ACT_CLICK && rt->style == GC_HOLD) { rt->action = GC_ACT_USE_DRAG; if (upgraded) *upgraded = 1; }
        GcBinding *ert = &out->b[GC_EXPLORE][GC_BTN_RT];
        if (ert->action == GC_ACT_USE && ert->style == GC_HOLD) { ert->action = GC_ACT_USE_DRAG; if (upgraded) *upgraded = 1; }
        if (version == 11 && rb->action == GC_ACT_DOUBLE_CLICK && rb->style == GC_TAP) { rb->action = GC_ACT_SCROLL_DOWN; rb->style = GC_HOLD; if (upgraded) *upgraded = 1; }
    }
    if (version < 10) {                                  /* Select (Back) opens the mods menu, D-pad down the journal, left/right zoom */
        GcBindings d; gc_bindings_default(&d);
        for (int m = 0; m < GC_NMODES; m++) {
            GcBinding *bk = &out->b[m][GC_BTN_BACK], *dd = &out->b[m][GC_BTN_DDOWN];
            GcAction wasBack = m == GC_MENU ? GC_ACT_BACK : GC_ACT_JOURNAL;
            if (bk->action == wasBack && bk->style == GC_TAP && dd->action == GC_ACT_HEARTH_MENU) {   /* both untouched */
                *bk = d.b[m][GC_BTN_BACK]; *dd = d.b[m][GC_BTN_DDOWN];
                if (upgraded) *upgraded = 1;
            }
            for (int k = GC_BTN_DLEFT; k <= GC_BTN_DRIGHT; k++)
                if (out->b[m][k].action == GC_ACT_NONE && d.b[m][k].action != GC_ACT_NONE) {
                    out->b[m][k] = d.b[m][k];
                    if (upgraded) *upgraded = 1;
                }
        }
    }
    if (version < 9) {                                   /* "Block" was the right mouse button - it walks you; the game has no block */
        GcBinding *b = &out->b[GC_COMBAT][GC_BTN_B];
        if (b->action == GC_ACT_BLOCK || (version < 8 && b->action == GC_ACT_ALT_ATTACK)) { b->action = GC_ACT_NONE; b->style = GC_HOLD; if (upgraded) *upgraded = 1; }
    }
    if (version < 8) {                                   /* combat: LB jab, RB overhead, B block, X sprint (each still on its old default) */
        GcBinding *c = out->b[GC_COMBAT];
        static const struct { int btn; GcAction was; GcAction now; } mv[] = {
            { GC_BTN_LB, GC_ACT_BLOCK, GC_ACT_ALT_ATTACK }, { GC_BTN_RB, GC_ACT_SPRINT, GC_ACT_OVERHEAD },
            { GC_BTN_B, GC_ACT_ALT_ATTACK, GC_ACT_BLOCK }, { GC_BTN_X, GC_ACT_NONE, GC_ACT_SPRINT } };
        for (unsigned i = 0; i < sizeof mv / sizeof mv[0]; i++)
            if (c[mv[i].btn].action == mv[i].was) { c[mv[i].btn].action = mv[i].now; c[mv[i].btn].style = GC_HOLD; if (upgraded) *upgraded = 1; }
    }
    if (version < 7) {                                   /* crouch works only in combat stance: off Explore B, onto Combat L3 */
        if (out->b[GC_EXPLORE][GC_BTN_B].action == GC_ACT_CROUCH) {
            out->b[GC_EXPLORE][GC_BTN_B].action = GC_ACT_NONE; out->b[GC_EXPLORE][GC_BTN_B].style = GC_HOLD;
            if (upgraded) *upgraded = 1;
        }
        if (out->b[GC_COMBAT][GC_BTN_L3].action == GC_ACT_NONE) {
            out->b[GC_COMBAT][GC_BTN_L3].action = GC_ACT_CROUCH; out->b[GC_COMBAT][GC_BTN_L3].style = GC_TOGGLE;
            if (upgraded) *upgraded = 1;
        }
    }
    if (version < 6) {                                   /* crouch was a tap - too short for the game to crouch */
        for (int m = 0; m < GC_NMODES; m++)
            for (int k = 0; k < GC_NBTN; k++) {
                GcBinding *c = &out->b[m][k];
                if (c->action == GC_ACT_CROUCH && c->style == GC_TAP) { c->style = GC_TOGGLE; if (upgraded) *upgraded = 1; }
            }
    }
    if (version < 5) {                                   /* Y opens your inventory again; transfer moved to R3 */
        GcBinding *y = &out->b[GC_INVENTORY][GC_BTN_Y], *r3 = &out->b[GC_INVENTORY][GC_BTN_R3];
        if (y->action == GC_ACT_TRANSFER) { y->action = GC_ACT_INVENTORY; y->style = GC_TAP; if (upgraded) *upgraded = 1; }
        if (r3->action == GC_ACT_NONE) { r3->action = GC_ACT_TRANSFER; r3->style = GC_TAP; if (upgraded) *upgraded = 1; }
    }
    if (version < 13) {                                  /* spells on D-pad left/right and B, zoom on up/down, no journal button */
        for (int m = GC_EXPLORE; m <= GC_COMBAT; m++) {
            GcBinding *c = out->b[m];
            static const struct { int btn; GcAction was; GcStyle wasStyle; GcAction now; GcStyle style; } mv[] = {
                { GC_BTN_DUP, GC_ACT_NONE, GC_HOLD, GC_ACT_ZOOM_IN, GC_HOLD },
                { GC_BTN_DDOWN, GC_ACT_JOURNAL, GC_TAP, GC_ACT_ZOOM_OUT, GC_HOLD },
                { GC_BTN_DLEFT, GC_ACT_ZOOM_OUT, GC_HOLD, GC_ACT_PREV_SPELL, GC_TAP },
                { GC_BTN_DRIGHT, GC_ACT_ZOOM_IN, GC_HOLD, GC_ACT_NEXT_SPELL, GC_TAP },
                { GC_BTN_B, GC_ACT_NONE, GC_HOLD, GC_ACT_CAST_SPELL, GC_HOLD } };
            for (unsigned i = 0; i < sizeof mv / sizeof mv[0]; i++) {
                GcBinding *x = &c[mv[i].btn];
                if (x->action == mv[i].was && (x->action == GC_ACT_NONE || x->style == mv[i].wasStyle)) {
                    x->action = mv[i].now; x->style = mv[i].style;
                    if (upgraded) *upgraded = 1;
                }
            }
        }
        GcBinding *dd = &out->b[GC_INVENTORY][GC_BTN_DDOWN];
        if (dd->action == GC_ACT_JOURNAL && dd->style == GC_TAP) { dd->action = GC_ACT_NONE; dd->style = GC_HOLD; if (upgraded) *upgraded = 1; }
    }
    return bad;
}

int gc_bindfile_write(const GcBindings *in, char *buf, int cap)
{
    int n = snprintf(buf, cap, "[BetterControls]\r\nVersion=%d\r\n", GC_BINDFILE_VERSION);
    if (n < 0 || n >= cap) return -1;
    for (int m = 0; m < GC_NMODES; m++) {
        int k = snprintf(buf + n, cap - n, "[%s]\r\n", gc_mode_id(m));
        if (k < 0 || k >= cap - n) return -1;
        n += k;
        for (int b = 0; b < GC_NBTN; b++) {
            const GcBinding *x = &in->b[m][b];
            k = x->action == GC_ACT_NONE
                ? snprintf(buf + n, cap - n, "%s=None\r\n", gc_button_id(b))
                : snprintf(buf + n, cap - n, "%s=%s,%s\r\n", gc_button_id(b), gc_action_id(x->action), gc_style_id(x->style));
            if (k < 0 || k >= cap - n) return -1;
            n += k;
        }
    }
    for (int m = 0; m < GC_NMODES; m++) {
        int k = snprintf(buf + n, cap - n, "[Keys.%s]\r\n", gc_mode_id(m));
        if (k < 0 || k >= cap - n) return -1;
        n += k;
        GcBindings d; gc_bindings_default(&d);
        for (int a = 0; a < GC_NKEYACT; a++) {
            char name[16];
            if (in->key[m][a] == d.key[m][a]) continue;          /* only what differs from the defaults */
            if (!in->key[m][a]) strcpy(name, "Game");
            else if (!gc_key_name(in->key[m][a], name, sizeof name)) continue;
            k = snprintf(buf + n, cap - n, "%s=%s\r\n", gc_keyact_id(a), name);
            if (k < 0 || k >= cap - n) return -1;
            n += k;
        }
    }
    return n;
}
