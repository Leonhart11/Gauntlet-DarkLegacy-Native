#ifndef GAME_MB_MB_CAMERA_H
#define GAME_MB_MB_CAMERA_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern s32 pb_fix_camera_hack;
extern s32 pb_use_mb_camera;
extern f32 mb_saved_camera[20];

int MBWorldSphereClip(f32* sphere, f32 radius);
void MBScreenToWorld(f32* dst, f32* world);
void MBWorldToScreen(f32* dst, f32* world);
int MBWorldSphereVisible(f32* sphere, f32 radius);
int MBWorldSphereVisible3(f32* sphere, f32 radius);
void MBCameraUpdate(f32* position, f32* matrix);

#ifdef __cplusplus
}
#endif

#endif
