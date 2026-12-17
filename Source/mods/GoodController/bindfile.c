#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bindfile.h"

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

enum { SEC_NONE = -3, SEC_HEADER = -2, SEC_BAD = -1 };   /* >= 0: a mode */

static int parse_line(char *l, int *sec, GcBindings *out, int *newer)
{
    l = trim(l);
    if (!*l || *l == ';' || *l == '#') return 0;
    if (*l == '[') {
        char *e = strchr(l, ']');
        if (!e) { *sec = SEC_BAD; return 1; }
        *e = 0;
        if (!strcmp(l + 1, "GoodController")) { *sec = SEC_HEADER; return 0; }
        int m = gc_mode_from_id(l + 1);
        *sec = m >= 0 ? m : SEC_BAD;
        return m >= 0 ? 0 : 1;
    }
    char *eq = strchr(l, '=');
    if (!eq) return 1;
    *eq = 0;
    char *key = trim(l), *val = trim(eq + 1);
    if (*sec == SEC_HEADER) {
        if (!strcmp(key, "Version")) { if (newer && atoi(val) > GC_BINDFILE_VERSION) *newer = 1; return 0; }
        return 0;   /* unknown header keys: from a later version, ignore */
    }
    if (*sec < 0) return 1;
    int btn = gc_button_from_id(key);
    if (btn < 0) return 1;
    char *comma = strchr(val, ',');
    const char *style = "hold";
    if (comma) { *comma = 0; style = trim(comma + 1); }
    val = trim(val);
    int act = (!*val || !strcmp(val, "None")) ? GC_ACT_NONE : gc_action_from_id(val);
    int st = gc_style_from_id(style);
    if (act < 0 || st < 0 || !gc_action_allowed((GcMode)*sec, (GcAction)act)) return 1;
    out->b[*sec][btn].action = (GcAction)act;
    out->b[*sec][btn].style = act == GC_ACT_NONE ? GC_HOLD : (GcStyle)st;
    return 0;
}

int gc_bindfile_parse(const char *text, GcBindings *out, int *newer)
{
    gc_bindings_default(out);
    if (newer) *newer = 0;
    if (!text) return 0;
    int bad = 0, sec = SEC_NONE;
    char line[512];
    while (*text) {
        size_t n = strcspn(text, "\n");
        size_t c = n < sizeof line - 1 ? n : sizeof line - 1;
        memcpy(line, text, c); line[c] = 0;
        bad += n >= sizeof line ? 1 : parse_line(line, &sec, out, newer);
        text += n; if (*text == '\n') text++;
    }
    return bad;
}

int gc_bindfile_write(const GcBindings *in, char *buf, int cap)
{
    int n = snprintf(buf, cap, "[GoodController]\r\nVersion=%d\r\n", GC_BINDFILE_VERSION);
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
    return n;
}
