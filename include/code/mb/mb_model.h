#ifndef CODE_MB_MB_MODEL_H
#define CODE_MB_MB_MODEL_H

#include "types.h"
#include "game/mbnode.h"
#include "code/mb/mb_struct.h"

struct fileinfo; /* MLFILE, code/mb/ml_mem.h */

#ifdef __cplusplus
extern "C" {
#endif

/* Per-slot background load progress: Xbox struct modelinfo (0x18; model_info
 * is modelinfo[MAX_MODELS] there too; Xbox names objects, textures, lightmaps, state,
 * done, counter). */
typedef struct MBBgLoadInfo {
    /* 0x00 */ struct fileinfo *objRead;
    /* 0x04 */ struct fileinfo *texRead;
    /* 0x08 */ struct fileinfo *lightmaps; /* only cleared */
    /* 0x0C */ s32 state;
    /* 0x10 */ s32 done;
    /* 0x14 */ s32 time;
} MBBgLoadInfo;

/* objects.ngc records (Xbox MB_MODEL types, names and layouts from the Xbox
 * PDB; file format in AGENTS.md 6.8). The file is little-endian; SetupModel
 * swaps it in place and turns its offsets into pointers. */

/* Xbox SUBOBJECT (8): a ROMOBJECT's sub-objects after the first */
typedef struct SUBOBJECT {
    /* 0x0 */ u16 QWC;
    /* 0x2 */ u16 TexIdx;
    /* 0x4 */ u16 LMIdx;
    /* 0x6 */ s16 LodK;
} SUBOBJECT;

struct OBJDEF;

/* Xbox ROMOBJECT (0x40); an OBJECT_NODE's data.romobj points at one */
typedef struct ROMOBJECT {
    /* 0x00 */ f32 InvRad;
    /* 0x04 */ f32 BndRad;
    /* 0x08 */ u32 Flags;             /* bit 0: alpha (sorted) */
    /* 0x0C */ s32 SubObjCnt;
    /* 0x10 */ u16 SubObj0_QWC;
    /* 0x12 */ u16 SubObj0_TexIdx;
    /* 0x14 */ u16 SubObj0_LMIdx;
    /* 0x16 */ s16 SubObj0_LodK;
    /* 0x18 */ SUBOBJECT *SubObjPtr;
    /* 0x1C */ u32 *DataPtr;
    /* 0x20 */ s32 VertCount;
    /* 0x24 */ s32 TriCount;
    /* 0x28 */ s32 IDnum;
    /* 0x2C */ struct OBJDEF *ObjDef;
    /* 0x30 */ s32 Unused[4];
} ROMOBJECT;

/* Xbox TEXDEF (0x24) */
typedef struct TEXDEF {
    /* 0x00 */ char Name[30];
    /* 0x1E */ s16 Index;
    /* 0x20 */ u16 Width;
    /* 0x22 */ u16 Height;
} TEXDEF;

/* Xbox ROMTEX (0x40, PS2 GS layout) as stored in the file. SetupModel reads
 * Format, Flags, TexBase, TexShiftIdx, Width and Height and rewrites the
 * table in place as 16-byte MBRomTexture entries (code/mb/mb_struct.h). */
typedef struct ROMTEX {
    /* 0x00 */ u8 Format;
    /* 0x01 */ s8 LodK;
    /* 0x02 */ u8 MipMaps;
    /* 0x03 */ u8 Width64;
    /* 0x04 */ u16 WidthLog2;
    /* 0x06 */ u16 HeightLog2;
    /* 0x08 */ u16 Flags;
    /* 0x0A */ u16 TexPalIndex;
    /* 0x0C */ u32 *TexBase;
    /* 0x10 */ u16 TexPalCnt;
    /* 0x12 */ u16 TexShiftIdx;
    /* 0x14 */ u16 NumFrames;
    /* 0x16 */ u16 Width;
    /* 0x18 */ u16 Height;
    /* 0x1A */ u16 Size;
    /* 0x1C */ TEXDEF *TexDef;
    /* 0x20 */ u32 TEX0[2];
    /* 0x28 */ u32 MIPTBP1[2];
    /* 0x30 */ u32 MIPTBP2[2];
    /* 0x38 */ u16 vram_addr[2];
    /* 0x3C */ u16 clut_addr[2];
} ROMTEX;

/* Xbox OBJDEF (0x18), binary searched by name (objcmp) */
typedef struct OBJDEF {
    /* 0x00 */ char name[16];
    /* 0x10 */ f32 bndrad;
    /* 0x14 */ s16 index;
    /* 0x16 */ s16 nframes;
} OBJDEF;

struct PbTextureObject; /* code/mb/pb_texture.c */

/* Xbox MODELHEADER (0xA0): the start of objects.ngc, which
 * pb_global_model.info[i].header points at. */
typedef struct MODELHEADER {
    /* 0x00 */ char DirName[32];
    /* 0x20 */ char ModelName[32];
    /* 0x40 */ u32 Version;               /* 0xF00B000D (Xbox types it void *) */
    /* 0x44 */ u32 romobj_cnt;
    /* 0x48 */ u32 romtex_cnt;
    /* 0x4C */ u32 objdef_cnt;
    /* 0x50 */ u32 texdef_cnt;
    /* 0x54 */ ROMOBJECT *romobjs;
    /* 0x58 */ MBRomTexture *romtexs;     /* Xbox ROMTEX *; the file's ROMTEX
                                           * table until SetupModel converts it */
    /* 0x5C */ OBJDEF *objdefs;
    /* 0x60 */ TEXDEF *texdefs;
    /* 0x64 */ SUBOBJECT *subobjs;
    /* 0x68 */ u32 *geom;
    /* 0x6C */ u32 *obj_end;
    /* 0x70 */ u32 *tex_start;
    /* 0x74 */ u32 *tex_end;
    /* 0x78 */ u8 *texbits;               /* a byte per texture, a bit per tex page */
    /* 0x7C */ u16 lmtex_first;
    /* 0x7E */ u16 lmtex_num;
    /* 0x80 */ struct PbTextureObject *texinfo; /* Xbox u32 *: GX texture objects
                                                 * after the MBRomTexture table */
    /* 0x84 */ u32 Unused[7];
#ifdef PC_PTR8
    u8 *file;                            /* objects.ngc as read, with textures.ngc after it */
#endif
} MODELHEADER;

/* where a model's file is read: at its header, except with 8-byte pointers, where the header is a native copy */
#ifdef PC_PTR8
#define MODEL_FILE(header) ((header)->file)
#else
#define MODEL_FILE(header) (header)
#endif

extern s32 model_count;
extern s32 bg_model;
extern MBBgLoadInfo model_info[MAX_MODELS];
extern char model_name[MAX_MODELS][0x20];
extern s32 lock_model_count[4];
extern s32 mb_model_unused[7];

void BGLoadTextures(struct fileinfo *finfo);
void BGLoadObjects(struct fileinfo *finfo);
void SetupModel(s32 model, const char *name);
s32 MBOX_AllocModelMem(s32 geosize, s32 texsize, const char *desc);
s32 MBOX_AllocModel(const char *dir);
s32 MBOX_FindObject_Sub(const char *string, s32 model_min, s32 model_max, s32 err);
s32 MBOX_FindTexture_Sub(const char *name, TEXDEF **tex, s32 mbidx_min, s32 mbidx_max, s32 err);
s32 MBOX_LoadModelFixed(const char *dir, s32 obj_size, s32 tex_size, s32 texcount_max, s32 model);
int objcmp(const void *obj1, const void *obj2);
s32 MBOX_FindObject(const char *string);
void MBOX_SetObject(mbnode *node, const char *name);
mbnode *MBOX_NewObject(const char *name, void *mat, void *parent, u32 flags);
int texidxcmp(const void *ta, const void *tb);
void *MBOX_GetTexDef(s32 tidx);
int texcmp(const void *ta, const void *tb);
s32 MBOX_FindTexture_Err(const char *name, TEXDEF **tex, s32 err);
s32 MBOX_FindTexture(const char *name, TEXDEF **tex);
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
