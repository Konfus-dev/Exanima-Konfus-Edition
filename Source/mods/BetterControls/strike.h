/* Better Controls - slash, jab and overhead as the game's own inputs (pure C).
 * The game picks the attack when the attack button goes down (0xC2409 -> 0xAE9D0):
 *   alternate attack held (state bit 0x80)          -> jab (thrust)
 *   a second press within 300 ms of the last one    -> overhead
 *   otherwise                                       -> slash, from the side the pointer is on
 * One step per pad poll. */
#ifndef GC_STRIKE_H
#define GC_STRIKE_H
#include <stdint.h>

#define GC_STRIKE_ALT_BIT 0x80u          /* the game's alternate attack state bit */
typedef struct { int stage, n, prevOver; } GcStrike;
void gc_strike_reset(GcStrike *s);
/* slash / jab / overhead: held this poll. Out: the attack button (mouse bit 1) and key bits to add. */
void gc_strike_step(GcStrike *s, int slash, int jab, int over, uint32_t *mouse, uint32_t *keys);

#endif
