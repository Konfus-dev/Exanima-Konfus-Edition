/* Good Controller - Bindings.ini text format (pure C). */
#ifndef GC_BINDFILE_H
#define GC_BINDFILE_H
#include "bindings.h"

#define GC_BINDFILE_VERSION 1
/* Parses text into out (starting from defaults). Returns the number of lines it couldn't
   use; *newer (may be NULL) = 1 if Version > GC_BINDFILE_VERSION. Never fails. */
int gc_bindfile_parse(const char *text, GcBindings *out, int *newer);
/* Writes the whole table (CRLF); returns bytes written (excluding NUL), or -1 if cap is too small. */
int gc_bindfile_write(const GcBindings *in, char *buf, int cap);
const char *gc_style_id(GcStyle);      /* "hold", "tap", "toggle" */
int gc_style_from_id(const char *id);  /* -1 if unknown */

#endif
