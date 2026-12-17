#ifndef GAME_WORLD_NEWCAM_H
#define GAME_WORLD_NEWCAM_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* NEWCAM camera object: Xbox misc.h `struct newcam` (size 0x1B0), the type of
 * the Xbox NEWCAM.OBJ statics StdCamera and DebugCamera (0x1B0 apart there and
 * here: .bss 0x80274AA0/0x80274C50). Not the 0x18C `Camera` of
 * game/world/camera.h that gCameras[] holds. Field offsets agree with the Xbox
 * layout; names differ where noted. Ranges no GC code touches stay `u8` runs.
 * Read outside newcam.c only by items.c ProcessItems (StdCam->attention). */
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
    /* 0x0A4 */ NcVec3 attention;     /* Xbox attn; look-at point; items.c ProcessItems reads it */
    /* 0x0B0 */ NcVec3 attn_prev;     /* Xbox attn_ref; DebugCamControlInputs copies attention here */
    /* 0x0BC */ NcVec3 velocity;      /* Xbox attn_vel_dir; per-frame attention step (StdCamStartUpdate) */
    /* 0x0C8 */ NcVec3 attn_vel_dir_vel;
    /* 0x0D4 */ f32 attn_dist;
    /* 0x0D8 */ f32 attn_dist_vel;
    /* 0x0DC */ f32 dist_current;     /* Xbox cur_max_dist; the radius CalcDist fits to */
    /* 0x0E0 */ NcVec3 direction;     /* Xbox lookdir; forward vector */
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
    /* 0x1A8 */ s32 lastTransmitter;        /* last Cur3DTransmitter seen by LimitYawPitch; CamReset sets -1 */
    /* 0x1AC */ f32 frameCount;
} NcCamera;                           /* 0x1B0 */

#ifdef __MWERKS__
/* size guard: fails to compile unless sizeof(NcCamera) == 0x1B0 */
typedef char _nccamera_size_check[sizeof(NcCamera) == 0x1B0 ? 1 : -1];
#endif

struct Transmitter; /* game/world/items.h */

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
void CamInit(NcCamera *cam, struct Transmitter *src);
f32 GetPlayerAvgPos(f32 *out, f32 *outMin, f32 *outMax, s32 mode);
s32 CamGetPlayerAvgPos(f32 *out, s32 flags);
struct Transmitter *GetTransmitter(f32 *pos);
struct Transmitter *GetTransmitter3D(f32 *p);
s32 LimitYawPitch(f32 farg0, f32 farg1, NcCamera *arg0);
void CamLookInDir(f32 *dir, NcCamera *camera);
void CamReset(NcCamera *p);
void CurTransmitterBlink(s32 arg0);

struct NcPlayer; /* newcam.c's view of Player */
s32 NewCamLimitPlayerDpos(NcCamera *cam, struct NcPlayer *obj, f32 *vel, s32 slide);
s32 StdCamLimitPlayerDpos(struct NcPlayer *player, f32 *vel, s32 slide);

#ifdef __cplusplus
}
#endif

#endif
