#ifndef GAME_MB_MB_MODEL_H
#define GAME_MB_MB_MODEL_H

#include "types.h"
#include "game/mbnode.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct MBFileHandle {
    s32 unk0;
    s32 unk4;
    s32 unk8;
    s32 unkC;
    s32 done;
} MBFileHandle;

/* Per-slot background load progress. */
typedef struct MBBgLoadInfo {
    MBFileHandle *objRead;
    MBFileHandle *texRead;
    s32 unk8;
    s32 state;
    s32 done;
    s32 time;
} MBBgLoadInfo;

/* Texture definition record (TEXDEF), 0x24 bytes, binary searched by Index
 * (texidxcmp) or by name (texcmp). */
typedef struct MBTexDef {
    char Name[30];
    s16 Index;
    u16 Width;
    u16 Height;
} MBTexDef;

extern s32 mbox_num_models;
extern s32 bg_model;
extern MBBgLoadInfo mbBgLoadInfo[21];
extern char mbox_model_names[21][0x20];
extern s32 mbox_locked_models[4];
extern s32 mb_model_unused[7];

void BGLoadTextures(MBFileHandle *fh);
void BGLoadObjects(MBFileHandle *fh);
void SetupModel(s32 idx, const char *name);
s32 MBOX_AllocModelMem(s32 addr, s32 size, const char *name);
s32 MBOX_AllocModel(const char *name);
s32 MBOX_ReallyFindObject(const char *name, s32 start, s32 end, s32 flag);
s32 MBOX_FindTexture_Sub(const char *name, MBTexDef **out, s32 first, s32 last, s32 mode);
s32 MBOX_LoadModelFixed(const char *name, s32 maxLen, s32 unused1, s32 unused2, s32 idx);
s32 objcmp(const void *a, const void *b);
s32 MBOX_FindObject(const char *name);
void MBOX_SetObject(mbnode *node, const char *name);
mbnode *MBOX_NewObject(const char *name, void *matrix, void *parent, u32 flags);
s32 texidxcmp(const void *a, const void *b);
void *MBOX_GetTexDef(s32 handle);
s32 texcmp(const void *a, const void *b);
s32 MBOX_FindTexture_Err(const char *name, MBTexDef **out, s32 mode);
s32 MBOX_FindTexture(const char *name, MBTexDef **out);
void MBOX_ResetModels(void);
void MBOX_ResetUnlockedModels(s32 lock);
void MBOX_LockModels(s32 lock);
s32 MBOX_LoadModel(const char *name);
s32 MBBackgroundLoading(void);
s32 MBOX_BGLoadModelStart(const char *name, s32 idx);
s32 MBOX_BGLoadModelDone(void);

#ifdef __cplusplus
}
#endif

#endif
