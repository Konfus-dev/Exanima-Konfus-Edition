/* Better Controls - when the game's "camera follow" is held off (pure C).
 * With it on, the game turns the camera to keep your facing in view. In combat the game faces you toward
 * the pointer, so the camera chases the pointer: with the controller (the camera is yours: R3 centres it,
 * lock-on turns it) and with the mouse in combat, follow is off. Elsewhere the player's own option stands. */
#ifndef GC_CAMERA_H
#define GC_CAMERA_H
#include "bindings.h"

/* pad: the controller drives; padActive: it is driving gameplay now; hearthMenu: the F10 menu is open */
int gc_camera_follow_off(int pad, int padActive, int hearthMenu, GcMode mode);

#endif
