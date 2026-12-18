/*
 * Better Controls - drawing on the game's frame (reticle, controls bar).
 * Runs in the frame hook on the window thread with the game's GL context current,
 * before Hearth's own swap hook (so Hearth's menu and messages stay on top).
 * Like Hearth's overlay: OpenGL 3.2 core, every piece of state touched is saved
 * first and restored after.
 */
#include <math.h>
#include <stddef.h>
#include <string.h>
#include <windows.h>
#include "overlay.h"
#include "bar.h"
#include "config.h"
#include "game.h"
#include "input.h"
#include "hand.h"

typedef unsigned int GLenum, GLuint; typedef int GLint, GLsizei; typedef char GLchar;
typedef float GLfloat; typedef unsigned char GLboolean; typedef ptrdiff_t GLsizeiptr;
#define GL_TRIANGLES 0x0004
#define GL_SRC_ALPHA 0x0302
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_ONE 1
#define GL_CULL_FACE 0x0B44
#define GL_DEPTH_TEST 0x0B71
#define GL_STENCIL_TEST 0x0B90
#define GL_VIEWPORT 0x0BA2
#define GL_BLEND 0x0BE2
#define GL_SCISSOR_BOX 0x0C10
#define GL_SCISSOR_TEST 0x0C11
#define GL_COLOR_WRITEMASK 0x0C23
#define GL_TEXTURE_2D 0x0DE1
#define GL_UNSIGNED_BYTE 0x1401
#define GL_FLOAT 0x1406
#define GL_RGBA 0x1908
#define GL_LINEAR 0x2601
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_FUNC_ADD 0x8006
#define GL_BLEND_EQUATION_RGB 0x8009
#define GL_TEXTURE_BINDING_2D 0x8069
#define GL_BLEND_DST_RGB 0x80C8
#define GL_BLEND_SRC_RGB 0x80C9
#define GL_BLEND_DST_ALPHA 0x80CA
#define GL_BLEND_SRC_ALPHA 0x80CB
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_RGBA8 0x8058
#define GL_UNPACK_ROW_LENGTH 0x0CF2
#define GL_UNPACK_ALIGNMENT 0x0CF5
#define GL_TEXTURE0 0x84C0
#define GL_ACTIVE_TEXTURE 0x84E0
#define GL_VERTEX_ARRAY_BINDING 0x85B5
#define GL_BLEND_EQUATION_ALPHA 0x883D
#define GL_ARRAY_BUFFER 0x8892
#define GL_ARRAY_BUFFER_BINDING 0x8894
#define GL_STREAM_DRAW 0x88E0
#define GL_PIXEL_UNPACK_BUFFER 0x88EC
#define GL_PIXEL_UNPACK_BUFFER_BINDING 0x88EF
#define GL_SAMPLER_BINDING 0x8919
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_VERTEX_SHADER 0x8B31
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_CURRENT_PROGRAM 0x8B8D
#define GL_DRAW_FRAMEBUFFER_BINDING 0x8CA6
#define GL_DRAW_FRAMEBUFFER 0x8CA9
#define GL_FRAMEBUFFER_SRGB 0x8DB9

#define GLF(ret, name, args) typedef ret (WINAPI *PFN_##name) args; static PFN_##name p_##name;
GLF(void, glEnable, (GLenum)) GLF(void, glDisable, (GLenum)) GLF(GLboolean, glIsEnabled, (GLenum))
GLF(void, glGetIntegerv, (GLenum, GLint *)) GLF(void, glGetBooleanv, (GLenum, GLboolean *))
GLF(void, glViewport, (GLint, GLint, GLsizei, GLsizei)) GLF(void, glScissor, (GLint, GLint, GLsizei, GLsizei))
GLF(void, glColorMask, (GLboolean, GLboolean, GLboolean, GLboolean))
GLF(void, glGenTextures, (GLsizei, GLuint *)) GLF(void, glBindTexture, (GLenum, GLuint))
GLF(void, glTexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *))
GLF(void, glTexParameteri, (GLenum, GLenum, GLint)) GLF(void, glPixelStorei, (GLenum, GLint))
GLF(void, glDrawArrays, (GLenum, GLint, GLsizei))
GLF(void, glBlendFuncSeparate, (GLenum, GLenum, GLenum, GLenum)) GLF(void, glBlendEquationSeparate, (GLenum, GLenum))
GLF(GLuint, glCreateShader, (GLenum)) GLF(void, glShaderSource, (GLuint, GLsizei, const GLchar *const *, const GLint *))
GLF(void, glCompileShader, (GLuint)) GLF(void, glGetShaderiv, (GLuint, GLenum, GLint *))
GLF(GLuint, glCreateProgram, (void)) GLF(void, glAttachShader, (GLuint, GLuint)) GLF(void, glLinkProgram, (GLuint))
GLF(void, glGetProgramiv, (GLuint, GLenum, GLint *)) GLF(void, glUseProgram, (GLuint))
GLF(void, glBindAttribLocation, (GLuint, GLuint, const GLchar *)) GLF(void, glBindFragDataLocation, (GLuint, GLuint, const GLchar *))
GLF(GLint, glGetUniformLocation, (GLuint, const GLchar *)) GLF(void, glUniform2f, (GLint, GLfloat, GLfloat)) GLF(void, glUniform1i, (GLint, GLint))
GLF(void, glGenVertexArrays, (GLsizei, GLuint *)) GLF(void, glBindVertexArray, (GLuint))
GLF(void, glGenBuffers, (GLsizei, GLuint *)) GLF(void, glBindBuffer, (GLenum, GLuint))
GLF(void, glBufferData, (GLenum, GLsizeiptr, const void *, GLenum))
GLF(void, glVertexAttribPointer, (GLuint, GLint, GLenum, GLboolean, GLsizei, const void *)) GLF(void, glEnableVertexAttribArray, (GLuint))
GLF(void, glActiveTexture, (GLenum)) GLF(void, glBindFramebuffer, (GLenum, GLuint)) GLF(void, glBindSampler, (GLuint, GLuint))

static int load_gl(void)
{
    HMODULE gl = GetModuleHandleW(L"opengl32.dll");
    if (!gl) return 0;
    typedef PROC (WINAPI *GetProc)(LPCSTR);
    GetProc wglGet = (GetProc)(void *)GetProcAddress(gl, "wglGetProcAddress");
#define LOAD(name) do { void *f = wglGet ? (void *)wglGet(#name) : NULL; \
        if (!f || f == (void *)1 || f == (void *)2 || f == (void *)3 || f == (void *)-1) f = (void *)GetProcAddress(gl, #name); \
        p_##name = (PFN_##name)f; } while (0)
    LOAD(glEnable); LOAD(glDisable); LOAD(glIsEnabled); LOAD(glGetIntegerv); LOAD(glGetBooleanv); LOAD(glViewport); LOAD(glScissor);
    LOAD(glColorMask); LOAD(glGenTextures); LOAD(glBindTexture); LOAD(glTexImage2D); LOAD(glTexParameteri); LOAD(glPixelStorei);
    LOAD(glDrawArrays); LOAD(glBlendFuncSeparate); LOAD(glBlendEquationSeparate);
    LOAD(glCreateShader); LOAD(glShaderSource); LOAD(glCompileShader); LOAD(glGetShaderiv); LOAD(glCreateProgram); LOAD(glAttachShader);
    LOAD(glLinkProgram); LOAD(glGetProgramiv); LOAD(glUseProgram); LOAD(glBindAttribLocation); LOAD(glBindFragDataLocation);
    LOAD(glGetUniformLocation); LOAD(glUniform2f); LOAD(glUniform1i); LOAD(glGenVertexArrays); LOAD(glBindVertexArray);
    LOAD(glGenBuffers); LOAD(glBindBuffer); LOAD(glBufferData); LOAD(glVertexAttribPointer); LOAD(glEnableVertexAttribArray);
    LOAD(glActiveTexture); LOAD(glBindFramebuffer); LOAD(glBindSampler);
#undef LOAD
    return p_glEnable && p_glGetIntegerv && p_glGetBooleanv && p_glIsEnabled && p_glTexImage2D && p_glDrawArrays &&
           p_glCreateShader && p_glCreateProgram && p_glUseProgram && p_glGenVertexArrays && p_glBindVertexArray &&
           p_glGenBuffers && p_glBufferData && p_glVertexAttribPointer && p_glActiveTexture && p_glBlendFuncSeparate &&
           p_glBindFramebuffer && p_glGetUniformLocation && p_glViewport && p_glScissor && p_glColorMask &&
           p_glPixelStorei && p_glTexParameteri && p_glGenTextures && p_glBindTexture;
}

/* ---- batch of coloured / textured triangles ---- */
typedef struct { float x, y, u, v, r, g, b, a; } Vtx;
#define MAXV 6144
static Vtx g_v[MAXV];
static int g_vn, g_texFrom = -1;   /* vertices from g_texFrom on use the text texture */
static GLuint g_prog, g_vao, g_vbo, g_tex;
static GLint g_uScreen, g_uMode;
static int g_resOk, g_failed;
static HGLRC g_ctx;

static const char *k_vs =
    "#version 150\n"
    "in vec2 aPos; in vec2 aUV; in vec4 aCol; uniform vec2 uScreen; out vec2 vUV; out vec4 vCol;\n"
    "void main(){ vUV=aUV; vCol=aCol; gl_Position=vec4(aPos.x/uScreen.x*2.0-1.0, 1.0-aPos.y/uScreen.y*2.0, 0.0, 1.0); }\n";
static const char *k_fs =
    "#version 150\n"
    "in vec2 vUV; in vec4 vCol; uniform sampler2D uTex; uniform int uMode; out vec4 oCol;\n"
    "void main(){ oCol = uMode==1 ? texture(uTex,vUV)*vCol : vCol; }\n";

static GLuint compile(GLenum type, const char *src)
{
    GLuint s = p_glCreateShader(type);
    p_glShaderSource(s, 1, &src, NULL);
    p_glCompileShader(s);
    GLint ok = 0; p_glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    return ok ? s : 0;
}

static int make_resources(void)
{
    GLuint vs = compile(GL_VERTEX_SHADER, k_vs), fs = compile(GL_FRAGMENT_SHADER, k_fs);
    if (!vs || !fs) return 0;
    g_prog = p_glCreateProgram();
    p_glAttachShader(g_prog, vs); p_glAttachShader(g_prog, fs);
    p_glBindAttribLocation(g_prog, 0, "aPos"); p_glBindAttribLocation(g_prog, 1, "aUV"); p_glBindAttribLocation(g_prog, 2, "aCol");
    if (p_glBindFragDataLocation) p_glBindFragDataLocation(g_prog, 0, "oCol");
    p_glLinkProgram(g_prog);
    GLint ok = 0; p_glGetProgramiv(g_prog, GL_LINK_STATUS, &ok);
    if (!ok) return 0;
    g_uScreen = p_glGetUniformLocation(g_prog, "uScreen");
    g_uMode = p_glGetUniformLocation(g_prog, "uMode");
    p_glGenVertexArrays(1, &g_vao);
    p_glGenBuffers(1, &g_vbo);
    p_glBindVertexArray(g_vao);
    p_glBindBuffer(GL_ARRAY_BUFFER, g_vbo);
    p_glEnableVertexAttribArray(0); p_glEnableVertexAttribArray(1); p_glEnableVertexAttribArray(2);
    p_glVertexAttribPointer(0, 2, GL_FLOAT, 0, sizeof(Vtx), (void *)0);
    p_glVertexAttribPointer(1, 2, GL_FLOAT, 0, sizeof(Vtx), (void *)8);
    p_glVertexAttribPointer(2, 4, GL_FLOAT, 0, sizeof(Vtx), (void *)16);
    p_glGenTextures(1, &g_tex);
    return 1;
}

static void vtx(float x, float y, float u, float v, const float c[4])
{
    if (g_vn >= MAXV) return;
    Vtx *p = &g_v[g_vn++];
    p->x = x; p->y = y; p->u = u; p->v = v; p->r = c[0]; p->g = c[1]; p->b = c[2]; p->a = c[3];
}

void gc_ov_quad(float x0, float y0, float x1, float y1, const float c[4])
{
    vtx(x0, y0, 0, 0, c); vtx(x1, y0, 0, 0, c); vtx(x1, y1, 0, 0, c);
    vtx(x0, y0, 0, 0, c); vtx(x1, y1, 0, 0, c); vtx(x0, y1, 0, 0, c);
}

void gc_ov_ring(float cx, float cy, float r, float w, const float c[4])
{
    const int N = 32;
    for (int i = 0; i < N; i++) {
        float a0 = 6.2831853f * i / N, a1 = 6.2831853f * (i + 1) / N;
        float ri = r - w / 2, ro = r + w / 2;
        float x0 = cosf(a0), y0 = sinf(a0), x1 = cosf(a1), y1 = sinf(a1);
        vtx(cx + x0 * ri, cy + y0 * ri, 0, 0, c); vtx(cx + x0 * ro, cy + y0 * ro, 0, 0, c); vtx(cx + x1 * ro, cy + y1 * ro, 0, 0, c);
        vtx(cx + x0 * ri, cy + y0 * ri, 0, 0, c); vtx(cx + x1 * ro, cy + y1 * ro, 0, 0, c); vtx(cx + x1 * ri, cy + y1 * ri, 0, 0, c);
    }
}

/* the text texture (one picture, uploaded when it changes) */
void gc_ov_text_texture(const uint32_t *rgba, int w, int h)
{
    p_glBindTexture(GL_TEXTURE_2D, g_tex);
    p_glPixelStorei(GL_UNPACK_ALIGNMENT, 4); p_glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}
void gc_ov_text_quad(float x0, float y0, float x1, float y1)
{
    static const float white[4] = { 1, 1, 1, 1 };
    g_texFrom = g_vn;
    vtx(x0, y0, 0, 0, white); vtx(x1, y0, 1, 0, white); vtx(x1, y1, 1, 1, white);
    vtx(x0, y0, 0, 0, white); vtx(x1, y1, 1, 1, white); vtx(x0, y1, 0, 1, white);
}

/* filled by the bar (Task 9); called inside the GL frame with the window size */
void (*gc_ov_bar)(float W, float H, float s);

static void tri(float x0, float y0, float x1, float y1, float x2, float y2, const float c[4])
{
    vtx(x0, y0, 0, 0, c); vtx(x1, y1, 0, 0, c); vtx(x2, y2, 0, 0, c);
}

static void draw_pointer(const GcFrameView *v, float s)
{
    static const float shade[4] = { 0, 0, 0, 0.85f }, white[4] = { 1, 1, 1, 1 };
    float x = v->px, y = v->py, o = 2.0f * s;
    tri(x - o, y - 2 * o, x - o, y + 22 * s + o, x + 16 * s + 2 * o, y + 16 * s + o, shade);   /* outline */
    tri(x, y, x, y + 22 * s, x + 16 * s, y + 16 * s, white);
}

static void draw_lock(const GcFrameView *v, float s)
{
    static const float shade[4] = { 0, 0, 0, 0.6f }, red[4] = { 0.95f, 0.2f, 0.15f, 1 };
    float x = (float)v->lx, y = (float)v->ly, r = 9 * s, o = 2 * s;
    tri(x - r - o, y, x, y - r - o, x + r + o, y, shade); tri(x - r - o, y, x + r + o, y, x, y + r + o, shade);
    tri(x - r, y, x, y - r, x + r, y, red); tri(x - r, y, x + r, y, x, y + r, red);   /* a red diamond over its head */
}

/* "you can use this": hand and reticle share one gold (hand.h) */
static void use_colour(float c[4], uint32_t argb)
{
    c[0] = ((argb >> 16) & 0xFF) / 255.0f; c[1] = ((argb >> 8) & 0xFF) / 255.0f; c[2] = (argb & 0xFF) / 255.0f; c[3] = (argb >> 24) / 255.0f;
}

/* the hand (hand.h): its picture as a texture with smaller copies (mipmaps, made here: 2x2 averages
   weighted by alpha), so it stays smooth at any size; drawn last, in its own call */
static GLuint g_handTex;
static int g_handFrom = -1;
static void hand_texture(void)
{
    int w, h, hx, hy; const uint32_t *src = gc_hand_image(&w, &h, &hx, &hy);
    static uint32_t a[128 * 128], b[128 * 128];
    if (w > 128 || h > 128) return;
    p_glGenTextures(1, &g_handTex);
    p_glBindTexture(GL_TEXTURE_2D, g_handTex);
    p_glPixelStorei(GL_UNPACK_ALIGNMENT, 4); p_glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    for (int i = 0; i < w * h; i++) {                   /* ARGB -> RGBA bytes */
        uint32_t p = src[i];
        a[i] = ((p >> 16) & 0xFF) | (p & 0xFF00) | ((p & 0xFF) << 16) | (p & 0xFF000000u);
    }
    int level = 0;
    for (;;) {
        p_glTexImage2D(GL_TEXTURE_2D, level, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, a);
        if (w == 1 && h == 1) break;
        int nw = w > 1 ? w / 2 : 1, nh = h > 1 ? h / 2 : 1;
        for (int y = 0; y < nh; y++)
            for (int x = 0; x < nw; x++) {
                float s[4] = { 0 }, al = 0;
                for (int dy = 0; dy < 2; dy++)
                    for (int dx = 0; dx < 2; dx++) {
                        int sx = x * 2 + dx < w ? x * 2 + dx : w - 1, sy = y * 2 + dy < h ? y * 2 + dy : h - 1;
                        uint32_t p = a[sy * w + sx]; float pa = (float)(p >> 24);
                        for (int c = 0; c < 3; c++) s[c] += pa * (float)((p >> (8 * c)) & 0xFF);
                        al += pa;
                    }
                uint32_t o = (uint32_t)(al / 4 + 0.5f) << 24;
                if (al > 0) for (int c = 0; c < 3; c++) o |= (uint32_t)(s[c] / al + 0.5f) << (8 * c);
                b[y * nw + x] = o;
            }
        w = nw; h = nh; level++;
        for (int i = 0; i < w * h; i++) a[i] = b[i];
    }
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, 0x2703 /* GL_LINEAR_MIPMAP_LINEAR */);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

static void draw_hand(const GcFrameView *v, float s)
{
    static const float white[4] = { 1, 1, 1, 1 };
    int w, h, hx, hy; gc_hand_image(&w, &h, &hx, &hy);
    float k = GC_HAND_HEIGHT * s / (float)h, x0 = v->hx - hx * k, y0 = v->hy - hy * k, x1 = x0 + w * k, y1 = y0 + h * k;
    g_handFrom = g_vn;
    vtx(x0, y0, 0, 0, white); vtx(x1, y0, 1, 0, white); vtx(x1, y1, 1, 1, white);
    vtx(x0, y0, 0, 0, white); vtx(x1, y1, 1, 1, white); vtx(x0, y1, 0, 1, white);
}

static void draw_reticle(const GcFrameView *v, float s)
{
    if (!v->reticle || !g_gcCfg.reticle) return;
    float x = (float)v->rx, y = (float)v->ry;
    static const float shade[4] = { 0, 0, 0, 0.45f }, white[4] = { 1, 1, 1, 0.9f };
    float gold[4]; use_colour(gold, GC_HAND_FILL);
    const float *c = v->canUse ? gold : white;
    float r = (v->canUse ? 15.0f : 11.0f) * s;
    gc_ov_ring(x, y, r, 4.5f * s, shade);
    gc_ov_ring(x, y, r, 2.0f * s, c);
    gc_ov_quad(x - 1.5f * s, y - 1.5f * s, x + 1.5f * s, y + 1.5f * s, c);
}

void gc_overlay_draw(void)
{
    const GcFrameView *v = gc_input_view();
    int wantReticle = v->reticle && v->reticleShown && g_gcCfg.reticle, wantBar = gc_ov_bar && g_gcCfg.bar && v->source == GC_SRC_PAD, wantPtr = v->pointer, wantLock = v->lock,
        wantHand = v->hand && !g_failed && !v->hearthMenu;
    if (g_failed || !v->active || v->hearthMenu) wantReticle = wantBar = wantPtr = 0;
    if (g_failed || v->hearthMenu) wantLock = 0;
    if (wantLock) wantReticle = 0;                       /* the marker stands in for the reticle */
    if (!wantBar) gc_bar_hidden();
    if (!wantReticle && !wantBar && !wantPtr && !wantLock && !wantHand) return;
    HWND w = gc_game_hwnd();
    RECT rc;
    if (!w || !GetClientRect(w, &rc) || rc.right < 64 || rc.bottom < 64) return;
    float W = (float)rc.right, H = (float)rc.bottom, s = H / 1080.0f;
    if (s < 0.7f) s = 0.7f;
    if (s > 2.2f) s = 2.2f;

    static HGLRC (WINAPI *getCtx)(void);
    if (!getCtx) { HMODULE gl = GetModuleHandleW(L"opengl32.dll"); if (gl) getCtx = (HGLRC (WINAPI *)(void))(void *)GetProcAddress(gl, "wglGetCurrentContext"); }
    HGLRC ctx = getCtx ? getCtx() : NULL;
    if (!ctx) return;
    if (ctx != g_ctx) { g_ctx = ctx; g_resOk = 0; g_handTex = 0; gc_ov_context_lost(); }
    if (!p_glGetIntegerv && !load_gl()) { g_failed = 1; return; }

    /* save the game's state */
    GLint prog, vao, abuf, atex, tex2d, samp = 0, fbo, vp[4], sc[4], bsr, bdr, bsa, bda, beqr, beqa, unpackBuf, unpackAlign, unpackRow;
    GLboolean cmask[4];
    p_glGetIntegerv(GL_CURRENT_PROGRAM, &prog); p_glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao); p_glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &abuf);
    p_glGetIntegerv(GL_ACTIVE_TEXTURE, &atex);
    p_glActiveTexture(GL_TEXTURE0);
    p_glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex2d);
    if (p_glBindSampler) p_glGetIntegerv(GL_SAMPLER_BINDING, &samp);
    p_glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fbo); p_glGetIntegerv(GL_VIEWPORT, vp); p_glGetIntegerv(GL_SCISSOR_BOX, sc);
    p_glGetIntegerv(GL_BLEND_SRC_RGB, &bsr); p_glGetIntegerv(GL_BLEND_DST_RGB, &bdr); p_glGetIntegerv(GL_BLEND_SRC_ALPHA, &bsa); p_glGetIntegerv(GL_BLEND_DST_ALPHA, &bda);
    p_glGetIntegerv(GL_BLEND_EQUATION_RGB, &beqr); p_glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &beqa);
    p_glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &unpackBuf); p_glGetIntegerv(GL_UNPACK_ALIGNMENT, &unpackAlign); p_glGetIntegerv(GL_UNPACK_ROW_LENGTH, &unpackRow);
    p_glGetBooleanv(GL_COLOR_WRITEMASK, cmask);
    GLboolean eBlend = p_glIsEnabled(GL_BLEND), eDepth = p_glIsEnabled(GL_DEPTH_TEST), eCull = p_glIsEnabled(GL_CULL_FACE),
              eScis = p_glIsEnabled(GL_SCISSOR_TEST), eSten = p_glIsEnabled(GL_STENCIL_TEST), eSrgb = p_glIsEnabled(GL_FRAMEBUFFER_SRGB);

    if (!g_resOk) { if (make_resources()) g_resOk = 1; else g_failed = 1; }
    if (g_resOk) {
        p_glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        p_glViewport(0, 0, (GLsizei)W, (GLsizei)H);
        p_glDisable(GL_DEPTH_TEST); p_glDisable(GL_CULL_FACE); p_glDisable(GL_SCISSOR_TEST); p_glDisable(GL_STENCIL_TEST); p_glDisable(GL_FRAMEBUFFER_SRGB);
        p_glEnable(GL_BLEND);
        if (p_glBlendEquationSeparate) p_glBlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
        p_glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        p_glColorMask(1, 1, 1, 1);
        p_glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
        if (p_glBindSampler) p_glBindSampler(0, 0);

        g_vn = 0; g_texFrom = -1; g_handFrom = -1;
        if (wantBar) gc_ov_bar(W, H, s);
        int solidFrom = g_vn;
        if (wantReticle) draw_reticle(v, s);
        if (wantPtr) draw_pointer(v, s);
        if (wantLock) draw_lock(v, s);
        int solidTo = g_vn;
        if (wantHand) { if (!g_handTex) hand_texture(); if (g_handTex) draw_hand(v, s); }

        p_glUseProgram(g_prog);
        p_glUniform2f(g_uScreen, W, H);
        p_glBindVertexArray(g_vao);
        p_glBindBuffer(GL_ARRAY_BUFFER, g_vbo);
        p_glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(g_vn * sizeof(Vtx)), g_v, GL_STREAM_DRAW);
        p_glBindTexture(GL_TEXTURE_2D, g_tex);
        /* bar: background (solid), text (texture, 6 vertices from g_texFrom); then the reticle (solid) */
        int tf = g_texFrom >= 0 && g_texFrom < solidFrom ? g_texFrom : solidFrom;
        if (tf > 0) { p_glUniform1i(g_uMode, 0); p_glDrawArrays(GL_TRIANGLES, 0, tf); }
        if (tf < solidFrom) { p_glUniform1i(g_uMode, 1); p_glDrawArrays(GL_TRIANGLES, tf, solidFrom - tf); }
        if (solidTo > solidFrom) { p_glUniform1i(g_uMode, 0); p_glDrawArrays(GL_TRIANGLES, solidFrom, solidTo - solidFrom); }
        if (g_handFrom >= 0) { p_glBindTexture(GL_TEXTURE_2D, g_handTex); p_glUniform1i(g_uMode, 1); p_glDrawArrays(GL_TRIANGLES, g_handFrom, 6); }
    }

    /* restore the game's state */
    p_glBindVertexArray((GLuint)vao); p_glBindBuffer(GL_ARRAY_BUFFER, (GLuint)abuf); p_glUseProgram((GLuint)prog);
    p_glBindTexture(GL_TEXTURE_2D, (GLuint)tex2d);
    if (p_glBindSampler) p_glBindSampler(0, (GLuint)samp);
    p_glActiveTexture((GLenum)atex);
    p_glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)fbo);
    p_glViewport(vp[0], vp[1], vp[2], vp[3]); p_glScissor(sc[0], sc[1], sc[2], sc[3]);
    p_glBlendFuncSeparate((GLenum)bsr, (GLenum)bdr, (GLenum)bsa, (GLenum)bda);
    if (p_glBlendEquationSeparate) p_glBlendEquationSeparate((GLenum)beqr, (GLenum)beqa);
    p_glBindBuffer(GL_PIXEL_UNPACK_BUFFER, (GLuint)unpackBuf); p_glPixelStorei(GL_UNPACK_ALIGNMENT, unpackAlign); p_glPixelStorei(GL_UNPACK_ROW_LENGTH, unpackRow);
    p_glColorMask(cmask[0], cmask[1], cmask[2], cmask[3]);
    if (eBlend) p_glEnable(GL_BLEND); else p_glDisable(GL_BLEND);
    if (eDepth) p_glEnable(GL_DEPTH_TEST); else p_glDisable(GL_DEPTH_TEST);
    if (eCull) p_glEnable(GL_CULL_FACE); else p_glDisable(GL_CULL_FACE);
    if (eScis) p_glEnable(GL_SCISSOR_TEST); else p_glDisable(GL_SCISSOR_TEST);
    if (eSten) p_glEnable(GL_STENCIL_TEST); else p_glDisable(GL_STENCIL_TEST);
    if (eSrgb) p_glEnable(GL_FRAMEBUFFER_SRGB); else p_glDisable(GL_FRAMEBUFFER_SRGB);
}

void (*gc_ov_context_lost_hook)(void);
void gc_ov_context_lost(void) { if (gc_ov_context_lost_hook) gc_ov_context_lost_hook(); }

void gc_overlay_init(void) { gc_input_draw = gc_overlay_draw; }
