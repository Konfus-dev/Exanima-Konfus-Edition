/* keys.c - see keys.h */
#include "keys.h"

#define VK_F5_  0x74
#define VK_F8_  0x77
#define VK_F10_ 0x79

static int held(unsigned binding, RealKeyFn real)
{
    unsigned vk = binding & 0xFF, mods = (binding >> 8) & 7;
    if (!vk || !(real((int)vk) & 0x8000)) return 0;
    if ((mods & CRUOR_MOD_CTRL) && !(real(0x11) & 0x8000)) return 0;
    if ((mods & CRUOR_MOD_SHIFT) && !(real(0x10) & 0x8000)) return 0;
    if ((mods & CRUOR_MOD_ALT) && !(real(0x12) & 0x8000)) return 0;
    return 1;
}

short cruor_map_key(int vk, const KeyState *s, RealKeyFn real)
{
    const short DOWN = (short)0x8000;
    if (s->menuOpen) return 0;
    switch (vk) {
    case VK_F10_: return s->testStream && held(s->streamKey, real) ? DOWN : 0;
    case VK_F8_:  return held(s->clearKey, real) ? DOWN : 0;
    case VK_F5_:  return held(s->onOffKey, real) ? DOWN : 0;
    default:      return real(vk);
    }
}
