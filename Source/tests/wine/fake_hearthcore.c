/* Stand-in for HearthLoader\HearthCore.dll: counts HearthStart calls. */
#include <windows.h>
static int g_starts;
__declspec(dllexport) int HearthStart(const wchar_t *gameDir) { (void)gameDir; return ++g_starts; }
__declspec(dllexport) int fake_starts(void) { return g_starts; }
