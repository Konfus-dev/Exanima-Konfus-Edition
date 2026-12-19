/* Stand-in for the game's real OpenAL64.dll (OpenAL64-real.dll): two real names, results kept for the test. */
#include <windows.h>
static unsigned g_src, g_param; static float g_a, g_b, g_c;
__declspec(dllexport) void alSource3f(unsigned src, int param, float a, float b, float c) { g_src = src; g_param = (unsigned)param; g_a = a; g_b = b; g_c = c; }
__declspec(dllexport) int alGetError(void) { return 0xA001; }
__declspec(dllexport) float fake_result(void) { return (float)g_src * 1000.0f + (float)g_param + g_a + g_b * 10.0f + g_c * 100.0f; }
