/* settings_file.h - read and write Cruor's own settings file (Cruor-settings.txt). Pure C. */
#pragma once
#include <stddef.h>

#define CRUOR_NSET 13
extern const char *const g_cruorKeys[CRUOR_NSET];     /* in the order Cruor writes them */
extern const double g_cruorDefaults[CRUOR_NSET];      /* Cruor 1.0.1's shipped values */

/* "key = value" lines; returns how many known keys were found. Unknown or
 * malformed lines are ignored; keys not in the text keep out[]'s value. */
int cruor_parse(const char *text, double out[CRUOR_NSET]);
/* Cruor's own layout. Returns the length written, or 0 if buf is too small. */
size_t cruor_format(const double v[CRUOR_NSET], char *buf, size_t cap);
