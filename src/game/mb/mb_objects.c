/* game/mb/mb_objects.c: 0x800B90A4-0x800B9E4C. From sabishii-bit's Gauntlet decomp (game/mb/mb_objects.c), names mapped to this project's symbols. */
#include "game/ps2/ml_error.h"
#include "game/mb/mb_objects.h"
#include "game/ps2/ml_fmath.h"
#include "game/mb/mb_stats.h"
#include "game/mb/mb_camera.h"
#include "game/mb/mb_main.h"
#include "game/mb/mb_window.h"
/* ---- from types.h ---- */
#ifndef TYPES_H
#define TYPES_H

typedef signed char s8;
typedef signed short s16;
typedef signed long s32;
typedef signed long long s64;
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long u32;
typedef unsigned long long u64;

typedef volatile u8 vu8;
typedef volatile u16 vu16;
typedef volatile u32 vu32;
typedef volatile u64 vu64;
typedef volatile s8 vs8;
typedef volatile s16 vs16;
typedef volatile s32 vs32;
typedef volatile s64 vs64;

typedef float f32;
typedef double f64;
typedef volatile f32 vf32;
typedef volatile f64 vf64;

typedef int BOOL;
typedef unsigned int uint;
typedef unsigned long size_t;

#define TRUE 1
#define FALSE 0

#ifndef NULL
#define NULL 0
#endif

#ifdef __MWERKS__
#define DECL_SECT(name) __declspec(section name)
#define WEAKFUNC __declspec(weak)
#else
#define DECL_SECT(name)
#define WEAKFUNC
#endif

#define SECTION_INIT DECL_SECT(".init")

#ifdef __MWERKS__
#define ATTRIBUTE_ALIGN(n) __attribute__((aligned(n)))
#else
#define ATTRIBUTE_ALIGN(n)
#endif

#endif

/* ---- end types.h ---- */
#include "game/mbobject.h"

/* Midway "MB" 3D object list / billboard layer (GCN mb_objects.obj region,
 * .text 0x800B90A4-0x800B9E4C). This module maintains the per-frame draw
 * lists for camera-facing "objects" (sprites/billboards attached to model
 * nodes) and the three deferred draw queues used for correct alpha sorting:
 *
 *   - psys queue  (particle-system objects, drawn unsorted)
 *   - dist queue  (alpha objects sorted back-to-front by camera distance)
 *   - sort queue  (alpha objects sorted back-to-front by explicit key)
 *
 * Each queue is a fixed array of MBObjEntry (0x4C bytes: a 4x4 transform, a
 * float sort key, the owning mbnode*, and a blit page). MBSetupObject decides,
 * from an object's flags, whether it draws immediately or is deferred into the
 * dist/sort queue; MBEndFrame later flushes the queues via MBDrawPsysObjects /
 * MBDrawDistObjects / MBDrawSortObjects, each of which qsort()s by CmpDist and
 * hands the run to DrawSortObjectsSub.
 *
 * Status: NonMatching (all functions translated; FaceCamMat and QuickYawMat
 * retain instruction-scheduling differences).
 */

/* MBObjEntry (0x4C deferred-draw queue entry) and mbnode (the 0x80 mbnode
 * scene-graph node) are defined in include/game/mbobject.h. In this TU the
 * node's OBJECT_NODE payload (+0x70) is a resolved rom object/texture pointer,
 * reached via obj->data.romobj. */

/* Per-object rom record (64 bytes each) that OBJECT_NODE data.romobj points at;
 * only the fields read here are named. */
typedef struct MBRomObj {
    /* 0x00 */ u32 InvRad;
    /* 0x04 */ f32 BndRad;           /* bounding-sphere BndRad */
    /* 0x08 */ u32 Flags;            /* bit0: needs alpha-sorted draw */
} MBRomObj;

/* ---- externs (resolved via symbols.txt) ---- */
extern void* MBNewNode(void* parent, void* name, int count); /* render-node/tree alloc */
extern void qsort(void* base, u32 num, u32 size,
                  int (*cmp)(const void*, const void*));
extern void mbBlitGetPage(void);
extern void mbBlitSetPage(void);
extern void pbSendObjTextures(mbnode* obj);          /* 0x800C3AFC */
extern s32 MBDrawPsys(mbnode* obj, void* e);        /* GX special dispatch */
extern u32* pbDrawObject(f32* matrix, mbnode* obj, u32* buffer); /* GX draw object */
extern void pbGsSyncPath(int a, int b, void* c);        /* debug bbox draw */
extern void vec4ApplyTrans__FR4vec4R4vec4R5mat44(f32* dst, f32* src,
                                                  f32* mtx);
extern f32 atan2(f32 y, f32 x);
extern f64 __sin(f64 angle);
extern f64 __cos(f64 angle);

/* module data */
/* .bss */
static MBObjEntry mbPsysObjects[256];
static MBObjEntry mbDistObjects[256];
static MBObjEntry mbSortObjects[1024];

/* .sdata (Xbox mb_objects.obj: ALPHADISTMAX, ALPHADIST2MAX) */
f32 ALPHADISTMAX = 100.0f;
f32 ALPHADIST2MAX = 200.0f;

/* .sbss (emitted in reverse definition order) */
mbnode* gMBPreSceneRoot;          /* tree A (flag bit 18 clear) */
mbnode* gSceneRoot;            /* tree B (flag bit 18 set)   */
mbnode* gMBPostSceneRoot;
mbnode* gMBSortObjNode;
mbnode* gMBDistObjNode;
mbnode* gMBOverlayDistObjNode;
s32 mbNumSortObjects;
s32 mbNumDistObjects;
s32 mbNumPsysObjects;
f32 front_face_sin;
f32 front_face_cos;
s32 dbg_sync_sort_objects;                /* debug-bbox enable (DrawSortObjectsSub) */

/* mb_objects render trees (purpose unconfirmed -> kept as lbl_ names) */

/* shared globals owned by other MB TUs */
extern s32* gWinDebug;               /* 0x80343FB8 : ptr; [0]=hide-objs [1]=... */
extern s32 draw_psys_on;              /* 0xE-dispatch enable */
extern u8* gWinGlobals;               /* 0x80344FC0 : window/model-mgr context */


/* internal helpers (same TU) */
static void DrawSortObjectsSub(int start, MBObjEntry* base, int count);
static int CmpDist(const void* a, const void* b);
int AddDistObject(void* mtx, mbnode* obj, f32 dist);
int AddSortObject(void* mtx, mbnode* obj, f32 key);

/* =====================================================================
 * Object list init / node creation
 * ===================================================================== */

/* Allocate (or clear) the six render trees that objects are attached to. */
static const f32 sZero = 0.0f;

/* Inlined equality helper: both params are opaque locals inside the inlinee,
 * so MWCC keeps the var-first fcmpu operand order the target has (it would
 * canonicalize a visible-const compare const-first). mwld deadstrips the
 * standalone copy. */
static int feq(f32 a, f32 b) {
    return a == b;
}

void MBInitObjects(int enable) {
    if (enable) {
        gMBPreSceneRoot = MBNewNode(0, gIdentityMatrix, 1);
        gSceneRoot = MBNewNode(0, gIdentityMatrix, 1);
        gMBPostSceneRoot = MBNewNode(0, gIdentityMatrix, 1);
        gMBSortObjNode = MBNewNode(0, gIdentityMatrix, 7);
        gMBDistObjNode = MBNewNode(0, gIdentityMatrix, 8);
        gMBOverlayDistObjNode = MBNewNode(0, gIdentityMatrix, 8);
        gSceneRoot->flags |= 4;
        gMBPreSceneRoot->flags |= 4;
        gMBSortObjNode->flags |= 4;
        gMBDistObjNode->flags |= 4;
        gMBOverlayDistObjNode->flags |= 4;
    } else {
        gMBPreSceneRoot = 0;
        gSceneRoot = 0;
        gMBPostSceneRoot = 0;
        gMBSortObjNode = 0;
        gMBDistObjNode = 0;
        gMBOverlayDistObjNode = 0;
    }
}

/* Bind an object node to a rom object (shared guts of MBNewObject /
 * MBSetObject; defined before both so -inline auto folds it into each ---
 * the inlinee's param webs are what give MBNewObject its obj=r31/flags=r30
 * coloring; open-coding the body rotates them). */
static void SetObjectGuts(mbnode* obj, s32 objid) {
    u8* mgr = gWinGlobals;
    if (objid < 0) {
        FatalError("Bad MBSetObject", 0x800000);
        obj->index = objid;
        obj->data.romobj = 0;
    } else {
        void** table = *(void***)(mgr + 0x30);
        table = (void**)table[(objid >> 16) * 4 + 1];
        obj->index = objid;
        obj->data.romobj = (u8*)*(void**)((u8*)table + 0x54) +
                      ((objid << 6) & 0x003FFFC0);
        obj->type = 2;
        obj->flags &= ~1u;
    }
}

/* Create a new object node under a parent tree and bind it to a rom object. */
mbnode* MBNewObject(s32 objid, void* matrix, void* parent, u32 flags) {
    mbnode* obj;

    if (parent == 0) {
        parent = (flags & 0x00002000) ? gMBPreSceneRoot : gSceneRoot;
    }

    if (objid == -1) {
        obj = (mbnode*)MBNewNode(parent, matrix, 1);
    } else {
        obj = (mbnode*)MBNewNode(parent, matrix, 2);
        if (obj != 0) {
            SetObjectGuts(obj, objid);
            obj->flags |= flags;
        }
    }
    return obj;
}

/* Rebind an existing object node to a different rom object. */
void MBSetObject(mbnode* obj, s32 objid) {
    SetObjectGuts(obj, objid);
}

/* =====================================================================
 * Per-object draw decision + setup
 * ===================================================================== */

/* Returns 0 = cull, 1 = draw immediately, 2 = defer to a sort queue. */
int MBDrawObjectTest(mbnode* obj, void* cam, int allowDefer) {
    int cull;
    cull = !MBWorldSphereVisible3((f32*)((u8*)cam + 48), ((MBRomObj*)obj->data.romobj)->BndRad);
    if (gWinDebug[0] != 0 && gWinDebug[1] != 0) {
        cull = 0;
    }
    if (cull) {
        return 0;
    }
    if (obj->flags & 0x00100400) {
        return 2;
    }
    if (allowDefer != 0 && (obj->flags & 0x00000800)) {
        if (obj->alpha != 0 || (obj->flags & 0x40800000) ||
            (((MBRomObj*)obj->data.romobj)->Flags & 1)) {
            return 2;
        }
    }
    return 1;
}

/* Transform an object into view space and route it to the correct queue. */
void MBSetupObject(mbnode* obj, MBObjEntry* entry, int allowDefer,
                   f32 sortOverride, f32 zadd) {
    f32 fade;
    f32 key;

    mbFrameCounters[0]++;
    mbFrameCounters[5]++;
    if (mb_blit_page[1] == 0) {
        mbFrameCounters[6]++;
    }
    if ((obj->flags & 0x00100400) != 0) {
        f32 transformed[4];

        vec4ApplyTrans__FR4vec4R4vec4R5mat44(
            transformed, &entry->mtx[12],
            (f32*)(*(u8**)(gWinGlobals + 4) + 0x2C0));
        if ((obj->flags & 0x00100000) != 0) {
            fade = (f32)(transformed[3] * (255.0 / ALPHADIST2MAX));
        } else {
            fade = (f32)(transformed[3] * (255.0 / ALPHADISTMAX));
        }
        if (fade < 255.0) {
            if (fade < 0.0) {
                obj->alpha = 0;
            } else {
                obj->alpha = (u8)(s32)fade;
            }
            AddDistObject(entry, obj, transformed[3] + zadd);
            return;
        }
        obj->alpha = 0xFF;
    }
    if (allowDefer != 0 && (obj->flags & 0x800) != 0 &&
        (obj->alpha != 0 || (obj->flags & 0x40800000) != 0 ||
         (((MBRomObj*)obj->data.romobj)->Flags & 1) != 0)) {
        f32 sortTransformed[4];

        vec4ApplyTrans__FR4vec4R4vec4R5mat44(
            sortTransformed, &entry->mtx[12],
            (f32*)(*(u8**)(gWinGlobals + 4) + 0x2C0));
        if (0.0 == sortOverride) {
            key = sortTransformed[3];
        } else {
            key = sortOverride;
        }
        AddSortObject(entry, obj, key + zadd);
    } else {
        pbSendObjTextures(obj);
        pbDrawObject(entry->mtx, obj, NULL);
    }
}

/* =====================================================================
 * Billboard matrix helpers (pure math; bodies stubbed)
 * ===================================================================== */

void TopFaceMat(f32* mtx) {
    u8 pad[16];
    f32 side[3];
    f32 dx = gMBCurWindow->worldcammat.pos[0] - mtx[12];
    f32 dy = gMBCurWindow->worldcammat.pos[1] - mtx[13];
    f32 dz = gMBCurWindow->worldcammat.pos[2] - mtx[14];
    f32 length;

    side[0] = dy * mtx[10] - dz * mtx[9];
    side[1] = dz * mtx[8] - dx * mtx[10];
    side[2] = dx * mtx[9] - dy * mtx[8];
    length = NormalVector(side);
    if (length < 0.01) {
        mtx[4] = sZero;
        mtx[5] = 1.0f;
        mtx[6] = sZero;
        mtx[0] = mtx[5] * mtx[10] - mtx[6] * mtx[9];
        mtx[1] = mtx[6] * mtx[8] - mtx[4] * mtx[10];
        mtx[2] = mtx[4] * mtx[9] - mtx[5] * mtx[8];
    } else {
        mtx[0] = side[0];
        mtx[1] = side[1];
        mtx[2] = side[2];
        mtx[4] = mtx[9] * mtx[2] - mtx[10] * mtx[1];
        mtx[5] = mtx[10] * mtx[0] - mtx[8] * mtx[2];
        mtx[6] = mtx[8] * mtx[1] - mtx[9] * mtx[0];
    }
}

void FaceCamMat(f32* mtx, f32 limit) {
    f32 toCamera[3];
    f32 yaw;
    f32 pitch;
    f32 hole;
    f32 cameraYaw;
    f32 cameraPitch;
    u8 pad[8];

    toCamera[0] = gMBCurWindow->worldcammat.pos[0] - mtx[12];
    toCamera[1] = gMBCurWindow->worldcammat.pos[1] - mtx[13];
    toCamera[2] = gMBCurWindow->worldcammat.pos[2] - mtx[14];
    if (feq(limit, sZero)) {
        goto no_pitch;
    } else {
        GetYawPitch(&mtx[8], &yaw, &pitch);
        GetYawPitch(toCamera, &cameraYaw, &cameraPitch);
        cameraYaw -= yaw;
        cameraPitch -= pitch;
        if (limit > sZero) {
            if (cameraPitch > limit) {
                cameraPitch = limit;
            } else if (cameraPitch < -limit) {
                cameraPitch = -limit;
            }
        }
        {
            f32 a = cameraYaw;
            YawMat3(mtx, a);
        }
        {
            f32 b = cameraPitch;
            PitchMat3(mtx, b);
        }
        return;
    }

no_pitch:
    {
        f32 mz = mtx[10];
        yaw = atan2(mtx[8], mz);
        cameraYaw = atan2(toCamera[0], toCamera[2]) - yaw;
        YawMat3(mtx, cameraYaw);
    }
}

void InitFrontFaceYaw(f32* cam) {
    f32 pitch;
    f32 yaw;

    GetYawPitch(cam, &yaw, &pitch);
    front_face_sin = (f32)__sin(3.141592654 + yaw);
    front_face_cos = (f32)__cos(3.141592654 + yaw);
}

void QuickYawMat(f32* mtx) {
    u8 pad[16];
    f32 mz = mtx[10];
    f32 objectYaw = atan2(mtx[8], mz);
    f32 cz = gMBCurWindow->worldcammat.mat[10];
    f32 cameraYaw = atan2(gMBCurWindow->worldcammat.mat[8], cz);
    f32 yaw = (f32)(3.141592654 + cameraYaw) - objectYaw;
    f64 result;

    if (yaw > 3.141592654) {
        result = yaw - 6.283185308;
    } else if (yaw <= -3.141592654) {
        result = 6.283185308 + yaw;
    } else {
        result = yaw;
    }
    {
        f32 fy = (f32)result;
        YawMat3(mtx, fy);
    }
}

/* =====================================================================
 * Deferred-queue flush (called from MBEndFrame)
 * ===================================================================== */

void MBDrawPsysObjects(void) {
    mbBlitGetPage();
    DrawSortObjectsSub(0, mbPsysObjects, mbNumPsysObjects);
    mbBlitSetPage();
}

void MBDrawDistObjects(void) {
    s32 n = mbNumDistObjects;
    qsort(mbDistObjects, n, sizeof(MBObjEntry), CmpDist);
    DrawSortObjectsSub(0, mbDistObjects, n);
}

void MBDrawSortObjects(void) {
    s32 n = mbNumSortObjects;
    qsort(mbSortObjects, n, sizeof(MBObjEntry), CmpDist);
    DrawSortObjectsSub(0, mbSortObjects, n);
}

/* Draw a run of queue entries, dispatching on each object's drawType. */
static void DrawSortObjectsSub(int start, MBObjEntry* base, int count) {
    int i;
    MBObjEntry* e = &base[start];
    for (i = start; i < count; i++, e++) {
        s8 t = e->obj->type;
        if (t == 12) {
            /* nothing */
        } else if (t == 14) {
            if (draw_psys_on != 0) {
                MBDrawPsys(e->obj, e);
            }
        } else if (t == 2) {
            pbSendObjTextures(e->obj);
            mb_blit_page[1] = e->page;
            pbDrawObject(e->mtx, e->obj, NULL);
            mbFrameCounters[7]++;
        }
        if (dbg_sync_sort_objects != 0) {
            pbGsSyncPath(0, 0, "mb_objects.c:__LINE__");
        }
    }
}

/* =====================================================================
 * Deferred-queue insertion
 * ===================================================================== */

int AddPsysObject(void* mtx, mbnode* obj) {
    MBObjEntry* e;
    if (mbNumPsysObjects >= 0xFF) {
        ErrorPrintf("TOO MANY PSYS OBJECTS: %d", mbNumPsysObjects);
        return 0;
    }
    e = &mbPsysObjects[mbNumPsysObjects++];
    CopyMat4(mtx, (f32 *)e);
    e->key = sZero;
    e->obj = obj;
    e->page = mb_blit_page[1];
    return 1;
}

int AddDistObject(void* mtx, mbnode* obj, f32 dist) {
    MBObjEntry* e;
    if (mbNumDistObjects >= 0xFF) {
        ErrorPrintf("TOO MANY ALPHA DIST OBJECTS: %d", mbNumDistObjects);
        return 0;
    }
    if (dist > 536870912.0f) {
        dist = 536870912.0f;
    }
    e = &mbDistObjects[mbNumDistObjects++];
    CopyMat4(mtx, (f32 *)e);
    e->key = dist + obj->zsort_add;
    e->obj = obj;
    e->page = mb_blit_page[1];
    if (e->obj->flags & 0x00400000) {
        e->key *= 1e-05;
    } else if (e->obj->flags & 0x00080000) {
        e->key *= 0.001;
    }
    return 1;
}

int AddSortObject(void* mtx, mbnode* obj, f32 key) {
    MBObjEntry* e;
    if (mbNumSortObjects >= 1023) {
        ErrorPrintf("TOO MANY ALPHA SORT OBJECTS: %d", mbNumSortObjects);
        return 0;
    }
    if (key > 536870912.0f) {
        key = 536870912.0f;
    }
    e = &mbSortObjects[mbNumSortObjects++];
    CopyMat4(mtx, (f32 *)e);
    e->key = key + obj->zsort_add;
    e->obj = obj;
    e->page = mb_blit_page[1];
    if (e->obj->flags & 0x00100400) {
        e->key = e->key - 30000.0;
    } else if (e->obj->flags & 0x00400000) {
        e->key = e->key - 20000.0;
    } else if (e->obj->flags & 0x00080000) {
        e->key = e->key - 10000.0;
    }
    return 1;
}

/* Reset the three deferred queues at the start of a frame. */
void InitSortObjects(void) {
    mbNumSortObjects = 0;
    mbNumDistObjects = 0;
    mbNumPsysObjects = 0;
}

/* qsort comparator: back-to-front by key. */
static int CmpDist(const void* a, const void* b) {
    f32 d = ((const MBObjEntry*)b)->key - ((const MBObjEntry*)a)->key;
    if (d > 0.0) return 1;
    if (d < 0.0) return -1;
    return 0;
}
