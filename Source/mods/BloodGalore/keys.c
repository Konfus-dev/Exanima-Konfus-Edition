/* keys.c - see keys.h */
#include "keys.h"

#define VK_F5_  0x74
#define VK_F8_  0x77
#define VK_F10_ 0x79
#define PULSE_DOWN 3
#define PULSE_UP   3

short cruor_map_key(int vk, const KeyState *s, RealKeyFn real)
{
    const short DOWN = (short)0x8000;
    switch (vk) {                               /* Cruor's own keys: only ever from Blood Galore */
    case VK_F8_:  return s->clearDown ? DOWN : 0;
    case VK_F5_:  return s->onOffDown ? DOWN : 0;
    case VK_F10_: return s->testStream && !s->menuOpen ? DOWN : 0;
    default:      return s->menuOpen ? 0 : real(vk);
    }
}

void cruor_pulse_add(KeyPulse *p, int clicks) { if (clicks > 0) p->pending += clicks; }

int cruor_pulse_query(KeyPulse *p)
{
    if (!p->n && p->pending > 0) { p->pending--; p->n = PULSE_DOWN + PULSE_UP; }
    if (!p->n) return 0;
    return p->n-- > PULSE_UP;
}
