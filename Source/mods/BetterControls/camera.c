#include "camera.h"

int gc_camera_follow_off(int pad, int padActive, int hearthMenu, GcMode mode)
{
    if (hearthMenu) return 0;
    if (pad) return padActive && (mode == GC_EXPLORE || mode == GC_COMBAT);
    return mode == GC_COMBAT;
}
