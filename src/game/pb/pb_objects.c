/* game/pb/pb_objects.c: 0x800C38C0-0x800C3F58 (Xbox pb_objects.obj).
 * The allocator, model and sequence-counter routines that used to open this
 * file are Xbox PB_MEM / PB_MODEL / pb_irqhandle and now live in pb_mem.c,
 * pb_model.c and pb_irqhandle.c: the alignment padding in .sdata/.sbss
 * between their data only fits separate TUs. */
#include "common.h"

/* 0x800-byte object push-buffer node (free list). */
typedef struct PBSPRBUF {
    struct PBSPRBUF *next;
    u8 pad[0x7FC];
} PBSPRBUF;

typedef struct PBGLOBAL_MEM {
    s32 spr_buf_sema_id;
    PBSPRBUF *spr_free_head;
} PBGLOBAL_MEM;

typedef struct PBMODELINFO {
    void *header;
    u32 geo_size;
    u32 tex_size;
    s32 unready;
} PBMODELINFO;

typedef struct PBModelTable {
    s32 count;
    PBMODELINFO info[21];
} PBModelTable;

typedef struct PBGlobal {
    u8 pad0[0x2C];
    PBGLOBAL_MEM *mem_p;
    PBModelTable *model_p;
} PBGlobal;

typedef struct PBSubObject {
    u16 QWC;
    u16 TexIdx;
    u16 LMIdx;
    s16 LodK;
} PBSubObject;

typedef struct PBRomObject {
    f32 InvRad;
    f32 BndRad;
    u32 Flags;
    s32 SubObjCnt;
    u16 SubObj0_QWC;
    u16 SubObj0_TexIdx;
    u16 SubObj0_LMIdx;
    s16 SubObj0_LodK;
    PBSubObject *SubObjPtr;
    u32 *DataPtr;
    s32 VertCount;
    s32 TriCount;
    s32 IDnum;
    char *ObjDef;
} PBRomObject;

typedef struct PBObject {
    u8 pad0[0x58];
    u32 texaltidx;
    s16 texchangeidx;
    u8 pad5E[2];
    u32 flags;
    u8 pad64[8];
    u32 index;
    PBRomObject *data;
} PBObject;

/* Object-debug control block (0xE4 bytes, .data 0x801281AC). */
typedef struct PBObjDebug {
    s32 state;      /* 0x00 : single-step level */
    s32 unk04[5];   /* 0x04 */
    s32 unk18[5];   /* 0x18 : initialised to -1 */
    u8 pad2C[8];    /* 0x2C */
    s32 step;       /* 0x34 : current PB_ODB_* state */
    void *obj;      /* 0x38 */
    char *defName;  /* 0x3C */
    u8 pad40[0xA4]; /* 0x40 */
} PBObjDebug;

extern PBGlobal *gWinGlobals;

/* .data */
char *pb_odb_state_names[7] = {
    "PB_ODB_NOT_DRAWING_OBJECT",
    "PB_ODB_DONE",
    "PB_ODB_OBJ_GETTEX",
    "PB_ODB_OBJ_GETTEX_DONE",
    "PB_ODB_OBJ_DRAWING",
    "PB_ODB_OBJ_DRAWING_DONE",
    "PB_ODB_END",
};
PBObjDebug odb = {0, {0}, {-1, -1, -1, -1, -1}};

/* .sdata */
s32 pb_win_setup_pending = -1;  /* cleared by pbWinSetup (pb_window.c) */
s32 pb_obj_pos_lights_on = 1;   /* draw-hook enable (Xbox screen_clip_near_objs?) */
PBObjDebug *odb_p = &odb;

void FatalError(void *, s32);
void pbPageEnd(s32);
u32 pbGsSyncPath(s32, s32, const char *);
s32 pbLoadTex(u32);
void bulletproof_printf(const char *fmt, ...);
u32 pbGetTime(void);
s32 pbSetDORegs(s32 a, u32 b, s32 c, u32 d, u32 e, u32 f, f32 *g, void *h, void *i);
void pbSetupPosLights(f32 r, s32 a, void *obj, f32 *m);

s32 pbObjTexSub(PBObject *obj, s32 arg1, s32 arg2, u32 *arg3);
s32 pbSendObjTexturesSub(s32 arg0, PBRomObject *arg1);
void pbDebugObjSStep(PBObject *arg0, s32 arg1);

#pragma push
#pragma exceptions on
static inline s32 pbDrawObjectExtra(PBRomObject *data) {
    return data->SubObjCnt - 1;
}

s32 pbDrawObject(f32 *arg0, PBObject *obj) {
    PBGlobal *mgr = gWinGlobals;
    u32 pad0[1];
    u32 flags;
    PBRomObject *data;
    int id;
    PBSubObject *sub;
    s32 n;
    s32 tex;
    register u32 *ptr;
    s32 s;
    u32 t;
    u32 pad[1];

    if (obj->index == 0) {
        return 0;
    }
    id = obj->index >> 16;
    data = obj->data;
    if (mgr->model_p->info[id].unready != 0) {
        return 0;
    }
    if (data->SubObjCnt == 0) {
        return 0;
    }
    flags = obj->flags & 0x1090D7C0;
    tex = pbObjTexSub(obj, data->SubObj0_TexIdx, id, &flags);
    s = data->SubObj0_LodK;
    ptr = data->DataPtr;
    t = data->SubObj0_LMIdx;
    if (data->Flags & 0x100) {
        flags |= 0x20000;
    }
    if (flags & 0x8000) {
        flags |= 0x20000;
    }
    if ((int)pb_obj_pos_lights_on != 0) {
        pbSetupPosLights(data->BndRad, 0, obj, arg0);
    }
    pbSetDORegs(0, tex, s, t, flags, id, arg0, ptr, obj);
    n = pbDrawObjectExtra(data);
    if (n) {
        unsigned long w;
        sub = data->SubObjPtr;
        w = data->SubObj0_QWC;
        do {
            ptr += (s32)w * 4;
            tex = pbObjTexSub(obj, sub->TexIdx, id, &flags);
            s = sub->LodK;
            t = sub->LMIdx;
            w = sub->QWC;
            pbSetDORegs(0, tex, s, t, flags, id, 0, ptr, 0);
            sub++;
        } while (--n);
    }
    return 0;
}
#pragma pop

/* GUESS: pbObjectBsearch and printSelObj (Xbox pb_objects.obj, between
 * pbDrawObject and pbObjTexSub in reverse) are dead-stripped from the GC DOL,
 * but their strings stay in this file's .rodata string pool between the
 * PB_ODB_* names and "NO-ObjDef". Only the strings are evidence; the bodies
 * below are minimal stand-ins that emit them in pool order. */
void pbObjectBsearch(s32 model, s32 obj) {
    bulletproof_printf("BINARY SEARCH: Is object visible? (yy/nn)\n");
    if (model >= 0) {
        bulletproof_printf("Binary search selected model %d\n", model);
    } else {
        bulletproof_printf("Could not locate model with binary search\n");
    }
    if (obj >= 0) {
        bulletproof_printf("Binary search selected obj %d\n", obj);
    } else {
        bulletproof_printf("Could not locate object with binary search\n");
    }
}

void printSelObj(s32 m0, s32 m1, s32 o0, s32 o1, s32 sub, s32 nsub, s32 tri, s32 ntri) {
    bulletproof_printf("SELECTED:  Model");
    bulletproof_printf("s %d - %d;", m0, m1);
    bulletproof_printf("   Object");
    bulletproof_printf("s %d - %d", o0, o1);
    bulletproof_printf("  (all objs);");
    bulletproof_printf("   Subobj %d", sub);
    bulletproof_printf("   (all %d subobjs);", nsub);
    bulletproof_printf("   Triangle %d", tri);
    bulletproof_printf("   (%d tris in obj);", ntri);
}

s32 pbObjTexSub(PBObject *obj, s32 arg1, s32 arg2, u32 *arg3) {
    s32 result;
    s16 id = obj->texchangeidx;

    *arg3 &= ~0x80000;
    switch (id) {
    case -1:
        result = (arg1 & 0xFFFF) | (arg2 << 16);
        break;
    case -2:
        result = obj->texaltidx;
        break;
    case -4:
        result = (arg1 & 0xFFFF) | (arg2 << 16);
        *arg3 |= 0x08000000;
        break;
    case -3:
        result = obj->texaltidx;
        *arg3 |= 0x80000;
        break;
    default:
        if (arg1 == id) {
            result = obj->texaltidx;
        } else {
            result = (arg1 & 0xFFFF) | (arg2 << 16);
        }
        break;
    }
    return result;
}

#pragma push
#pragma exceptions on
static inline void fn_800C3AFC_SetState(s32 state, PBObject *obj, char *name) {
    odb_p->step = state;
    odb_p->obj = obj;
    odb_p->defName = name ? name : "NO-ObjDef";
    if (odb_p->state != 0) {
        pbDebugObjSStep(obj, state);
    }
}

#pragma optimize_for_size on
s32 pbSendObjTextures(PBObject *obj) {
    s32 load;
    s32 ok;
    u32 id;

    ok = 1;
    id = 0xFFFFFFFF;
    fn_800C3AFC_SetState(2, obj, obj->data->ObjDef);
    switch (obj->texchangeidx) {
    case -1:
        load = 1;
        break;
    case -2:
        id = obj->texaltidx;
        load = 0;
        break;
    case -4:
        id = obj->texaltidx;
        load = 1;
        break;
    case -3:
        id = obj->texaltidx;
        load = 0;
        break;
    default:
        id = obj->texaltidx;
        load = 1;
        break;
    }
    if (id != 0xFFFFFFFF) {
        ok = pbLoadTex(id);
        if (ok == 0) {
            pbPageEnd(0);
            ok = pbLoadTex(id);
        }
    }
    if (ok != 0 && load != 0) {
        ok = pbSendObjTexturesSub(obj->index >> 16, obj->data);
        if (ok == 0) {
            ok = 1;
            pbPageEnd(0);
            if (id != 0xFFFFFFFF) {
                ok = pbLoadTex(id);
            }
            if (ok != 0) {
                ok = pbSendObjTexturesSub(obj->index >> 16, obj->data);
            }
            if (ok == 0) {
                FatalError("Obj Textures Larger than a page", 0x800000);
            }
        }
    }
    odb_p->step = 3;
    if (odb_p->state != 0) {
        pbDebugObjSStep(obj, 3);
    }
    return ok;
}
#pragma optimize_for_size reset
#pragma pop

#pragma push
#pragma optimize_for_size on
s32 pbSendObjTexturesSub(s32 arg0, PBRomObject *arg1) {
    PBSubObject *e;
    u32 hi;
    s32 n;
    s32 v;
    PBModelTable *list;

    list = gWinGlobals->model_p;
    if (list->info[arg0].unready != 0) {
        return 1;
    }
    if (arg1->SubObjCnt == 0) {
        return 1;
    }
    v = arg1->SubObj0_TexIdx;
    n = arg1->SubObjCnt;
    e = arg1->SubObjPtr;
    hi = arg0 << 16;
    do {
        if (v < 0) {
            v = 0;
        }
        v |= hi;
        if (pbLoadTex(v) == 0) {
            return 0;
        }
        v = e->TexIdx;
        e++;
    } while (--n != 0);
    return 1;
}
#pragma optimize_for_size reset
#pragma pop

#pragma push
#pragma exceptions on
void pbDebugObjSStep(PBObject *arg0, s32 arg1) {
    u32 time;
    u32 flags;

    switch (arg1) {
    case 2:
        if (odb_p->state < 4) return;
    case 3:
        if (odb_p->state < 3) return;
    case 4:
        if (odb_p->state < 2) return;
    case 5:
    case 6:
        break;
    }

    time = pbGetTime();
    for (;;) {
        flags = pbGsSyncPath(1, 0, "pb_objects.c:__LINE__");
        if (flags == 0) break;
        if (pbGetTime() - time > 0x23C34600U) {
            time = pbGetTime();
            bulletproof_printf("OBJECT SINGLE STEP TIMEOUT\n");
            bulletproof_printf("STATE:    %s\n", arg1 <= 6 ? pb_odb_state_names[arg1] : "???");
            bulletproof_printf("  node=   0x%08x\n", arg0);
            bulletproof_printf("  objidx= 0x%08x\n", arg0->index);
            if ((u32)arg0->data->ObjDef != 0) {
                bulletproof_printf("OBJECT = '%s'\n", arg0->data->ObjDef);
            }
            bulletproof_printf("Status from SyncPath:\n");
            bulletproof_printf("    GIF:  %s\n", (flags & 0x10) ? "busy" : "idle");
            bulletproof_printf("    VU1:  %s\n", (flags & 0x8) ? "busy" : "idle");
            bulletproof_printf("    VIF1: %s\n", (flags & 0x4) ? "busy" : "idle");
            bulletproof_printf("    DMA2: %s\n", (flags & 0x2) ? "busy" : "idle");
            bulletproof_printf("    DMA1: %s\n", (flags & 0x1) ? "busy" : "idle");
            bulletproof_printf("===========================\n");
        }
    }
}
#pragma pop
