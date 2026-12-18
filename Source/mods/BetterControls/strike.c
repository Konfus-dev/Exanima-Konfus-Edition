/* Better Controls - slash, jab and overhead (see strike.h). */
#include <string.h>
#include "strike.h"

enum { ST_IDLE, ST_FIRST, ST_GAP, ST_SECOND };
#define POLLS 2                          /* each part of the double press: long enough for the game to see it */

void gc_strike_reset(GcStrike *s) { memset(s, 0, sizeof *s); }

void gc_strike_step(GcStrike *s, int slash, int jab, int over, uint32_t *mouse, uint32_t *keys)
{
    int press = 0;
    if (over && !s->prevOver && s->stage == ST_IDLE) { s->stage = ST_FIRST; s->n = 0; }
    s->prevOver = over;
    switch (s->stage) {
    case ST_FIRST:  press = 1; if (++s->n >= POLLS) { s->stage = ST_GAP; s->n = 0; } break;
    case ST_GAP:    press = 0; if (++s->n >= POLLS) { s->stage = ST_SECOND; s->n = 0; } break;
    case ST_SECOND:
        if (!over && s->n >= POLLS) { s->stage = ST_IDLE; break; }   /* held as long as the button, at least POLLS */
        press = 1; s->n++;
        break;
    }
    *mouse = (press || slash || jab) ? 1u : 0;
    *keys = jab ? GC_STRIKE_ALT_BIT : 0;
}
