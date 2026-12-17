/* Unit tests for mods/BloodGalore/settings_file.c (host build). */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../mods/BloodGalore/settings_file.h"

static int g_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __func__, __LINE__, #c); g_fail++; } } while (0)

static const char *k_shipped =
    "# Cruor settings (change in game with the numpad; this file is saved automatically)\n"
    "amount = 0.977\nforce = 0.958\nspread = 2.273\ndrop_size = 0.753\nsplat_size = 0.570\n"
    "gravity = 1.463\nstickiness = 0.175\ndrip_seconds = 15.000\ndarkness = 1.150\n"
    "drip_amount = 2.615\nhit_impact = 0.400\ncast_off = 0.750\ncast_off_string = 0.750\n";

static void test_parse_shipped(void)
{
    double v[CRUOR_NSET] = { 0 };
    CHECK(cruor_parse(k_shipped, v) == CRUOR_NSET);
    for (int i = 0; i < CRUOR_NSET; i++) CHECK(fabs(v[i] - g_cruorDefaults[i]) < 1e-9);
    CHECK(strcmp(g_cruorKeys[0], "amount") == 0 && strcmp(g_cruorKeys[12], "cast_off_string") == 0);
}

static void test_roundtrip(void)
{
    double v[CRUOR_NSET], w[CRUOR_NSET];
    for (int i = 0; i < CRUOR_NSET; i++) { v[i] = 0.1234 * (i + 1); w[i] = -1; }
    char buf[2048];
    size_t n = cruor_format(v, buf, sizeof buf);
    CHECK(n > 0 && n < sizeof buf);
    CHECK(strncmp(buf, "# Cruor settings", 16) == 0);
    CHECK(cruor_parse(buf, w) == CRUOR_NSET);
    for (int i = 0; i < CRUOR_NSET; i++) CHECK(fabs(w[i] - v[i]) < 0.0006);
}

static void test_partial(void)
{
    double v[CRUOR_NSET];
    for (int i = 0; i < CRUOR_NSET; i++) v[i] = 7;
    CHECK(cruor_parse("gravity = 2\n", v) == 1);
    CHECK(v[5] == 2);
    CHECK(v[0] == 7 && v[12] == 7);
}

static void test_crlf_and_garbage(void)
{
    double v[CRUOR_NSET] = { 0 };
    CHECK(cruor_parse("amount = 1.5\r\nnonsense line\r\nwhat = 3\r\nforce=0.25\r\n", v) == 2);
    CHECK(v[0] == 1.5 && v[1] == 0.25);
}

static void test_format_too_small(void)
{
    double v[CRUOR_NSET] = { 0 };
    char buf[16];
    CHECK(cruor_format(v, buf, sizeof buf) == 0);
}

int main(void)
{
    test_parse_shipped(); test_roundtrip(); test_partial(); test_crlf_and_garbage(); test_format_too_small();
    printf("test_settings_file: %s\n", g_fail ? "FAILED" : "all passed");
    return g_fail != 0;
}
