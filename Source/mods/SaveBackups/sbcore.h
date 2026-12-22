/* Save Backups - names, order and row text of the backup copies (pure C, tested on Linux).
 *
 * Exanima keeps each character in %APPDATA%\Exanima as ExanimaNNN.rsg (the save) and
 * ExanimaNNN.rcp (its checkpoint). A copy goes to Backups\ExanimaNNN\<stamp>.rsg|.rcp, where
 * <stamp> is the local time it was taken, "YYYYMMDD-HHMMSS", plus "-2", "-3"... if two land in
 * the same second. Names sort by time, so the newest is the last name. */
#ifndef SB_CORE_H
#define SB_CORE_H
#include <stdint.h>

enum { SB_SAVE = 0, SB_CHECKPOINT = 1 };

typedef struct {
    char stem[32];        /* "Exanima001" */
    char file[40];        /* "20261219-051233.rsg" */
    char stamp[16];       /* "20261219-051233" */
    int seq;              /* 1, or the n of "-n" */
    int kind;             /* SB_SAVE / SB_CHECKPOINT */
    int64_t size;
} SbEntry;

/* "Exanima001.rsg" -> stem "Exanima001", kind SB_SAVE; 0 if it isn't a save or checkpoint file */
int sb_save_file(const char *name, char stem[32], int *kind);
const char *sb_ext(int kind);                      /* ".rsg" / ".rcp" */
/* a backup copy's file name, e.g. "20261219-051233.rsg" or "20261219-051233-2.rcp" (seq > 1) */
void sb_make_name(int y, int mo, int d, int h, int mi, int s, int seq, int kind, char out[40]);
/* parses a backup file name into e (stem is left alone); 0 if it isn't one */
int sb_parse_name(const char *file, SbEntry *e);
int sb_newer_first(const void *a, const void *b);  /* qsort: newest first, then by stem and kind */
int sb_slot(const char *stem);                     /* "Exanima001" -> 1; 0 if no number */
/* "Slot 1   save         19 Dec 2026  05:12:33   1.8 MB" */
void sb_row_text(const SbEntry *e, char *out, int cap);
/* "Slot 1 save from 19 Dec 2026 05:12:33" */
void sb_describe(const SbEntry *e, char *out, int cap);
int sb_clamp_keep(int keep);                       /* copies kept per file: 3..100 */
uint64_t sb_hash(const void *data, uint64_t n, uint64_t h);   /* FNV-1a 64; start with SB_HASH_START */
#define SB_HASH_START 0xCBF29CE484222325ull

#endif
