#include "code/mb/ml_error.h"
#include "code/mb/mb_objects.h"
#include "code/mb/mb_model.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/mb_stats.h"
#include "code/mb/mb_camera.h"
#include "code/mb/mb_main.h"
#include "code/mb/mb_window.h"
#include "code/mb/mb_tree.h"
#include "code/mb/mb_particle.h"
#include "code/mb/mb_blit.h"
#include "code/mb/pb_attribute.h"
#include "code/mb/pb_objects.h"
#include "code/mb/pb_tree.h"
#include "code/mb/pb_window.h"
#include "game/pbwindow.h"
#include "game/mbobject.h"
#include "code/fakeps2/fakelib.h"
#include "code/fakeps2/vucode.h"
#include "game/libc.h"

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

/* C library calls game/libc.h lacks */
f64 __sin(f64 angle);
f64 __cos(f64 angle);

/* .bss */
#ifdef PLATFORM_PC
#define PSYS_OBJECTS 4096
#define DIST_OBJECTS 4096
#define SORT_OBJECTS 16384 /* room for Veteran Mode's enemies and everybody's effects */
#else
#define PSYS_OBJECTS 256
#define DIST_OBJECTS 256
#define SORT_OBJECTS 1024
#endif
static MBObjEntry psys_objects[PSYS_OBJECTS];
static MBObjEntry dist_objects[DIST_OBJECTS];
static MBObjEntry sort_objects[SORT_OBJECTS];

/* .sdata (Xbox MB_OBJECTS.OBJ data: ALPHADISTMAX, ALPHADIST2MAX) */
f32 ALPHADISTMAX = 100.0f;
f32 ALPHADIST2MAX = 200.0f;

/* .sbss (emitted in reverse definition order) */
mbnode* MBFirstParentNode;          /* MBNewObject's default parent when flags & 0x2000 */
mbnode* MBObjectParentNode;            /* ... and otherwise */
mbnode* MBPreSortParentNode;
mbnode* MBSortObjParentNode;
mbnode* MBDistObjParentNode;
mbnode* MBLastObjParentNode;
s32 sort_object_count;
s32 dist_object_count;
s32 psys_object_count;
f32 cam_yaw_sin;
f32 cam_yaw_cos;
s32 dbg_sync_sort_objects;                /* nonzero: DrawSortObjectsSub calls pbGsSyncPath after each entry */

/* forward declarations */
static void DrawSortObjectsSub(int start, MBObjEntry* list, int count);
static int CmpDist(const void* va, const void* vb);
int AddDistObject(void* mat, mbnode* node, f32 distsq);
int AddSortObject(void* mat, mbnode* node, f32 distsq);

static const f32 sZero = 0.0f;

/* Inlined into FaceCamMat. Comparing through it gives `fcmpu f31,f0`
 * (limit first); `limit == sZero` written out gives `fcmpu f0,f31`. The
 * linker strips the standalone copy. */
static int feq(f32 a, f32 b) {
    return a == b;
}

/* Create (enable != 0) or forget the six scene nodes: three type-1 roots,
 * the sort-queue node (type 7) and two dist-queue nodes (type 8). */
void MBInitObjects(int create) {
    if (create) {
        MBFirstParentNode = MBNewNode(0, unitmat, 1);
        MBObjectParentNode = MBNewNode(0, unitmat, 1);
        MBPreSortParentNode = MBNewNode(0, unitmat, 1);
        MBSortObjParentNode = MBNewNode(0, unitmat, 7);
        MBDistObjParentNode = MBNewNode(0, unitmat, 8);
        MBLastObjParentNode = MBNewNode(0, unitmat, 8);
        MBObjectParentNode->flags |= 4;
        MBFirstParentNode->flags |= 4;
        MBSortObjParentNode->flags |= 4;
        MBDistObjParentNode->flags |= 4;
        MBLastObjParentNode->flags |= 4;
    } else {
        MBFirstParentNode = 0;
        MBObjectParentNode = 0;
        MBPreSortParentNode = 0;
        MBSortObjParentNode = 0;
        MBDistObjParentNode = 0;
        MBLastObjParentNode = 0;
    }
}

/* Bind an object node to a rom object; inlined into MBNewObject and
 * MBSetObject. Writing the body out in MBNewObject swaps r30/r31 there
 * (obj/flags). */
static void SetObjectGuts(mbnode* obj, s32 objid) {
    PBGLOBAL *mgr = (PBGLOBAL *)((u8*)pbg);
    if (objid < 0) {
        FatalErrorC("Bad MBSetObject", 0x800000);
        obj->index = objid;
        obj->data.romobj = 0;
    } else {
        MODELHEADER *mh = mgr->model_p->info[objid >> 16].header;
        obj->index = objid;
        obj->data.romobj = &mh->romobjs[objid & 0xFFFF];
        obj->type = 2;
        obj->flags &= ~1u;
    }
}

/* Create a new object node under a parent tree and bind it to a rom object. */
mbnode* MBNewObject(s32 mbidx, void* mat, void* parent, u32 flags) {
    mbnode* obj;

    if (parent == 0) {
        parent = (flags & 0x00002000) ? MBFirstParentNode : MBObjectParentNode;
    }

    if (mbidx == -1) {
        obj = (mbnode*)MBNewNode(parent, mat, 1);
    } else {
        obj = (mbnode*)MBNewNode(parent, mat, 2);
        if (obj != 0) {
            SetObjectGuts(obj, mbidx);
            obj->flags |= flags;
        }
    }
    return obj;
}

/* Rebind an existing object node to a different rom object. */
void MBSetObject(mbnode* node, s32 mbidx) {
    SetObjectGuts(node, mbidx);
}

/* Returns 0 = cull, 1 = draw immediately, 2 = goes to a queue. */
int MBDrawObjectTest(mbnode* node, void* mat, int alphasort) {
    int cull;
#ifdef PLATFORM_PC
    cull = !pc_near_view((f32*)mat, node->data.romobj->BndRad);
#else
    cull = !MBWorldSphereVisible((f32*)((u8*)mat + 48), node->data.romobj->BndRad);
#endif
    if (pb_window_debug->enable != 0 && pb_window_debug->no_view_cull != 0) {
        cull = 0;
    }
    if (cull) {
        return 0;
    }
    if (node->flags & 0x00100400) {
        return 2;
    }
    if (alphasort != 0 && (node->flags & 0x00000800)) {
        if (node->alpha != 0 || (node->flags & 0x40800000) ||
            (node->data.romobj->Flags & 1)) {
            return 2;
        }
    }
    return 1;
}

/* Queue obj in the dist or sort queue (see the top of the file), or draw it now. */
void MBSetupObject(mbnode* node, MBObjEntry* mat, int alphasort,
                   f32 dist, f32 distadd) {
    f32 fade;
    f32 key;

    MboxCounts[0]++;
    MboxCounts[5]++;
    if (MboxGlobal[1] == 0) {
        MboxCounts[6]++;
    }
    if ((node->flags & 0x00100400) != 0) {
        f32 transformed[4];

        pbApplyMatrix(
            transformed, &mat->mtx[12],
            pbg->cwin_p->world_screen);
        if ((node->flags & 0x00100000) != 0) {
            fade = (f32)(transformed[3] * (255.0 / ALPHADIST2MAX));
        } else {
            fade = (f32)(transformed[3] * (255.0 / ALPHADISTMAX));
        }
        if (fade < 255.0) {
            if (fade < 0.0) {
                node->alpha = 0;
            } else {
                node->alpha = (u8)fade;
            }
            AddDistObject(mat, node, transformed[3] + distadd);
            return;
        }
        node->alpha = 0xFF;
    }
    if (alphasort != 0 && (node->flags & 0x800) != 0 &&
        (node->alpha != 0 || (node->flags & 0x40800000) != 0 ||
         (node->data.romobj->Flags & 1) != 0)) {
        f32 sortTransformed[4];

        pbApplyMatrix(
            sortTransformed, &mat->mtx[12],
            pbg->cwin_p->world_screen);
        if (0.0 == dist) {
            key = sortTransformed[3];
        } else {
            key = dist;
        }
        AddSortObject(mat, node, key + distadd);
    } else {
        pbSendObjTextures((struct PBObject *)node);
        pbDrawObject(mat->mtx, (struct PBObject *)node, NULL);
    }
}

/* Billboard matrix helpers: turn mtx toward the camera. */

static inline void CrossVec(f32 *out, f32 *a, f32 *b) {
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

void TopFaceMat(f32* mat) {
    f32 d[3];
    f32 xuv[3];
    f32 length;

    d[0] = MboxWinPtr->worldcammat.pos[0] - mat[12];
    d[1] = MboxWinPtr->worldcammat.pos[1] - mat[13];
    d[2] = MboxWinPtr->worldcammat.pos[2] - mat[14];
    CrossVec(xuv, d, &mat[8]);
    length = NormalVector(xuv);
    if (length < 0.01) {
        mat[4] = sZero;
        mat[5] = 1.0f;
        mat[6] = sZero;
        CrossVec(&mat[0], &mat[4], &mat[8]);
    } else {
        mat[0] = xuv[0];
        mat[1] = xuv[1];
        mat[2] = xuv[2];
        CrossVec(&mat[4], &mat[8], &mat[0]);
    }
}

static inline f32 YawOf(f32 x, f32 z) {
    return atan2(x, z);
}

void FaceCamMat(f32* mat, f32 maxpitch) {
    f32 dvec[3];
    f32 yaw0;
    f32 pitch0;
    f32 hole;
    f32 yaw;
    f32 pitch;

    dvec[0] = MboxWinPtr->worldcammat.pos[0] - mat[12];
    dvec[1] = MboxWinPtr->worldcammat.pos[1] - mat[13];
    dvec[2] = MboxWinPtr->worldcammat.pos[2] - mat[14];
    if (!feq(maxpitch, sZero)) {
        GetYawPitch(&mat[8], &yaw0, &pitch0);
        GetYawPitch(dvec, &yaw, &pitch);
        yaw -= yaw0;
        pitch -= pitch0;
        if (maxpitch > sZero) {
            if (pitch > maxpitch) {
                pitch = maxpitch;
            } else if (pitch < -maxpitch) {
                pitch = -maxpitch;
            }
        }
        /* copies: passing yaw/pitch directly loads f1 after r3, not before */
        {
            f32 a = yaw;
            YawMat3(mat, a);
        }
        {
            f32 b = pitch;
            PitchMat3(mat, b);
        }
    } else {
        yaw0 = YawOf(mat[8], mat[10]);
        yaw = YawOf(dvec[0], dvec[2]) - yaw0;
        YawMat3(mat, yaw);
    }
}

void InitFrontFaceYaw(f32* dv) {
    f32 pitch;
    f32 yaw;

    GetYawPitch(dv, &yaw, &pitch);
    cam_yaw_sin = (f32)__sin(3.141592654 + yaw);
    cam_yaw_cos = (f32)__cos(3.141592654 + yaw);
}

static inline f32 WrapYaw(f32 yaw) {
    f64 result;

    if (yaw > 3.141592654) {
        result = yaw - 6.283185308;
    } else if (yaw <= -3.141592654) {
        result = 6.283185308 + yaw;
    } else {
        result = yaw;
    }
    return result;
}

void QuickYawMat(f32* mat) {
    f32 objectYaw = YawOf(mat[8], mat[10]);
    f32 cameraYaw = YawOf(MboxWinPtr->worldcammat.mat[8], MboxWinPtr->worldcammat.mat[10]);
    f32 yaw = (f32)(3.141592654 + cameraYaw) - objectYaw;

    YawMat3(mat, WrapYaw(yaw));
}

/* Queue flushes; pbRenderNode calls them for node types 9, 8 and 7. */

void MBDrawPsysObjects(void) {
    MBStartBlits();
    DrawSortObjectsSub(0, psys_objects, psys_object_count);
    MBEndBlits();
}

void MBDrawDistObjects(void) {
    s32 n = dist_object_count;
    qsort(dist_objects, n, sizeof(MBObjEntry), CmpDist);
    DrawSortObjectsSub(0, dist_objects, n);
}

void MBDrawSortObjects(void) {
    s32 n = sort_object_count;
    qsort(sort_objects, n, sizeof(MBObjEntry), CmpDist);
    DrawSortObjectsSub(0, sort_objects, n);
}

/* Draw a run of queue entries, dispatching on each object's drawType. */
static void DrawSortObjectsSub(int start, MBObjEntry* list, int count) {
    int i;
    MBObjEntry* e = &list[start];
    for (i = start; i < count; i++, e++) {
        s8 t = e->obj->type;
        if (t == 12) {
            /* nothing */
        } else if (t == 14) {
            if (EnableDrawPsys != 0) {
                MBDrawPsys(e->obj, e);
            }
        } else if (t == 2) {
            pbSendObjTextures((struct PBObject *)e->obj);
            MboxGlobal[1] = e->page;
            pbDrawObject(e->mtx, (struct PBObject *)e->obj, NULL);
            MboxCounts[7]++;
        }
        if (dbg_sync_sort_objects != 0) {
            pbGsSyncPath(0, 0, "mb_objects.c:__LINE__");
        }
    }
}

/* Queue insertion. */

int AddPsysObject(void* mat, mbnode* node) {
    MBObjEntry* e;
    if (psys_object_count >= PSYS_OBJECTS - 1) {
        Errorf("TOO MANY PSYS OBJECTS: %d", psys_object_count);
        return 0;
    }
    e = &psys_objects[psys_object_count++];
    CopyMat4(mat, (f32 *)e);
    e->key = sZero;
    e->obj = node;
    e->page = MboxGlobal[1];
    return 1;
}

int AddDistObject(void* mat, mbnode* node, f32 distsq) {
    MBObjEntry* e;
    if (dist_object_count >= DIST_OBJECTS - 1) {
        Errorf("TOO MANY ALPHA DIST OBJECTS: %d", dist_object_count);
        return 0;
    }
    if (distsq > 536870912.0f) {
        distsq = 536870912.0f;
    }
    e = &dist_objects[dist_object_count++];
    CopyMat4(mat, (f32 *)e);
    e->key = distsq + node->zsort_add;
    e->obj = node;
    e->page = MboxGlobal[1];
    if (e->obj->flags & 0x00400000) {
        e->key *= 1e-05;
    } else if (e->obj->flags & 0x00080000) {
        e->key *= 0.001;
    }
    return 1;
}

int AddSortObject(void* mat, mbnode* node, f32 distsq) {
    MBObjEntry* e;
    if (sort_object_count >= SORT_OBJECTS - 1) {
        Errorf("TOO MANY ALPHA SORT OBJECTS: %d", sort_object_count);
        return 0;
    }
    if (distsq > 536870912.0f) {
        distsq = 536870912.0f;
    }
    e = &sort_objects[sort_object_count++];
    CopyMat4(mat, (f32 *)e);
    e->key = distsq + node->zsort_add;
    e->obj = node;
    e->page = MboxGlobal[1];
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
    sort_object_count = 0;
    dist_object_count = 0;
    psys_object_count = 0;
}

/* qsort comparator: descending key (larger w first). */
static int CmpDist(const void* va, const void* vb) {
    f32 d = ((const MBObjEntry*)vb)->key - ((const MBObjEntry*)va)->key;
    if (d > 0.0) return 1;
    if (d < 0.0) return -1;
    return 0;
}
