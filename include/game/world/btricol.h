#ifndef GAME_WORLD_BTRICOL_H
#define GAME_WORLD_BTRICOL_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Xbox coltri (0x28) */
typedef struct coltri {
    s32 miny_maxy;
    f32 scale;
    f32 norm[3];
    f32 V1[3];
    s16 v2xz_v3xz[4];
} coltri;

extern f32 col_start_local[4];
extern f32 col_end_local[4];

void BodyVectorNorm(f32 *in, f32 *out, f32 *v, f32 s);
void WorldVectorNorm(f32 *out, f32 *v, f32 x, f32 y, f32 z, f32 s);
s32 TriLineCol(coltri *o, f32 *out);
f32 LineLineDist3D2D(f32 *a, f32 *b, f32 *out, f32 *c, f32 *d, s32 flag);
f32 BTriLineCol(u8 *obj, f32 *res, f32 r);
f32 LineLineDist(f32 *p0, f32 *d0, f32 *out, f32 *p1, f32 *d1, f32 max0, f32 max1, int x8, int x9, int x10, f32 y3, f32 y4, f32 y5, f32 y6);
f32 PointLineDist2D(f32 *a, f32 *b, f32 *dir, f32 *out);

#ifdef __cplusplus
}
#endif

#endif
