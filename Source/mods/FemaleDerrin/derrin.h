/* derrin.h - find Derrin's character record in save-file data and switch his
 * body between the saved (male) one and the female one. Pure C, no Windows. */
#pragma once
#include <stddef.h>
#include <stdint.h>

#define FD_FEMALE_BODY "HF02"
#define FD_OFF_NAME 0x08
#define FD_OFF_BODY 0x48
#define FD_OFF_SEX  0x5C
#define FD_HDR      (FD_OFF_SEX + 1)   /* bytes needed to see and change a record */

/* One stream of reads (or writes) on one file handle. Records may be split
 * across two calls; the last FD_HDR-1 bytes are kept to find them. */
typedef struct {
    uint8_t  tail[FD_HDR - 1];
    uint32_t tailLen;
    uint8_t *prevEnd;     /* end of the previous buffer: fields that fell in it can still be
                             changed only when this buffer follows it directly in memory */
    char     origBody[4]; /* what Derrin's body was before we changed it (reads) */
    uint8_t  origSex;
    int      haveOrig;
    int      patched;     /* records changed so far */
    /* writes only: bytes that must change in data an earlier call already wrote,
       counted back from the start of this call's buffer. Filled by each
       fd_restore_write call (nFix = 0 when none); the caller writes them to the file. */
    struct { uint32_t back; uint8_t val; } fix[FD_HDR];
    int      nFix;
} FdStream;

void fd_stream_reset(FdStream *s);
/* Save data just read: make Derrin female. Returns records changed (0 or 1). */
int fd_patch_read(FdStream *s, uint8_t *buf, size_t len);
/* Save data about to be written (a copy): put back the body/sex remembered in `orig`
 * (the read stream that changed it). Without remembered originals nothing changes, so a
 * Derrin who was already female stays female. Returns records changed; see fix[]. */
int fd_restore_write(FdStream *s, const FdStream *orig, uint8_t *buf, size_t len);
