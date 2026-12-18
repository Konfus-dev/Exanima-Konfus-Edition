/* keys.h - what Cruor sees when it asks GetAsyncKeyState. Pure C. */
#pragma once
#include <stdint.h>

typedef struct {
    int testStream;   /* debug spray on: Cruor sees F10 held (its blood stream) */
    int menuOpen;     /* Hearth's menu open or capturing a key: Cruor sees no real keys */
    int clearDown;    /* the F10 "Clear" button's press: Cruor sees F8 (clear blood) */
    int onOffDown;    /* the F10 "Blood on / off" button's press: Cruor sees F5 */
} KeyState;

typedef short (*RealKeyFn)(int vk);
short cruor_map_key(int vk, const KeyState *s, RealKeyFn real);

/* A button click as a key press Cruor notices: down for a few of its checks, then up for a few. */
typedef struct { int pending, n; } KeyPulse;
void cruor_pulse_add(KeyPulse *p, int clicks);
int cruor_pulse_query(KeyPulse *p);   /* call once each time Cruor asks for that key: 1 = down */
