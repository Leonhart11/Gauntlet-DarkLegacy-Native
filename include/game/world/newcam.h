#ifndef GAME_WORLD_NEWCAM_H
#define GAME_WORLD_NEWCAM_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* NEWCAM camera object - the Xbox StdCamera/DebugCamera CAMERA type, NOT the
 * 0x18C CAMERA.OBJ element that game/camera.h models as `Camera` and that
 * gCameras[] holds.
 *
 * The Xbox PDB does contain struct newcam: full type 0x4050, reached through
 * pointer type 0x4052 and forward type 0x4051, size 0x1B0. It corroborates
 * the attention/direction/history fields and supplies names for further
 * reconstruction. The partial layout below was independently read from
 * the GameCube target asm of src/game/world/newcam.c; do not substitute
 * cross-platform member types or nested array dimensions without checking
 * the GC accesses. This was a file-local view before its second consumer.
 * Ranges with no named field stay explicit `u8` runs rather than invented
 * members, so the 0x1B0 stride the target assumes is exact either way.
 *
 * The second consumer is src/game/world/gauntworld.c ProcessItems, which
 * reads the live camera `StdCam` at 0xA4/0xA8/0xAC as an f32 triple and
 * subtracts an item's OBJGRP.attn_pos from it - the same three words newcam.c
 * writes as the look-at point, which is what promotes `attention` from a
 * one-TU reading to a cross-TU one. */
typedef struct NcVec3 {
    f32 x;
    f32 y;
    f32 z;
} NcVec3;

typedef struct NcPlane {
    NcVec3 normal;
    f32 unused;
} NcPlane;

typedef struct NcCamera {
    /* 0x000 */ u8 _000[0x030];
    /* 0x030 */ NcVec3 position;      /* world position                      */
    /* 0x03C */ u8 _03C[0x040 - 0x03C];
    /* 0x040 */ NcPlane planes[4];    /* frustum plane normals (CalcDist)    */
    /* 0x080 */ u8 _080[0x0A4 - 0x080];
    /* 0x0A4 */ NcVec3 attention;     /* look-at point; gauntworld reads it  */
    /* 0x0B0 */ NcVec3 attn_prev;     /* previous attention (debug cam)      */
    /* 0x0BC */ NcVec3 velocity;      /* per-frame attention step            */
    /* 0x0C8 */ NcVec3 attn_vel_dir_vel;
    /* 0x0D4 */ f32 attn_dist;
    /* 0x0D8 */ f32 attn_dist_vel;
    /* 0x0DC */ f32 dist_current;     /* clamped working distance            */
    /* 0x0E0 */ NcVec3 direction;     /* forward vector                      */
    /* 0x0EC */ f32 yaw;
    /* 0x0F0 */ f32 yaw_rate;
    /* 0x0F4 */ f32 distance;         /* smoothed follow distance            */
    /* 0x0F8 */ f32 dist_rate;
    /* 0x0FC */ u8 _0FC[0x100 - 0x0FC];
    /* 0x100 */ f32 viewdist;        /* debug HUD "(%.2f)" value            */
    /* 0x104 */ f32 pitch;
    /* 0x108 */ f32 pitch_rate;
    /* 0x10C */ f32 zoom;
    /* 0x110 */ f32 aspect;
    /* 0x114 */ NcVec3 ring_pos[9];   /* attention history ring              */
    /* 0x180 */ f32 ring_dist[9];     /* distance history ring               */
    /* 0x1A4 */ s32 histIndex;        /* history ring index                  */
    /* 0x1A8 */ s32 lastTransmitter;        /* reset to -1                         */
    /* 0x1AC */ f32 frameCount;
} NcCamera;                           /* 0x1B0 */

#ifdef __MWERKS__
/* offset-exact size guard */
typedef char _nccamera_size_check[sizeof(NcCamera) == 0x1B0 ? 1 : -1];
#endif

/*
 * Marker/waypoint record (0x28 stride) scanned by the nearest-selectors below.
 * Only the fields the selectors touch are named.  Array base sTriggerCameras.
 */
typedef struct NcMarker {
    u8    attract;    /* 0x00 Xbox TRANSMITTER.attract; nonzero = skipped by the selectors */
    u8    dist;       /* 0x01 Xbox TRANSMITTER.delay; GC uses it as a fixed camera-distance override */
    u8    _02[2];
    f32   x;          /* 0x04 */
    f32   y;          /* 0x08 */
    f32   z;          /* 0x0C */
    u8    _10[0x14 - 0x10];
    f32   pitch;      /* 0x14 */
    f32   yaw;        /* 0x18 */
    u8    _1C[0x24 - 0x1C];
    void* node;       /* 0x24 scene node handle */
} NcMarker;           /* 0x28 */

extern NcCamera* StdCam;
extern NcCamera* DebugCam;
extern s32 ZOOM_FRAMES;
extern s32 newcam_inited;
extern s32 debugcam_mode;
extern u32 debugcam_levels;
extern u32 oldlevels;
extern s32 camPerformanceTest;
extern s32 StdCamFrozen;
extern s32 CAM_HIST_SIZE;
extern s32 MAX_ZOOM_FRAMES;
extern f32 ZOOM_ADJUST;
extern f32 MAX_ZOOM_ADJUST;
extern s32 ADJUST_SPF;
extern f32 ADJUST_MAX_RAD;
extern f32 ADJUST_MAX_RAD_1PLAYER;
extern s32 CAM_ROT_FRAMES;
extern f32 CAM_EPSILON;
extern s32 CurTransmitter;
extern s32 Cur3DTransmitter;
extern f32 spfmul;
extern void* CamAvgPosArrow;
extern u8 curTransAlpha;

void DebugCamControlInputs(void);
void StdCamStartUpdate(void);
s32 UpdateCam(void);
void DebugCamExtract(void);
s32 DebugCamUpdate(void);
void StdCamReturn(void);
void StdCamFreeze(void);
void DebugCamInit(void);
s32 StdCamUpdate(NcCamera *cam);
f32 CalcDist(NcVec3 *a, NcVec3 *b, NcPlane *planes, f32 angle, f32 z);
void CalcFrustrumNormals(NcVec3 *pos, NcVec3 *unused, NcPlane *out, f32 angle);
void StdCamInit(s32 arg0);
void CamInit(NcCamera *cam, NcMarker *src);
f32 GetPlayerAvgPos(f32 *out, f32 *outMin, f32 *outMax, s32 mode);
s32 CamGetPlayerAvgPos(f32 *out, s32 flags);
NcMarker *GetTransmitter(f32 *pos);
NcMarker *GetTransmitter3D(f32 *p);
s32 LimitYawPitch(f32 farg0, f32 farg1, NcCamera *arg0);
void CamLookInDir(f32 *dir, NcCamera *camera);
void CamReset(NcCamera *p);
void CurTransmitterBlink(s32 arg0);

/* Left out: NewCamLimitPlayerDpos and StdCamLimitPlayerDpos, which take
 * newcam.c's local NcPlayer view of Player. */

#ifdef __cplusplus
}
#endif

#endif
