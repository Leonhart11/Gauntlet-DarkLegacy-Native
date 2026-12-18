#ifndef CODE_MB_MB_UTIL_H
#define CODE_MB_MB_UTIL_H

#include "types.h"
#include "game/mbnode.h"

#ifdef __cplusplus
extern "C" {
#endif

int PointVisible(f32 rad, f32* pt);
int GetWorldMat(mbnode* node, f32* mat, f32* offset);
void UnparentMatrix(f32* mat, mbnode* pnode);

#ifdef __cplusplus
}
#endif

#endif
