#ifndef GAME_BOSS_BOSSCAM_H
#define GAME_BOSS_BOSSCAM_H

#include "types.h"

struct worldobj;
#include "game/worlddata.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Boss camera, trigger camera and game camera limits (BOSSCAM.OBJ). */
extern u8 GameCam[0x60];
extern u8 BossCamera[0x1B4];
extern s32 BossCameraMode;
extern bosscam_data *BossCamData;
extern f32 *BossCam;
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
extern s32 trig_cam_active;
extern s32 trig_cam_wait;
extern s32 trig_cam_delay;
extern s32 trig_cam_hold;
extern struct worldobj *trig_cam_wobj;
extern s32 pvd_minplane;
extern s32 pvd_mask;

/* trigger camera */
void TriggerCameraActivate(u8 *obj, f32 *pos, f32 *pyr, s32 time, s32 delay, s32 hold);
s32 TriggerCamUpdate(void);
void TriggerCameraEnd(void);

/* boss camera */
void GameCameraInit(void);
void BossCameraStart(void);
s32 BossCameraUpdate(void);
void BossCamBossCalc(void);
void BossCamPlayerCalc(void);
void BossCamLimitAttn(f32 *pos);
void GetBossAvgPos(f32 *out, f32 *minIn, f32 *maxIn, s32 mode, f32 t);
f32 GetActualAvgVec(f32 *out, f32 *pos, s32 flag);
f32 GetPlayerViewDist(f32 *cam);
f32 PointViewDist(f32 *pos, f32 radius);

/* game camera */
void BossCameraInit(void);
s32 CameraLimitPlayerDpos(s32 idx, f32 *pos, s32 slide);
void CamLimitPlayerDpos(u8 *camera, u8 *ps, f32 *dpos, s32 arg);
f32 LimitCamVal2(f32 *vel, s32 wrap, f32 cur, f32 target, f32 min, f32 max, f32 rate, f32 scale);

#ifdef __cplusplus
}
#endif

#endif
