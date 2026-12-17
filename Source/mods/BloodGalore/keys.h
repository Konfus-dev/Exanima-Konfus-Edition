/* keys.h - what Cruor sees when it asks GetAsyncKeyState. Pure C. */
#pragma once
#include <stdint.h>

/* a key binding as Hearth stores it: vk | (modifiers << 8) */
#define CRUOR_KEY(vk, mods) ((unsigned)(((unsigned)(vk) & 0xFF) | (((unsigned)(mods) & 7) << 8)))
enum { CRUOR_MOD_CTRL = 1, CRUOR_MOD_SHIFT = 2, CRUOR_MOD_ALT = 4 };

typedef struct {
    int      testStream;   /* "Testing mode" switch: Cruor sees F10 held (its blood stream) while on */
    int      menuOpen;     /* Hearth's menu open or capturing a key: Cruor sees nothing */
    unsigned clearKey;     /* binding Cruor sees as F8 (clear blood); 0 = none */
    unsigned onOffKey;     /* binding Cruor sees as F5 (blood on/off); 0 = none */
} KeyState;

typedef short (*RealKeyFn)(int vk);
short cruor_map_key(int vk, const KeyState *s, RealKeyFn real);
