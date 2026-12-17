#ifndef GAME_MB_MB_MODEL_H
#define GAME_MB_MB_MODEL_H

#include "types.h"
#include "game/mbnode.h"

struct fileinfo; /* MLFILE, sys/ml_mem.h */

#ifdef __cplusplus
extern "C" {
#endif

/* Per-slot background load progress: Xbox struct modelinfo (0x18; model_info
 * is modelinfo[21] there too; Xbox names objects, textures, lightmaps, state,
 * done, counter). */
typedef struct MBBgLoadInfo {
    /* 0x00 */ struct fileinfo *objRead;
    /* 0x04 */ struct fileinfo *texRead;
    /* 0x08 */ struct fileinfo *lightmaps; /* only cleared */
    /* 0x0C */ s32 state;
    /* 0x10 */ s32 done;
    /* 0x14 */ s32 time;
} MBBgLoadInfo;

/* Texture definition record (TEXDEF), 0x24 bytes, binary searched by Index
 * (texidxcmp) or by name (texcmp). */
typedef struct MBTexDef {
    char Name[30];
    s16 Index;
    u16 Width;
    u16 Height;
} MBTexDef;

extern s32 model_count;
extern s32 bg_model;
extern MBBgLoadInfo model_info[21];
extern char model_name[21][0x20];
extern s32 lock_model_count[4];
extern s32 mb_model_unused[7];

void BGLoadTextures(struct fileinfo *finfo);
void BGLoadObjects(struct fileinfo *finfo);
void SetupModel(s32 model, const char *name);
s32 MBOX_AllocModelMem(s32 geosize, s32 texsize, const char *desc);
s32 MBOX_AllocModel(const char *dir);
s32 MBOX_ReallyFindObject(const char *string, s32 start, s32 end, s32 flag);
s32 MBOX_FindTexture_Sub(const char *name, MBTexDef **tex, s32 mbidx_min, s32 mbidx_max, s32 err);
s32 MBOX_LoadModelFixed(const char *dir, s32 obj_size, s32 tex_size, s32 texcount_max, s32 model);
s32 objcmp(const void *obj1, const void *obj2);
s32 MBOX_FindObject(const char *string);
void MBOX_SetObject(mbnode *node, const char *name);
mbnode *MBOX_NewObject(const char *name, void *mat, void *parent, u32 flags);
s32 texidxcmp(const void *ta, const void *tb);
void *MBOX_GetTexDef(s32 tidx);
s32 texcmp(const void *ta, const void *tb);
s32 MBOX_FindTexture_Err(const char *name, MBTexDef **tex, s32 err);
s32 MBOX_FindTexture(const char *name, MBTexDef **tex);
void MBOX_ResetModels(void);
void MBOX_ResetUnlockedModels(s32 level);
void MBOX_LockModels(s32 level);
s32 MBOX_LoadModel(const char *dir);
s32 MBBackgroundLoading(void);
s32 MBOX_BGLoadModelStart(const char *dir, s32 model);
s32 MBOX_BGLoadModelDone(void);

#ifdef __cplusplus
}
#endif

#endif
