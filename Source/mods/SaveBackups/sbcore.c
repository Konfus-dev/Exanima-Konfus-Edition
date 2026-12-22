#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sbcore.h"

static int ieq(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
    return *a == *b;
}

int sb_save_file(const char *name, char stem[32], int *kind)
{
    size_t n = name ? strlen(name) : 0;
    if (n < 5 || n - 4 >= 32 || name[n - 4] != '.') return 0;
    int k = ieq(name + n - 4, ".rsg") ? SB_SAVE : ieq(name + n - 4, ".rcp") ? SB_CHECKPOINT : -1;
    if (k < 0) return 0;
    if (n - 4 < 8 || strncmp(name, "Exanima", 7)) return 0;      /* ExanimaNNN only: not the game's other files */
    for (size_t i = 7; i < n - 4; i++) if (!isdigit((unsigned char)name[i])) return 0;
    memcpy(stem, name, n - 4); stem[n - 4] = 0;
    *kind = k;
    return 1;
}

const char *sb_ext(int kind) { return kind == SB_CHECKPOINT ? ".rcp" : ".rsg"; }

void sb_make_name(int y, int mo, int d, int h, int mi, int s, int seq, int kind, char out[40])
{
    if (seq > 1) snprintf(out, 40, "%04d%02d%02d-%02d%02d%02d-%d%s", y, mo, d, h, mi, s, seq, sb_ext(kind));
    else snprintf(out, 40, "%04d%02d%02d-%02d%02d%02d%s", y, mo, d, h, mi, s, sb_ext(kind));
}

int sb_parse_name(const char *file, SbEntry *e)
{
    size_t n = file ? strlen(file) : 0;
    if (n < 19 || n >= sizeof e->file) return 0;
    for (int i = 0; i < 15; i++) if (i == 8 ? file[i] != '-' : !isdigit((unsigned char)file[i])) return 0;
    int seq = 1;
    const char *p = file + 15;
    if (*p == '-') {
        char *end; long v = strtol(p + 1, &end, 10);
        if (end == p + 1 || v < 2 || v > 9999) return 0;
        seq = (int)v; p = end;
    }
    int kind = ieq(p, ".rsg") ? SB_SAVE : ieq(p, ".rcp") ? SB_CHECKPOINT : -1;
    if (kind < 0) return 0;
    memcpy(e->file, file, n + 1);
    memcpy(e->stamp, file, 15); e->stamp[15] = 0;
    e->seq = seq; e->kind = kind;
    return 1;
}

int sb_newer_first(const void *a, const void *b)
{
    const SbEntry *x = a, *y = b;
    int c = strcmp(y->stamp, x->stamp);
    if (c) return c;
    if (x->seq != y->seq) return y->seq - x->seq;
    c = strcmp(x->stem, y->stem);
    return c ? c : x->kind - y->kind;
}

int sb_slot(const char *stem)
{
    if (!stem || strncmp(stem, "Exanima", 7) || !isdigit((unsigned char)stem[7])) return 0;
    return atoi(stem + 7);
}

static void when(const SbEntry *e, char *out, int cap)
{
    static const char *mon[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    const char *s = e->stamp;
    int mo = (s[4] - '0') * 10 + (s[5] - '0');
    snprintf(out, cap, "%c%c %s %.4s  %c%c:%c%c:%c%c", s[6] == '0' ? ' ' : s[6], s[7], mo >= 1 && mo <= 12 ? mon[mo - 1] : "???", s,
             s[9], s[10], s[11], s[12], s[13], s[14]);
}

void sb_row_text(const SbEntry *e, char *out, int cap)
{
    char w[40]; when(e, w, sizeof w);
    snprintf(out, cap, "Slot %d   %-10s   %s   %.1f MB", sb_slot(e->stem), e->kind == SB_CHECKPOINT ? "checkpoint" : "save", w,
             (double)e->size / (1024.0 * 1024.0));
}

void sb_describe(const SbEntry *e, char *out, int cap)
{
    char w[40]; when(e, w, sizeof w);
    char *t = w; while (*t == ' ') t++;
    char *gap = strstr(t, "  ");                       /* "9 Dec 2026  05:12:33" -> "9 Dec 2026, 05:12:33" */
    if (gap) { gap[0] = ','; }
    snprintf(out, cap, "Slot %d %s from %s", sb_slot(e->stem), e->kind == SB_CHECKPOINT ? "checkpoint" : "save", t);
}

int sb_clamp_keep(int keep) { return keep < 3 ? 3 : keep > 100 ? 100 : keep; }

uint64_t sb_hash(const void *data, uint64_t n, uint64_t h)
{
    const unsigned char *p = data;
    for (uint64_t i = 0; i < n; i++) { h ^= p[i]; h *= 0x100000001B3ull; }
    return h;
}
