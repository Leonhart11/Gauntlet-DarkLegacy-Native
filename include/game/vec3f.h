#ifndef GAME_VEC3F_H
#define GAME_VEC3F_H

#include "types.h"

/* Three-float vector the GC code uses for some position/velocity triples
 * (camera.c, items.c, combat.c, boss.c, player.c, message.c); the Xbox and
 * PS2 code at the same places use float[3]. No Xbox type of this name. */
typedef struct Vec3f {
    f32 x, y, z;
} Vec3f;

#endif /* GAME_VEC3F_H */
