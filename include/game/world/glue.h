#ifndef GAME_WORLD_GLUE_H
#define GAME_WORLD_GLUE_H

#include "types.h"
#include "game/enemy/enemy.h"

#ifdef __cplusplus
extern "C" {
#endif

s32 AllocModel(const char* dir, void** atreelist);
s32 LoadModel(const char* dir, void** atreelist, s32 dotexmodinit, s32 preload_model);
void UpdateObjAttnOffset(OBJGRP* obj, f32* attn_offset);
void UpdateObjColOffset(OBJGRP* obj, f32* coll_offset);
void GetObjWorldMat(OBJGRP* obj, f32* coll_offset, f32* attn_offset);
void UpdateObjWorldMat(OBJGRP* obj);
void UpdateObjOffsets(OBJGRP* obj, f32* coll_offset, f32* attn_offset);
int CheckMat4(f32* mat);

#ifdef __cplusplus
}
#endif

#endif
