/* game/boss/bosscam.c: boss / trigger / game camera control (BOSSCAM.OBJ), 0x8001BC88-0x8001EAE0. */
#include "types.h"
#include "game/camera.h"
#include "game/worlddata.h"

typedef struct {
    f32 m[4][4];
} CameraMatrix;

typedef struct {
    u8 _pad00[0x40];
    f32 attn_pos[3];
    u8 _pad4C[0x14];
    void *node;
} ObjGrpView;

typedef struct {
    u8 _pad00[0x14];
    u8 *node;
    u8 _pad18[0xD8];
} EffectView;

typedef struct {
    u8 pad_0x00[0x54];
    f32 pos[3];
    u8 pad_0x60[0x88];
    s32 state;
    u8 pad_0xEC[0x768];
    f32 radius;
    u8 pad_0x858[0x30];
    f32 offset[3];
    u8 pad_0x894[0x2AC8];
} PlayerCam;

typedef struct {
    u8 pad_0x00[0xBC];
    f32 attn_vel_dir[3];
    f32 attn_vel_dir_vel[3];
} NewCamView;

static CameraMatrix gTriggerCameraMatrix;
static f32 gPlayerViewPos[3];
u8 gGameCameraData[0x1B4];
u8 gBossCamData[0x60];
extern f32 gZAxis[];
extern PlayerCam gPlayers[];
extern EffectView Effects[];
extern ObjGrpView gGoodWiz;
extern s32 SandglassBlit[];

extern s32 gFrameTicks;
extern u64 gControllerButtons;
extern s32 time_stop_active;
extern s32 gWhiteTex;
extern s32 gBossDead;
extern s32 gBossDying;
extern s32 gBossType;
extern s32 debugcam_mode;
extern s32 newcam;
extern s32 gBossActive;
extern s32 gGameMode;
extern s32 level_intro_state;
extern s32 gScriptedCameraState;
extern s32 cur_cam_idx;
extern s32 boss_target_added;
extern s32 good_wiz_state;
extern s32 gBossKeyBlit;
extern u8 *gBossObj;
extern u8 *gCurLevel;
extern f32 *gStartTransmitter;
extern u8 *gMBCurWindow;
extern f32 gCameraWindowScaleY;
extern f32 gCameraWindowScaleX;
extern f32 gClockFrameStep;
extern f32 gClockFrameReciprocal;

/* camera tuning (.sdata 0x80343B80; Xbox BOSSCAM.OBJ: BOSS_MIN_FLIP_ANGLE,
 * BOSS_DIST_FACTOR, CAMMAXYAWVEL, CAMYAWACCEL, CAMMAXPITCHVEL, CAMPITCHACCEL,
 * CAMMAXDISTVEL, CAMDISTACCEL, CAMMAXPOSVEL, CAMPOSACCEL, ..., BORDER_HT) */
f32 BOSS_MIN_FLIP_ANGLE = 160.0f;
f32 BOSS_DIST_FACTOR = 0.85f;
f32 CAMMAXYAWVEL = 1.5707964f;
f32 CAMYAWACCEL = 0.5235988f;
f32 CAMMAXPITCHVEL = 1.5707964f;
f32 CAMPITCHACCEL = 0.2617994f;
f32 CAMMAXDISTVEL = 200.0f;
f32 CAMDISTACCEL = 75.0f;
f32 CAMMAXDIRVEL = 20.0f;
f32 CAMDIRACCEL = 20.0f;
s32 BORDER_HT = 48;

/* .sbss 0x803443A8..0x803443D8, allocated in reverse order of definition */
f32 *gGameCamera;
bosscam_data *gBossCamParams;
s32 gPointViewClipFlags;
s32 gPointViewNearPlane;
u8 *gTriggerCameraObject;
s32 gTriggerCameraHoldTimer;
s32 gTriggerCameraTimer;
s32 gTriggerCameraDelay;
s32 gTriggerCameraState;
s32 BOSS_CAM_TEST;
s32 lbl_803443AC;
s32 gBossCamActive;



void do_camera(void);
void chg_target_state(s32);
void EnablePlayerControls(void);
void DisablePlayerControls(void);
void StdCamReturn(void);
void StdCamFreeze(void);
void vibrators_off(void);
void MBBlitSetColor(s32, s32);
void mbBlitCvtCoord(s32, f32);
void mbBlitInit3414(s32, s32);
s32 MBNewTempBlit(s32, s32, s32, s32, s32);
void MBCameraUpdate(f32 *, f32 *);
void LookInDirection(f32 *, f32 *);
void PitchVec3(f32 *, f32 *, f32);
void YawVec3(f32 *, f32 *, f32);
s32 IsGoldActive(void);
s32 StdCamLimitPlayerDpos(s32 *, f32 *, s32);
s32 camera_debug_supervisor(s32, f32 *);
void NewCamLimitPlayerDpos(u8 *, u8 *, f32 *, s32);
void CalcFrustrumNormals(u8 *, u8 *, u8 *, f32);
void MulBodyVecMat4(f32 *, f32 *, void *);
void MulVecMat4(f32 *, f32 *, void *);
f32 GetPlayerAvgPos(f32 *, f32 *, f32 *, s32);
f32 *GetTransmitter(f32 *);
void DoShake(f32 *, f32 *);
void FatalError(const char *, s32);
void ExtractYPR(f32 *, f32 *);
void GetYawPitch(f32 *, f32 *, f32 *);
void SlowNormalVector2D(f32 *);
f32 NormalVector2D(f32 *);
f32 NormalVector(f32 *);
f32 atan2(f32, f32);
f32 cos(f32);
f32 sin(f32);
void CamReset(f32 *);
void dbgTextPrintfCell(s32 a, s32 b, s32 id, const char *fmt, ...);
int sprintf(char *buf, const char *fmt, ...);
unsigned long strlen(const char *);
void *memset(void *, int, unsigned long);

void CamLimitPlayerDpos(u8 *camera, u8 *ps, f32 *dpos, s32 arg);
f32 PointViewDist(f32 *pos, f32 radius);
f32 GetPlayerViewDist(f32 *cam);
void GetBossAvgPos(f32 *, f32 *, f32 *, s32, f32);
f32 GetActualAvgVec(f32 *, f32 *, s32);
void BossCamLimitAttn(f32 *);
void BossCamBossCalc(void);
void BossCamPlayerCalc(void);
void BossCameraStart(void);
f32 LimitCamVal2(f32 *arg0, s32 wrap, f32 cur, f32 target, f32 min, f32 max, f32 rate, f32 scale);

static inline f32 sqrtf_inline(f32 x) {
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}

static inline f32 fabsf_inline(f32 x) {
    *(u32 *)&x &= 0x7FFFFFFF;
    return x;
}

static inline f32 fabsf_ptr(f32 x) {
    u32 *bits = (u32 *)&x;
    *bits &= 0x7FFFFFFF;
    return x;
}

static inline void wrapAngle(f32 *a) {
    *a = (*a > 3.141592654) ? *a - 6.283185308 : ((*a <= -3.141592654) ? 6.283185308 + *a : *a);
}

static inline f32 CamDist(f32 *v, f32 *p, f32 *cam, f32 r) {
    MulBodyVecMat4(p, v, cam);
    return PointViewDist(v, r);
}

static inline void SnapCam(f32 *pos) {
    f32 dir[3];

    gGameCamera[0xA4 / 4] = pos[0];
    gGameCamera[0xA8 / 4] = pos[1];
    gGameCamera[0xAC / 4] = pos[2];
    gGameCamera[0xB0 / 4] = pos[0];
    gGameCamera[0xB4 / 4] = pos[1];
    gGameCamera[0xB8 / 4] = pos[2];
    dir[0] = gGameCamera[0xA4 / 4] - *(f32 *)(gMBCurWindow + 0x94);
    dir[1] = gGameCamera[0xA8 / 4] - *(f32 *)(gMBCurWindow + 0x98);
    dir[2] = gGameCamera[0xAC / 4] - *(f32 *)(gMBCurWindow + 0x9C);
    gGameCamera[0xF4 / 4] = sqrtf_inline(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    GetYawPitch(dir, &gGameCamera[0xEC / 4], &gGameCamera[0x104 / 4]);
}

static inline void CamDebug(f32 yaw, f32 dist, f32 pitch) {
    u8 unused[4];

    (void)unused;
    if ((gControllerButtons & 1) && (gControllerButtons & 0x10)) {
        dbgTextPrintfCell(0xFFFF00, 1, 0x21, "BCAM DY:%.2f DD:%.2f DP:%.2f ", 0.31830988614222805 * (180.0 * yaw), dist,
                    0.31830988614222805 * (180.0 * pitch));
    }
}

static inline f32 CamSpringAngle(f32 *vel, f32 cur, f32 target, f32 max, f32 rate) {
    return LimitCamVal2(vel, 1, cur, target, -max, max, rate, 0.1f);
}

#pragma optimize_for_size on
s32 TriggerCamUpdate(void) {
    f32* x;
    f32* y;
    f32* z;
    s32 i;
    s32 h;
    f32 fx;
    f32 fy;
    f32 fz;

    if (gTriggerCameraState == 0) {
        return 0;
    }
    if (gTriggerCameraDelay > 0) {
        gTriggerCameraDelay -= gFrameTicks;
        return 0;
    }
    StdCamFreeze();
    MBCameraUpdate(gTriggerCameraMatrix.m[3], (f32 *)&gTriggerCameraMatrix);
    x = &gCameras[0].attn[0];
    y = &gCameras[0].attn[1];
    z = &gCameras[0].attn[2];
    *x = fx = gTriggerCameraMatrix.m[3][0];
    *y = fy = gTriggerCameraMatrix.m[3][1];
    *z = fz = gTriggerCameraMatrix.m[3][2];
    gCameras[0].mat[3][0] = fx;
    gCameras[0].mat[3][1] = fy;
    gCameras[0].mat[3][2] = fz;
    h = MBNewTempBlit(gWhiteTex, 0, 0, 0x200, BORDER_HT);
    MBBlitSetColor(h, 0);
    mbBlitCvtCoord(h, 0.5f);
    h = MBNewTempBlit(gWhiteTex, 0, 0x130, 0x200, 0x50);
    MBBlitSetColor(h, 0);
    mbBlitCvtCoord(h, 0.5f);
    if (time_stop_active != 0) {
        for (i = 0; i < 4; i++) {
            mbBlitInit3414(SandglassBlit[i], 1);
        }
    }
    gTriggerCameraTimer -= gFrameTicks;
    if (gTriggerCameraTimer <= 0) {
        if (gTriggerCameraHoldTimer > 0) {
            gTriggerCameraHoldTimer -= gFrameTicks;
        } else if (gTriggerCameraObject == NULL || !(*(u32*)(gTriggerCameraObject + 0x10) & 0x08000000)) {
            if (gTriggerCameraState == 2) {
                EnablePlayerControls();
            }
            gTriggerCameraState = 0;
            if (time_stop_active != 0) {
                for (i = 0; i < 4; i++) {
                    mbBlitInit3414(SandglassBlit[i], 0);
                }
            }
            if (gControllerButtons & 2) {
                StdCamReturn();
            } else {
                do_camera();
            }
            *x = gCameras[0].attn_dest[0];
            *y = gCameras[0].attn_dest[1];
            *z = gCameras[0].attn_dest[2];
            chg_target_state(10);
        }
    }
    return gTriggerCameraState;
}
#pragma optimize_for_size reset

void TriggerCameraEnd(void) {
    gTriggerCameraDelay = 0;
    gTriggerCameraTimer = 0;
    gTriggerCameraHoldTimer = 0;
    gTriggerCameraObject = 0;
}

#pragma push
void TriggerCameraActivate(u8 *arg0, f32 *arg1, f32 *arg2, s32 arg3, s32 arg4, s32 arg5) {
    f32 q[4];
    s32 n;

    if (arg3 >= 0) {
        if (arg3 != 0) {
            n = arg3 * 6;
        } else {
            n = 0x28;
        }
        gTriggerCameraTimer = n;
        gTriggerCameraState = 2;
    } else {
        gTriggerCameraTimer = 1000000;
        gTriggerCameraState = 2;
    }
    if (gTriggerCameraState == 2) {
        DisablePlayerControls();
    }
    gTriggerCameraDelay = arg4;
    gTriggerCameraHoldTimer = arg5;
    gTriggerCameraObject = arg0;
    YawVec3(gZAxis, q, 3.141592654 - arg2[1]);
    PitchVec3(q, q, arg2[0]);
    gTriggerCameraMatrix.m[3][0] = arg1[0];
    gTriggerCameraMatrix.m[3][1] = arg1[1];
    gTriggerCameraMatrix.m[3][2] = arg1[2];
    LookInDirection(q, (f32 *)&gTriggerCameraMatrix);
    vibrators_off();
}
#pragma pop

#pragma push
#pragma optimize_for_size on
s32 CameraLimitPlayerDpos(s32 idx, f32 *pos, s32 arg2) {
    s32 result;
    s32 *obj;
    f32 y;

    obj = (s32 *)&gPlayers[idx];
    result = 1;
    y = pos[1];
    if (gBossCamActive != 0) {
        if ((gBossDead != 0 || gBossDying != 0) &&
            (gBossType == 0x29 || gBossType == 0x25 || (s32)gBossType == 0x24) &&
            IsGoldActive() != 0 && BOSS_CAM_TEST == 0) {
        } else {
            CamLimitPlayerDpos((u8 *)gGameCamera, (u8 *)obj, pos, arg2);
            pos[1] = y;
        }
    } else if (debugcam_mode == 2) {
        result = StdCamLimitPlayerDpos(obj, pos, arg2);
    } else {
        result = camera_debug_supervisor(*obj, pos);
        pos[1] = y;
    }
    return result;
}
#pragma optimize_for_size reset
#pragma pop

#pragma push
#pragma optimize_for_size on
void CamLimitPlayerDpos(u8 *camera, u8 *ps, f32 *dpos, s32 arg) {
    f32 padTop[3];
    f32 world[3];
    f32 padMid[3];
    f32 viewpt[3];
    f32 padLow[4];
    f32 radius0, radius1, dist;
    s32 planeLR, flags;
    f32 *py;
    f32 *pz;
    f32 dy, dx, dz;
    f32 v0, v1, v2;

    u8 *cam = camera;

    if (newcam != 0) {
        CalcFrustrumNormals(cam + 0xE0, cam + 0xA4, cam + 64, *(f32 *)(cam + 0xEC));
        NewCamLimitPlayerDpos(camera, ps, dpos, arg);
        return;
    }
    if (*(f32 *)(cam + 0xF4) > *(f32 *)(cam + 0xDC)) {
        arg = 0;
    }
    radius0 = 1.5 * *(f32 *)(ps + 0x854);
    MulBodyVecMat4((f32 *)(ps + 0x54), gPlayerViewPos, camera);
    radius0 = PointViewDist(gPlayerViewPos, radius0);

    world[0] = *(f32 *)(ps + 0x54) + dpos[0];
    world[1] = *(f32 *)(ps + 0x54 + 4) + dpos[1];
    world[2] = *(f32 *)(ps + 0x54 + 8) + dpos[2];
    radius1 = 1.5 * *(f32 *)(ps + 0x854);
    MulBodyVecMat4(world, gPlayerViewPos, camera);
    dist = PointViewDist(gPlayerViewPos, radius1);
    if (!(dist < 0.0)) return;
    if (!(dist < radius0)) return;

    flags = gPointViewClipFlags;
    if (arg == 0 || ((planeLR = flags & 0x30) != 0 && (flags & 0x300) != 0) ||
        (flags & 1) != 0) {
        dpos[0] = 0.0f;
        dpos[1] = 0.0f;
        dpos[2] = 0.0f;
    } else {
        if (flags == 0) return;
        MulBodyVecMat4((f32 *)(ps + 0x54), viewpt, camera);
        py = &gPlayerViewPos[1];
        pz = &gPlayerViewPos[2];
        dx = gPlayerViewPos[0] - (v0 = viewpt[0]);
        dy = *py;
        dy -= (v1 = viewpt[1]);
        dz = *pz - (v2 = viewpt[2]);
        if (planeLR != 0) {
            dx = 0.0f;
        } else if ((flags & 0x300) != 0) {
            dy = 0.0f;
        }
        if (dz < 0.0f && (flags & 0x230) != 0) {
            dz = 0.0f;
        } else if (dz > 0.0f && (flags & 0x130) != 0) {
            dz = 0.0f;
        }
        gPlayerViewPos[0] = v0 + dx;
        *py = v1 + dy;
        *pz = v2 + dz;
        MulVecMat4(gPlayerViewPos, world, camera);
        dpos[0] = world[0] - *(f32 *)(ps + 0x54);
        dpos[1] = world[1] - *(f32 *)(ps + 0x54 + 4);
        dpos[2] = world[2] - *(f32 *)(ps + 0x54 + 8);
    }
}
#pragma optimize_for_size reset
#pragma pop

static inline void CheckPlane(f32 dist, s32 bit, f32 *best, s32 *side, s32 *mask) {
    if (dist < *best) {
        *best = dist;
        *side = bit;
        if (dist < 0.0) {
            *mask |= bit;
        }
    }
}

extern s32 gPointViewNearPlane;
extern s32 gPointViewClipFlags;
extern u8 *gMBCurWindow;
f32 PointViewDist(f32 *pos, f32 radius) {
    s32 mask = 0;
    s32 side = 0;
    f32 z = pos[2];
    f32 best = 1.0e20f;
    f32 d, x, y, hz, vz;

    d = z - *(f32 *)(gMBCurWindow + 0x5C) - radius;
    CheckPlane(d, 1, &best, &side, &mask);
    hz = z * *(f32 *)(gMBCurWindow + 0x24);
    vz = z * *(f32 *)(gMBCurWindow + 0x28);
    x = pos[0];
    d = *(f32 *)(gMBCurWindow + 0x34) * (x + hz) - radius;
    CheckPlane(d, 0x10, &best, &side, &mask);
    d = *(f32 *)(gMBCurWindow + 0x34) * (hz - x) - radius;
    CheckPlane(d, 0x20, &best, &side, &mask);
    y = pos[1];
    d = *(f32 *)(gMBCurWindow + 0x38) * (y + vz) - radius;
    CheckPlane(d, 0x200, &best, &side, &mask);
    d = *(f32 *)(gMBCurWindow + 0x38) * (vz - y) - radius;
    CheckPlane(d, 0x100, &best, &side, &mask);
    gPointViewNearPlane = side;
    gPointViewClipFlags = mask;
    return best;
}

#pragma push
void BossCameraInit(void) {
    lbl_803443AC = 0;
    memset(gBossCamData, 0, 0x60);
}
#pragma pop

#pragma push
s32 BossCameraUpdate(void) {
    f32 pitch;
    f32 yaw;
    f32 dist;
    f32 d[3];
    f32 pos[3];
    f32 *p;

    if (level_intro_state == 0) {
        gScriptedCameraState = 0;
    }
    gCameraWindowScaleX = 0.0f;
    if (gBossCamActive == 0) {
        BossCameraStart();
    }
    if (gGameMode == 0x4013 || gGameMode == 0x400D || gGameMode == 0x4017) {
        if (gBossCamActive == 0) {
            gBossCamActive = 1;
        }
    } else {
        if (gBossCamParams == NULL) {
            return 0;
        }
        if (gBossCamActive == 0) {
            if (gBossObj == NULL) {
                FatalError("BossCamStartCalc called with no boss", 0x800000);
            }
            p = gStartTransmitter;
            level_intro_state = 1;
            GetPlayerAvgPos(pos, 0, 0, 1);
            d[0] = pos[0] - p[1];
            d[1] = pos[1] - p[2];
            d[2] = pos[2] - p[3];
            dist = sqrtf_inline(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
            GetYawPitch(d, &yaw, &pitch);
            gGameCamera[0xA4 / 4] = pos[0];
            gGameCamera[0xA8 / 4] = pos[1];
            gGameCamera[0xAC / 4] = pos[2];
            gGameCamera[0xB0 / 4] = pos[0];
            gGameCamera[0xB4 / 4] = pos[1];
            gGameCamera[0xB8 / 4] = pos[2];
            gGameCamera[0xEC / 4] = yaw;
            gGameCamera[0x104 / 4] = pitch;
            gGameCamera[0xF4 / 4] = dist;
        } else if (*(void **)(gCurLevel + 0x6C) != NULL) {
            if (gBossActive == 0) {
                BossCamPlayerCalc();
            } else {
                BossCamBossCalc();
            }
        }
    }
    wrapAngle(&gGameCamera[0xEC / 4]);
    wrapAngle(&gGameCamera[0x104 / 4]);
    YawVec3(gZAxis, &gGameCamera[0xE0 / 4], -gGameCamera[0xEC / 4]);
    PitchVec3(&gGameCamera[0xE0 / 4], &gGameCamera[0xE0 / 4], -gGameCamera[0x104 / 4]);
    DoShake(&gGameCamera[0x30 / 4], &gGameCamera[0xA4 / 4]);
    gGameCamera[0x30 / 4] = gGameCamera[0xE0 / 4] * -gGameCamera[0xF4 / 4] + gGameCamera[0xA4 / 4];
    gGameCamera[0x34 / 4] = gGameCamera[0xE4 / 4] * -gGameCamera[0xF4 / 4] + gGameCamera[0xA8 / 4];
    gGameCamera[0x38 / 4] = gGameCamera[0xE8 / 4] * -gGameCamera[0xF4 / 4] + gGameCamera[0xAC / 4];
    LookInDirection(&gGameCamera[0xE0 / 4], gGameCamera);
    cur_cam_idx = 0;
    gCameras[0].attn[0] = gGameCamera[0xA4 / 4];
    gCameras[0].attn[1] = gGameCamera[0xA8 / 4];
    gCameras[0].attn[2] = gGameCamera[0xAC / 4];
    gCameras[0].wpos[0] = gGameCamera[0x30 / 4];
    gCameras[0].wpos[1] = gGameCamera[0x34 / 4];
    gCameras[0].wpos[2] = gGameCamera[0x38 / 4];
    ExtractYPR(gGameCamera, gCameras[0].pyr);
    gCameras[0].pyr[1] += 3.141592654;
    wrapAngle(&gCameras[0].pyr[1]);
    MBCameraUpdate(&gGameCamera[0x30 / 4], gGameCamera);
    gBossCamActive = 1;
    if ((gControllerButtons & 1) && (gControllerButtons & 0x10)) {
        dbgTextPrintfCell(0xFFFF00, 1, 0x20, "BCAM Y:%.0f P:%.0f D:%.2f(%.2f)  ATN:%.1f %.1f %.1f  ",
                    0.31830988614222805 * (180.0 * gGameCamera[0xEC / 4]),
                    0.31830988614222805 * (180.0 * gGameCamera[0x104 / 4]),
                    gGameCamera[0xF4 / 4], gGameCamera[0x100 / 4], gGameCamera[0xA4 / 4],
                    gGameCamera[0xA8 / 4], gGameCamera[0xAC / 4]);
    }
    return 1;
}
#pragma pop

#pragma push
static inline f32 CamAtan2(f32 y, f32 x) {
    return atan2(y, x);
}


static inline f32 CamMinDist(f32 *p, f32 *cam, f32 r) {
    f32 minDist;
    f32 d;

    minDist = GetPlayerViewDist(cam);
    d = CamDist(gPlayerViewPos, p, cam, r);
    if (d < minDist) {
        minDist = d;
    }
    return minDist;
}

static inline void CamTurn(f32 yaw, f32 dist, f32 pitch) {
    gGameCamera[0xEC / 4] = CamSpringAngle(&gGameCamera[0xF0 / 4], gGameCamera[0xEC / 4], yaw,
                                            CAMMAXYAWVEL, CAMYAWACCEL);
    gGameCamera[0xF4 / 4] = LimitCamVal2(&gGameCamera[0xF8 / 4], 0, gGameCamera[0xF4 / 4], dist,
                                         0.25 * -CAMMAXDISTVEL, CAMMAXDISTVEL, CAMDISTACCEL, 0.1f);
    gGameCamera[0x104 / 4] = CamSpringAngle(&gGameCamera[0x108 / 4], gGameCamera[0x104 / 4], pitch,
                                             CAMMAXPITCHVEL, CAMPITCHACCEL);
    CamDebug(yaw, dist, pitch);
}

#pragma optimize_for_size on
void BossCamBossCalc(void) {
    u8 unused0[20];
    f32 yaw;
    u8 unused[8];
    f32 pitch;
    f32 look[3];
    u8 unused2[12];
    f32 dir[3];
    f32 pos[3];
    f32 off[3];
    u8 unused3[4];
    f32 *p;
    s32 snap;
    f32 *mtx;
    s32 level;
    f32 radius;
    f32 t;
    f32 dist;
    f32 range;
    f32 diff;
    s32 i;

    level_intro_state = 0;
    snap = 0;
    mtx = (f32 *)(gBossObj + 0x3D8);
    gGameCamera[0xDC / 4] = gBossCamParams->maxdist;
    if (newcam != 0) {
        gGameCamera[0xDC / 4] *= BOSS_DIST_FACTOR;
    }
    for (i = 0; i < 3; i++) {
        off[i] = gGameCamera[0xFC / 4] * (gBossCamParams->maxattn[i] - gBossCamParams->minattn[i]) +
                 gBossCamParams->minattn[i];
    }
    if (gBossCamActive != 0) {
        level = 1;
        if (good_wiz_state != 0 && gGoodWiz.node != NULL) {
            p = gGoodWiz.attn_pos;
            level = 2;
            radius = 4.0f;
            pos[0] = p[0] + gBossCamParams->wizattn[0];
            pos[1] = p[1] + gBossCamParams->wizattn[1];
            pos[2] = p[2] + gBossCamParams->wizattn[2];
        } else if (gBossKeyBlit >= 0 && Effects[gBossKeyBlit].node != NULL) {
            p = (f32 *)(Effects[gBossKeyBlit].node + 0x30);
            level = 2;
            radius = 5.0f;
            pos[0] = p[0] + gBossCamParams->keyattn[0];
            pos[1] = p[1] + gBossCamParams->keyattn[1];
            pos[2] = p[2] + gBossCamParams->keyattn[2];
        } else if (good_wiz_state != 0 || gBossDying != 0) {
            p = pos;
            radius = 5.0f;
            pos[0] = gGameCamera[0xA4 / 4];
            pos[1] = gGameCamera[0xA8 / 4];
            pos[2] = gGameCamera[0xAC / 4];
        } else if (gBossObj != NULL && *(u8 **)(gBossObj + 4) != NULL) {
            f32 *src;
            f32 min[3];
            f32 max[3];

            if (gBossCamParams->flags & 0x10) {
                GetBossAvgPos(look, min, max, 1, GetPlayerAvgPos(look, min, max, 1));
                src = look;
            } else if (gBossCamParams->flags & 1) {
                src = (f32 *)(gBossObj + 0x4C);
            } else {
                src = (f32 *)(gBossObj + 0x418);
            }
            p = (f32 *)(gBossObj + 0x4C);
            pos[0] = src[0] + off[0];
            pos[1] = src[1] + off[1];
            pos[2] = src[2] + off[2];
            radius = *(f32 *)(*(u8 **)(gBossObj + 4) + 0x78);
        } else {
            p = pos;
            radius = 5.0f;
            pos[0] = *(f32 *)(gBossObj + 0x418) + off[0];
            pos[1] = *(f32 *)(gBossObj + 0x41C) + off[1];
            pos[2] = *(f32 *)(gBossObj + 0x420) + off[2];
        }
        dir[0] = gGameCamera[0xA4 / 4] - pos[0];
        dir[1] = gGameCamera[0xA8 / 4] - pos[1];
        dir[2] = gGameCamera[0xAC / 4] - pos[2];
        dist = sqrtf_inline(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
        if (gClockFrameStep > 0.0 && dist > CAMMAXDISTVEL * gClockFrameStep) {
            snap = level;
        }
    } else {
        p = pos;
        pos[0] = *(f32 *)(gBossObj + 0x418) + off[0];
        pos[1] = *(f32 *)(gBossObj + 0x41C) + off[1];
        pos[2] = *(f32 *)(gBossObj + 0x420) + off[2];
        radius = *(f32 *)(*(u8 **)(gBossObj + 4) + 0x78);
    }

    if (gBossCamParams->flags & 0x20) {
        f32 min[3];
        f32 max[3];

        t = GetPlayerAvgPos(look, min, max, 1);
        if (gBossCamParams->flags & 8) {
            GetBossAvgPos(look, min, max, 1, t);
        }
        look[0] = gGameCamera[0xA4 / 4] - look[0];
        look[1] = gGameCamera[0xA8 / 4] - look[1];
        look[2] = gGameCamera[0xAC / 4] - look[2];
        if (NormalVector2D(look) < 1.0) {
            t = 0.0f;
        }
    } else {
        t = GetActualAvgVec(look, &gGameCamera[0xA4 / 4], gBossCamParams->flags & 8);
    }

    if (t == 0.0) {
        yaw = gGameCamera[0xEC / 4];
    } else {
        f32 fz;
        f32 dot;
        f32 score;

        if (gBossCamActive != 0) {
            dir[0] = gGameCamera[0x30 / 4] - gGameCamera[0xA4 / 4];
            dir[1] = 0.0f;
            dir[2] = gGameCamera[0x38 / 4] - gGameCamera[0xAC / 4];
            SlowNormalVector2D(dir);
            if (!(gBossCamParams->flags & 4)) {
                dot = look[0] * mtx[0x20 / 4] + look[2] * mtx[0x28 / 4];
                if (dot >= gBossCamParams->cosmaxyaw) {
                    score = dir[0] * look[0] + dir[2] * look[2];
                } else {
                    score = -1.0f;
                }
            } else {
                score = dot = -1.0f;
            }
            if (!(gBossCamParams->flags & 2)) {
                f32 fx = -1.0 * look[0];
                f32 fy = -1.0 * look[1];
                f32 fdot;
                f32 fscore;

                fz = -1.0 * look[2];
                fdot = fx * mtx[0x20 / 4] + fz * mtx[0x28 / 4];
                if (fdot >= gBossCamParams->cosmaxyaw) {
                    fscore = dir[0] * fx + dir[2] * fz;
                } else {
                    fscore = -1.0f;
                }
                if (fscore > score) {
                    look[0] = fx;
                    dot = fdot;
                    look[1] = fy;
                    look[2] = fz;
                }
            }
        } else {
            dot = look[0] * mtx[0x20 / 4] + look[2] * mtx[0x28 / 4];
        }
        if (dot < gBossCamParams->cosmaxyaw) {
            f32 a = CamAtan2(mtx[0x20 / 4], mtx[0x28 / 4]);

            if (look[2] * mtx[0x20 / 4] - look[0] * mtx[0x28 / 4] >= 0.0) {
                yaw = a - gBossCamParams->maxyaw;
            } else {
                yaw = a + gBossCamParams->maxyaw;
            }
            yaw += 3.141592654;
            wrapAngle(&yaw);
        } else {
            yaw = CamAtan2(look[0], look[2]);
            yaw += 3.141592654;
            wrapAngle(&yaw);
        }
    }

    if (gBossCamActive == 0) {
        dir[0] = gGameCamera[0xA4 / 4] - *(f32 *)(gMBCurWindow + 0x94);
        dir[1] = gGameCamera[0xA8 / 4] - *(f32 *)(gMBCurWindow + 0x98);
        dir[2] = gGameCamera[0xAC / 4] - *(f32 *)(gMBCurWindow + 0x9C);
        dist = sqrtf_inline(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
        gGameCamera[0x100 / 4] = 0.0f;
    } else {
        f32 farDist;
        u32 flags;
        f32 d;

        flags = gBossCamParams->flags & ~0x300;
        farDist = gBossCamParams->maxdist;
        gGameCamera[0x100 / 4] = CamMinDist(p, gGameCamera, radius);
        if (good_wiz_state != 0) {
            farDist *= 2.0;
        }
        d = gGameCamera[0x100 / 4];
        dist = gGameCamera[0xF4 / 4];
        if (d < 0.0f) {
            flags |= 0x200;
            dist += 10.0;
        } else if (d < 2.0 && dist < farDist) {
            flags |= 0x200;
            dist += 2.0 * (2.5 - d);
        } else if (d < 2.25 && dist < farDist && (gBossCamParams->flags & 0x200)) {
            flags |= 0x200;
            dist += 2.0 * (2.5 - d);
        } else if (d > 4.0) {
            flags |= 0x100;
            dist -= d - 2.5;
        } else if (d > 2.5 && (gBossCamParams->flags & 0x100)) {
            flags |= 0x100;
            dist -= d - 2.5;
        }
        gBossCamParams->flags = flags;
        dist = (dist < gBossCamParams->mindist) ? gBossCamParams->mindist
               : (dist > 2.0 * farDist) ? 2.0 * farDist : dist;
    }

    range = gBossCamParams->maxdist - gBossCamParams->mindist;
    diff = gGameCamera[0xF4 / 4] - dist;
    if (range > 0.01) {
        gGameCamera[0xFC / 4] = (gGameCamera[0xF4 / 4] - gBossCamParams->mindist) / range;
    } else {
        gGameCamera[0xFC / 4] = 1.0f;
    }
    gGameCamera[0xFC / 4] = (gGameCamera[0xFC / 4] < 0.0) ? 0.0
                             : (gGameCamera[0xFC / 4] > 1.0) ? 1.0 : gGameCamera[0xFC / 4];
    if (fabsf_inline(diff) < 10.0) {
        pitch = gGameCamera[0xFC / 4] * (gBossCamParams->maxpitch - gBossCamParams->minpitch) +
                gBossCamParams->minpitch;
        pitch = -pitch;
    } else {
        pitch = gGameCamera[0x104 / 4];
    }

    if (gBossCamActive == 0) {
        SnapCam(pos);
    } else if (snap != 0) {
        BossCamLimitAttn(pos);
        dir[0] = gGameCamera[0xA4 / 4] - gGameCamera[0x30 / 4];
        dir[1] = gGameCamera[0xA8 / 4] - gGameCamera[0x34 / 4];
        dir[2] = gGameCamera[0xAC / 4] - gGameCamera[0x38 / 4];
        dist = sqrtf_inline(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
        GetYawPitch(dir, &yaw, &pitch);
        gGameCamera[0xEC / 4] = yaw;
        gGameCamera[0x104 / 4] = pitch;
        if (dist > gGameCamera[0xF4 / 4] || snap >= 2) {
            gGameCamera[0xF4 / 4] = dist;
        }
        if ((gControllerButtons & 1) && (gControllerButtons & 0x10)) {
            dbgTextPrintfCell(0xFFFF00, 1, 0x21, "BCAM DY:%.2f DD:%.2f DP:%.2f", 0.31830988614222805 * (180.0 * yaw), dist,
                        0.31830988614222805 * (180.0 * pitch));
        }
    } else {
        BossCamLimitAttn(pos);
        CamTurn(yaw, dist, pitch);
    }
}
#pragma optimize_for_size reset
#pragma pop

#pragma push
static inline f32 MinPlayerDist_8001D750(f32 *cam) {
    f32 pt[3];
    f32 minDist;
    f32 d;
    s32 i;

    minDist = 1e20f;
    for (i = 0; i < 4; i++) {
        if (gPlayers[i].state == 1) {
            pt[0] = gPlayers[i].pos[0] + gPlayers[i].offset[0];
            pt[1] = gPlayers[i].pos[1] + gPlayers[i].offset[1];
            pt[2] = gPlayers[i].pos[2] + gPlayers[i].offset[2];
            d = CamDist(gPlayerViewPos, pt, cam, gPlayers[i].radius);
            if (d < minDist) {
                minDist = d;
            }
        }
    }
    return minDist;
}


static inline void CamFollow_8001D750(f32 *pos, f32 yaw, f32 dist, f32 pitch) {
    gGameCamera[0xA4 / 4] = pos[0];
    gGameCamera[0xA8 / 4] = pos[1];
    gGameCamera[0xAC / 4] = pos[2];
    gGameCamera[0xB0 / 4] = pos[0];
    gGameCamera[0xB4 / 4] = pos[1];
    gGameCamera[0xB8 / 4] = pos[2];
    gGameCamera[0xEC / 4] = CamSpringAngle(&gGameCamera[0xF0 / 4], gGameCamera[0xEC / 4], yaw,
                                                     CAMMAXYAWVEL, CAMYAWACCEL);
    gGameCamera[0xF4 / 4] = LimitCamVal2(&gGameCamera[0xF8 / 4], 0, gGameCamera[0xF4 / 4], dist,
                                         0.25 * -CAMMAXDISTVEL, CAMMAXDISTVEL, CAMDISTACCEL, 0.1f);
    gGameCamera[0x104 / 4] = CamSpringAngle(&gGameCamera[0x108 / 4], gGameCamera[0x104 / 4], pitch,
                                                      CAMMAXPITCHVEL, CAMPITCHACCEL);
    CamDebug(yaw, dist, pitch);
}


#pragma optimize_for_size on
void BossCamPlayerCalc(void) {
    f32 pos[3];
    u8 unused[4];
    f32 *p;
    f32 yaw;
    f32 farDist;
    f32 pitch;
    f32 target;
    f32 diff;
    u32 flags;
    f32 dist;
    f32 d;

    boss_target_added = 0;
    farDist = 1.5 * gBossCamParams->maxpdist;
    gGameCamera[0xDC / 4] = farDist;
    if (newcam != 0) {
        gGameCamera[0xDC / 4] *= BOSS_DIST_FACTOR;
    }
    GetPlayerAvgPos(pos, 0, 0, 2);
    p = (level_intro_state != 0) ? gStartTransmitter : GetTransmitter(pos);
    if (p != NULL) {
        f32 ang = p[0x18 / 4];
        ang -= 3.141592654;
        yaw = (ang > 3.141592654) ? ang - 6.283185308 : (ang <= -3.141592654) ? 6.283185308 + ang : ang;
    } else {
        yaw = 0.0f;
    }
    if (p != NULL) {
        pitch = -p[0x14 / 4];
    } else {
        pitch = 0.0f;
    }

    flags = gBossCamParams->flags & ~0x300;
    gGameCamera[0x100 / 4] = MinPlayerDist_8001D750(gGameCamera);
    d = gGameCamera[0x100 / 4];
    dist = gGameCamera[0xF4 / 4];
    if (d < 0.0f) {
        flags |= 0x200;
        dist += 10.0;
    } else if (d < 2.0 && dist < farDist) {
        flags |= 0x200;
        dist += 2.0 * (2.5 - d);
    } else if (d < 2.25 && dist < farDist && (gBossCamParams->flags & 0x200)) {
        flags |= 0x200;
        dist += 2.0 * (2.5 - d);
    } else if (d > 2.5) {
        flags |= 0x100;
        dist -= 2.0 * (d - 2.5);
    } else if (d > 2.25 && (gBossCamParams->flags & 0x100)) {
        flags |= 0x100;
        dist -= 2.0 * (d - 2.25);
    }
    gBossCamParams->flags = flags;
    target = (dist < gBossCamParams->minpdist) ? gBossCamParams->minpdist
             : (dist > 2.0 * farDist) ? 2.0 * farDist : dist;
    diff = target - gGameCamera[0xF4 / 4];
    if (level_intro_state != 0 && fabsf_inline(diff) < 5.0) {
        level_intro_state = 0;
    }

    if (gBossCamActive == 0) {
        SnapCam(pos);
    } else {
        CamFollow_8001D750(pos, yaw, target, pitch);
    }
}
#pragma optimize_for_size reset
#pragma pop

#pragma push
static inline f32 CamSpring(f32 *vel, f32 cur, f32 target, f32 max, f32 rate) {
    return LimitCamVal2(vel, 0, cur, target, -max, max, rate, 0.0f);
}
#pragma optimize_for_size on
void BossCamLimitAttn(f32 *pos) {
    char buf[0x24];
    f32 d[3];
    f32 dist;
    f32 zero;
    s32 i;
    s32 len;

    d[0] = pos[0] - gGameCamera[0xB0 / 4];
    d[1] = pos[1] - gGameCamera[0xB4 / 4];
    d[2] = pos[2] - gGameCamera[0xB8 / 4];
    dist = NormalVector(d);
    if (dist <= 0.001) {
        zero = 0.0f;
        gGameCamera[0xD4 / 4] = zero;
        gGameCamera[0xD8 / 4] = zero;
        gGameCamera[0xBC / 4] = zero;
        gGameCamera[0xC0 / 4] = zero;
        gGameCamera[0xC4 / 4] = zero;
        gGameCamera[0xC8 / 4] = zero;
        gGameCamera[0xCC / 4] = zero;
        gGameCamera[0xD0 / 4] = zero;
        gGameCamera[0xA4 / 4] = pos[0];
        gGameCamera[0xA8 / 4] = pos[1];
        gGameCamera[0xAC / 4] = pos[2];
        gGameCamera[0xB0 / 4] = pos[0];
        gGameCamera[0xB4 / 4] = pos[1];
        gGameCamera[0xB8 / 4] = pos[2];
    } else if (gGameCamera[0xD4 / 4] <= 0.0) {
        gGameCamera[0xD4 / 4] = CamSpring(&gGameCamera[0xD8 / 4], gGameCamera[0xD4 / 4], dist,
                                                    CAMMAXDISTVEL, CAMDISTACCEL);
        gGameCamera[0xBC / 4] = d[0];
        gGameCamera[0xC0 / 4] = d[1];
        gGameCamera[0xC4 / 4] = d[2];
        zero = 0.0f;
        gGameCamera[0xC8 / 4] = zero;
        gGameCamera[0xCC / 4] = zero;
        gGameCamera[0xD0 / 4] = zero;
        gGameCamera[0xA4 / 4] = gGameCamera[0xBC / 4] * gGameCamera[0xD4 / 4] + gGameCamera[0xB0 / 4];
        gGameCamera[0xA8 / 4] = gGameCamera[0xC0 / 4] * gGameCamera[0xD4 / 4] + gGameCamera[0xB4 / 4];
        gGameCamera[0xAC / 4] = gGameCamera[0xC4 / 4] * gGameCamera[0xD4 / 4] + gGameCamera[0xB8 / 4];
    } else {
        if (d[0] * gGameCamera[0xBC / 4] + d[1] * gGameCamera[0xC0 / 4] + d[2] * gGameCamera[0xC4 / 4] < 0.965) {
            gGameCamera[0xD4 / 4] = 0.0f;
            gGameCamera[0xB0 / 4] = gGameCamera[0xA4 / 4];
            gGameCamera[0xB4 / 4] = gGameCamera[0xA8 / 4];
            gGameCamera[0xB8 / 4] = gGameCamera[0xAC / 4];
        } else {
            gGameCamera[0xD4 / 4] = CamSpring(&gGameCamera[0xD8 / 4], gGameCamera[0xD4 / 4], dist,
                                                        CAMMAXDISTVEL, CAMDISTACCEL);
        }
        for (i = 0; i < 3; i++) {
            ((NewCamView *)gGameCamera)->attn_vel_dir[i] = CamSpring(
                &((NewCamView *)gGameCamera)->attn_vel_dir_vel[i], ((NewCamView *)gGameCamera)->attn_vel_dir[i], d[i],
                CAMMAXDIRVEL, CAMDIRACCEL);
        }
        gGameCamera[0xA4 / 4] = gGameCamera[0xBC / 4] * gGameCamera[0xD4 / 4] + gGameCamera[0xB0 / 4];
        gGameCamera[0xA8 / 4] = gGameCamera[0xC0 / 4] * gGameCamera[0xD4 / 4] + gGameCamera[0xB4 / 4];
        gGameCamera[0xAC / 4] = gGameCamera[0xC4 / 4] * gGameCamera[0xD4 / 4] + gGameCamera[0xB8 / 4];
    }
    if (gControllerButtons & 0x10) {
        sprintf(buf, " ATN:%.2Lf %.2Lf %.2Lf", pos[0], pos[1], pos[2]);
        len = strlen(buf) + 2;
        if (gControllerButtons & 1) {
            dbgTextPrintfCell(0xFFFF00, 0x3F - len, 0x22, " REF:%.2f %.2f %.2f",
                        gGameCamera[0xB0 / 4], gGameCamera[0xB4 / 4], gGameCamera[0xB8 / 4]);
            dbgTextPrintfCell(0xFFFF00, 0x3F - len, 0x23, buf);
        }
    }
}
#pragma pop

#pragma push
void BossCameraStart(void) {
    bosscam_data *p;
    f32 *q;

    gBossCamParams = *(bosscam_data **)(gCurLevel + 0x6C);
    if (gBossCamParams != NULL) {
        gBossCamParams->cosmaxyaw = cos(gBossCamParams->maxyaw);
        p = gBossCamParams;
        q = &p->maxpdist;
        if (0.0f == *q) {
            *q = p->maxdist;
        }
        if (gBossCamParams->maxattn[1] >= 999998.0) {
            gBossCamParams->maxattn[0] = gBossCamParams->minattn[0];
            gBossCamParams->maxattn[1] = gBossCamParams->minattn[1];
            gBossCamParams->maxattn[2] = gBossCamParams->minattn[2];
        }
        gGameCamera[0xDC / 4] = 1.5 * gBossCamParams->maxpdist;
        if (newcam != 0) {
            gGameCamera[0xDC / 4] *= BOSS_DIST_FACTOR;
        }
    }
    gGameCamera[0x100 / 4] = gGameCamera[0xD8 / 4] = gGameCamera[0xD4 / 4] =
        gGameCamera[0xD0 / 4] = gGameCamera[0xCC / 4] = gGameCamera[0xC8 / 4] =
        gGameCamera[0xC4 / 4] = gGameCamera[0xC0 / 4] = gGameCamera[0xBC / 4] =
        gGameCamera[0x108 / 4] = gGameCamera[0xF8 / 4] = gGameCamera[0xF0 / 4] = 0.0f;
}
#pragma pop

#pragma push
#pragma cplusplus on
#pragma optimize_for_size on
f32 GetPlayerViewDist(f32 *arg0) {
    f32 r;
    f32 d;
    f32 best;
    s32 i;
    u8 *p;
    f32 v[3];
    f32 pos[3];

    best = 1.0e20f;
    for (i = 0; i < 4; i++) {
        p = (u8 *)&gPlayers[i];
        if (*(s32 *)(p + 0xE8) == 1) {
            v[0] = *(f32 *)(p + 0x54) + *(f32 *)(p + 0x888);
            v[1] = *(f32 *)(p + 0x58) + *(f32 *)(p + 0x88C);
            v[2] = *(f32 *)(p + 0x5C) + *(f32 *)(p + 0x890);
            r = *(f32 *)(p + 0x854);
            MulBodyVecMat4(v, gPlayerViewPos, arg0);
            d = PointViewDist(gPlayerViewPos, r);
            if (d < best) {
                best = d;
            }
        }
    }
    return best;
}
#pragma optimize_for_size reset
#pragma pop

static inline void scaleVec(f32* v, f64 s) {
    v[0] *= s;
    v[1] *= s;
    v[2] *= s;
}
#pragma optimize_for_size on
void GetBossAvgPos(f32* out, f32* minIn, f32* maxIn, s32 mode, f32 t) {
    f32* target = (f32*)(gBossObj + 0x4C);
    f32 lo[3];
    f32 hi[3];
    s32 i;

    if (t <= 0.0) {
        out[0] = target[0];
        out[1] = target[1];
        out[2] = target[2];
        return;
    }
    if (mode == 0) {
        f32 inv;
        t += 1.0;
        inv = 1.0 / t;
        scaleVec(out, (t - 1.0) * inv);
        out[0] += target[0] * inv;
        out[1] += target[1] * inv;
        out[2] += target[2] * inv;
        return;
    }
    if (maxIn != NULL) {
        hi[0] = maxIn[0];
        hi[1] = maxIn[1];
        hi[2] = maxIn[2];
    } else {
        hi[0] = (-1.0e20f);
        hi[1] = (-1.0e20f);
        hi[2] = (-1.0e20f);
    }
    if (minIn != NULL) {
        lo[0] = minIn[0];
        lo[1] = minIn[1];
        lo[2] = minIn[2];
    } else {
        lo[0] = 1.0e20f;
        lo[1] = 1.0e20f;
        lo[2] = 1.0e20f;
    }
    for (i = 0; i < 3; i++) {
        lo[i] = lo[i] < target[i] ? lo[i] : target[i];
        hi[i] = hi[i] > target[i] ? hi[i] : target[i];
        out[i] = 0.5 * (lo[i] + hi[i]);
    }
}
#pragma optimize_for_size reset

#pragma push
#pragma optimize_for_size on
/* GUESS - hypothetical helper. The original source of this part is unknown; this
 * form is reconstructed from two kinds of evidence in the target code:
 *  - the frame of GetActualAvgVec holds 12 unused float words, which is what two
 *    inline expansions with a promoted local f32[3] leave behind;
 *  - MWCC only reproduces the register allocation (yaw1 in f27, yaw2 in f26,
 *    x2/z2 in f24/f25, "fmr f1; fmr f2" before the second atan2) when x reaches
 *    atan2 through a local copy while z does not, y and z each have one more
 *    discarded use, and both yaws have a discarded use after their call.
 * Discarded comparisons survive until after register allocation (the release
 * assert pattern also seen in sndfx.c), so they are written that way here. */
static inline f32 VecYaw(f32 x, f32 y, f32 z) {
    f32 v[3];

    v[0] = x;
    v[1] = y;
    v[2] = z;
    (void)(y == 0.0f);
    (void)(z == 0.0f);
    return atan2(v[0], z);
}

f32 GetActualAvgVec(f32 *out, f32 *pos, s32 flag)
{
  f32 d[3];
  f32 total;
  f32 best1;
  f32 x1;
  f32 y1;
  f32 z1;
  f32 best2;
  f32 x2;
  f32 y2;
  f32 z2;
  f32 dist;
  f32 angle;
  f32 a1;
  f32 a2;
  s32 i;
  s32 count;
  u8 *pl;
  total = 0.0f;
  best1 = 0.0f;
  best2 = 0.0f;
  count = 0;
  for (i = -1; i < 4; i++)
  {
    if (i < 0)
    {
      if (flag == 0)
      {
        continue;
      }
      d[0] = pos[0] - (*((f32 *) (gBossObj + 0x4C)));
      d[1] = pos[1] - (*((f32 *) (gBossObj + 0x50)));
      d[2] = pos[2] - (*((f32 *) (gBossObj + 0x54)));
    }
    else
    {
      pl = (u8 *)&gPlayers[i];
      if ((*((s32 *) (pl + 0xE8))) != 1)
      {
        continue;
      }
      if ((*((s16 *) (pl + 0x964))) & 0x20)
      {
        d[0] = pos[0] - (*((f32 *) (pl + 0xDC)));
        d[1] = pos[1] - (*((f32 *) (pl + 0xE0)));
        d[2] = pos[2] - (*((f32 *) (pl + 0xE4)));
      }
      else
      {
        d[0] = pos[0] - (*((f32 *) (pl + 0x44)));
        d[1] = pos[1] - (*((f32 *) (pl + 0x48)));
        d[2] = pos[2] - (*((f32 *) (pl + 0x4C)));
      }
    }
    dist = NormalVector2D(d);
    if (dist > best1)
    {
      if (best1 > (3.141592654 * 0.0))
      {
        x2 = x1;
        y2 = y1;
        z2 = z1;
        best2 = best1;
      }
      best1 = dist;
      x1 = d[0];
      y1 = d[1];
      count++;
      z1 = d[2];
    }
    else
      if (dist > best2)
    {
      best2 = dist;
      x2 = d[0];
      y2 = d[1];
      count++;
      z2 = d[2];
    }
    total += 1.0;
  }

  if (count == 0)
  {
    total = 0.0f;
  }
  else
  {
    if (count == 1)
    {
      a1 = atan2(x1, z1);
      angle = a1;
      if ((gControllerButtons & 1) != 0)
      {
        dbgTextPrintfCell(0xFFFF00, 1, 0x22, "YAW1: %.2f VEC1: %.2f %.2f %.2f ", 0.31830988614222805 * (180.0 * angle), x1, y1, z1);
      }
    }
    else
    {
      a1 = VecYaw(x1, y1, z1);
      (void)(a1 == a1);
      a2 = VecYaw(x2, y2, z2);
      (void)(a2 == a2);
      angle = 0.5 * (a1 + a2);
      angle = (angle > 3.141592654) ? (angle - 6.283185308) : ((angle <= (-3.141592654)) ? (6.283185308 + angle) : (angle));
      if (__fabs(((angle - a1) > 3.141592654) ? ((angle - a1) - 6.283185308) : (((angle - a1) <= (-3.141592654)) ? (6.283185308 + (angle - a1)) : (angle - a1))) > 1.570796327)
      {
        angle = ((3.141592654 + angle) > 3.141592654) ? ((3.141592654 + angle) - 6.283185308) : (((3.141592654 + angle) <= (-3.141592654)) ? (6.283185308 + (3.141592654 + angle)) : (3.141592654 + angle));
      }
      if (__fabs(((a1 - a2) > 3.141592654) ? ((a1 - a2) - 6.283185308) : (((a1 - a2) <= (-3.141592654)) ? (6.283185308 + (a1 - a2)) : (a1 - a2))) > (0.005555555555555556 * (3.141592654 * BOSS_MIN_FLIP_ANGLE)))
      {
        if (__fabs(((gGameCamera[0xEC / 4] - angle) > 3.141592654) ? ((gGameCamera[0xEC / 4] - angle) - 6.283185308) : (((gGameCamera[0xEC / 4] - angle) <= (-3.141592654)) ? (6.283185308 + (gGameCamera[0xEC / 4] - angle)) : (gGameCamera[0xEC / 4] - angle))) > 1.570796327)
        {
          angle = ((3.141592654 + angle) > 3.141592654) ? ((3.141592654 + angle) - 6.283185308) : (((3.141592654 + angle) <= (-3.141592654)) ? (6.283185308 + (3.141592654 + angle)) : (3.141592654 + angle));
        }
      }
      if ((gControllerButtons & 1) != 0)
      {
        dbgTextPrintfCell(0xFFFF00, 1, 0x22, "YAW1: %.2f VEC1: %.2f %.2f %.2f ", 0.31830988614222805 * (180.0 * a1), x1, y1, z1);
        dbgTextPrintfCell(0xFFFF00, 1, 0x23, "YAW2: %.2f VEC2: %.2f %.2f %.2f ", 0.31830988614222805 * (180.0 * a2), x2, y2, z2);
      }
    }
    out[0] = -sin(angle);
    out[1] = 0.0f;
    out[2] = -cos(angle);
  }
  return total;
}
#pragma pop

void GameCameraInit(void) {
    gGameCamera = (f32 *)gGameCameraData;
    gBossCamActive = 0;
    CamReset(gGameCamera);
    gCameraWindowScaleY = 1.0f;
    gCameraWindowScaleX = 1.0f;
}

f32 LimitCamVal2(f32 *arg0, s32 wrap, f32 cur, f32 target, f32 min, f32 max, f32 rate, f32 scale) {
    f32 ad;
    f32 av;
    f32 v;
    f32 g;
    f32 half;
    f32 d;
    f32 n;

    d = target - cur;
    half = rate * gClockFrameStep;
    if (wrap) {
        d = (d > 3.141592654) ? d - 6.283185308 : (d <= -3.141592654) ? 6.283185308 + d : d;
    }
    ad = fabsf_ptr(d);
    n = (g = gClockFrameStep) * (scale * max);
    av = fabsf_inline(v = *arg0);
    if (scale > 0.0 && av < n && ad < n) {
        n = 0.0f;
    } else if (ad < g * (av + half)) {
        n = d * gClockFrameReciprocal;
    } else {
        if (av / rate >= ad / av) {
            if (v > 0.0) {
                n = v - half;
                if (n < 0.0) {
                    n = 0.0f;
                }
            } else {
                n = v + half;
                if (n > 0.0) {
                    n = 0.0f;
                }
            }
        } else if (d > 0.0) {
            n = v + half;
        } else {
            n = v - half;
        }
        n = (n < min) ? min : (n > max) ? max : n;
    }
    *arg0 = n;
    cur += n * gClockFrameStep;
    return cur;
}
