/* Better Controls - player settings (filled from the F10 page). */
#ifndef GC_CONFIG_H
#define GC_CONFIG_H

typedef struct {
    float leftDead, rightDead;   /* stick dead zones, 0..0.6 */
    float pointerSpeed;          /* menu pointer, px/s at full push */
    float snapRadius;            /* reticle snap, world units around the aim point (0 = off) */
    int bar, reticle;            /* show the controls bar / the reticle */
    int crouchToggle, combatHold; /* crouch: press on/off (else hold); combat: hold to fight (else press on/off) */
} GcConfig;

extern GcConfig g_gcCfg;
#define GC_CONFIG_DEFAULTS { 0.22f, 0.24f, 1400.0f, 60.0f, 1, 1, 1, 1 }

#endif
