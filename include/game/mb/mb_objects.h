#ifndef GAME_MB_MB_OBJECTS_H
#define GAME_MB_MB_OBJECTS_H

#include "types.h"
#include "game/mbobject.h"

#ifdef __cplusplus
extern "C" {
#endif

extern f32 ALPHADISTMAX;
extern f32 ALPHADIST2MAX;
extern mbnode* MBFirstParentNode;
extern mbnode* MBObjectParentNode;
extern mbnode* MBPreSortParentNode;
extern mbnode* MBSortObjParentNode;
extern mbnode* MBDistObjParentNode;
extern mbnode* MBLastObjParentNode;
extern s32 sort_object_count;
extern s32 dist_object_count;
extern s32 psys_object_count;
extern f32 cam_yaw_sin;
extern f32 cam_yaw_cos;
extern s32 dbg_sync_sort_objects;

int AddDistObject(void* mat, mbnode* node, f32 distsq);
int AddSortObject(void* mat, mbnode* node, f32 distsq);
void MBInitObjects(int create);
mbnode* MBNewObject(s32 mbidx, void* mat, void* parent, u32 flags);
void MBSetObject(mbnode* node, s32 mbidx);
int MBDrawObjectTest(mbnode* node, void* mat, int alphasort);
void MBSetupObject(mbnode* node, MBObjEntry* mat, int alphasort,
                   f32 dist, f32 distadd);
void TopFaceMat(f32* mat);
void FaceCamMat(f32* mat, f32 maxpitch);
void InitFrontFaceYaw(f32* dv);
void QuickYawMat(f32* mat);
void MBDrawPsysObjects(void);
void MBDrawDistObjects(void);
void MBDrawSortObjects(void);
int AddPsysObject(void* mat, mbnode* node);
void InitSortObjects(void);

#ifdef __cplusplus
}
#endif

#endif
