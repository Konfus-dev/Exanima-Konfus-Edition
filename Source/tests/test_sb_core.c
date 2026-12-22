#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../mods/SaveBackups/sbcore.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL %s:%d: %s\n", __func__, __LINE__, #c); fails++; } } while (0)

static void test_save_files(void)
{
    char stem[32]; int k = -1;
    CHECK(sb_save_file("Exanima001.rsg", stem, &k) && !strcmp(stem, "Exanima001") && k == SB_SAVE);
    CHECK(sb_save_file("Exanima012.RCP", stem, &k) && !strcmp(stem, "Exanima012") && k == SB_CHECKPOINT);
    CHECK(!sb_save_file("Exanima.ini", stem, &k));
    CHECK(!sb_save_file("Exanima.set", stem, &k));
    CHECK(!sb_save_file("Exanima001.rsg.tmp", stem, &k));
    CHECK(!sb_save_file("Other001.rsg", stem, &k));
    CHECK(!sb_save_file("Exanima.rsg", stem, &k));
    CHECK(!sb_save_file("Exanima0a1.rsg", stem, &k));
}

static void test_names_roundtrip(void)
{
    char n[40]; SbEntry e; memset(&e, 0, sizeof e);
    sb_make_name(2026, 12, 19, 5, 12, 33, 1, SB_SAVE, n);
    CHECK(!strcmp(n, "20261219-051233.rsg"));
    CHECK(sb_parse_name(n, &e) && !strcmp(e.stamp, "20261219-051233") && e.seq == 1 && e.kind == SB_SAVE);
    sb_make_name(2026, 1, 2, 3, 4, 5, 3, SB_CHECKPOINT, n);
    CHECK(!strcmp(n, "20260102-030405-3.rcp"));
    CHECK(sb_parse_name(n, &e) && e.seq == 3 && e.kind == SB_CHECKPOINT);
    CHECK(!sb_parse_name("20261219-051233.rsg.tmp", &e));
    CHECK(!sb_parse_name("2026121-0512330.rsg", &e));
    CHECK(!sb_parse_name("20261219-051233-1.rsg", &e));
    CHECK(!sb_parse_name("notes.txt", &e));
}

static void test_order(void)
{
    SbEntry v[4]; memset(v, 0, sizeof v);
    sb_parse_name("20261219-051233.rsg", &v[0]); strcpy(v[0].stem, "Exanima001");
    sb_parse_name("20261220-000001.rsg", &v[1]); strcpy(v[1].stem, "Exanima001");
    sb_parse_name("20261219-051233-2.rsg", &v[2]); strcpy(v[2].stem, "Exanima001");
    sb_parse_name("20251231-235959.rcp", &v[3]); strcpy(v[3].stem, "Exanima002");
    qsort(v, 4, sizeof v[0], sb_newer_first);
    CHECK(!strcmp(v[0].file, "20261220-000001.rsg"));
    CHECK(!strcmp(v[1].file, "20261219-051233-2.rsg"));
    CHECK(!strcmp(v[2].file, "20261219-051233.rsg"));
    CHECK(!strcmp(v[3].file, "20251231-235959.rcp"));
}

static void test_text(void)
{
    SbEntry e; memset(&e, 0, sizeof e);
    sb_parse_name("20261209-051233.rcp", &e); strcpy(e.stem, "Exanima001"); e.size = 1913241;
    char t[128];
    sb_row_text(&e, t, sizeof t);
    CHECK(strstr(t, "Slot 1") && strstr(t, "checkpoint") && strstr(t, " 9 Dec 2026") && strstr(t, "05:12:33") && strstr(t, "1.8 MB"));
    sb_describe(&e, t, sizeof t);
    CHECK(!strcmp(t, "Slot 1 checkpoint from 9 Dec 2026, 05:12:33"));
    CHECK(sb_slot("Exanima012") == 12 && sb_slot("Other") == 0);
}

static void test_misc(void)
{
    CHECK(sb_clamp_keep(0) == 3 && sb_clamp_keep(20) == 20 && sb_clamp_keep(500) == 100);
    CHECK(sb_hash("a", 1, SB_HASH_START) != sb_hash("b", 1, SB_HASH_START));
    CHECK(sb_hash("ab", 2, SB_HASH_START) == sb_hash("b", 1, sb_hash("a", 1, SB_HASH_START)));   /* in pieces = at once */
}

int main(void)
{
    test_save_files(); test_names_roundtrip(); test_order(); test_text(); test_misc();
    printf(fails ? "test_sb_core: FAILED\n" : "test_sb_core: all passed\n");
    return fails != 0;
}
