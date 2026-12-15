/* game/mb/mb_model.c: 0x800b7758-0x800b90a4. MB model loader (objects.ngc / textures.ngc),
 * model memory allocator and the object/texture definition lookups. Real names from the Xbox PDB
 * (MB_MODEL.OBJ). cflags_demo (-O4, -Cpp_exceptions on, -str reuse,readonly). */
#include "types.h"

/* ---- types ---- */
typedef struct MBFileHandle {
    s32 unk0;
    s32 unk4;
    s32 unk8;
    s32 unkC;
    s32 done;
} MBFileHandle;

/* One row of the model table, 0x10 bytes, following a 4-byte count. */
typedef struct MBModelInfo {
    u8 *header;
    s32 geo_size;
    s32 tex_size;
    s32 unready;
} MBModelInfo;

typedef struct MBModelTable {
    s32 count;
    MBModelInfo info[1];
} MBModelTable;

typedef struct MBModelGlobals {
    u8 pad0[0x30];
    MBModelTable *model_p;
} MBModelGlobals;

/* Per-slot background load progress. */
typedef struct MBBgLoadInfo {
    MBFileHandle *objRead;
    MBFileHandle *texRead;
    s32 unk8;
    s32 state;
    s32 done;
    s32 time;
} MBBgLoadInfo;

/* All of the TU's .bss, one object. */
typedef struct MBModelState {
    s32 unk0[7];
    s32 lockCount[4];
    char names[21][0x20];
    MBBgLoadInfo info[21];
} MBModelState;

typedef struct MBSubObject {
    u16 QWC;
    u16 TexIdx;
    u16 LMIdx;
    u16 LodK;
} MBSubObject;

typedef struct MBRomObj {
    f32 InvRad;
    f32 BndRad;
    s32 Flags;
    s32 SubObjCnt;
    u16 SubObj0_QWC;
    u16 SubObj0_TexIdx;
    u16 SubObj0_LMIdx;
    u16 SubObj0_LodK;
    u32 SubObjPtr;
    u32 DataPtr;
    s32 VertCount;
    s32 TriCount;
    s32 IDnum;
    u32 ObjDef;
    u8 Unused[0x10];
} MBRomObj;

typedef struct MBRomTex {
    u8 Format;
    u16 unk8_pad[3];
    u16 Flags;
    s32 TexBase;
    u16 TexPalCnt;
    u16 TexShiftIdx;
    u16 NumFrames;
    u16 Width;
    u16 Height;
    u8 pad1A[0x26];
} MBRomTex;

typedef struct MBRomTexOut {
    u8 format;
    u16 flags;
    s32 data;
    u16 tex_shift_idx;
    u16 width;
    u16 height;
} MBRomTexOut;

/* Object definition record, 0x18 bytes, binary searched by name. */
typedef struct MBObjDef {
    char name[0x10];
    f32 bndrad;
    s16 index;
    u16 nframes;
} MBObjDef;

/* Texture definition record, 0x24 bytes, binary searched by id. */
typedef struct MBTexDef {
    s8 Name;
    u8 pad1[0x1D];
    s16 Index;
    u16 Width;
    u16 Height;
} MBTexDef;

typedef struct MBModelHeader {
    u8 DirName[0x20];
    char ModelName[0x20];
    u32 Version;
    u32 romobj_cnt;
    u32 romtex_cnt;
    u32 objdef_cnt;
    u32 texdef_cnt;
    MBRomObj *romobjs;
    MBRomTex *romtexs;
    MBObjDef *objdefs;
    MBTexDef *texdefs;
    u32 subobjs;
    u32 geom;
    u32 obj_end;
    u32 tex_start;
    u32 tex_end;
    u32 texbits;
    u16 lmtex_first;
    u16 lmtex_num;
    MBRomTexOut *texinfo;
} MBModelHeader;

/* ---- externs ---- */
extern s32 gClockFrameNumber;
extern s32 mlmMemUsed;
extern MBModelGlobals *gWinGlobals;

MBFileHandle *StartFileRead(const char *, const char *, s32, s32, s32, void (*)());
s32 FileSize(const char *, const char *);
u32 MLMReadFile(const char *, const char *, s32, void *);
void AllocMem(s32);
s32 GetMemBase(void);
s32 BytesFree(void);
void LockMem(s32);
void FreeUnlockedMem(s32);
void FatalError(char *, s32);
void FatalErrorf(const char *, ...);
void ErrorPrintf(char *, ...);
void bulletproof_printf(char *, ...);
s32 pbGetCPUTime(void);
void pbSetTime(s32);
void pbSetupTexture(s32 idx);
void pbRemoveAllTextures(s32 arg0);
void MBLockFonts(s32);
void MBResetUnlockedFonts(s32);
void MBResetFonts(void);
void MBTreeInit(void);
void MBInitStats(void);
void MBInitPsys(void);
void MBNewObject(s32, s32, s32, s32);
void MBSetObject(s32, s32);
char *strcpy(char *, const char *);
char *strncpy(char *, const char *, u32);
s32 strcmp(char *, char *);
int strncmp(const char *, const char *, int);
int toupper(int c);
extern void *bsearch(void *key, void *base, u32 num, u32 size, s32 (*cmp)(const void *, const void *));

/* ---- data ---- */
extern u8 gStaticModelData[];
s32 mbox_num_models;
s32 bg_model;
MBBgLoadInfo mbBgLoadInfo[21];
char mbox_model_names[21][0x20];
s32 mbox_locked_models[4];
s32 mb_model_unused[7];

/* forward declarations */
void BGLoadTextures(MBFileHandle *);
void BGLoadObjects(MBFileHandle *);
void SetupModel(s32 idx, char *name);
s32 MBOX_AllocModelMem(s32 addr, s32 size, char *name);
s32 MBOX_AllocModel(char *arg0);
s32 MBOX_ReallyFindObject(char *name, s32 start, s32 end, s32 flag);
s32 MBOX_FindTexture_Sub(char *name, MBTexDef **out, s32 first, s32 last, s32 mode);
s32 MBOX_LoadModelFixed(char *name, s32 arg1, s32 arg2, s32 arg3, s32 idx);
s32 texcmp(const void *, const void *);
s32 texidxcmp(const void *, const void *);
s32 objcmp(const void *, const void *);

static const char sGeoFileName[] = "objects.ngc";
static const char sTexFileName[] = "textures.ngc";

static inline u32 swap32(u32 value) {
    u32 result;
    u8 *src = (u8 *) &value;
    u8 *dst = (u8 *) &result;

    dst[0] = src[3];
    dst[1] = src[2];
    dst[2] = src[1];
    dst[3] = src[0];
    return result;
}
static inline u16 swap16(u16 value) {
    u8 *src = (u8 *) &value;

    return src[0] | (src[1] << 8);
}
static inline f32 swapF32(f32 value) {
    u32 result = swap32(*(u32 *) &value);

    return *(f32 *) &result;
}
s32 objcmp(const void *a, const void *b) {
    if (a == NULL || b == NULL) {
        return -1;
    }
    return strncmp(a, b, 15);
}

#pragma push
#pragma optimize_for_size on
s32 MBOX_ReallyFindObject(char *name, s32 start, s32 end, s32 flag) {
    MBModelGlobals *g;
    MBObjDef *rec;
    s32 i;
    char key[0x18];
    MBModelHeader *m;
    s32 idx;

    rec = NULL;
    g = gWinGlobals;
    if (start < 0) {
        start = 0;
    }
    if (end < 0 || end >= mbox_num_models) {
        end = mbox_num_models - 1;
    }
    if (name == NULL || *name == '\0') {
        strcpy(key, "AAANULLOBJ");
    } else {
        strncpy(key, name, 0x10);
    }
    for (i = start; i <= end; i++) {
        if (g->model_p->info[i].unready == 0) {
            m = (MBModelHeader *)g->model_p->info[i].header;
            rec = bsearch(key, m->objdefs, m->objdef_cnt, sizeof(MBObjDef), objcmp);
            if (rec != NULL) {
                break;
            }
        }
    }
    if (rec == NULL) {
        if (flag == -1) {
            return -1;
        }
        strcpy(key, "AAANULLOBJ");
        for (i = 0; i < mbox_num_models; i++) {
            if (g->model_p->info[i].unready == 0) {
                m = (MBModelHeader *)g->model_p->info[i].header;
                rec = bsearch(key, m->objdefs, m->objdef_cnt, sizeof(MBObjDef), objcmp);
                if (rec != NULL) {
                    break;
                }
            }
        }
    }
    if (rec == NULL) {
        FatalErrorf("MBOX_FindObject: %s(%s)", name, key);
    }
    m = (MBModelHeader *)g->model_p->info[i].header;
    if (m->objdef_cnt == 0) {
        idx = rec - m->objdefs;
    } else {
        idx = rec->index;
    }
    return (idx & 0xFFFF) | (i << 16);
}
#pragma pop

void MBOX_FindObject(char *arg0) {
    MBOX_ReallyFindObject(arg0, -1, -1, 0);
}

void MBOX_SetObject(s32 arg0, char *arg1) {
    MBSetObject(arg0, MBOX_ReallyFindObject(arg1, -1, -1, 1));
}

#pragma push
#pragma optimize_for_size on
void MBOX_NewObject(char *arg0, s32 arg1, s32 arg2, s32 arg3) {
    MBNewObject(MBOX_ReallyFindObject(arg0, -1, -1, 1), arg1, arg2, arg3);
}
#pragma pop

s32 texidxcmp(const void *a, const void *b) {
    return ((MBTexDef *)a)->Index - ((MBTexDef *)b)->Index;
}

static inline void *MBOX_LookupTexDef(s32 handle) {
    MBTexDef key;
    MBModelGlobals *mgr;
    s32 idx;
    s32 lo;
    MBModelHeader *m;

    idx = handle >> 16;
    lo = handle & 0xFFFF;
    mgr = gWinGlobals;
    if (idx >= mbox_num_models) {
        return NULL;
    }
    if (mgr->model_p->info[idx].unready != 0) {
        return NULL;
    }
    if (((MBModelHeader *)mgr->model_p->info[idx].header)->texdef_cnt == 0) {
        return NULL;
    }
    key.Index = (s16)lo;
    m = (MBModelHeader *)mgr->model_p->info[idx].header;
    return bsearch(&key, m->texdefs, m->texdef_cnt, 0x24, texidxcmp);
}

void *MBOX_GetTexDef(s32 handle) {
    void *res = MBOX_LookupTexDef(handle);

    if (res != NULL) {
        return res;
    }
    return "???";
}

s32 texcmp(const void *a, const void *b) {
    return strncmp(a, b, 30);
}

#pragma push
#pragma scheduling 603
s32 MBOX_FindTexture_Sub(char *name, MBTexDef **out, s32 first, s32 last, s32 mode) {
    char *d;
    char buf[0x2C];
    char *s;
    MBModelGlobals *mgr;
    MBTexDef *found;
    s32 i;
    s32 ret;

    s = name;
    found = NULL;
    d = buf;
    mgr = gWinGlobals;
    while (*s == ' ' || *s == '\t' || *s == '\n') {
        s += 1;
    }
    while (*s != 0 && *s != ' ' && *s != '\t' && *s != '\n') {
        *d = toupper(*s);
        s++;
        d++;
    }
    *d = 0;
    if (first < 0) {
        first = 0;
    }
    if (last < 0 || last >= mbox_num_models) {
        last = mbox_num_models - 1;
    }
    for (i = first; i <= last; i++) {
        if (mgr->model_p->info[i].unready == 0) {
            MBModelHeader *m = (MBModelHeader *)mgr->model_p->info[i].header;

            found = bsearch(buf, m->texdefs, m->texdef_cnt, 0x24, texcmp);
            if (found != NULL) {
                break;
            }
        }
    }
    if (found == NULL) {
        if (mode == -1) {
            return -1;
        }
        if (out != NULL) {
            *out = NULL;
        }
        return 0;
    }
    ret = (i << 16) | (found->Index & 0xFFFF);
    if (out != NULL) {
        *out = found;
    }
    return ret;
}
#pragma pop

void MBOX_FindTexture_Err(char *name, MBTexDef **out, s32 mode) {
    MBOX_FindTexture_Sub(name, out, 0, mbox_num_models - 1, mode);
}

void MBOX_FindTexture(char *name, MBTexDef **out) {
    MBOX_FindTexture_Sub(name, out, 0, mbox_num_models - 1, 0);
}

void MBOX_ResetModels(void) {
    MBModelGlobals *p = gWinGlobals;

    MBResetFonts();
    pbRemoveAllTextures(0);
    mbox_num_models = 0;
    p->model_p->count = 0;
    bg_model = -1;
}

#pragma push
#pragma optimize_for_size on
void MBOX_ResetUnlockedModels(s32 arg0) {
    MBModelGlobals *p = gWinGlobals;

    pbRemoveAllTextures(arg0);
    FreeUnlockedMem(arg0);
    MBResetUnlockedFonts(arg0);
    mbox_num_models = mbox_locked_models[arg0];
    p->model_p->count = mbox_num_models;
    MBTreeInit();
    bg_model = -1;
    if (arg0 == 1) {
        MBInitStats();
        MBInitPsys();
    }
}
#pragma pop

void MBOX_LockModels(s32 arg0) {
    LockMem(arg0);
    MBLockFonts(arg0);
    mbox_locked_models[arg0] = mbox_num_models;
}

s32 MBOX_AllocModelMem(s32 addr, s32 size, char *name) {
    MBModelGlobals *g;
    s32 before;
    s32 idx;
    s32 avail;
    s32 p;
    s32 end;

    g = gWinGlobals;
    idx = g->model_p->count++;
    mbox_num_models = g->model_p->count;
    g->model_p->info[idx].unready = 8;
    g->model_p->info[idx].header = 0;
    g->model_p->info[idx].geo_size = 0;
    g->model_p->info[idx].tex_size = 0;
    addr = (addr + 0xFF) & ~0xFF;
    size = (size + 0xF) & ~0xF;
    if (strcmp(name, "static") != 0) {
        end = addr + size;
        avail = BytesFree();
        before = mlmMemUsed;
        if (idx >= 21) {
            FatalError("MBOX_AllocModel: > max models", 0x800000);
        }
        if (end > avail) {
            FatalError("Not enough mem to alloc model", 0x800000);
        }
        p = GetMemBase();
        end += 0x100 - (p & 0xFF);
        p += 0x100 - (p & 0xFF);
        AllocMem(end);
        size = avail - BytesFree() - addr;
        g->model_p->info[idx].header = (u8 *)p;
    } else {
        g->model_p->info[idx].header = (u8 *)gStaticModelData;
    }
    g->model_p->info[idx].geo_size = addr;
    g->model_p->info[idx].tex_size = size;
    bulletproof_printf("==== ALLOC model[%d]=%-16s, MEM:%06dk -> ", idx, name ? name : "<NO DESC>", before >> 10);
    bulletproof_printf("%06dK  [GEO=%dK TEX=%dK]\n", mlmMemUsed >> 10, addr >> 10, size >> 10);
    return idx;
}


#pragma push
#pragma optimize_for_size on
s32 MBOX_AllocModel(char *arg0) {
    s32 a = FileSize(arg0, sGeoFileName);
    s32 b = FileSize(arg0, sTexFileName);

    return MBOX_AllocModelMem(a, b, arg0);
}
#pragma pop

#pragma push
#pragma optimize_for_size on
void SetupModel(s32 idx, char *name) {
    MBModelGlobals *mgr = gWinGlobals;
    MBModelHeader *o = *(MBModelHeader **) ((u8 *) mgr->model_p + idx * 16 + 4); /* cast view kept: typed form changes regalloc */
    u8 swapped = TRUE;
    MBRomTex *b;
    u32 i;
    s32 j;

    o->Version = swap32(o->Version);
    if (o->Version != 0xF00B000D) {
        o->Version = swap32(o->Version);
        swapped = FALSE;
    }
    if (swapped) {
        o->romobj_cnt = swap32(o->romobj_cnt);
        o->romtex_cnt = swap32(o->romtex_cnt);
        o->objdef_cnt = swap32(o->objdef_cnt);
        o->texdef_cnt = swap32(o->texdef_cnt);
        o->romobjs = (MBRomObj *) swap32((u32) o->romobjs);
        o->romtexs = (MBRomTex *) swap32((u32) o->romtexs);
        o->objdefs = (MBObjDef *) swap32((u32) o->objdefs);
        o->texdefs = (MBTexDef *) swap32((u32) o->texdefs);
        o->subobjs = swap32(o->subobjs);
        o->geom = swap32(o->geom);
        o->obj_end = swap32(o->obj_end);
        o->tex_start = swap32(o->tex_start);
        o->tex_end = swap32(o->tex_end);
        o->texbits = swap32(o->texbits);
        o->lmtex_first = swap16(o->lmtex_first);
        o->lmtex_num = swap16(o->lmtex_num);
    }
    if (o->Version != 0xF00B000D) {
        ErrorPrintf("model[%d]=%s has a bad version (%08x) (want %08x)\n", idx, o->ModelName, o->Version, 0xF00B000D);
    }
    strncpy(o->ModelName, name, 0x20);
    o->ModelName[0x1F] = 0;
    o->romobjs = (MBRomObj *) ((u8 *) o + (u32) o->romobjs);
    o->romtexs = (MBRomTex *) ((u8 *) o + (u32) o->romtexs);
    o->objdefs = (MBObjDef *) ((u8 *) o + (u32) o->objdefs);
    o->texdefs = (MBTexDef *) ((u8 *) o + (u32) o->texdefs);
    o->subobjs = (u32) ((u8 *) o + o->subobjs);
    o->geom = (u32) ((u8 *) o + o->geom);
    o->texbits = (u32) ((u8 *) o + o->texbits);
    o->obj_end = (u32) ((u8 *) o + o->obj_end);
    {
        u32 offset = mgr->model_p->info[idx].geo_size;

        o->tex_start = (u32) o + offset;
    }
    o->tex_end = mgr->model_p->info[idx].tex_size + ((u32) o + mgr->model_p->info[idx].geo_size);
    b = o->romtexs;
    if (swapped) {
        for (i = 0; i < o->romobj_cnt; i++) {
            MBRomObj *a = &o->romobjs[i];

            a->InvRad = swapF32(a->InvRad);
            a->BndRad = swapF32(a->BndRad);
            a->Flags = swap32(a->Flags);
            a->SubObjCnt = swap32(a->SubObjCnt);
            a->SubObj0_QWC = swap16(a->SubObj0_QWC);
            a->SubObj0_TexIdx = swap16(a->SubObj0_TexIdx);
            a->SubObj0_LMIdx = swap16(a->SubObj0_LMIdx);
            a->SubObj0_LodK = swap16(a->SubObj0_LodK);
            a->SubObjPtr = swap32(a->SubObjPtr);
            a->DataPtr = swap32(a->DataPtr);
            a->VertCount = swap32(a->VertCount);
            a->TriCount = swap32(a->TriCount);
            a->IDnum = swap32(a->IDnum);
            a->ObjDef = swap32(a->ObjDef);
        }
        for (i = 0; i < o->romtex_cnt; i++) {
            MBRomTex *p = &b[i];

            p->Flags = swap16(p->Flags);
            p->TexBase = swap32(p->TexBase);
            p->TexShiftIdx = swap16(p->TexShiftIdx);
            p->Width = swap16(p->Width);
            p->Height = swap16(p->Height);
        }
        for (i = 0; i < o->romtex_cnt; i++) {
            MBRomTex *src = &b[i];
            MBRomTexOut *dst = &((MBRomTexOut *) b)[i];

            dst->format = src->Format;
            dst->flags = src->Flags;
            dst->data = src->TexBase;
            dst->tex_shift_idx = src->TexShiftIdx;
            dst->width = src->Width;
            dst->height = src->Height;
        }
        o->texinfo = &((MBRomTexOut *) b)[o->romtex_cnt];
        for (i = 0; i < o->objdef_cnt; i++) {
            MBObjDef *c = &o->objdefs[i];

            c->bndrad = swapF32(c->bndrad);
            c->index = swap16(c->index);
            c->nframes = swap16(c->nframes);
        }
        for (i = 0; i < o->texdef_cnt; i++) {
            MBTexDef *d = &o->texdefs[i];

            d->Index = swap16(d->Index);
            d->Width = swap16(d->Width);
            d->Height = swap16(d->Height);
        }
    }
    for (j = o->texdef_cnt - 1; j >= 0; j--) {
        if (o->texdefs[j].Name != 0) {
            break;
        }
        o->texdef_cnt--;
    }
    for (i = 0; i < o->romobj_cnt; i++) {
        MBRomObj *a = &o->romobjs[i];

        a->ObjDef = 0;
        if (a->SubObjCnt < 1 || a->SubObj0_QWC < 1 || a->DataPtr == 0 || (a->SubObjCnt > 1 && a->SubObjPtr == 0)) {
            a->SubObjCnt = 0;
        } else {
            a->SubObjPtr = (u32) ((u8 *) o + a->SubObjPtr);
            a->DataPtr = (u32) ((u8 *) o + a->DataPtr);
            if (swapped) {
                for (j = 0; j < a->SubObjCnt - 1; j++) {
                    MBSubObject *k = &((MBSubObject *) a->SubObjPtr)[j];

                    k->QWC = swap16(k->QWC);
                    k->TexIdx = swap16(k->TexIdx);
                    k->LMIdx = swap16(k->LMIdx);
                    k->LodK = swap16(k->LodK);
                }
            }
        }
    }
    for (i = 0; i < o->objdef_cnt; i++) {
        o->romobjs[o->objdefs[i].index].ObjDef = (u32) &o->objdefs[i];
    }
}
#pragma pop

static inline void MBOX_CheckTexLoad(char *name, s32 idx) {
    MBModelInfo *s = &gWinGlobals->model_p->info[idx];
    u32 size = (MLMReadFile(name, sTexFileName, s->tex_size, *(void **)(s->header + 0x70)) + 0xF) & ~0xF;

    if (size > s->tex_size) {
        ErrorPrintf("tex %s load size (%x) > alloc size (%x)\n", name, size, s->tex_size);
    }
}

s32 MBOX_LoadModelFixed(char *name, s32 arg1, s32 arg2, s32 arg3, s32 idx) {
    MBModelGlobals *mgr = gWinGlobals;
    MBModelInfo *slot;
    u8 *obj;
    u32 size;
    s32 off;

    if (idx < 0) {
        idx = MBOX_AllocModel(name);
    }
    off = idx * 16;
    slot = &mgr->model_p->info[idx];
    obj = slot->header;
    slot->unready = 2;
    strncpy(mbox_model_names[idx], name, 0x20);
    mbox_model_names[idx][0x1F] = 0;
    if (strcmp(name, "static") != 0) {
        size = MLMReadFile(name, sGeoFileName, arg1, obj);
        bulletproof_printf("=== LFIXED model[%d]=%-15s, size=0x%08x\n", idx, name, slot->geo_size);
        if (size > slot->geo_size) {
            ErrorPrintf("model[%d]=%s load size (%x) > alloc size (%x)\n", idx, name, size, slot->geo_size);
        }
    }
    strncpy((char *)obj + 0x20, name, 0x20);
    obj[0x3F] = 0;
    SetupModel(idx, name);
    if (slot->unready != 2) {
        return idx;
    }
    slot->unready = 1;
    if (strcmp(name, "static") == 0) {
        pbSetupTexture(idx);
    } else {
        MBOX_CheckTexLoad(name, idx);
        pbSetupTexture(idx);
    }
    if (slot->unready != 1) {
        return idx;
    }
    slot->unready = 0;
    return idx;
}

void MBOX_LoadModel(char *arg0) {
    MBOX_LoadModelFixed(arg0, 0, 0, 0, -1);
}

s32 MBBackgroundLoading(void) {
    if (bg_model >= 0) {
        return bg_model + 1;
    }
    return 0;
}

void BGLoadObjects(MBFileHandle *arg0) {
    if (arg0->done != 1) {
        arg0->unk4 += arg0->unk8;
    }
}

void BGLoadTextures(MBFileHandle *arg0) {
    if (arg0->done != 1) {
        arg0->unk4 += arg0->unk8;
    }
}

#pragma push
#pragma optimize_for_size on
s32 MBOX_BGLoadModelStart(char *name, s32 idx) {
    MBModelGlobals *g;
    MBModelInfo *e;

    g = gWinGlobals;
    pbSetTime(0);
    if (bg_model >= 0) {
        FatalError("MBOX_BGLoadModelStart: bg_model >= 0", 0x800000);
    }
    if (idx < 0) {
        idx = MBOX_AllocModel(name);
    }
    e = &g->model_p->info[idx];
    e->unready = 6;
    bulletproof_printf("============ BGLOAD model[%d]=%s alloc=%x\n", idx, name, e->geo_size);
    bg_model = idx;
    mbBgLoadInfo[idx].objRead = 0;
    mbBgLoadInfo[idx].texRead = 0;
    mbBgLoadInfo[idx].unk8 = 0;
    mbBgLoadInfo[idx].state = 0;
    mbBgLoadInfo[idx].done = 0;
    mbBgLoadInfo[idx].time = pbGetCPUTime();
    strncpy(mbox_model_names[idx], name, 0x20);
    mbox_model_names[idx][0x1F] = 0;
    bg_model = idx;
    return idx;
}
#pragma pop

s32 MBOX_BGLoadModelDone(void) {
    MBModelGlobals *g = gWinGlobals;
    MBModelTable *tbl;
    MBBgLoadInfo *slot;
    MBModelInfo *row;
    s32 idx;
    s32 *done;
    s32 size;
    s32 addr;

    if (bg_model < 0) {
        return 1;
    }
    idx = bg_model;
    tbl = g->model_p;
    slot = &mbBgLoadInfo[idx];
    row = &tbl->info[idx];
    switch (slot->state) {
    case 0: {
        char *name = mbox_model_names[idx];
        addr = (s32)row->header;
        size = tbl->info[idx].geo_size;
        row->unready = 2;
        slot->objRead = StartFileRead(name, sGeoFileName, 0, size, addr, BGLoadObjects);
        slot->state = 1;
        bulletproof_printf("MBOX loading(%d): %s/objects.ps2 [Time=%d]\n", idx, name, gClockFrameNumber);
        break;
    }
    case 1:
        done = &slot->objRead->done;
        if (*done != 0) {
            *done = -1;
            SetupModel(idx, mbox_model_names[idx]);
            slot->objRead = NULL;
            slot->state = 2;
            slot->time = pbGetCPUTime();
            if (row->unready >= 9) {
                return 1;
            }
            row->unready = 4;
        }
        break;
    case 2: {
        char *name = mbox_model_names[idx];
        size = row->tex_size;
        addr = (s32)row->header + row->geo_size;
        row->unready = 3;
        slot->texRead = StartFileRead(name, sTexFileName, 0, size, addr, BGLoadTextures);
        slot->state = 3;
        bulletproof_printf("MBOX loading(%d): %s/textures.ps2 [Time=%d]\n", idx, name, gClockFrameNumber);
        break;
    }
    case 3:
        done = &slot->texRead->done;
        if (*done != 0) {
            *done = -1;
            slot->texRead = NULL;
            slot->state = 4;
            slot->time = pbGetCPUTime();
            pbSetupTexture(idx);
            if (row->unready >= 9) {
                return 1;
            }
            row->unready = 0;
        }
        break;
    case 4:
        bulletproof_printf("MBOX loading(%d) %s: done [TIME=%d]\n", idx, mbox_model_names[idx], gClockFrameNumber);
        bg_model = -1;
        slot->done = 1;
        return 1;
    }
    return 0;
}

