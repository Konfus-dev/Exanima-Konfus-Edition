/* Unit tests for mods/FemaleDerrin/derrin.c (host build). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../mods/FemaleDerrin/derrin.h"

static int g_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __func__, __LINE__, #c); g_fail++; } } while (0)

static uint8_t g_rec[1200]; static size_t g_len;

static void load(void)
{
    FILE *f = fopen(FIXTURE, "rb");
    if (!f) { printf("cannot open %s\n", FIXTURE); exit(2); }
    g_len = fread(g_rec, 1, sizeof g_rec, f); fclose(f);
}

/* everything except the two fields must be unchanged */
static int others_same(const uint8_t *a, const uint8_t *b, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (i >= 0x48 && i < 0x4C) continue;
        if (i == 0x5C) continue;
        if (a[i] != b[i]) return 0;
    }
    return 1;
}

static void test_patch_whole_record(void)
{
    uint8_t b[1200]; memcpy(b, g_rec, g_len);
    FdStream s; fd_stream_reset(&s);
    CHECK(fd_patch_read(&s, b, g_len) == 1);
    CHECK(memcmp(b + 0x48, "HF02", 4) == 0);
    CHECK(b[0x5C] == 1);
    CHECK(s.haveOrig && memcmp(s.origBody, "vi04", 4) == 0 && s.origSex == 0);
    CHECK(others_same(b, g_rec, g_len));
}

static void test_patch_split(void)
{
    for (size_t cut = 1; cut <= 0x60; cut++) {
        uint8_t b[1200]; memcpy(b, g_rec, g_len);
        FdStream s; fd_stream_reset(&s);
        int n = fd_patch_read(&s, b, cut) + fd_patch_read(&s, b + cut, g_len - cut);
        if (n != 1 || memcmp(b + 0x48, "HF02", 4) || b[0x5C] != 1 || !others_same(b, g_rec, g_len)) {
            printf("FAIL test_patch_split at cut %zu (n=%d)\n", cut, n); g_fail++; return;
        }
    }
}

static void test_no_magic(void)
{
    uint8_t b[1200]; memcpy(b, g_rec, g_len); memset(b, 0, 4);
    uint8_t c[1200]; memcpy(c, b, g_len);
    FdStream s; fd_stream_reset(&s);
    CHECK(fd_patch_read(&s, b, g_len) == 0);
    CHECK(memcmp(b, c, g_len) == 0);
}

static void test_already_female(void)
{
    uint8_t b[1200]; memcpy(b, g_rec, g_len); memcpy(b + 0x48, "HF01", 4);
    uint8_t c[1200]; memcpy(c, b, g_len);
    FdStream s; fd_stream_reset(&s);
    CHECK(fd_patch_read(&s, b, g_len) == 0);
    CHECK(memcmp(b, c, g_len) == 0);
}

static void test_restore(void)
{
    uint8_t b[1200]; memcpy(b, g_rec, g_len);
    FdStream r; fd_stream_reset(&r);
    fd_patch_read(&r, b, g_len);
    FdStream w; fd_stream_reset(&w);
    CHECK(fd_restore_write(&w, &r, b, g_len) == 1);
    CHECK(memcmp(b, g_rec, g_len) == 0);
}

/* The game may write the record in pieces, each from its own buffer: what reaches the
 * "file" (the pieces in order, plus the fix-ups the stream asks for afterwards) must be
 * exactly the original. */
static void test_restore_split(void)
{
    for (size_t cut = 1; cut <= 0x60; cut++) {
        uint8_t patched[1200]; memcpy(patched, g_rec, g_len);
        FdStream r; fd_stream_reset(&r); fd_patch_read(&r, patched, g_len);
        uint8_t file[1200], a[1200], b[1200];
        memcpy(a, patched, cut); memcpy(b, patched + cut, g_len - cut);    /* separate buffers */
        FdStream w; fd_stream_reset(&w);
        int n = fd_restore_write(&w, &r, a, cut);
        memcpy(file, a, cut); for (int k = 0; k < w.nFix; k++) file[cut - w.fix[k].back] = w.fix[k].val;
        n += fd_restore_write(&w, &r, b, g_len - cut);
        memcpy(file + cut, b, g_len - cut); for (int k = 0; k < w.nFix; k++) file[cut - w.fix[k].back] = w.fix[k].val;
        if (n != 1 || memcmp(file, g_rec, g_len)) { printf("FAIL test_restore_split at cut %zu (n=%d)\n", cut, n); g_fail++; return; }
    }
}

/* the game writes its own name for the body it now has (vi02, not HF02): a save we
 * changed is still put back to exactly what it was */
static void test_restore_game_renamed_body(void)
{
    uint8_t b[1200]; memcpy(b, g_rec, g_len);
    FdStream r; fd_stream_reset(&r); CHECK(fd_patch_read(&r, b, g_len) == 1);
    memcpy(b + 0x48, "vi02", 4); b[0x5C] = 1;          /* what Exanima saved */
    FdStream w; fd_stream_reset(&w);
    CHECK(fd_restore_write(&w, &r, b, g_len) == 1);
    CHECK(memcmp(b, g_rec, g_len) == 0);
}

/* nothing was changed on read (no originals): a female Derrin is written as she is */
static void test_restore_without_originals(void)
{
    uint8_t b[1200]; memcpy(b, g_rec, g_len); memcpy(b + 0x48, "HF01", 4); b[0x5C] = 1;
    uint8_t c[1200]; memcpy(c, b, g_len);
    FdStream none; fd_stream_reset(&none);
    FdStream w; fd_stream_reset(&w);
    CHECK(fd_restore_write(&w, &none, b, g_len) == 0);
    CHECK(fd_restore_write(&w, NULL, b, g_len) == 0);
    CHECK(memcmp(b, c, g_len) == 0);
}

/* a save that already had a female Derrin (another mod, an edited save) stays female */
static void test_already_female_roundtrip(void)
{
    uint8_t b[1200]; memcpy(b, g_rec, g_len); memcpy(b + 0x48, "HF01", 4); b[0x5C] = 1;
    uint8_t c[1200]; memcpy(c, b, g_len);
    FdStream r; fd_stream_reset(&r);
    CHECK(fd_patch_read(&r, b, g_len) == 0);
    FdStream w; fd_stream_reset(&w);
    CHECK(fd_restore_write(&w, &r, b, g_len) == 0);
    CHECK(memcmp(b, c, g_len) == 0);
}

static void test_restore_leaves_male_alone(void)
{
    uint8_t b[1200]; memcpy(b, g_rec, g_len);
    FdStream none; fd_stream_reset(&none);
    FdStream w; fd_stream_reset(&w);
    CHECK(fd_restore_write(&w, &none, b, g_len) == 0);
    CHECK(memcmp(b, g_rec, g_len) == 0);
}

/* split across two buffers that are not next to each other in memory: never half-change */
static void test_split_not_contiguous(void)
{
    for (size_t cut = 0x49; cut <= 0x5C; cut++) {
        uint8_t a[1200], b[1200]; memcpy(a, g_rec, cut); memcpy(b, g_rec + cut, g_len - cut);
        FdStream s; fd_stream_reset(&s);
        int n = fd_patch_read(&s, a, cut) + fd_patch_read(&s, b, g_len - cut);
        if (n != 0 || memcmp(a, g_rec, cut) || memcmp(b, g_rec + cut, g_len - cut)) {
            printf("FAIL test_split_not_contiguous at cut %zu (n=%d)\n", cut, n); g_fail++; return;
        }
    }
}

int main(void)
{
    load();
    test_patch_whole_record(); test_patch_split(); test_no_magic(); test_already_female();
    test_restore(); test_restore_split(); test_restore_game_renamed_body(); test_restore_without_originals(); test_already_female_roundtrip(); test_restore_leaves_male_alone();
    test_split_not_contiguous();
    printf("test_derrin: %s\n", g_fail ? "FAILED" : "all passed");
    return g_fail != 0;
}
