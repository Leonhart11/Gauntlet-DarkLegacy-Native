#ifndef GAME_MB_MB_UTIL_H
#define GAME_MB_MB_UTIL_H

#include "types.h"
#include "game/mbnode.h"

#ifdef __cplusplus
extern "C" {
#endif

int PointVisible(f32 radius, f32* sphere);
int GetWorldMat(mbnode* node, f32* matrix, f32* offset);
void UnparentMatrix(f32* matrix, mbnode* node);

#ifdef __cplusplus
}
#endif

#endif
