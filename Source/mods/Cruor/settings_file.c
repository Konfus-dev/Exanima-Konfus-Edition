/* settings_file.c - see settings_file.h */
#include "settings_file.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *const g_cruorKeys[CRUOR_NSET] = {
    "amount", "force", "spread", "drop_size", "splat_size", "gravity", "stickiness",
    "drip_seconds", "darkness", "drip_amount", "hit_impact", "cast_off", "cast_off_string" };
const double g_cruorDefaults[CRUOR_NSET] = {
    0.977, 0.958, 2.273, 0.753, 0.570, 1.463, 0.175, 15.000, 1.150, 2.615, 0.400, 0.750, 0.750 };

static const char k_header[] = "# Cruor settings (change in game with the numpad; this file is saved automatically)\n";

int cruor_parse(const char *text, double out[CRUOR_NSET])
{
    int found = 0;
    for (const char *p = text; p && *p;) {
        const char *e = strchr(p, '\n'); size_t n = e ? (size_t)(e - p) : strlen(p);
        char line[256];
        if (n < sizeof line) {
            memcpy(line, p, n); line[n] = 0;
            char *eq = strchr(line, '=');
            if (line[0] != '#' && eq) {
                *eq = 0;
                char *k = line; while (*k == ' ' || *k == '\t') k++;
                char *ke = eq; while (ke > k && (ke[-1] == ' ' || ke[-1] == '\t')) *--ke = 0;
                char *vs = eq + 1, *end;
                double v = strtod(vs, &end);
                while (*end == ' ' || *end == '\t' || *end == '\r') end++;
                if (end != vs && !*end)
                    for (int i = 0; i < CRUOR_NSET; i++)
                        if (!strcmp(k, g_cruorKeys[i])) { out[i] = v; found++; break; }
            }
        }
        p = e ? e + 1 : NULL;
    }
    return found;
}

size_t cruor_format(const double v[CRUOR_NSET], char *buf, size_t cap)
{
    size_t n = 0;
    int w = snprintf(buf, cap, "%s", k_header);
    if (w < 0 || (size_t)w >= cap) return 0;
    n = (size_t)w;
    for (int i = 0; i < CRUOR_NSET; i++) {
        w = snprintf(buf + n, cap - n, "%s = %.3f\n", g_cruorKeys[i], v[i]);
        if (w < 0 || (size_t)w >= cap - n) return 0;
        n += (size_t)w;
    }
    return n;
}
