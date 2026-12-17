#include "game/ps2/ml_error.h"
#include "game/mb/mb_objects.h"
#include "game/ps2/ml_fmath.h"
#include "game/mb/mb_stats.h"
#include "game/mb/mb_camera.h"
#include "game/mb/mb_main.h"
#include "game/mb/mb_window.h"
#include "game/mb/mb_tree.h"
#include "game/mb/mb_particle.h"
#include "game/mb/mb_blit.h"
#include "game/pb/pb_winglobals.h"
#include "game/pb/pb_objects.h"
#include "game/pb/pb_tree.h"
#include "game/pb/pb_window.h"
#include "game/pbwindow.h"
#include "game/mbobject.h"

/* mb_objects.c - MB object nodes and the deferred draw queues (Xbox
 * MB_OBJECTS.OBJ), .text 0x800B90A4..0x800B9E4C.
 *
 * MBNewObject/MBSetObject bind a scene node to a ROMOBJECT of a loaded model.
 * MBSetupObject draws an object node at once or queues it in one of three
 * queues of MBObjEntry (include/game/mbobject.h):
 *   - psys queue: particle-system nodes (AddPsysObject), drawn in order;
 *   - dist queue: nodes with flags 0x100400 inside their fade distance, keyed
 *     by view-space w;
 *   - sort queue: alpha nodes (flag 0x800 plus alpha, flags 0x40800000 or
 *     ROMOBJECT Flags bit 0), keyed by w or the caller's key.
 * pbTreeTraverse clears the queues (InitSortObjects); pbRenderNode flushes the
 * sort queue at a type-7 node, the dist queue at a type-8 node (MBInitObjects
 * makes these) and the psys queue at a type-9 node. The dist and sort queues
 * are qsorted by CmpDist first.
 */

/* The start of a ROMOBJECT (0x40 bytes, objects.ngc), which an object node's
 * data.romobj points at; only the fields read here are named. */
typedef struct MBRomObj {
    /* 0x00 */ u32 InvRad;
    /* 0x04 */ f32 BndRad;           /* bounding-sphere BndRad */
    /* 0x08 */ u32 Flags;            /* bit0: alpha; sends the node to the sort queue */
} MBRomObj;

/* ---- declarations from other units ---- */
extern void qsort(void* base, u32 num, u32 size,
                  int (*cmp)(const void*, const void*));
/* g3d/g3dMath3D.cpp, by mangled C++ name; that unit has no header. */
extern void vec4ApplyTrans__FR4vec4R4vec4R5mat44(f32* dst, f32* src,
                                                  f32* mtx);
extern f32 atan2(f32 y, f32 x);
extern f64 __sin(f64 angle);
extern f64 __cos(f64 angle);

/* .bss */
static MBObjEntry mbPsysObjects[256];
static MBObjEntry mbDistObjects[256];
static MBObjEntry mbSortObjects[1024];

/* .sdata (Xbox MB_OBJECTS.OBJ data: ALPHADISTMAX, ALPHADIST2MAX) */
f32 ALPHADISTMAX = 100.0f;
f32 ALPHADIST2MAX = 200.0f;

/* .sbss (emitted in reverse definition order) */
mbnode* gMBPreSceneRoot;          /* MBNewObject's default parent when flags & 0x2000 */
mbnode* gSceneRoot;            /* ... and otherwise */
mbnode* gMBPostSceneRoot;
mbnode* gMBSortObjNode;
mbnode* gMBDistObjNode;
mbnode* gMBOverlayDistObjNode;
s32 mbNumSortObjects;
s32 mbNumDistObjects;
s32 mbNumPsysObjects;
f32 front_face_sin;
f32 front_face_cos;
s32 dbg_sync_sort_objects;                /* nonzero: DrawSortObjectsSub calls pbGsSyncPath after each entry */

/* forward declarations */
static void DrawSortObjectsSub(int start, MBObjEntry* base, int count);
static int CmpDist(const void* a, const void* b);
int AddDistObject(void* mtx, mbnode* obj, f32 dist);
int AddSortObject(void* mtx, mbnode* obj, f32 key);

static const f32 sZero = 0.0f;

/* Inlined into FaceCamMat. Comparing through it gives `fcmpu f31,f0`
 * (limit first); `limit == sZero` written out gives `fcmpu f0,f31`. The
 * linker strips the standalone copy. */
static int feq(f32 a, f32 b) {
    return a == b;
}

/* Create (enable != 0) or forget the six scene nodes: three type-1 roots,
 * the sort-queue node (type 7) and two dist-queue nodes (type 8). */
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

/* Bind an object node to a rom object; inlined into MBNewObject and
 * MBSetObject. Writing the body out in MBNewObject swaps r30/r31 there
 * (obj/flags). */
static void SetObjectGuts(mbnode* obj, s32 objid) {
    PBGLOBAL *mgr = (PBGLOBAL *)((u8*)gWinGlobals);
    if (objid < 0) {
        FatalError("Bad MBSetObject", 0x800000);
        obj->index = objid;
        obj->data.romobj = 0;
    } else {
        /* model_p->info[objid >> 16].header, then that MODELHEADER's romobjs (+0x54) */
        void** table = (void * *)mgr->model_p;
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

/* Returns 0 = cull, 1 = draw immediately, 2 = goes to a queue. */
int MBDrawObjectTest(mbnode* obj, void* cam, int allowDefer) {
    int cull;
    cull = !MBWorldSphereVisible3((f32*)((u8*)cam + 48), ((MBRomObj*)obj->data.romobj)->BndRad);
    if (gWinDebug->enable != 0 && gWinDebug->no_view_cull != 0) {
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

/* Queue obj in the dist or sort queue (see the top of the file), or draw it now. */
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
            (f32*)gWinGlobals->cwin_p->world_screen);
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
            (f32*)gWinGlobals->cwin_p->world_screen);
        if (0.0 == sortOverride) {
            key = sortTransformed[3];
        } else {
            key = sortOverride;
        }
        AddSortObject(entry, obj, key + zadd);
    } else {
        pbSendObjTextures((struct PBObject *)obj);
        pbDrawObject(entry->mtx, (struct PBObject *)obj, NULL);
    }
}

/* Billboard matrix helpers: turn mtx toward the camera. */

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

/* Queue flushes; pbRenderNode calls them for node types 9, 8 and 7. */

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
            pbSendObjTextures((struct PBObject *)e->obj);
            mb_blit_page[1] = e->page;
            pbDrawObject(e->mtx, (struct PBObject *)e->obj, NULL);
            mbFrameCounters[7]++;
        }
        if (dbg_sync_sort_objects != 0) {
            pbGsSyncPath(0, 0, "mb_objects.c:__LINE__");
        }
    }
}

/* Queue insertion. */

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

/* Empty the three queues; pbTreeTraverse calls it first. */
void InitSortObjects(void) {
    mbNumSortObjects = 0;
    mbNumDistObjects = 0;
    mbNumPsysObjects = 0;
}

/* qsort comparator: descending key (larger w first). */
static int CmpDist(const void* a, const void* b) {
    f32 d = ((const MBObjEntry*)b)->key - ((const MBObjEntry*)a)->key;
    if (d > 0.0) return 1;
    if (d < 0.0) return -1;
    return 0;
}
