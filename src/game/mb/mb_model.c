/* game/mb/mb_model.c: 0x800B7758-0x800B90A4. MB model loader (objects.ngc / textures.ngc),
 * model memory allocator and the object/texture definition lookups. Function names are
 * the Xbox MB_MODEL.OBJ ones. */
#include "types.h"
#include "game/mb/mb_model.h"
#include "game/ps2/ml_error.h"
#include "game/sys/ml_mem.h"
#include "game/sys/staticdata.h"
#include "game/mb/mb_stats.h"
#include "game/mb/mb_objects.h"
#include "game/mb/mb_tree.h"
#include "game/mb/mb_font.h"
#include "game/mb/mb_particle.h"
#include "game/pb/pbutils.h"
#include "game/pb/pb_texture.h"
#include "game/game/clock.h"
#include "game/pbwindow.h"

/* ---- types ---- */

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
    s32 Unused[4];
} MBRomObj;

/* Xbox ROMTEX (0x40, PS2 GS layout); SetupModel reads Format, Flags,
 * TexBase, TexShiftIdx, Width and Height. TexDef is a file offset here. */
typedef struct MBRomTex {
    /* 0x00 */ u8 Format;
    /* 0x01 */ s8 LodK;
    /* 0x02 */ u8 MipMaps;
    /* 0x03 */ u8 Width64;
    /* 0x04 */ u16 WidthLog2;
    /* 0x06 */ u16 HeightLog2;
    /* 0x08 */ u16 Flags;
    /* 0x0A */ u16 TexPalIndex;
    /* 0x0C */ s32 TexBase;
    /* 0x10 */ u16 TexPalCnt;
    /* 0x12 */ u16 TexShiftIdx;
    /* 0x14 */ u16 NumFrames;
    /* 0x16 */ u16 Width;
    /* 0x18 */ u16 Height;
    /* 0x1A */ u16 Size;
    /* 0x1C */ u32 TexDef;
    /* 0x20 */ u32 TEX0[2];
    /* 0x28 */ u32 MIPTBP1[2];
    /* 0x30 */ u32 MIPTBP2[2];
    /* 0x38 */ u16 vram_addr[2];
    /* 0x3C */ u16 clut_addr[2];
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

char *strcpy(char *, const char *);
char *strncpy(char *, const char *, u32);
s32 strcmp(char *, char *);
int strncmp(const char *, const char *, int);
int toupper(int c);
extern void *bsearch(void *key, void *base, u32 num, u32 size, s32 (*cmp)(const void *, const void *));

/* ---- data ---- */
s32 model_count;
s32 bg_model;
MBBgLoadInfo model_info[21];
char model_name[21][0x20];
s32 lock_model_count[4];
s32 mb_model_unused[7];

/* forward declarations */
void BGLoadTextures(MLFILE *);
void BGLoadObjects(MLFILE *);
void SetupModel(s32 model, const char *name);
s32 MBOX_AllocModelMem(s32 geosize, s32 texsize, const char *desc);
s32 MBOX_AllocModel(const char *dir);
s32 MBOX_ReallyFindObject(const char *string, s32 start, s32 end, s32 flag);
s32 MBOX_FindTexture_Sub(const char *name, MBTexDef **tex, s32 mbidx_min, s32 mbidx_max, s32 err);
s32 MBOX_LoadModelFixed(const char *dir, s32 obj_size, s32 tex_size, s32 texcount_max, s32 model);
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
s32 objcmp(const void *obj1, const void *obj2) {
    if (obj1 == NULL || obj2 == NULL) {
        return -1;
    }
    return strncmp(obj1, obj2, 15);
}

s32 MBOX_ReallyFindObject(const char *string, s32 start, s32 end, s32 flag) {
    PBGLOBAL *g;
    MBObjDef *rec;
    s32 model;
    char key[0x18];
    MBModelHeader *m;
    s32 idx;

    rec = NULL;
    g = pbg;
    if (start < 0) {
        start = 0;
    }
    if (end < 0 || end >= model_count) {
        end = model_count - 1;
    }
    if (string == NULL || *string == '\0') {
        strcpy(key, "AAANULLOBJ");
    } else {
        strncpy(key, string, 0x10);
    }
    for (model = start; model <= end; model++) {
        if (g->model_p->info[model].unready == 0) {
            m = (MBModelHeader *)g->model_p->info[model].header;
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
        for (model = 0; model < model_count; model++) {
            if (g->model_p->info[model].unready == 0) {
                m = (MBModelHeader *)g->model_p->info[model].header;
                rec = bsearch(key, m->objdefs, m->objdef_cnt, sizeof(MBObjDef), objcmp);
                if (rec != NULL) {
                    break;
                }
            }
        }
    }
    if (rec == NULL) {
        FatalErrorf("MBOX_FindObject: %s(%s)", string, key);
    }
    m = (MBModelHeader *)g->model_p->info[model].header;
    if (m->objdef_cnt == 0) {
        idx = rec - m->objdefs;
    } else {
        idx = rec->index;
    }
    return (idx & 0xFFFF) | (model << 16);
}

s32 MBOX_FindObject(const char *string) {
    return MBOX_ReallyFindObject(string, -1, -1, 0);
}

void MBOX_SetObject(mbnode *node, const char *name) {
    MBSetObject(node, MBOX_ReallyFindObject(name, -1, -1, 1));
}

mbnode *MBOX_NewObject(const char *name, void *mat, void *parent, u32 flags) {
    return MBNewObject(MBOX_ReallyFindObject(name, -1, -1, 1), mat, parent, flags);
}

s32 texidxcmp(const void *ta, const void *tb) {
    return ((MBTexDef *)ta)->Index - ((MBTexDef *)tb)->Index;
}

static inline void *MBOX_LookupTexDef(s32 handle) {
    MBTexDef key;
    PBGLOBAL *mgr;
    s32 idx;
    s32 lo;
    MBModelHeader *m;

    idx = handle >> 16;
    lo = handle & 0xFFFF;
    mgr = pbg;
    if (idx >= model_count) {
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

void *MBOX_GetTexDef(s32 tidx) {
    void *res = MBOX_LookupTexDef(tidx);

    if (res != NULL) {
        return res;
    }
    return "???";
}

s32 texcmp(const void *ta, const void *tb) {
    return strncmp(ta, tb, 30);
}

s32 MBOX_FindTexture_Sub(const char *name, MBTexDef **tex, s32 mbidx_min, s32 mbidx_max, s32 err) {
    char *d;
    char buf[0x2C];
    char *s;
    PBGLOBAL *pbg_p;
    MBTexDef *found;
    s32 i;
    s32 ret;

    s = name;
    found = NULL;
    d = buf;
    pbg_p = pbg;
    while (*s == ' ' || *s == '\t' || *s == '\n') {
        s += 1;
    }
    while (*s != 0 && *s != ' ' && *s != '\t' && *s != '\n') {
        *d = toupper(*s);
        s++;
        d++;
    }
    *d = 0;
    if (mbidx_min < 0) {
        mbidx_min = 0;
    }
    if (mbidx_max < 0 || mbidx_max >= model_count) {
        mbidx_max = model_count - 1;
    }
    for (i = mbidx_min; i <= mbidx_max; i++) {
        if (pbg_p->model_p->info[i].unready == 0) {
            MBModelHeader *m = (MBModelHeader *)pbg_p->model_p->info[i].header;

            found = bsearch(buf, m->texdefs, m->texdef_cnt, 0x24, texcmp);
            if (found != NULL) {
                break;
            }
        }
    }
    if (found == NULL) {
        if (err == -1) {
            return -1;
        }
        if (tex != NULL) {
            *tex = NULL;
        }
        return 0;
    }
    ret = (i << 16) | (found->Index & 0xFFFF);
    if (tex != NULL) {
        *tex = found;
    }
    return ret;
}

s32 MBOX_FindTexture_Err(const char *name, MBTexDef **tex, s32 err) {
    return MBOX_FindTexture_Sub(name, tex, 0, model_count - 1, err);
}

s32 MBOX_FindTexture(const char *name, MBTexDef **tex) {
    return MBOX_FindTexture_Sub(name, tex, 0, model_count - 1, 0);
}

void MBOX_ResetModels(void) {
    PBGLOBAL *p = pbg;

    MBResetFonts();
    pbRemoveAllTextures(0);
    model_count = 0;
    p->model_p->count = 0;
    bg_model = -1;
}

void MBOX_ResetUnlockedModels(s32 level) {
    PBGLOBAL *p = pbg;

    pbRemoveAllTextures(level);
    FreeUnlockedMem(level);
    MBResetUnlockedFonts(level);
    model_count = lock_model_count[level];
    p->model_p->count = model_count;
    MBTreeInit();
    bg_model = -1;
    if (level == 1) {
        MBInitStats();
        MBInitPsys();
    }
}

void MBOX_LockModels(s32 level) {
    LockMem(level);
    MBLockFonts(level);
    lock_model_count[level] = model_count;
}

s32 MBOX_AllocModelMem(s32 geosize, s32 texsize, const char *desc) {
    PBGLOBAL *g;
    s32 oldcount;
    s32 idx;
    s32 bytesfree;
    s32 base;
    s32 sizeadd;

    g = pbg;
    idx = g->model_p->count++;
    model_count = g->model_p->count;
    g->model_p->info[idx].unready = 8;
    g->model_p->info[idx].header = 0;
    g->model_p->info[idx].geo_size = 0;
    g->model_p->info[idx].tex_size = 0;
    geosize = (geosize + 0xFF) & ~0xFF;
    texsize = (texsize + 0xF) & ~0xF;
    if (strcmp(desc, "static") != 0) {
        sizeadd = geosize + texsize;
        bytesfree = BytesFree();
        oldcount = mem_count;
        if (idx >= 21) {
            FatalErrorC("MBOX_AllocModel: > max models", 0x800000);
        }
        if (sizeadd > bytesfree) {
            FatalErrorC("Not enough mem to alloc model", 0x800000);
        }
        base = (s32)GetMemBase();
        sizeadd += 0x100 - (base & 0xFF);
        base += 0x100 - (base & 0xFF);
        AllocMem(sizeadd);
        texsize = bytesfree - BytesFree() - geosize;
        g->model_p->info[idx].header = (u8 *)base;
    } else {
        g->model_p->info[idx].header = (u8 *)gStaticModelData;
    }
    g->model_p->info[idx].geo_size = geosize;
    g->model_p->info[idx].tex_size = texsize;
    bulletproof_printf("==== ALLOC model[%d]=%-16s, MEM:%06dk -> ", idx, desc ? desc : "<NO DESC>", oldcount >> 10);
    bulletproof_printf("%06dK  [GEO=%dK TEX=%dK]\n", mem_count >> 10, geosize >> 10, texsize >> 10);
    return idx;
}


s32 MBOX_AllocModel(const char *dir) {
    s32 a = FileSize(dir, sGeoFileName);
    s32 b = FileSize(dir, sTexFileName);

    return MBOX_AllocModelMem(a, b, dir);
}

void SetupModel(s32 model, const char *name) {
    PBGLOBAL *mgr = pbg;
    /* read through the field's address: a plain (MBModelHeader *) cast of the void *
     * value changes register allocation */
    MBModelHeader *o = *(MBModelHeader **)&mgr->model_p->info[model].header;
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
        Errorf("model[%d]=%s has a bad version (%08x) (want %08x)\n", model, o->ModelName, o->Version, 0xF00B000D);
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
        u32 offset = mgr->model_p->info[model].geo_size;

        o->tex_start = (u32) o + offset;
    }
    o->tex_end = mgr->model_p->info[model].tex_size + ((u32) o + mgr->model_p->info[model].geo_size);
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
        if (o->texdefs[j].Name[0] != 0) {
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

static inline void MBOX_CheckTexLoad(const char *name, s32 idx) {
    PBMODELINFO *s = &pbg->model_p->info[idx];
    u32 size = (MLMReadFile(name, sTexFileName, s->tex_size, (void *)((MBModelHeader *)s->header)->tex_start) + 0xF) & ~0xF;

    if (size > s->tex_size) {
        Errorf("tex %s load size (%x) > alloc size (%x)\n", name, size, s->tex_size);
    }
}

s32 MBOX_LoadModelFixed(const char *dir, s32 obj_size, s32 tex_size, s32 texcount_max, s32 model) {
    PBGLOBAL *mgr = pbg;
    PBMODELINFO *slot;
    u8 *mh;
    u32 size;
    s32 off;

    if (model < 0) {
        model = MBOX_AllocModel(dir);
    }
    off = model * 16;
    slot = &mgr->model_p->info[model];
    mh = slot->header;
    slot->unready = 2;
    strncpy(model_name[model], dir, 0x20);
    model_name[model][0x1F] = 0;
    if (strcmp(dir, "static") != 0) {
        size = MLMReadFile(dir, sGeoFileName, obj_size, mh);
        bulletproof_printf("=== LFIXED model[%d]=%-15s, size=0x%08x\n", model, dir, slot->geo_size);
        if (size > slot->geo_size) {
            Errorf("model[%d]=%s load size (%x) > alloc size (%x)\n", model, dir, size, slot->geo_size);
        }
    }
    strncpy((char *)mh + 0x20, dir, 0x20);
    mh[0x3F] = 0;
    SetupModel(model, dir);
    if (slot->unready != 2) {
        return model;
    }
    slot->unready = 1;
    if (strcmp(dir, "static") == 0) {
        pbSetupTexture(model);
    } else {
        MBOX_CheckTexLoad(dir, model);
        pbSetupTexture(model);
    }
    if (slot->unready != 1) {
        return model;
    }
    slot->unready = 0;
    return model;
}

s32 MBOX_LoadModel(const char *dir) {
    return MBOX_LoadModelFixed(dir, 0, 0, 0, -1);
}

s32 MBBackgroundLoading(void) {
    if (bg_model >= 0) {
        return bg_model + 1;
    }
    return 0;
}

void BGLoadObjects(MLFILE *finfo) {
    if (finfo->done != 1) {
        finfo->destbuf += finfo->destbufsize;
    }
}

void BGLoadTextures(MLFILE *finfo) {
    if (finfo->done != 1) {
        finfo->destbuf += finfo->destbufsize;
    }
}

s32 MBOX_BGLoadModelStart(const char *dir, s32 model) {
    PBGLOBAL *g;
    PBMODELINFO *e;

    g = pbg;
    pbSetTime(0);
    if (bg_model >= 0) {
        FatalErrorC("MBOX_BGLoadModelStart: bg_model >= 0", 0x800000);
    }
    if (model < 0) {
        model = MBOX_AllocModel(dir);
    }
    e = &g->model_p->info[model];
    e->unready = 6;
    bulletproof_printf("============ BGLOAD model[%d]=%s alloc=%x\n", model, dir, e->geo_size);
    bg_model = model;
    model_info[model].objRead = 0;
    model_info[model].texRead = 0;
    model_info[model].lightmaps = 0;
    model_info[model].state = 0;
    model_info[model].done = 0;
    model_info[model].time = pbGetTime();
    strncpy(model_name[model], dir, 0x20);
    model_name[model][0x1F] = 0;
    bg_model = model;
    return model;
}

s32 MBOX_BGLoadModelDone(void) {
    PBGLOBAL *g = pbg;
    PBGLOBAL_MODEL *tbl;
    MBBgLoadInfo *slot;
    PBMODELINFO *row;
    s32 idx;
    s32 *done;
    s32 size;
    s32 addr;

    if (bg_model < 0) {
        return 1;
    }
    idx = bg_model;
    tbl = g->model_p;
    slot = &model_info[idx];
    row = &tbl->info[idx];
    switch (slot->state) {
    case 0: {
        char *name = model_name[idx];
        addr = (s32)row->header;
        size = tbl->info[idx].geo_size;
        row->unready = 2;
        slot->objRead = (MLFILE *)StartFileRead(name, sGeoFileName, 0, size, (void *)addr, BGLoadObjects);
        slot->state = 1;
        bulletproof_printf("MBOX loading(%d): %s/objects.ps2 [Time=%d]\n", idx, name, ITime);
        break;
    }
    case 1:
        done = (s32 *)&slot->objRead->done;
        if (*done != 0) {
            *done = -1;
            SetupModel(idx, model_name[idx]);
            slot->objRead = NULL;
            slot->state = 2;
            slot->time = pbGetTime();
            if (row->unready >= 9) {
                return 1;
            }
            row->unready = 4;
        }
        break;
    case 2: {
        char *name = model_name[idx];
        size = row->tex_size;
        addr = (s32)row->header + row->geo_size;
        row->unready = 3;
        slot->texRead = (MLFILE *)StartFileRead(name, sTexFileName, 0, size, (void *)addr, BGLoadTextures);
        slot->state = 3;
        bulletproof_printf("MBOX loading(%d): %s/textures.ps2 [Time=%d]\n", idx, name, ITime);
        break;
    }
    case 3:
        done = (s32 *)&slot->texRead->done;
        if (*done != 0) {
            *done = -1;
            slot->texRead = NULL;
            slot->state = 4;
            slot->time = pbGetTime();
            pbSetupTexture(idx);
            if (row->unready >= 9) {
                return 1;
            }
            row->unready = 0;
        }
        break;
    case 4:
        bulletproof_printf("MBOX loading(%d) %s: done [TIME=%d]\n", idx, model_name[idx], ITime);
        bg_model = -1;
        slot->done = 1;
        return 1;
    }
    return 0;
}

