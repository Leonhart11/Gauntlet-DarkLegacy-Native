#ifndef CODE_MB_MB_CAMERA_H
#define CODE_MB_MB_CAMERA_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern s32 pb_fix_camera_hack;
extern s32 pb_use_mb_camera;
extern f32 mb_saved_camera[20];

int MBWorldSphereClip(f32* center_w, f32 radius);
void MBScreenToWorld(f32* world, f32* screen);
void MBWorldToScreen(f32* screen, f32* world);
int MBWorldSphereVisible3(f32* center_w3, f32 radius);
int MBWorldSphereVisible(f32* center_w, f32 radius);
#ifdef PLATFORM_PC
int pc_near_view(f32* mat, f32 radius);     /* for drawing only: in the view or a little outside it */
#endif
void MBCameraUpdate(f32* pos, f32* uvs);

#ifdef __cplusplus
}
#endif

#endif
