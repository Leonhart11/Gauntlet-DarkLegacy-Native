#ifndef GAME_WORLD_BTRICOL_H
#define GAME_WORLD_BTRICOL_H

#include "types.h"
#include "game/worldinfo.h"

#ifdef __cplusplus
extern "C" {
#endif

extern f32 col_start_local[4];
extern f32 col_end_local[4];

void BodyVectorNorm(f32 *in, f32 *out, f32 *v, f32 s);
void WorldVectorNorm(f32 *out, f32 *v, f32 x, f32 y, f32 z, f32 s);
s32 TriLineCol(coltri *o, f32 *out);
f32 LineLineDist3D2D(f32 *a, f32 *b, f32 *out, f32 *c, f32 *d, s32 flag);
f32 BTriLineCol(coltri *obj, f32 *res, f32 r);
/* The original takes the first 7 (Xbox PDB); pad0..pad6 only reserve frame
 * space, see btricol.c. */
f32 LineLineDist(f32 *L1pt, f32 *L1dir, f32 L1len, f32 *L1isect, f32 *L2pt, f32 *L2dir, f32 L2len,
                 int pad0, int pad1, int pad2, f32 pad3, f32 pad4, f32 pad5, f32 pad6);
f32 PointLineDist2D(f32 *a, f32 *b, f32 *dir, f32 *out);

#ifdef __cplusplus
}
#endif

#endif
