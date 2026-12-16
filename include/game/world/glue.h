#ifndef GAME_WORLD_GLUE_H
#define GAME_WORLD_GLUE_H

#include "types.h"
#include "game/enemy/enemy.h"

#ifdef __cplusplus
extern "C" {
#endif

s32 AllocModel(const char* name, void** outData);
s32 LoadModel(const char* name, void** outData, s32 initTexMods, s32 model);
void UpdateObjAttnOffset(OBJGRP* group, f32* offset);
void UpdateObjColOffset(OBJGRP* group, f32* offset);
void GetObjWorldMat(OBJGRP* group, f32* collOffset, f32* attnOffset);
void UpdateObjWorldMat(OBJGRP* group);
void UpdateObjOffsets(OBJGRP* group, f32* collOffset, f32* attnOffset);
int CheckMat4(f32* mat);

#ifdef __cplusplus
}
#endif

#endif
