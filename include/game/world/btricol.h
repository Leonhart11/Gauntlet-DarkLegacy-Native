#ifndef GAME_WORLD_BTRICOL_H
#define GAME_WORLD_BTRICOL_H

#include "types.h"
#include "game/worldinfo.h"

#ifdef __cplusplus
extern "C" {
#endif

extern f32 TColFirstP[4];
extern f32 TColLastP[4];

void BodyVectorNorm(f32 *uvec, f32 *bodvec, f32 *n, f32 s);
void WorldVectorNorm(f32 *uvec, f32 *n, f32 bv0, f32 bv1, f32 bv2, f32 s);
s32 TriLineCol(coltri *tri, f32 *col);
f32 LineLineDist3D2D(f32 *l1A, f32 *l1B, f32 *col, f32 *l2A, f32 *l2B, s32 onplane);
f32 BTriLineCol(coltri *tri, f32 *col, f32 rad);
f32 LineLineDist(f32 *L1pt, f32 *L1dir, f32 L1len, f32 *L1isect, f32 *L2pt, f32 *L2dir, f32 L2len);
f32 PointLineDist2D(f32 *pt, f32 *lA, f32 *dA, f32 *col);

#ifdef __cplusplus
}
#endif

#endif
