/* game/pb/pb_objects.c: .text 0x800C38C0..0x800C3F58 (Xbox pb_objects.obj). */
#include "common.h"
#include "game/pb/pb_objects.h"
#include "game/ps2/ml_error.h"
#include "game/pb/pb_model.h"
#include "game/pb/pbutils.h"
#include "game/pb/pb_attribute.h"
#include "game/pb/pb_texture.h"
#include "game/pb/pb_objregs.h"
#include "game/pbwindow.h"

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

/* struct mbnode (game/mbnode.h), field for field, with data typed as the
 * ROMOBJECT an OBJECT_NODE points at */
typedef struct PBObject {
    /* 0x00 */ f32 mat[4][4];
    /* 0x40 */ f32 scale[4];
    /* 0x50 */ u16 id;
    /* 0x52 */ s8 type;
    /* 0x53 */ u8 alpha;
    /* 0x54 */ f32 zsort_add;
    /* 0x58 */ u32 texaltidx;
    /* 0x5C */ s16 texchangeidx;
    /* 0x5E */ u8 tex_shift_idx;
    /* 0x5F */ u8 extra_byte;
    /* 0x60 */ u32 flags;
    /* 0x64 */ u32 color;
    /* 0x68 */ s16 zmod;
    /* 0x6A */ s16 ambient_add;
    /* 0x6C */ u32 index;
    /* 0x70 */ PBRomObject *data;
    /* 0x74 */ struct PBObject *parent;
    /* 0x78 */ struct PBObject *child;
    /* 0x7C */ struct PBObject *next;
} PBObject;

/* Object-debug control block (0xE4 bytes, .data 0x801281AC); Xbox PB_OBJ_DEBUG. */
typedef struct PBObjDebug {
    /* Field names: Xbox PDB struct PB_OBJ_DEBUG (0xD4 there; GC 0xE4). */
    s32 sstep;      /* 0x00 : single-step level */
    s32 enable;     /* 0x04 */
    s32 sel_modeln; /* 0x08 */
    s32 sel_modelx; /* 0x0C */
    s32 sel_objn;   /* 0x10 */
    s32 sel_objx;   /* 0x14 */
    s32 sel_subobj; /* 0x18 : initialised to -1, as are the next four */
    s32 sel_tri;    /* 0x1C */
    s32 sel_nobj;   /* 0x20 */
    s32 sel_nsubobj; /* 0x24 */
    s32 sel_ntri;   /* 0x28 */
    s32 mode;       /* 0x2C : PB_ODB_MODE; not used on GC */
    s32 selected;   /* 0x30 : not used on GC */
    s32 cur_state;  /* 0x34 : current PB_ODB_* state */
    void *cur_node; /* 0x38 */
    char *cur_obj;  /* 0x3C : object definition name */
    u8 pad40[0xA4]; /* 0x40 */
} PBObjDebug;


/* .data */
char *pbobjstatStr[7] = {
    "PB_ODB_NOT_DRAWING_OBJECT",
    "PB_ODB_DONE",
    "PB_ODB_OBJ_GETTEX",
    "PB_ODB_OBJ_GETTEX_DONE",
    "PB_ODB_OBJ_DRAWING",
    "PB_ODB_OBJ_DRAWING_DONE",
    "PB_ODB_END",
};
PBObjDebug odb = {0, 0, 0, 0, 0, 0, -1, -1, -1, -1, -1};

/* .sdata */
s32 pb_win_setup_pending = -1;  /* cleared at the end of pbWinSetup (pb_window.c) */
s32 pb_do_poslights = 1;        /* nonzero: pbDrawObject calls pbSetupPosLights. Xbox PDB global
                                 * pb_do_poslights (int), in pb_objects' .data just before odb */
PBObjDebug *pb_obj_debug = &odb;

/* pb/pb_objregs.cpp; typed with its local records, see game/pb/pb_objregs.h. */
s32 pbSetDORegs(s32 base, u32 texidx, s32 lodk, u32 lmidx, u32 e, u32 f, f32 *mtx, void *geom, void *i);

s32 pbObjTexSub(PBObject *node, s32 texidx, s32 model, u32 *zatr_flags);
s32 pbSendObjTexturesSub(s32 model, PBRomObject *obj);
void pbDebugObjSStep(PBObject *node, s32 state);

static inline s32 pbDrawObjectExtra(PBRomObject *data) {
    return data->SubObjCnt - 1;
}

s32 pbDrawObject(f32 *mtx, PBObject *node, u32 *buffer) {
    PBGLOBAL *mgr = pbg;
    u32 pad0[1];
    u32 zatr_flags;
    PBRomObject *data;
    int id;
    PBSubObject *sub;
    s32 so_cnt;
    s32 texidx;
    register u32 *geom;
    s32 lodk;
    u32 lmidx;

    if (node->index == 0) {
        return 0;
    }
    id = node->index >> 16;
    data = node->data;
    if (mgr->model_p->info[id].unready != 0) {
        return 0;
    }
    if (data->SubObjCnt == 0) {
        return 0;
    }
    zatr_flags = node->flags & 0x1090D7C0;
    texidx = pbObjTexSub(node, data->SubObj0_TexIdx, id, &zatr_flags);
    lodk = data->SubObj0_LodK;
    geom = data->DataPtr;
    lmidx = data->SubObj0_LMIdx;
    if (data->Flags & 0x100) {
        zatr_flags |= 0x20000;
    }
    if (zatr_flags & 0x8000) {
        zatr_flags |= 0x20000;
    }
    if ((int)pb_do_poslights != 0) {
        pbSetupPosLights(0, (s32)node, (f32 (*)[4])mtx, data->BndRad);
    }
    pbSetDORegs(0, texidx, lodk, lmidx, zatr_flags, id, mtx, geom, node);
    so_cnt = pbDrawObjectExtra(data);
    if (so_cnt) {
        unsigned long w;
        sub = data->SubObjPtr;
        w = data->SubObj0_QWC;
        do {
            geom += (s32)w * 4;
            texidx = pbObjTexSub(node, sub->TexIdx, id, &zatr_flags);
            lodk = sub->LodK;
            lmidx = sub->LMIdx;
            w = sub->QWC;
            pbSetDORegs(0, texidx, lodk, lmidx, zatr_flags, id, 0, geom, 0);
            sub++;
        } while (--so_cnt);
    }
    return 0;
}

/* pbObjectBsearch and printSelObj (Xbox pb_objects.obj, between pbDrawObject
 * and pbObjTexSub in reverse) are dead-stripped from the GC DOL, but their
 * strings stay in this file's .rodata string pool between the PB_ODB_* names
 * and "NO-ObjDef". Recovered: the strings and the PDB signatures (both void();
 * printSelObj has no locals, so it prints odb's sel_* fields; pbObjectBsearch
 * has static locals cnt and oldx, left out here). The DOL holds no code for
 * them: the bodies are stand-ins that emit the strings in pool order. */
void pbObjectBsearch(void) {
    bulletproof_printf("BINARY SEARCH: Is object visible? (yy/nn)\n");
    if (odb.sel_modeln >= 0) {
        bulletproof_printf("Binary search selected model %d\n", odb.sel_modeln);
    } else {
        bulletproof_printf("Could not locate model with binary search\n");
    }
    if (odb.sel_objn >= 0) {
        bulletproof_printf("Binary search selected obj %d\n", odb.sel_objn);
    } else {
        bulletproof_printf("Could not locate object with binary search\n");
    }
}

void printSelObj(void) {
    bulletproof_printf("SELECTED:  Model");
    bulletproof_printf("s %d - %d;", odb.sel_modeln, odb.sel_modelx);
    bulletproof_printf("   Object");
    bulletproof_printf("s %d - %d", odb.sel_objn, odb.sel_objx);
    bulletproof_printf("  (all objs);");
    bulletproof_printf("   Subobj %d", odb.sel_subobj);
    bulletproof_printf("   (all %d subobjs);", odb.sel_nsubobj);
    bulletproof_printf("   Triangle %d", odb.sel_tri);
    bulletproof_printf("   (%d tris in obj);", odb.sel_ntri);
}

s32 pbObjTexSub(PBObject *node, s32 texidx, s32 model, u32 *zatr_flags) {
    s32 result;
    s16 id = node->texchangeidx;

    *zatr_flags &= ~0x80000;
    switch (id) {
    case -1:
        result = (texidx & 0xFFFF) | (model << 16);
        break;
    case -2:
        result = node->texaltidx;
        break;
    case -4:
        result = (texidx & 0xFFFF) | (model << 16);
        *zatr_flags |= 0x08000000;
        break;
    case -3:
        result = node->texaltidx;
        *zatr_flags |= 0x80000;
        break;
    default:
        if (texidx == id) {
            result = node->texaltidx;
        } else {
            result = (texidx & 0xFFFF) | (model << 16);
        }
        break;
    }
    return result;
}

static inline void pbDebugObjStart(s32 state, PBObject *node, char *name) {
    pb_obj_debug->cur_state = state;
    pb_obj_debug->cur_node = node;
    pb_obj_debug->cur_obj = name ? name : "NO-ObjDef";
    if (pb_obj_debug->sstep != 0) {
        pbDebugObjSStep(node, state);
    }
}

/* Xbox pb_objects.obj pbDebugObjEnd (L, 0x1C), inlined on GC. */
static inline void pbDebugObjEnd(PBObject *node) {
    pb_obj_debug->cur_state = 3;
    if (pb_obj_debug->sstep != 0) {
        pbDebugObjSStep(node, 3);
    }
}

s32 pbSendObjTextures(PBObject *node) {
    s32 load;
    s32 ok;
    u32 id;

    ok = 1;
    id = 0xFFFFFFFF;
    pbDebugObjStart(2, node, node->data->ObjDef);
    switch (node->texchangeidx) {
    case -1:
        load = 1;
        break;
    case -2:
        id = node->texaltidx;
        load = 0;
        break;
    case -4:
        id = node->texaltidx;
        load = 1;
        break;
    case -3:
        id = node->texaltidx;
        load = 0;
        break;
    default:
        id = node->texaltidx;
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
        ok = pbSendObjTexturesSub(node->index >> 16, node->data);
        if (ok == 0) {
            ok = 1;
            pbPageEnd(0);
            if (id != 0xFFFFFFFF) {
                ok = pbLoadTex(id);
            }
            if (ok != 0) {
                ok = pbSendObjTexturesSub(node->index >> 16, node->data);
            }
            if (ok == 0) {
                FatalErrorC("Obj Textures Larger than a page", 0x800000);
            }
        }
    }
    pbDebugObjEnd(node);
    return ok;
}

s32 pbSendObjTexturesSub(s32 model, PBRomObject *obj) {
    PBSubObject *e;
    u32 hi;
    s32 n;
    s32 v;
    PBGLOBAL_MODEL *list;

    list = pbg->model_p;
    if (list->info[model].unready != 0) {
        return 1;
    }
    if (obj->SubObjCnt == 0) {
        return 1;
    }
    v = obj->SubObj0_TexIdx;
    n = obj->SubObjCnt;
    e = obj->SubObjPtr;
    hi = model << 16;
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

void pbDebugObjSStep(PBObject *node, s32 state) {
    u32 time;
    u32 flags;

    switch (state) {
    case 2:
        if (pb_obj_debug->sstep < 4) return;
    case 3:
        if (pb_obj_debug->sstep < 3) return;
    case 4:
        if (pb_obj_debug->sstep < 2) return;
    case 5:
    case 6:
        break;
    }

    time = pbGetCPUTime();
    for (;;) {
        flags = pbGsSyncPath(1, 0, "pb_objects.c:__LINE__");
        if (flags == 0) break;
        if (pbGetCPUTime() - time > 0x23C34600U) {
            time = pbGetCPUTime();
            bulletproof_printf("OBJECT SINGLE STEP TIMEOUT\n");
            bulletproof_printf("STATE:    %s\n", state <= 6 ? pbobjstatStr[state] : "???");
            bulletproof_printf("  node=   0x%08x\n", node);
            bulletproof_printf("  objidx= 0x%08x\n", node->index);
            if ((u32)node->data->ObjDef != 0) {
                bulletproof_printf("OBJECT = '%s'\n", node->data->ObjDef);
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
