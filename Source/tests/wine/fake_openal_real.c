/* Stand-in for the game's real OpenAL64.dll (OpenAL64-real.dll): a few real names, results kept for the test.
   Between them they use every argument register (rcx, rdx, r8, r9, xmm0-xmm3) and the stack. */
#include <windows.h>
#include <stdio.h>
static unsigned g_src, g_param; static float g_a, g_b, g_c;
static int g_i[5]; static int g_lp; static float g_l[3]; static float g_sos;
__declspec(dllexport) void alSource3f(unsigned src, int param, float a, float b, float c) { g_src = src; g_param = (unsigned)param; g_a = a; g_b = b; g_c = c; }
__declspec(dllexport) void alSource3i(unsigned src, int param, int a, int b, int c) { g_i[0] = (int)src; g_i[1] = param; g_i[2] = a; g_i[3] = b; g_i[4] = c; }
__declspec(dllexport) void alListener3f(int param, float a, float b, float c) { g_lp = param; g_l[0] = a; g_l[1] = b; g_l[2] = c; }
__declspec(dllexport) void alSpeedOfSound(float v) { g_sos = v; }
__declspec(dllexport) int alGetError(void) { return 0xA001; }
__declspec(dllexport) float fake_result(void) { return (float)g_src * 1000.0f + (float)g_param + g_a + g_b * 10.0f + g_c * 100.0f; }
__declspec(dllexport) void fake_others(char *out, int n)
{
    _snprintf(out, n, "i=%d,%d,%d,%d,%d l=%d,%.1f,%.1f,%.1f sos=%.1f", g_i[0], g_i[1], g_i[2], g_i[3], g_i[4], g_lp, g_l[0], g_l[1], g_l[2], g_sos);
    out[n - 1] = 0;
}
