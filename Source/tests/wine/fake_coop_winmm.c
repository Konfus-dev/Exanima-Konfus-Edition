/* Stand-in for a chained winmm.dll (the co-op mod's, renamed winmm-coop.dll): one export with a value we can see. */
#include <windows.h>
__declspec(dllexport) DWORD WINAPI timeGetTime(void) { return 0xC0FFEE; }
