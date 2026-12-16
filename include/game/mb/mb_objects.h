#ifndef GAME_MB_MB_OBJECTS_H
#define GAME_MB_MB_OBJECTS_H

#include "types.h"
#include "game/mbobject.h"

#ifdef __cplusplus
extern "C" {
#endif

extern f32 ALPHADISTMAX;
extern f32 ALPHADIST2MAX;
extern mbnode* gMBPreSceneRoot;
extern mbnode* gSceneRoot;
extern mbnode* gMBPostSceneRoot;
extern mbnode* gMBSortObjNode;
extern mbnode* gMBDistObjNode;
extern mbnode* gMBOverlayDistObjNode;
extern s32 mbNumSortObjects;
extern s32 mbNumDistObjects;
extern s32 mbNumPsysObjects;
extern f32 front_face_sin;
extern f32 front_face_cos;
extern s32 dbg_sync_sort_objects;

int AddDistObject(void* mtx, mbnode* obj, f32 dist);
int AddSortObject(void* mtx, mbnode* obj, f32 key);
void MBInitObjects(int enable);
mbnode* MBNewObject(s32 objid, void* matrix, void* parent, u32 flags);
void MBSetObject(mbnode* obj, s32 objid);
int MBDrawObjectTest(mbnode* obj, void* cam, int allowDefer);
void MBSetupObject(mbnode* obj, MBObjEntry* entry, int allowDefer,
                   f32 sortOverride, f32 zadd);
void TopFaceMat(f32* mtx);
void FaceCamMat(f32* mtx, f32 limit);
void InitFrontFaceYaw(f32* cam);
void QuickYawMat(f32* mtx);
void MBDrawPsysObjects(void);
void MBDrawDistObjects(void);
void MBDrawSortObjects(void);
int AddPsysObject(void* mtx, mbnode* obj);
void InitSortObjects(void);

#ifdef __cplusplus
}
#endif

#endif
