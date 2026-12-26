/* code/mb/mb_model.c: 0x800B7758-0x800B90A4. MB model loader (objects.ngc / textures.ngc),
 * model memory allocator and the object/texture definition lookups. Function names are
 * the Xbox MB_MODEL.OBJ ones. */
#include "types.h"
#include "code/mb/mb_model.h"
#include "code/mb/ml_error.h"
#include "code/mb/ml_mem.h"
#include "gc/staticdata.h"
#include "code/mb/mb_stats.h"
#include "code/mb/mb_objects.h"
#include "code/mb/mb_tree.h"
#include "code/mb/mb_font.h"
#include "code/mb/mb_particle.h"
#include "code/mb/pb_utils.h"
#include "code/mb/pb_texture.h"
#include "code/game/clock.h"
#include "game/pbwindow.h"
#include "game/libc.h"
#ifdef PLATFORM_PC
#include "pc_seams.h"
#endif


/* ---- data ---- */
s32 model_count;
s32 bg_model;
MBBgLoadInfo model_info[MAX_MODELS];
char model_name[MAX_MODELS][0x20];
s32 lock_model_count[4];
s32 mb_model_unused[7];
#ifdef PC_PTR8
static MODELHEADER pc_header[MAX_MODELS];
extern const size_t pc_texture_object_size;   /* pb_texture.c */
#endif

/* forward declarations */
void BGLoadTextures(MLFILE *);
void BGLoadObjects(MLFILE *);
void SetupModel(s32 model, const char *name);
s32 MBOX_AllocModelMem(s32 geosize, s32 texsize, const char *desc);
s32 MBOX_AllocModel(const char *dir);
s32 MBOX_FindObject_Sub(const char *string, s32 model_min, s32 model_max, s32 err);
s32 MBOX_FindTexture_Sub(const char *name, TEXDEF **tex, s32 mbidx_min, s32 mbidx_max, s32 err);
s32 MBOX_LoadModelFixed(const char *dir, s32 obj_size, s32 tex_size, s32 texcount_max, s32 model);
int texcmp(const void *, const void *);
int texidxcmp(const void *, const void *);
int objcmp(const void *, const void *);

static const char sGeoFileName[] = "objects.ngc";
static const char sTexFileName[] = "textures.ngc";

static inline u32 swap32(u32 value) {
#ifdef PLATFORM_PC /* the files are little-endian (PS2 tools), as the PC is: nothing to swap */
    return value;
#endif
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
int objcmp(const void *obj1, const void *obj2) {
    if (obj1 == NULL || obj2 == NULL) {
        return -1;
    }
    return strncmp(obj1, obj2, 15);
}

/* PS2/Xbox MBOX_FindObject_Sub (PDB parameters): MBOX_FindObject, SetObject
 * and NewObject call it with (name, -1, -1, 0/1) on PS2 as here. PS2
 * MBOX_ReallyFindObject (a strstr wrapper around it) has no caller and no GC
 * copy. */
s32 MBOX_FindObject_Sub(const char *string, s32 model_min, s32 model_max, s32 err) {
    PBGLOBAL *pbg_p;
    OBJDEF *odef;
    s32 model;
    char key[0x18];
    MODELHEADER *m;
    s32 idx;

    odef = NULL;
    pbg_p = pbg;
    if (model_min < 0) {
        model_min = 0;
    }
    if (model_max < 0 || model_max >= model_count) {
        model_max = model_count - 1;
    }
    if (string == NULL || *string == '\0') {
        strcpy(key, "AAANULLOBJ");
    } else {
        strncpy(key, string, 0x10);
    }
    for (model = model_min; model <= model_max; model++) {
        if (pbg_p->model_p->info[model].unready == 0) {
            m = pbg_p->model_p->info[model].header;
            odef = bsearch(key, m->objdefs, m->objdef_cnt, sizeof(OBJDEF), objcmp);
            if (odef != NULL) {
                break;
            }
        }
    }
    if (odef == NULL) {
        if (err == -1) {
            return -1;
        }
        strcpy(key, "AAANULLOBJ");
        for (model = 0; model < model_count; model++) {
            if (pbg_p->model_p->info[model].unready == 0) {
                m = pbg_p->model_p->info[model].header;
                odef = bsearch(key, m->objdefs, m->objdef_cnt, sizeof(OBJDEF), objcmp);
                if (odef != NULL) {
                    break;
                }
            }
        }
    }
    if (odef == NULL) {
        FatalErrorf("MBOX_FindObject: %s(%s)", string, key);
    }
    m = pbg_p->model_p->info[model].header;
    if (m->objdef_cnt == 0) {
        idx = odef - m->objdefs;
    } else {
        idx = odef->index;
    }
    return (idx & 0xFFFF) | (model << 16);
}

s32 MBOX_FindObject(const char *string) {
    return MBOX_FindObject_Sub(string, -1, -1, 0);
}

void MBOX_SetObject(mbnode *node, const char *name) {
    MBSetObject(node, MBOX_FindObject_Sub(name, -1, -1, 1));
}

mbnode *MBOX_NewObject(const char *name, void *mat, void *parent, u32 flags) {
    return MBNewObject(MBOX_FindObject_Sub(name, -1, -1, 1), mat, parent, flags);
}

int texidxcmp(const void *ta, const void *tb) {
    return ((TEXDEF *)ta)->Index - ((TEXDEF *)tb)->Index;
}

static inline void *MBOX_LookupTexDef(s32 handle) {
    TEXDEF key;
    PBGLOBAL *mgr;
    s32 idx;
    s32 lo;
    MODELHEADER *m;

    idx = handle >> 16;
    lo = handle & 0xFFFF;
    mgr = pbg;
    if (idx >= model_count) {
        return NULL;
    }
    if (mgr->model_p->info[idx].unready != 0) {
        return NULL;
    }
    if (mgr->model_p->info[idx].header->texdef_cnt == 0) {
        return NULL;
    }
    key.Index = (s16)lo;
    m = mgr->model_p->info[idx].header;
    return bsearch(&key, m->texdefs, m->texdef_cnt, 0x24, texidxcmp);
}

void *MBOX_GetTexDef(s32 tidx) {
    void *res = MBOX_LookupTexDef(tidx);

    if (res != NULL) {
        return res;
    }
    return "???";
}

int texcmp(const void *ta, const void *tb) {
    return strncmp(ta, tb, 30);
}

s32 MBOX_FindTexture_Sub(const char *name, TEXDEF **tex, s32 mbidx_min, s32 mbidx_max, s32 err) {
    char *d;
    char buf[0x2C];
    char *s;
    PBGLOBAL *pbg_p;
    TEXDEF *found;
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
            MODELHEADER *m = pbg_p->model_p->info[i].header;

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

s32 MBOX_FindTexture_Err(const char *name, TEXDEF **tex, s32 err) {
    return MBOX_FindTexture_Sub(name, tex, 0, model_count - 1, err);
}

s32 MBOX_FindTexture(const char *name, TEXDEF **tex) {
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
#ifdef PLATFORM_PC
    {
        extern int pc_psys_none;   /* mb_particle.c */
        if (level == 0) pc_psys_none = 1;   /* from level 2 on (the tower) the ones of level 1 are kept and in use */
    }
#endif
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
    sptr base;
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
        if (idx >= MAX_MODELS) {
            FatalErrorC("MBOX_AllocModel: > max models", 0x800000);
        }
        if (sizeadd > bytesfree) {
            FatalErrorC("Not enough mem to alloc model", 0x800000);
        }
        base = (sptr)GetMemBase();
        sizeadd += 0x100 - (base & 0xFF);
        base += 0x100 - (base & 0xFF);
        AllocMem(sizeadd);
        texsize = bytesfree - BytesFree() - geosize;
#ifdef PC_PTR8
        g->model_p->info[idx].header = &pc_header[idx];
        pc_header[idx].file = (u8 *)base;
#else
        g->model_p->info[idx].header = (MODELHEADER *)base;
#endif
    } else {
#ifdef PC_PTR8
        g->model_p->info[idx].header = &pc_header[idx];
        pc_header[idx].file = gStaticModelData;
#else
        g->model_p->info[idx].header = (MODELHEADER *)gStaticModelData;
#endif
    }
    g->model_p->info[idx].geo_size = geosize;
    g->model_p->info[idx].tex_size = texsize;
    LogfilePrintf("==== ALLOC model[%d]=%-16s, MEM:%06dk -> ", idx, desc ? desc : "<NO DESC>", oldcount >> 10);
    LogfilePrintf("%06dK  [GEO=%dK TEX=%dK]\n", mem_count >> 10, geosize >> 10, texsize >> 10);
    return idx;
}


s32 MBOX_AllocModel(const char *dir) {
    s32 a = FileSize(dir, sGeoFileName);
    s32 b = FileSize(dir, sTexFileName);

    return MBOX_AllocModelMem(a, b, dir);
}

void SetupModel(s32 model, const char *name) {
    PBGLOBAL *mgr = pbg;
    /* read through the field's address: a plain read of the field changes
     * register allocation (pbg, the slot address and the load move) */
    MODELHEADER *o = *(MODELHEADER **)&mgr->model_p->info[model].header;
    u8 swapped = TRUE;
    ROMTEX *b;
    u32 i;
    s32 j;

#ifdef PC_PTR8
    pc_unpack(o, offsetof(MODELHEADER, file), o->file, 0xA0, "84 p10 4 p1 28", 1);
#endif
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
        o->romobjs = (ROMOBJECT *) swap32((uptr) o->romobjs);
        o->romtexs = (MBRomTexture *) swap32((uptr) o->romtexs);
        o->objdefs = (OBJDEF *) swap32((uptr) o->objdefs);
        o->texdefs = (TEXDEF *) swap32((uptr) o->texdefs);
        o->subobjs = (SUBOBJECT *) swap32((uptr) o->subobjs);
        o->geom = (u32 *) swap32((uptr) o->geom);
        o->obj_end = (u32 *) swap32((uptr) o->obj_end);
        o->tex_start = (u32 *) swap32((uptr) o->tex_start);
        o->tex_end = (u32 *) swap32((uptr) o->tex_end);
        o->texbits = (u8 *) swap32((uptr) o->texbits);
        o->lmtex_first = swap16(o->lmtex_first);
        o->lmtex_num = swap16(o->lmtex_num);
    }
    if (o->Version != 0xF00B000D) {
        Errorf("model[%d]=%s has a bad version (%08x) (want %08x)\n", model, o->ModelName, o->Version, 0xF00B000D);
    }
    strncpy(o->ModelName, name, 0x20);
    o->ModelName[0x1F] = 0;
    o->romobjs = (ROMOBJECT *) ((u8 *) MODEL_FILE(o) + (uptr) o->romobjs);
    o->romtexs = (MBRomTexture *) ((u8 *) MODEL_FILE(o) + (uptr) o->romtexs);
    o->objdefs = (OBJDEF *) ((u8 *) MODEL_FILE(o) + (uptr) o->objdefs);
    o->texdefs = (TEXDEF *) ((u8 *) MODEL_FILE(o) + (uptr) o->texdefs);
    o->subobjs = (SUBOBJECT *) ((u8 *) MODEL_FILE(o) + (uptr) o->subobjs);
    o->geom = (u32 *) ((u8 *) MODEL_FILE(o) + (uptr) o->geom);
    o->texbits = (u8 *) MODEL_FILE(o) + (uptr) o->texbits;
    o->obj_end = (u32 *) ((u8 *) MODEL_FILE(o) + (uptr) o->obj_end);
    {
        u32 offset = mgr->model_p->info[model].geo_size;

        o->tex_start = (u32 *) ((uptr) MODEL_FILE(o) + offset);
    }
    o->tex_end = (u32 *) (mgr->model_p->info[model].tex_size + ((uptr) MODEL_FILE(o) + mgr->model_p->info[model].geo_size));
#ifdef PC_PTR8
    o->romobjs = pc_native_array(o->romobjs, o->romobj_cnt, sizeof(ROMOBJECT), 0x40, "24 p2 12 p1 16");
    {
        const u8 *disc = (const u8 *) o->romtexs;
        MBRomTexture *t = pc_native_new(disc, o->romtex_cnt * (sizeof(MBRomTexture) + pc_texture_object_size));

        o->romtexs = t;
        o->texinfo = (struct PbTextureObject *) &t[o->romtex_cnt];
        for (i = 0; i < o->romtex_cnt; i++, disc += 0x40, t++) {
            t->format = disc[0];
            t->flags = *(u16 *) &disc[8];
            t->data = (void *) (uptr) *(u32 *) &disc[0xC];
            t->TexShiftIdx = *(u16 *) &disc[0x12];
            t->width = *(u16 *) &disc[0x16];
            t->height = *(u16 *) &disc[0x18];
        }
    }
#endif
#ifdef PLATFORM_PC
    pc_seams_forget(o->romobjs, o->romobj_cnt * sizeof(ROMOBJECT));
#endif
    b = (ROMTEX *) o->romtexs;
    if (swapped) {
        for (i = 0; i < o->romobj_cnt; i++) {
            ROMOBJECT *a = &o->romobjs[i];

            a->InvRad = swapF32(a->InvRad);
            a->BndRad = swapF32(a->BndRad);
            a->Flags = swap32(a->Flags);
            a->SubObjCnt = swap32(a->SubObjCnt);
            a->SubObj0_QWC = swap16(a->SubObj0_QWC);
            a->SubObj0_TexIdx = swap16(a->SubObj0_TexIdx);
            a->SubObj0_LMIdx = swap16(a->SubObj0_LMIdx);
            a->SubObj0_LodK = swap16(a->SubObj0_LodK);
            a->SubObjPtr = (SUBOBJECT *) swap32((uptr) a->SubObjPtr);
            a->DataPtr = (u32 *) swap32((uptr) a->DataPtr);
            a->VertCount = swap32(a->VertCount);
            a->TriCount = swap32(a->TriCount);
            a->IDnum = swap32(a->IDnum);
            a->ObjDef = (OBJDEF *) swap32((uptr) a->ObjDef);
        }
#ifndef PC_PTR8
        for (i = 0; i < o->romtex_cnt; i++) {
            ROMTEX *p = &b[i];

            p->Flags = swap16(p->Flags);
            p->TexBase = (u32 *) swap32((uptr) p->TexBase);
            p->TexShiftIdx = swap16(p->TexShiftIdx);
            p->Width = swap16(p->Width);
            p->Height = swap16(p->Height);
        }
        for (i = 0; i < o->romtex_cnt; i++) {
            ROMTEX *src = &b[i];
            MBRomTexture *dst = &((MBRomTexture *) b)[i];

            dst->format = src->Format;
            dst->flags = src->Flags;
            dst->data = src->TexBase;
            dst->TexShiftIdx = src->TexShiftIdx;
            dst->width = src->Width;
            dst->height = src->Height;
        }
        o->texinfo = (struct PbTextureObject *) &((MBRomTexture *) b)[o->romtex_cnt];
#endif
        for (i = 0; i < o->objdef_cnt; i++) {
            OBJDEF *c = &o->objdefs[i];

            c->bndrad = swapF32(c->bndrad);
            c->index = swap16(c->index);
            c->nframes = swap16(c->nframes);
        }
        for (i = 0; i < o->texdef_cnt; i++) {
            TEXDEF *d = &o->texdefs[i];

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
        ROMOBJECT *a = &o->romobjs[i];

        a->ObjDef = 0;
        if (a->SubObjCnt < 1 || a->SubObj0_QWC < 1 || a->DataPtr == 0 || (a->SubObjCnt > 1 && a->SubObjPtr == 0)) {
            a->SubObjCnt = 0;
        } else {
            a->SubObjPtr = (SUBOBJECT *) ((u8 *) MODEL_FILE(o) + (uptr) a->SubObjPtr);
            a->DataPtr = (u32 *) ((u8 *) MODEL_FILE(o) + (uptr) a->DataPtr);
            if (swapped) {
                for (j = 0; j < a->SubObjCnt - 1; j++) {
                    SUBOBJECT *k = &a->SubObjPtr[j];

                    k->QWC = swap16(k->QWC);
                    k->TexIdx = swap16(k->TexIdx);
                    k->LMIdx = swap16(k->LMIdx);
                    k->LodK = swap16(k->LodK);
                }
            }
        }
    }
    for (i = 0; i < o->objdef_cnt; i++) {
        o->romobjs[o->objdefs[i].index].ObjDef = &o->objdefs[i];
    }
}

/* PS2/Xbox MBLoadTexturesWait(dir, model) (no GC symbol: inlined in
 * MBOX_LoadModelFixed, its only caller on PS2). */
static inline void MBLoadTexturesWait(const char *dir, s32 model) {
    PBMODELINFO *s = &pbg->model_p->info[model];
    u32 size = (MLMReadFile(dir, sTexFileName, s->tex_size, s->header->tex_start) + 0xF) & ~0xF;

    if (size > s->tex_size) {
        Errorf("tex %s load size (%x) > alloc size (%x)\n", dir, size, s->tex_size);
    }
    pbSetupTexture(model);
}

s32 MBOX_LoadModelFixed(const char *dir, s32 obj_size, s32 tex_size, s32 texcount_max, s32 model) {
    PBGLOBAL *mgr = pbg;
    PBMODELINFO *slot;
    MODELHEADER *mh;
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
        size = MLMReadFile(dir, sGeoFileName, obj_size, MODEL_FILE(mh));
        LogfilePrintf("=== LFIXED model[%d]=%-15s, size=0x%08x\n", model, dir, slot->geo_size);
        if (size > slot->geo_size) {
            Errorf("model[%d]=%s load size (%x) > alloc size (%x)\n", model, dir, size, slot->geo_size);
        }
    }
    strncpy(mh->ModelName, dir, 0x20);
    mh->ModelName[0x1F] = 0;
    SetupModel(model, dir);
    if (slot->unready != 2) {
        return model;
    }
    slot->unready = 1;
    if (strcmp(dir, "static") == 0) {
        pbSetupTexture(model);
    } else {
        MBLoadTexturesWait(dir, model);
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
    LogfilePrintf("============ BGLOAD model[%d]=%s alloc=%x\n", model, dir, e->geo_size);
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
    sptr addr;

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
        addr = (sptr)MODEL_FILE(row->header);
        size = tbl->info[idx].geo_size;
        row->unready = 2;
        slot->objRead = (MLFILE *)StartFileRead(name, sGeoFileName, 0, size, (void *)addr, BGLoadObjects);
        slot->state = 1;
        LogfilePrintf("MBOX loading(%d): %s/objects.ps2 [Time=%d]\n", idx, name, ITime);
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
        addr = (sptr)MODEL_FILE(row->header) + row->geo_size;
        row->unready = 3;
        slot->texRead = (MLFILE *)StartFileRead(name, sTexFileName, 0, size, (void *)addr, BGLoadTextures);
        slot->state = 3;
        LogfilePrintf("MBOX loading(%d): %s/textures.ps2 [Time=%d]\n", idx, name, ITime);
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
        LogfilePrintf("MBOX loading(%d) %s: done [TIME=%d]\n", idx, model_name[idx], ITime);
        bg_model = -1;
        slot->done = 1;
        return 1;
    }
    return 0;
}

