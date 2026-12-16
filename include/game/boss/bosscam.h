#ifndef GAME_BOSS_BOSSCAM_H
#define GAME_BOSS_BOSSCAM_H

#include "types.h"

struct worldobj;
#include "game/worlddata.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Boss camera, trigger camera and game camera limits (BOSSCAM.OBJ). */
extern u8 gBossCamData[0x60];
extern u8 gGameCameraData[0x1B4];
extern s32 gBossCamActive;
extern bosscam_data *gBossCamParams;
extern f32 *gGameCamera;
extern s32 BOSS_CAM_TEST;
extern f32 BOSS_MIN_FLIP_ANGLE;
extern f32 BOSS_DIST_FACTOR;
extern f32 CAMMAXYAWVEL;
extern f32 CAMYAWACCEL;
extern f32 CAMMAXPITCHVEL;
extern f32 CAMPITCHACCEL;
extern f32 CAMMAXDISTVEL;
extern f32 CAMDISTACCEL;
extern f32 CAMMAXDIRVEL;
extern f32 CAMDIRACCEL;
extern s32 BORDER_HT;
extern s32 gTriggerCameraState;
extern s32 gTriggerCameraDelay;
extern s32 gTriggerCameraTimer;
extern s32 gTriggerCameraHoldTimer;
extern struct worldobj *gTriggerCameraObject;
extern s32 gPointViewNearPlane;
extern s32 gPointViewClipFlags;

/* trigger camera */
void TriggerCameraActivate(u8 *arg0, f32 *arg1, f32 *arg2, s32 arg3, s32 arg4, s32 arg5);
s32 TriggerCamUpdate(void);
void TriggerCameraEnd(void);

/* boss camera */
void BossCameraInit(void);
void BossCameraStart(void);
s32 BossCameraUpdate(void);
void BossCamBossCalc(void);
void BossCamPlayerCalc(void);
void BossCamLimitAttn(f32 *pos);
void GetBossAvgPos(f32 *out, f32 *minIn, f32 *maxIn, s32 mode, f32 t);
f32 GetActualAvgVec(f32 *out, f32 *pos, s32 flag);
f32 GetPlayerViewDist(f32 *arg0);
f32 PointViewDist(f32 *pos, f32 radius);

/* game camera */
void GameCameraInit(void);
s32 CameraLimitPlayerDpos(s32 idx, f32 *pos, s32 arg2);
void CamLimitPlayerDpos(u8 *camera, u8 *ps, f32 *dpos, s32 arg);
f32 LimitCamVal2(f32 *arg0, s32 wrap, f32 cur, f32 target, f32 min, f32 max, f32 rate, f32 scale);

#ifdef __cplusplus
}
#endif

#endif
