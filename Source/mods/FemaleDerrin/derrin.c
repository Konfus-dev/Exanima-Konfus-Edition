/* derrin.c - see derrin.h */
#include "derrin.h"
#include <string.h>

static const uint8_t k_magic[4] = { 0x07, 0xAC, 0xCD, 0x00 };
static const char k_name[7] = "Derrin";   /* with its 0 */

void fd_stream_reset(FdStream *s) { memset(s, 0, sizeof *s); }

/* A view of (previous tail + this buffer). Byte i of the view is in the tail when
 * i < tailLen; writes there go to the previous buffer only if it is contiguous. */
typedef struct { FdStream *s; uint8_t *buf; size_t len; int contiguous; int writing; } View;

static uint8_t vget(const View *v, size_t i)
{
    return i < v->s->tailLen ? v->s->tail[i] : v->buf[i - v->s->tailLen];
}
static int vset(View *v, size_t i, uint8_t b)
{
    if (i >= v->s->tailLen) { v->buf[i - v->s->tailLen] = b; return 1; }
    if (v->writing) {                         /* already written: the caller fixes the file */
        v->s->fix[v->s->nFix].back = (uint32_t)(v->s->tailLen - i); v->s->fix[v->s->nFix].val = b; v->s->nFix++;
        v->s->tail[i] = b; return 1;
    }
    if (!v->contiguous) return 0;
    *(v->buf - (v->s->tailLen - i)) = b;
    v->s->tail[i] = b;
    return 1;
}

/* mode 0: patch (male -> female), 1: restore (female -> original) */
static int run(FdStream *s, const FdStream *orig, uint8_t *buf, size_t len, int mode)
{
    View v = { s, buf, len, mode == 0 && s->prevEnd == buf && s->tailLen > 0, mode == 1 };
    s->nFix = 0;
    size_t total = s->tailLen + len, changed = 0;
    for (size_t i = 0; i + FD_HDR <= total; i++) {
        if (i + FD_HDR <= s->tailLen) continue;                   /* whole header was in the last call */
        int m = 1;
        for (int k = 0; k < 4 && m; k++) m = vget(&v, i + k) == k_magic[k];
        for (int k = 0; k < 7 && m; k++) m = vget(&v, i + FD_OFF_NAME + k) == (uint8_t)k_name[k];
        if (!m) continue;
        char body[4]; for (int k = 0; k < 4; k++) body[k] = (char)vget(&v, i + FD_OFF_BODY + k);
        int female = body[0] == 'H' && body[1] == 'F';
        if (i + FD_OFF_BODY < s->tailLen && !v.contiguous && !v.writing) { i += FD_HDR - 1; continue; }   /* fields partly in a buffer we can't reach: leave it whole */
        const char *nb; uint8_t ns;
        if (mode == 0) {
            if (female) continue;
            if (!s->haveOrig) { memcpy(s->origBody, body, 4); s->origSex = vget(&v, i + FD_OFF_SEX); s->haveOrig = 1; }
            nb = FD_FEMALE_BODY; ns = 1;
        } else {
            /* only undo what we did - whatever the game now calls the body (HF02, vi02...) */
            if (!orig || !orig->haveOrig) continue;
            if (!memcmp(body, orig->origBody, 4) && vget(&v, i + FD_OFF_SEX) == orig->origSex) { i += FD_HDR - 1; continue; }
            nb = orig->origBody; ns = orig->origSex;
        }
        int ok = 1;
        for (int k = 0; k < 4; k++) ok &= vset(&v, i + FD_OFF_BODY + k, (uint8_t)nb[k]);
        ok &= vset(&v, i + FD_OFF_SEX, ns);
        if (ok) { changed++; s->patched++; }
        i += FD_HDR - 1;
    }
    /* keep the last FD_HDR-1 bytes of the view for the next call */
    size_t keep = total < FD_HDR - 1 ? total : FD_HDR - 1;
    uint8_t nt[FD_HDR - 1];
    for (size_t k = 0; k < keep; k++) nt[k] = vget(&v, total - keep + k);
    memcpy(s->tail, nt, keep); s->tailLen = (uint32_t)keep;
    s->prevEnd = mode == 0 ? buf + len : NULL;
    return (int)changed;
}

int fd_patch_read(FdStream *s, uint8_t *buf, size_t len) { return run(s, NULL, buf, len, 0); }
int fd_restore_write(FdStream *s, const FdStream *orig, uint8_t *buf, size_t len) { return run(s, orig, buf, len, 1); }
