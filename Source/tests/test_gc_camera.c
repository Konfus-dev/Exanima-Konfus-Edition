#include <stdio.h>
#include "../mods/BetterControls/camera.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("  FAIL %s:%d: %s\n", __func__, __LINE__, #c); fails++; } } while (0)

int main(void)
{
    /* controller: the camera is yours in explore and combat */
    CHECK(gc_camera_follow_off(1, 1, 0, GC_EXPLORE) == 1);
    CHECK(gc_camera_follow_off(1, 1, 0, GC_COMBAT) == 1);
    CHECK(gc_camera_follow_off(1, 1, 0, GC_INVENTORY) == 0);
    /* mouse: in combat the game faces the pointer; its camera must not chase it */
    CHECK(gc_camera_follow_off(0, 0, 0, GC_COMBAT) == 1);
    CHECK(gc_camera_follow_off(0, 0, 0, GC_EXPLORE) == 0);   /* the player's own "camera follow" option */
    CHECK(gc_camera_follow_off(0, 0, 0, GC_MENU) == 0);
    /* the Hearth menu open: the game's own setting */
    CHECK(gc_camera_follow_off(1, 1, 1, GC_COMBAT) == 0);
    CHECK(gc_camera_follow_off(0, 0, 1, GC_COMBAT) == 0);
    printf("test_gc_camera: %s\n", fails ? "FAILED" : "all passed");
    return fails != 0;
}
