/* Good Controller - the controls bar: the current mode's controller buttons and what they do.
 * The text is drawn with GDI into a picture when it changes, then shown as one textured strip. */
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "bar.h"
#include "bindings.h"
#include "config.h"
#include "hearth_sdk.h"
#include "input.h"
#include "overlay.h"

static HearthSetMessageTopFn g_msgTop;
static int g_lastTop = -1;
static wchar_t g_text[1024];      /* what the picture shows (key for re-drawing) */
static int g_picW, g_picH, g_dirty = 1;
static uint32_t *g_pic;

static void set_top(int px)
{
    if (px != g_lastTop && g_msgTop) g_msgTop(px);
    g_lastTop = px;
}

/* runs of text: button names gold, action names white */
typedef struct { wchar_t s[48]; int gold; } Run;

static int make_runs(GcMode mode, Run *r, int max)
{
    const char *lab[GC_NBTN];
    gc_bar_labels(gc_input_bindings(), mode, lab);
    int n = 0;
    for (int k = 0; k < GC_NBTN && n + 2 <= max; k++) {
        if (!lab[k]) continue;
        MultiByteToWideChar(CP_UTF8, 0, gc_button_label((GcButton)k), -1, r[n].s, 48); r[n].gold = 1; n++;
        MultiByteToWideChar(CP_UTF8, 0, lab[k], -1, r[n].s, 48); r[n].gold = 0; n++;
    }
    return n;
}

static void render(const Run *r, int n, int W, int H, float s)
{
    free(g_pic); g_pic = NULL;
    BITMAPINFO bi; memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    void *bits = NULL;
    HDC dc = CreateCompatibleDC(NULL);
    HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!dc || !bm || !bits) { if (bm) DeleteObject(bm); if (dc) DeleteDC(dc); return; }
    HGDIOBJ oldBm = SelectObject(dc, bm);
    memset(bits, 0, (size_t)W * H * 4);
    HFONT f = CreateFontW(-(int)(19 * s), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI");
    HGDIOBJ oldF = SelectObject(dc, f);
    SetBkMode(dc, TRANSPARENT);
    int gap = (int)(10 * s), pairGap = (int)(26 * s), total = 0;
    SIZE sz[64];
    for (int i = 0; i < n; i++) { GetTextExtentPoint32W(dc, r[i].s, (int)wcslen(r[i].s), &sz[i]); total += sz[i].cx + (i & 1 ? (i + 1 < n ? pairGap : 0) : gap); }
    int x = total < W ? (W - total) / 2 : (int)(8 * s);
    for (int i = 0; i < n; i++) {
        SetTextColor(dc, r[i].gold ? RGB(255, 210, 90) : RGB(240, 240, 240));
        TextOutW(dc, x, (H - sz[i].cy) / 2, r[i].s, (int)wcslen(r[i].s));
        x += sz[i].cx + (i & 1 ? pairGap : gap);
    }
    GdiFlush();
    g_pic = malloc((size_t)W * H * 4);
    if (g_pic) {
        const uint8_t *p = bits;
        for (int i = 0; i < W * H; i++, p += 4) {   /* BGRx on black -> RGBA, alpha from brightness */
            uint8_t b = p[0], g = p[1], rr = p[2], a = rr > g ? (rr > b ? rr : b) : (g > b ? g : b);
            uint32_t R = a ? rr * 255u / a : 0, G = a ? g * 255u / a : 0, B = a ? b * 255u / a : 0;
            g_pic[i] = R | G << 8 | B << 16 | (uint32_t)a << 24;
        }
        g_picW = W; g_picH = H; g_dirty = 1;
    }
    SelectObject(dc, oldF); DeleteObject(f);
    SelectObject(dc, oldBm); DeleteObject(bm); DeleteDC(dc);
}

static void draw_bar(float W, float H, float s)
{
    (void)H;
    const GcFrameView *v = gc_input_view();
    Run r[2 * GC_NBTN];
    int n = make_runs(v->mode, r, 2 * GC_NBTN);
    int barH = (int)(34 * s);
    if (!n) { set_top(0); return; }
    wchar_t key[1024]; int kl = 0;
    kl += _snwprintf(key + kl, 1023 - kl, L"%d|%d|%d|", (int)W, barH, (int)v->mode);
    for (int i = 0; i < n && kl < 1000; i++) kl += _snwprintf(key + kl, 1023 - kl, L"%ls|", r[i].s);
    key[1023] = 0;
    if (wcscmp(key, g_text) || !g_pic) { wcscpy(g_text, key); render(r, n, (int)W, barH, s); }
    if (!g_pic) return;
    if (g_dirty) { gc_ov_text_texture(g_pic, g_picW, g_picH); g_dirty = 0; }
    static const float bg[4] = { 0.04f, 0.04f, 0.05f, 0.62f };
    gc_ov_quad(0, 0, W, (float)barH, bg);
    gc_ov_text_quad(0, 0, (float)g_picW, (float)g_picH);
    set_top(barH);
}

static void context_lost(void) { g_dirty = 1; }

void gc_bar_init(void)
{
    HMODULE hc = GetModuleHandleW(L"HearthCore.dll");
    g_msgTop = hc ? (HearthSetMessageTopFn)(void *)GetProcAddress(hc, "HearthSetMessageTop") : NULL;
    gc_ov_bar = draw_bar;
    gc_ov_context_lost_hook = context_lost;
}

void gc_bar_hidden(void) { if (g_lastTop > 0) set_top(0); }
