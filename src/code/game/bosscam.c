/* code/game/bosscam.c: boss / trigger / game camera control (BOSSCAM.OBJ), 0x8001BC88-0x8001EAE0. */
#include "types.h"
#include "code/game/bosscam.h"
#include "code/game/camera.h"
#include "game/worlddata.h"
#include "code/mb/ml_text.h"
#include "code/mb/ml_error.h"
#include "code/mb/ml_fmath.h"
#include "code/game/main.h"
#include "code/mb/mb_camera.h"
#include "code/mb/mb_window.h"
#include "code/mb/mb_blit.h"
#include "code/game/newcam.h"
#ifdef PLATFORM_PC
#include "../../../port/host/party.h"
#endif
#include "code/game/gauntworld.h"
#include "code/game/items.h"
#include "code/game/sfx.h"
#include "code/game/clock.h"
#include "code/game/controls.h"
#include "code/game/player.h"
#include "code/game/boss.h"
#include "code/game/auxscreen.h"
#include "code/game/gamemain.h"
#include "code/game/gamedefs.h"
#include "code/mb/vsprintf.h"
#include "game/libc.h"

typedef struct {
    f32 m[4][4];
} CameraMatrix;



static CameraMatrix trig_cam_mat;
static f32 piv_xpt[3];
u8 BossCamera[0x1B4];
u8 GameCam[0x60];


/* camera tuning (.sdata 0x80343B80..0x80343BB0). All names are Xbox BOSSCAM.OBJ
 * data names; Xbox also has CAMMAXPOSVEL/CAMPOSACCEL between CAMDISTACCEL and
 * CAMMAXDIRVEL, which GC does not. */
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
f32 *BossCam;
bosscam_data *BossCamData;
#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif
s32 pvd_mask;
s32 pvd_minplane;
worldobj *trig_cam_wobj;
s32 trig_cam_hold;
s32 trig_cam_delay;
s32 trig_cam_wait;
s32 trig_cam_active;
s32 BOSS_CAM_TEST;
s32 GameCameraInited;
s32 BossCameraMode;

f32 GetPlayerViewDist(f32 *cammat);
void GetBossAvgPos(f32* avgpos, f32* minp, f32* maxp, s32 mode, f32 n);
f32 GetActualAvgVec(f32 *out, f32 *pos, s32 flag);
void BossCamLimitAttn(f32 *attn);
void BossCamBossCalc(void);
void BossCamPlayerCalc(void);
void BossCameraStart(void);
f32 LimitCamVal2(f32 *vel, s32 isang, f32 curval, f32 destval, f32 maxveln, f32 maxvelp, f32 accel, f32 slowstart);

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

static inline f32 PointInView(f32 *pt, f32 rad, f32 *cammat) {
    MulBodyVecMat4(pt, piv_xpt, cammat);
    return PointViewDist(piv_xpt, rad);
}

/* The pos copy plus the body of PS2/Xbox BossCamGetCurrent (dvec, dist, GetYawPitch); written as a
 * separate BossCamGetCurrent inline the object changes. */
static inline void SnapCam(f32 *pos) {
    f32 dir[3];

    BossCam[0xA4 / 4] = pos[0];
    BossCam[0xA8 / 4] = pos[1];
    BossCam[0xAC / 4] = pos[2];
    BossCam[0xB0 / 4] = pos[0];
    BossCam[0xB4 / 4] = pos[1];
    BossCam[0xB8 / 4] = pos[2];
    dir[0] = BossCam[0xA4 / 4] - MboxWinPtr->worldcammat.pos[0];
    dir[1] = BossCam[0xA8 / 4] - MboxWinPtr->worldcammat.pos[1];
    dir[2] = BossCam[0xAC / 4] - MboxWinPtr->worldcammat.pos[2];
    BossCam[0xF4 / 4] = sqrtf_inline(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    GetYawPitch(dir, &BossCam[0xEC / 4], &BossCam[0x104 / 4]);
}

static inline void CamDebug(f32 yaw, f32 dist, f32 pitch) {
    u8 unused[4];

    /* discarded: without it BossCamBossCalc and BossCamPlayerCalc, which inline this, change */
    (void)unused;
    if ((AuxLevels & 1) && (AuxLevels & 0x10)) {
        xyprintfc(0xFFFF00, 1, 0x21, "BCAM DY:%.2f DD:%.2f DP:%.2f ", 0.31830988614222805 * (180.0 * yaw), dist,
                    0.31830988614222805 * (180.0 * pitch));
    }
}

static inline f32 LimitCamVal(f32 *vel, s32 isang, f32 curval, f32 destval, f32 maxvel, f32 accel, f32 slowstart) {
    return LimitCamVal2(vel, isang, curval, destval, -maxvel, maxvel, accel, slowstart);
}

s32 TriggerCamUpdate(void) {
    f32* x;
    f32* y;
    f32* z;
    s32 i;
    sptr h;
    f32 fx;
    f32 fy;
    f32 fz;

    if (trig_cam_active == 0) {
        return 0;
    }
    if (trig_cam_wait > 0) {
        trig_cam_wait -= vb_elapsed;
        return 0;
    }
    StdCamFreeze();
    MBCameraUpdate(trig_cam_mat.m[3], (f32 *)&trig_cam_mat);
    x = &Cam[0].attn[0];
    y = &Cam[0].attn[1];
    z = &Cam[0].attn[2];
    *x = fx = trig_cam_mat.m[3][0];
    *y = fy = trig_cam_mat.m[3][1];
    *z = fz = trig_cam_mat.m[3][2];
    Cam[0].mat[3][0] = fx;
    Cam[0].mat[3][1] = fy;
    Cam[0].mat[3][2] = fz;
    h = (sptr)MBNewTempBlit(TextureWhite, 0, 0, 0x200, BORDER_HT);
    MBBlitSetColor((MBBlit *)h, 0);
    MBBlitSetZ((MBBlit *)h, 0.5f);
    h = (sptr)MBNewTempBlit(TextureWhite, 0, 0x130, 0x200, 0x50);
    MBBlitSetColor((MBBlit *)h, 0);
    MBBlitSetZ((MBBlit *)h, 0.5f);
    if (StopTime != 0) {
        for (i = 0; i < 4; i++) {
            MBBlitSetHide(SandglassBlit[i], 1);
        }
    }
    trig_cam_delay -= vb_elapsed;
    if (trig_cam_delay <= 0) {
        if (trig_cam_hold > 0) {
            trig_cam_hold -= vb_elapsed;
        } else if (trig_cam_wobj == NULL || !(trig_cam_wobj->flags & 0x08000000)) {
            if (trig_cam_active == 2) {
                EnablePlayerControls();
            }
            trig_cam_active = 0;
            if (StopTime != 0) {
                for (i = 0; i < 4; i++) {
                    MBBlitSetHide(SandglassBlit[i], 0);
                }
            }
            if (AuxLevels & 2) {
                StdCamReturn();
            } else {
                do_camera();
            }
            *x = Cam[0].attn_dest[0];
            *y = Cam[0].attn_dest[1];
            *z = Cam[0].attn_dest[2];
            CameraNewPos(10);
        }
    }
    return trig_cam_active;
}

#ifdef PLATFORM_PC
s32 pc_cutscene(void) {
    s32 SumnerActive(void);
    return game_mode == MG_PLAY && ((trig_cam_active != 0 && trig_cam_wait <= 0) || (CurWorld == 13 && SumnerActive() != 0));
}
#endif

void TriggerCameraEnd(void) {
    trig_cam_wait = 0;
    trig_cam_delay = 0;
    trig_cam_hold = 0;
    trig_cam_wobj = 0;
}

void TriggerCameraActivate(u8 *wobj, f32 *pos, f32 *pyr, s32 delay, s32 wait, s32 hold) {
    f32 lookdir[4];
    s32 n;

    if (delay >= 0) {
        if (delay != 0) {
            n = delay * 6;
        } else {
            n = 0x28;
        }
        trig_cam_delay = n;
        trig_cam_active = 2;
    } else {
        trig_cam_delay = 1000000;
        trig_cam_active = 2;
    }
    if (trig_cam_active == 2) {
        DisablePlayerControls();
    }
    trig_cam_wait = wait;
    trig_cam_hold = hold;
    trig_cam_wobj = (worldobj *)wobj;
    YawVec3(fvector, lookdir, 3.141592654 - pyr[1]);
    PitchVec3(lookdir, lookdir, pyr[0]);
    trig_cam_mat.m[3][0] = pos[0];
    trig_cam_mat.m[3][1] = pos[1];
    trig_cam_mat.m[3][2] = pos[2];
    LookInDirection(lookdir, (f32 *)&trig_cam_mat);
    vibrators_off();
}

s32 CameraLimitPlayerDpos(s32 pidx, f32 *dpos, s32 slideok) {
    s32 result;
    s32 *obj;
    f32 dy;

    obj = (s32 *)&players[pidx];
    result = 1;
    dy = dpos[1];
    if (BossCameraMode != 0) {
        if ((BossIsDead != 0 || BossIsDying != 0) &&
            (BossType == 0x29 || BossType == 0x25 || (s32)BossType == 0x24) &&
            IsGoldActive() != 0 && BOSS_CAM_TEST == 0) {
        } else {
            CamLimitPlayerDpos((u8 *)BossCam, (u8 *)obj, dpos, slideok);
            dpos[1] = dy;
        }
    } else if (newcam_mode == 2) {
#ifdef PLATFORM_PC
        if (party_leaves(pidx, dpos)) {
            return 1; /* Party Cameras: this hero goes on with a window of their own */
        }
#endif
        result = StdCamLimitPlayerDpos((struct NcPlayer *)obj, dpos, slideok);
    } else {
        result = screen_limitation(*obj, dpos);
        dpos[1] = dy;
    }
    return result;
}

/* pp is a Player; reading col_pos[1]/[2] through the type instead of pp + 0x58/0x5C
 * makes the function 2 instructions longer (tested). */
void CamLimitPlayerDpos(u8 *cam, u8 *pp, f32 *dpos, s32 slideok) {
    f32 padTop[1];
    f32 npos[4];
    f32 padMid[2];
    f32 viewpt[4];
    f32 padLow[1];
    f32 dist0, radius1, dist;
    s32 planeLR, flags;
    f32 *py;
    f32 *pz;
    f32 dy, dx, dz;
    f32 v0, v1, v2;

    Camera *ccam = (Camera *)cam;

    if (new_camera_switch != 0) {
        CalcFrustrumNormals((NcVec3 *)(((u8 *)ccam) + 0xE0), (NcVec3 *)(((u8 *)ccam) + 0xA4), (NcPlane *)(((u8 *)ccam) + 64), *(f32 *)&ccam->c_mode);
        NewCamLimitPlayerDpos((struct newcam *)cam, (struct NcPlayer *)pp, dpos, slideok);
        return;
    }
#ifdef PC_PTR8
    if (((struct newcam *)cam)->dist > ccam->value) {
#else
    if (*(f32 *)&ccam->camobj > ccam->value) {
#endif
        slideok = 0;
    }
    dist0 = 1.5 * ((Player *)pp)->col_height;
    dist0 = PointInView((f32 *)(pp + offsetof(Player, col_pos)), dist0, (f32 *)cam);

    npos[0] = ((Player *)pp)->col_pos[0] + dpos[0];
    npos[1] = *(f32 *)(pp + offsetof(Player, col_pos) + 4) + dpos[1];
    npos[2] = *(f32 *)(pp + offsetof(Player, col_pos) + 8) + dpos[2];
    radius1 = 1.5 * *(f32 *)(pp + offsetof(Player, col_height));
    dist = PointInView(npos, radius1, (f32 *)cam);
    if (!(dist < 0.0)) return;
    if (!(dist < dist0)) return;

    flags = pvd_mask;
    if (slideok == 0 || ((planeLR = flags & 0x30) != 0 && (flags & 0x300) != 0) ||
        (flags & 1) != 0) {
        dpos[0] = 0.0f;
        dpos[1] = 0.0f;
        dpos[2] = 0.0f;
    } else {
        if (flags == 0) return;
        MulBodyVecMat4((f32 *)(pp + offsetof(Player, col_pos)), viewpt, (f32 *)cam);
        py = &piv_xpt[1];
        pz = &piv_xpt[2];
        dx = piv_xpt[0] - (v0 = viewpt[0]);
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
        piv_xpt[0] = v0 + dx;
        *py = v1 + dy;
        *pz = v2 + dz;
        MulVecMat4(piv_xpt, npos, (f32 *)cam);
        dpos[0] = npos[0] - *(f32 *)(pp + offsetof(Player, col_pos));
        dpos[1] = npos[1] - *(f32 *)(pp + offsetof(Player, col_pos) + 4);
        dpos[2] = npos[2] - *(f32 *)(pp + offsetof(Player, col_pos) + 8);
    }
}

static inline void CheckPlane(f32 dist, s32 bit, f32 *best, s32 *side, s32 *mask) {
    if (dist < *best) {
        *best = dist;
        *side = bit;
        if (dist < 0.0) {
            *mask |= bit;
        }
    }
}

f32 PointViewDist(f32 *pt, f32 rad) {
    s32 mask = 0;
    s32 side = 0;
    f32 z = pt[2];
    f32 best = 1.0e20f;
    f32 dist, x, y, hplane, vplane;

    dist = z - MboxWinPtr->frontclip - rad;
    CheckPlane(dist, 1, &best, &side, &mask);
    hplane = z * MboxWinPtr->hvam;
    vplane = z * MboxWinPtr->vvam;
    x = pt[0];
    dist = MboxWinPtr->hcos * (x + hplane) - rad;
    CheckPlane(dist, 0x10, &best, &side, &mask);
    dist = MboxWinPtr->hcos * (hplane - x) - rad;
    CheckPlane(dist, 0x20, &best, &side, &mask);
    y = pt[1];
    dist = MboxWinPtr->vcos * (y + vplane) - rad;
    CheckPlane(dist, 0x200, &best, &side, &mask);
    dist = MboxWinPtr->vcos * (vplane - y) - rad;
    CheckPlane(dist, 0x100, &best, &side, &mask);
    pvd_minplane = side;
    pvd_mask = mask;
    return best;
}

void GameCameraInit(void) {
    GameCameraInited = 0;
    memset(GameCam, 0, 0x60);
}

s32 BossCameraUpdate(void) {
    f32 pitch;
    f32 yaw;
    f32 dist;
    f32 d[3];
    f32 pos[3];
    f32 *p;

    if (start_of_stage == 0) {
        cam_wait = 0;
    }
    WindowScaleH = 0.0f;
    if (BossCameraMode == 0) {
        BossCameraStart();
    }
    if (game_mode == 0x4013 || game_mode == 0x400D || game_mode == 0x4017) {
        if (BossCameraMode == 0) {
            BossCameraMode = 1;
        }
    } else {
        if (BossCamData == NULL) {
            return 0;
        }
        if (BossCameraMode == 0) {
            if (BossCritInst == NULL) {
                FatalErrorC("BossCamStartCalc called with no boss", 0x800000);
            }
            p = (f32 *)StartTransmitter;
            start_of_stage = 1;
            GetPlayerAvgPos(pos, 0, 0, 1);
            d[0] = pos[0] - p[1];
            d[1] = pos[1] - p[2];
            d[2] = pos[2] - p[3];
            dist = sqrtf_inline(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
            GetYawPitch(d, &yaw, &pitch);
            BossCam[0xA4 / 4] = pos[0];
            BossCam[0xA8 / 4] = pos[1];
            BossCam[0xAC / 4] = pos[2];
            BossCam[0xB0 / 4] = pos[0];
            BossCam[0xB4 / 4] = pos[1];
            BossCam[0xB8 / 4] = pos[2];
            BossCam[0xEC / 4] = yaw;
            BossCam[0x104 / 4] = pitch;
            BossCam[0xF4 / 4] = dist;
        } else if (level_data->bosscam != NULL) {
            if (BossActive == 0) {
                BossCamPlayerCalc();
            } else {
                BossCamBossCalc();
            }
        }
    }
    wrapAngle(&BossCam[0xEC / 4]);
    wrapAngle(&BossCam[0x104 / 4]);
    YawVec3(fvector, &BossCam[0xE0 / 4], -BossCam[0xEC / 4]);
    PitchVec3(&BossCam[0xE0 / 4], &BossCam[0xE0 / 4], -BossCam[0x104 / 4]);
    DoShake(&BossCam[0x30 / 4], &BossCam[0xA4 / 4]);
    BossCam[0x30 / 4] = BossCam[0xE0 / 4] * -BossCam[0xF4 / 4] + BossCam[0xA4 / 4];
    BossCam[0x34 / 4] = BossCam[0xE4 / 4] * -BossCam[0xF4 / 4] + BossCam[0xA8 / 4];
    BossCam[0x38 / 4] = BossCam[0xE8 / 4] * -BossCam[0xF4 / 4] + BossCam[0xAC / 4];
    LookInDirection(&BossCam[0xE0 / 4], BossCam);
    cam_no = 0;
    Cam[0].attn[0] = BossCam[0xA4 / 4];
    Cam[0].attn[1] = BossCam[0xA8 / 4];
    Cam[0].attn[2] = BossCam[0xAC / 4];
    Cam[0].wpos[0] = BossCam[0x30 / 4];
    Cam[0].wpos[1] = BossCam[0x34 / 4];
    Cam[0].wpos[2] = BossCam[0x38 / 4];
    ExtractYPR(BossCam, Cam[0].pyr);
    Cam[0].pyr[1] += 3.141592654;
    wrapAngle(&Cam[0].pyr[1]);
    MBCameraUpdate(&BossCam[0x30 / 4], BossCam);
    BossCameraMode = 1;
    if ((AuxLevels & 1) && (AuxLevels & 0x10)) {
        xyprintfc(0xFFFF00, 1, 0x20, "BCAM Y:%.0f P:%.0f D:%.2f(%.2f)  ATN:%.1f %.1f %.1f  ",
                    0.31830988614222805 * (180.0 * BossCam[0xEC / 4]),
                    0.31830988614222805 * (180.0 * BossCam[0x104 / 4]),
                    BossCam[0xF4 / 4], BossCam[0x100 / 4], BossCam[0xA4 / 4],
                    BossCam[0xA8 / 4], BossCam[0xAC / 4]);
    }
    return 1;
}

static inline f32 CamAtan2(f32 y, f32 x) {
    return atan2(y, x);
}


static inline f32 GetBossCamViewDist(f32 *cammat, f32 *bossattn, f32 bossrad) {
    f32 mindist;
    f32 d;

    mindist = GetPlayerViewDist(cammat);
    d = PointInView(bossattn, bossrad, cammat);
    if (d < mindist) {
        mindist = d;
    }
    return mindist;
}

static inline void BossCamLimit(f32 yaw, f32 dist, f32 pitch) {
    BossCam[0xEC / 4] = LimitCamVal(&BossCam[0xF0 / 4], 1, BossCam[0xEC / 4], yaw,
                                            CAMMAXYAWVEL, CAMYAWACCEL, 0.1f);
    BossCam[0xF4 / 4] = LimitCamVal2(&BossCam[0xF8 / 4], 0, BossCam[0xF4 / 4], dist,
                                         0.25 * -CAMMAXDISTVEL, CAMMAXDISTVEL, CAMDISTACCEL, 0.1f);
    BossCam[0x104 / 4] = LimitCamVal(&BossCam[0x108 / 4], 1, BossCam[0x104 / 4], pitch,
                                             CAMMAXPITCHVEL, CAMPITCHACCEL, 0.1f);
    CamDebug(yaw, dist, pitch);
}

void BossCamBossCalc(void) {
    f32 flip[4]; /* look reversed */
    f32 yaw;
    u8 unused[8];
    f32 pitch;
    f32 look[3];
    u8 unused2[8];
    f32 dir[4];
    f32 pos[3];
    f32 off[3];
    u8 unused3[4];
    f32 *p;
    s32 snap;
    f32 *bossmat;
    s32 level;
    f32 bossrad;
    f32 t;
    f32 dist;
    f32 range;
    f32 diff;
    s32 i;

    start_of_stage = 0;
    snap = 0;
    bossmat = BossCritInst->initmat[0];
    BossCam[0xDC / 4] = BossCamData->maxdist;
    if (new_camera_switch != 0) {
        BossCam[0xDC / 4] *= BOSS_DIST_FACTOR;
    }
    for (i = 0; i < 3; i++) {
        off[i] = BossCam[0xFC / 4] * (BossCamData->maxattn[i] - BossCamData->minattn[i]) +
                 BossCamData->minattn[i];
    }
    if (BossCameraMode != 0) {
        level = 1;
        if (GoodWizard != 0 && gGoodWiz.node != NULL) {
            p = gGoodWiz.attn_pos;
            level = 2;
            bossrad = 4.0f;
            pos[0] = p[0] + BossCamData->wizattn[0];
            pos[1] = p[1] + BossCamData->wizattn[1];
            pos[2] = p[2] + BossCamData->wizattn[2];
        } else if (BossKeySfx >= 0 && Effects[BossKeySfx].node != NULL) {
            p = (f32 *)((u8 *)Effects[BossKeySfx].node + 0x30);
            level = 2;
            bossrad = 5.0f;
            pos[0] = p[0] + BossCamData->keyattn[0];
            pos[1] = p[1] + BossCamData->keyattn[1];
            pos[2] = p[2] + BossCamData->keyattn[2];
        } else if (GoodWizard != 0 || BossIsDying != 0) {
            p = pos;
            bossrad = 5.0f;
            pos[0] = BossCam[0xA4 / 4];
            pos[1] = BossCam[0xA8 / 4];
            pos[2] = BossCam[0xAC / 4];
        } else if (BossCritInst != NULL && BossCritInst->hdr != NULL) {
            f32 *src;
            f32 tmin[3];
            f32 tmax[3];

            if (BossCamData->flags & 0x10) {
                GetBossAvgPos(look, tmin, tmax, 1, GetPlayerAvgPos(look, tmin, tmax, 1));
                src = look;
            } else if (BossCamData->flags & 1) {
                src = BossCritInst->attn_pos;
            } else {
                src = BossCritInst->initpos;
            }
            p = BossCritInst->attn_pos;
            pos[0] = src[0] + off[0];
            pos[1] = src[1] + off[1];
            pos[2] = src[2] + off[2];
            bossrad = BossCritInst->hdr->hht;
        } else {
            p = pos;
            bossrad = 5.0f;
            pos[0] = BossCritInst->initpos[0] + off[0];
            pos[1] = BossCritInst->initpos[1] + off[1];
            pos[2] = BossCritInst->initpos[2] + off[2];
        }
        dir[0] = BossCam[0xA4 / 4] - pos[0];
        dir[1] = BossCam[0xA8 / 4] - pos[1];
        dir[2] = BossCam[0xAC / 4] - pos[2];
        dist = sqrtf_inline(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
        if (SPF > 0.0 && dist > CAMMAXDISTVEL * SPF) {
            snap = level;
        }
    } else {
        p = pos;
        pos[0] = BossCritInst->initpos[0] + off[0];
        pos[1] = BossCritInst->initpos[1] + off[1];
        pos[2] = BossCritInst->initpos[2] + off[2];
        bossrad = BossCritInst->hdr->hht;
    }

    if (BossCamData->flags & 0x20) {
        f32 tmin[3];
        f32 tmax[3];

        t = GetPlayerAvgPos(look, tmin, tmax, 1);
        if (BossCamData->flags & 8) {
            GetBossAvgPos(look, tmin, tmax, 1, t);
        }
        look[0] = BossCam[0xA4 / 4] - look[0];
        look[1] = BossCam[0xA8 / 4] - look[1];
        look[2] = BossCam[0xAC / 4] - look[2];
        if (NormalVector2D(look) < 1.0) {
            t = 0.0f;
        }
    } else {
        t = GetActualAvgVec(look, &BossCam[0xA4 / 4], BossCamData->flags & 8);
    }

    if (t == 0.0) {
        yaw = BossCam[0xEC / 4];
    } else {
        f32 dot;
        f32 score;

        if (BossCameraMode != 0) {
            dir[0] = BossCam[0x30 / 4] - BossCam[0xA4 / 4];
            dir[1] = 0.0f;
            dir[2] = BossCam[0x38 / 4] - BossCam[0xAC / 4];
            SlowNormalVector2D(dir);
            if (!(BossCamData->flags & 4)) {
                dot = look[0] * bossmat[0x20 / 4] + look[2] * bossmat[0x28 / 4];
                if (dot >= BossCamData->cosmaxyaw) {
                    score = dir[0] * look[0] + dir[2] * look[2];
                } else {
                    score = -1.0f;
                }
            } else {
                score = dot = -1.0f;
            }
            if (!(BossCamData->flags & 2)) {
                f32 fdot;
                f32 fscore;

                flip[0] = -1.0 * look[0];
                flip[1] = -1.0 * look[1];
                flip[2] = -1.0 * look[2];
                fdot = flip[0] * bossmat[0x20 / 4] + flip[2] * bossmat[0x28 / 4];
                if (fdot >= BossCamData->cosmaxyaw) {
                    fscore = dir[0] * flip[0] + dir[2] * flip[2];
                } else {
                    fscore = -1.0f;
                }
                if (fscore > score) {
                    look[0] = flip[0];
                    dot = fdot;
                    look[1] = flip[1];
                    look[2] = flip[2];
                }
            }
        } else {
            dot = look[0] * bossmat[0x20 / 4] + look[2] * bossmat[0x28 / 4];
        }
        if (dot < BossCamData->cosmaxyaw) {
            f32 a = CamAtan2(bossmat[0x20 / 4], bossmat[0x28 / 4]);

            if (look[2] * bossmat[0x20 / 4] - look[0] * bossmat[0x28 / 4] >= 0.0) {
                yaw = a - BossCamData->maxyaw;
            } else {
                yaw = a + BossCamData->maxyaw;
            }
            yaw += 3.141592654;
            wrapAngle(&yaw);
        } else {
            yaw = CamAtan2(look[0], look[2]);
            yaw += 3.141592654;
            wrapAngle(&yaw);
        }
    }

    if (BossCameraMode == 0) {
        dir[0] = BossCam[0xA4 / 4] - MboxWinPtr->worldcammat.pos[0];
        dir[1] = BossCam[0xA8 / 4] - MboxWinPtr->worldcammat.pos[1];
        dir[2] = BossCam[0xAC / 4] - MboxWinPtr->worldcammat.pos[2];
        dist = sqrtf_inline(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
        BossCam[0x100 / 4] = 0.0f;
    } else {
        f32 farDist;
        u32 flags;
        f32 d;

        flags = BossCamData->flags & ~0x300;
        farDist = BossCamData->maxdist;
        BossCam[0x100 / 4] = GetBossCamViewDist(BossCam, p, bossrad);
        if (GoodWizard != 0) {
            farDist *= 2.0;
        }
        d = BossCam[0x100 / 4];
        dist = BossCam[0xF4 / 4];
        if (d < 0.0f) {
            flags |= 0x200;
            dist += 10.0;
        } else if (d < 2.0 && dist < farDist) {
            flags |= 0x200;
            dist += 2.0 * (2.5 - d);
        } else if (d < 2.25 && dist < farDist && (BossCamData->flags & 0x200)) {
            flags |= 0x200;
            dist += 2.0 * (2.5 - d);
        } else if (d > 4.0) {
            flags |= 0x100;
            dist -= d - 2.5;
        } else if (d > 2.5 && (BossCamData->flags & 0x100)) {
            flags |= 0x100;
            dist -= d - 2.5;
        }
        BossCamData->flags = flags;
        dist = (dist < BossCamData->mindist) ? BossCamData->mindist
               : (dist > 2.0 * farDist) ? 2.0 * farDist : dist;
    }

    range = BossCamData->maxdist - BossCamData->mindist;
    diff = BossCam[0xF4 / 4] - dist;
    if (range > 0.01) {
        BossCam[0xFC / 4] = (BossCam[0xF4 / 4] - BossCamData->mindist) / range;
    } else {
        BossCam[0xFC / 4] = 1.0f;
    }
    BossCam[0xFC / 4] = (BossCam[0xFC / 4] < 0.0) ? 0.0
                             : (BossCam[0xFC / 4] > 1.0) ? 1.0 : BossCam[0xFC / 4];
    if (fabsf_inline(diff) < 10.0) {
        pitch = BossCam[0xFC / 4] * (BossCamData->maxpitch - BossCamData->minpitch) +
                BossCamData->minpitch;
        pitch = -pitch;
    } else {
        pitch = BossCam[0x104 / 4];
    }

    if (BossCameraMode == 0) {
        SnapCam(pos);
    } else if (snap != 0) {
        BossCamLimitAttn(pos);
        dir[0] = BossCam[0xA4 / 4] - BossCam[0x30 / 4];
        dir[1] = BossCam[0xA8 / 4] - BossCam[0x34 / 4];
        dir[2] = BossCam[0xAC / 4] - BossCam[0x38 / 4];
        dist = sqrtf_inline(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
        GetYawPitch(dir, &yaw, &pitch);
        BossCam[0xEC / 4] = yaw;
        BossCam[0x104 / 4] = pitch;
        if (dist > BossCam[0xF4 / 4] || snap >= 2) {
            BossCam[0xF4 / 4] = dist;
        }
        if ((AuxLevels & 1) && (AuxLevels & 0x10)) {
            xyprintfc(0xFFFF00, 1, 0x21, "BCAM DY:%.2f DD:%.2f DP:%.2f", 0.31830988614222805 * (180.0 * yaw), dist,
                        0.31830988614222805 * (180.0 * pitch));
        }
    } else {
        BossCamLimitAttn(pos);
        BossCamLimit(yaw, dist, pitch);
    }
}

static inline f32 GetPlayerViewDistCopy(f32 *cam) {
    f32 pt[3];
    f32 minDist;
    f32 d;
    s32 i;

    minDist = 1e20f;
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (players[i].state == 1) {
            pt[0] = players[i].col_pos[0] + players[i].dpos[0];
            pt[1] = players[i].col_pos[1] + players[i].dpos[1];
            pt[2] = players[i].col_pos[2] + players[i].dpos[2];
            d = PointInView(pt, players[i].col_height, cam);
            if (d < minDist) {
                minDist = d;
            }
        }
    }
    return minDist;
}


static inline void CamFollow(f32 *pos, f32 yaw, f32 dist, f32 pitch) {
    BossCam[0xA4 / 4] = pos[0];
    BossCam[0xA8 / 4] = pos[1];
    BossCam[0xAC / 4] = pos[2];
    BossCam[0xB0 / 4] = pos[0];
    BossCam[0xB4 / 4] = pos[1];
    BossCam[0xB8 / 4] = pos[2];
    BossCamLimit(yaw, dist, pitch);
}


void BossCamPlayerCalc(void) {
    f32 attn[3];
    u8 unused[4];
    f32 *p;
    f32 yaw;
    f32 maxpdist;
    f32 pitch;
    f32 target;
    f32 diff;
    u32 flags;
    f32 dist;
    f32 d;

    BossCamMode = 0;
    maxpdist = 1.5 * BossCamData->maxpdist;
    BossCam[0xDC / 4] = maxpdist;
    if (new_camera_switch != 0) {
        BossCam[0xDC / 4] *= BOSS_DIST_FACTOR;
    }
    GetPlayerAvgPos(attn, 0, 0, 2);
    p = (start_of_stage != 0) ? (f32 *)StartTransmitter : (f32 *)GetTransmitter(attn);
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

    flags = BossCamData->flags & ~0x300;
    BossCam[0x100 / 4] = GetPlayerViewDistCopy(BossCam);
    d = BossCam[0x100 / 4];
    dist = BossCam[0xF4 / 4];
    if (d < 0.0f) {
        flags |= 0x200;
        dist += 10.0;
    } else if (d < 2.0 && dist < maxpdist) {
        flags |= 0x200;
        dist += 2.0 * (2.5 - d);
    } else if (d < 2.25 && dist < maxpdist && (BossCamData->flags & 0x200)) {
        flags |= 0x200;
        dist += 2.0 * (2.5 - d);
    } else if (d > 2.5) {
        flags |= 0x100;
        dist -= 2.0 * (d - 2.5);
    } else if (d > 2.25 && (BossCamData->flags & 0x100)) {
        flags |= 0x100;
        dist -= 2.0 * (d - 2.25);
    }
    BossCamData->flags = flags;
    target = (dist < BossCamData->minpdist) ? BossCamData->minpdist
             : (dist > 2.0 * maxpdist) ? 2.0 * maxpdist : dist;
    diff = target - BossCam[0xF4 / 4];
    if (start_of_stage != 0 && fabsf_inline(diff) < 5.0) {
        start_of_stage = 0;
    }

    if (BossCameraMode == 0) {
        SnapCam(attn);
    } else {
        CamFollow(attn, yaw, target, pitch);
    }
}

void BossCamLimitAttn(f32 *attn) {
    char tbuf[0x24];
    f32 tdir[3];
    f32 tlen;
    f32 zero;
    s32 i;
    s32 len;

    tdir[0] = attn[0] - BossCam[0xB0 / 4];
    tdir[1] = attn[1] - BossCam[0xB4 / 4];
    tdir[2] = attn[2] - BossCam[0xB8 / 4];
    tlen = NormalVector(tdir);
    if (tlen <= 0.001) {
        zero = 0.0f;
        BossCam[0xD4 / 4] = zero;
        BossCam[0xD8 / 4] = zero;
        BossCam[0xBC / 4] = zero;
        BossCam[0xC0 / 4] = zero;
        BossCam[0xC4 / 4] = zero;
        BossCam[0xC8 / 4] = zero;
        BossCam[0xCC / 4] = zero;
        BossCam[0xD0 / 4] = zero;
        BossCam[0xA4 / 4] = attn[0];
        BossCam[0xA8 / 4] = attn[1];
        BossCam[0xAC / 4] = attn[2];
        BossCam[0xB0 / 4] = attn[0];
        BossCam[0xB4 / 4] = attn[1];
        BossCam[0xB8 / 4] = attn[2];
    } else if (BossCam[0xD4 / 4] <= 0.0) {
        BossCam[0xD4 / 4] = LimitCamVal(&BossCam[0xD8 / 4], 0, BossCam[0xD4 / 4], tlen,
                                                    CAMMAXDISTVEL, CAMDISTACCEL, 0.0f);
        BossCam[0xBC / 4] = tdir[0];
        BossCam[0xC0 / 4] = tdir[1];
        BossCam[0xC4 / 4] = tdir[2];
        zero = 0.0f;
        BossCam[0xC8 / 4] = zero;
        BossCam[0xCC / 4] = zero;
        BossCam[0xD0 / 4] = zero;
        BossCam[0xA4 / 4] = BossCam[0xBC / 4] * BossCam[0xD4 / 4] + BossCam[0xB0 / 4];
        BossCam[0xA8 / 4] = BossCam[0xC0 / 4] * BossCam[0xD4 / 4] + BossCam[0xB4 / 4];
        BossCam[0xAC / 4] = BossCam[0xC4 / 4] * BossCam[0xD4 / 4] + BossCam[0xB8 / 4];
    } else {
        if (tdir[0] * BossCam[0xBC / 4] + tdir[1] * BossCam[0xC0 / 4] + tdir[2] * BossCam[0xC4 / 4] < 0.965) {
            BossCam[0xD4 / 4] = 0.0f;
            BossCam[0xB0 / 4] = BossCam[0xA4 / 4];
            BossCam[0xB4 / 4] = BossCam[0xA8 / 4];
            BossCam[0xB8 / 4] = BossCam[0xAC / 4];
        } else {
            BossCam[0xD4 / 4] = LimitCamVal(&BossCam[0xD8 / 4], 0, BossCam[0xD4 / 4], tlen,
                                                        CAMMAXDISTVEL, CAMDISTACCEL, 0.0f);
        }
        for (i = 0; i < 3; i++) {
            (BossCam + i)[0xBC / 4] = LimitCamVal(
                &(BossCam + i)[0xC8 / 4], 0, (BossCam + i)[0xBC / 4], tdir[i],
                CAMMAXDIRVEL, CAMDIRACCEL, 0.0f);
        }
        BossCam[0xA4 / 4] = BossCam[0xBC / 4] * BossCam[0xD4 / 4] + BossCam[0xB0 / 4];
        BossCam[0xA8 / 4] = BossCam[0xC0 / 4] * BossCam[0xD4 / 4] + BossCam[0xB4 / 4];
        BossCam[0xAC / 4] = BossCam[0xC4 / 4] * BossCam[0xD4 / 4] + BossCam[0xB8 / 4];
    }
    if (AuxLevels & 0x10) {
        sprintf(tbuf, " ATN:%.2Lf %.2Lf %.2Lf", attn[0], attn[1], attn[2]);
        len = strlen(tbuf) + 2;
        if (AuxLevels & 1) {
            xyprintfc(0xFFFF00, 0x3F - len, 0x22, " REF:%.2f %.2f %.2f",
                        BossCam[0xB0 / 4], BossCam[0xB4 / 4], BossCam[0xB8 / 4]);
            xyprintfc(0xFFFF00, 0x3F - len, 0x23, tbuf);
        }
    }
}

void BossCameraStart(void) {
    bosscam_data *p;
    f32 *q;

    BossCamData = level_data->bosscam;
    if (BossCamData != NULL) {
        BossCamData->cosmaxyaw = cos(BossCamData->maxyaw);
        p = BossCamData;
        q = &p->maxpdist;
        if (0.0f == *q) {
            *q = p->maxdist;
        }
        if (BossCamData->maxattn[1] >= 999998.0) {
            BossCamData->maxattn[0] = BossCamData->minattn[0];
            BossCamData->maxattn[1] = BossCamData->minattn[1];
            BossCamData->maxattn[2] = BossCamData->minattn[2];
        }
        BossCam[0xDC / 4] = 1.5 * BossCamData->maxpdist;
        if (new_camera_switch != 0) {
            BossCam[0xDC / 4] *= BOSS_DIST_FACTOR;
        }
    }
    BossCam[0x100 / 4] = BossCam[0xD8 / 4] = BossCam[0xD4 / 4] =
        BossCam[0xD0 / 4] = BossCam[0xCC / 4] = BossCam[0xC8 / 4] =
        BossCam[0xC4 / 4] = BossCam[0xC0 / 4] = BossCam[0xBC / 4] =
        BossCam[0x108 / 4] = BossCam[0xF8 / 4] = BossCam[0xF0 / 4] = 0.0f;
}

f32 GetPlayerViewDist(f32 *cammat) {
    f32 npos[3];
    f32 unused;
    f32 d;
    f32 mindist;
    s32 i;
    Player *p;

    mindist = 1.0e20f;
    for (i = 0; i < MAX_PLAYERS; i++) {
        p = (Player *)((u8 *)&players[i]);
        if (p->state == 1) {
            npos[0] = p->col_pos[0] + p->dpos[0];
            npos[1] = p->col_pos[1] + p->dpos[1];
            npos[2] = p->col_pos[2] + p->dpos[2];
            d = PointInView(npos, p->col_height, cammat);
            if (d < mindist) {
                mindist = d;
            }
        }
    }
    return mindist;
}

static inline void scaleVec(f32* v, f64 s) {
    v[0] *= s;
    v[1] *= s;
    v[2] *= s;
}
void GetBossAvgPos(f32* avgpos, f32* minp, f32* maxp, s32 mode, f32 n) {
    f32* target = (f32*)((u8 *)BossCritInst + offsetof(Critter, attn_pos));
    f32 min[3];
    f32 max[3];
    s32 i;

    if (n <= 0.0) {
        avgpos[0] = target[0];
        avgpos[1] = target[1];
        avgpos[2] = target[2];
        return;
    }
    if (mode == 0) {
        f32 invn;
        n += 1.0;
        invn = 1.0 / n;
        scaleVec(avgpos, (n - 1.0) * invn);
        avgpos[0] += target[0] * invn;
        avgpos[1] += target[1] * invn;
        avgpos[2] += target[2] * invn;
        return;
    }
    if (maxp != NULL) {
        max[0] = maxp[0];
        max[1] = maxp[1];
        max[2] = maxp[2];
    } else {
        max[0] = (-1.0e20f);
        max[1] = (-1.0e20f);
        max[2] = (-1.0e20f);
    }
    if (minp != NULL) {
        min[0] = minp[0];
        min[1] = minp[1];
        min[2] = minp[2];
    } else {
        min[0] = 1.0e20f;
        min[1] = 1.0e20f;
        min[2] = 1.0e20f;
    }
    for (i = 0; i < 3; i++) {
        min[i] = min[i] < target[i] ? min[i] : target[i];
        max[i] = max[i] > target[i] ? max[i] : target[i];
        avgpos[i] = 0.5 * (min[i] + max[i]);
    }
}

/* Reconstructed helper, descriptive name: not an Xbox function (the PDB's
 * BOSSCAM.OBJ has none; Xbox GetActualAvgVec's locals are dpos[3], vec1[3],
 * vec2[3], dist1, dist2, yaw, yaw2, pn). This form is chosen because it
 * matches; the original source of this part is not known. What it has to
 * reproduce:
 *  - the frame of GetActualAvgVec holds 12 unused float words, which is what two
 *    inline expansions with a promoted local f32[3] leave behind;
 *  - MWCC only reproduces the register allocation (yaw1 in f27, yaw2 in f26,
 *    x2/z2 in f24/f25, "fmr f1; fmr f2" before the second atan2) when x reaches
 *    atan2 through a local copy while z does not, y and z each have one more
 *    discarded use, and both yaws have a discarded use after their call.
 * Discarded comparisons survive until after register allocation (the release
 * assert pattern also seen in audio.c), so they are written that way here.
 * Tested: Xbox's vec1/vec2 arrays instead of x1..z2 with plain atan2 calls
 * give a frame 24 bytes short and f30/f31 swapped; with this inline as well,
 * 32 bytes too big. */
static inline f32 VecYaw(f32 x, f32 y, f32 z) {
    f32 v[3];

    v[0] = x;
    v[1] = y;
    v[2] = z;
    /* discarded comparisons: without them GetActualAvgVec changes */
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
  for (i = -1; i < MAX_PLAYERS; i++)
  {
    if (i < 0)
    {
      if (flag == 0)
      {
        continue;
      }
      d[0] = pos[0] - (*((f32 *) ((u8 *)BossCritInst + offsetof(Critter, attn_pos))));
      d[1] = pos[1] - (*((f32 *) ((u8 *)BossCritInst + offsetof(Critter, attn_pos) + 4)));
      d[2] = pos[2] - (*((f32 *) ((u8 *)BossCritInst + offsetof(Critter, attn_pos) + 8)));
    }
    else
    {
      pl = (u8 *)&players[i];
      if ((*((s32 *) (pl + offsetof(Player, state)))) != 1)
      {
        continue;
      }
      if ((*((s16 *) (pl + offsetof(Player, hud_flags)))) & 0x20)
      {
        d[0] = pos[0] - (*((f32 *) (pl + offsetof(Player, saved_pos))));
        d[1] = pos[1] - (*((f32 *) (pl + offsetof(Player, saved_pos) + 4)));
        d[2] = pos[2] - (*((f32 *) (pl + offsetof(Player, saved_pos) + 8)));
      }
      else
      {
        d[0] = pos[0] - (*((f32 *) (pl + offsetof(Player, pos))));
        d[1] = pos[1] - (*((f32 *) (pl + offsetof(Player, pos) + 4)));
        d[2] = pos[2] - (*((f32 *) (pl + offsetof(Player, pos) + 8)));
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
      if ((AuxLevels & 1) != 0)
      {
        xyprintfc(0xFFFF00, 1, 0x22, "YAW1: %.2f VEC1: %.2f %.2f %.2f ", 0.31830988614222805 * (180.0 * angle), x1, y1, z1);
      }
    }
    else
    {
      a1 = VecYaw(x1, y1, z1);
      /* discarded self-comparisons: without them GetActualAvgVec changes */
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
        if (__fabs(((BossCam[0xEC / 4] - angle) > 3.141592654) ? ((BossCam[0xEC / 4] - angle) - 6.283185308) : (((BossCam[0xEC / 4] - angle) <= (-3.141592654)) ? (6.283185308 + (BossCam[0xEC / 4] - angle)) : (BossCam[0xEC / 4] - angle))) > 1.570796327)
        {
          angle = ((3.141592654 + angle) > 3.141592654) ? ((3.141592654 + angle) - 6.283185308) : (((3.141592654 + angle) <= (-3.141592654)) ? (6.283185308 + (3.141592654 + angle)) : (3.141592654 + angle));
        }
      }
      if ((AuxLevels & 1) != 0)
      {
        xyprintfc(0xFFFF00, 1, 0x22, "YAW1: %.2f VEC1: %.2f %.2f %.2f ", 0.31830988614222805 * (180.0 * a1), x1, y1, z1);
        xyprintfc(0xFFFF00, 1, 0x23, "YAW2: %.2f VEC2: %.2f %.2f %.2f ", 0.31830988614222805 * (180.0 * a2), x2, y2, z2);
      }
    }
    out[0] = -sin(angle);
    out[1] = 0.0f;
    out[2] = -cos(angle);
  }
  return total;
}

void BossCameraInit(void) {
    BossCam = (f32 *)BossCamera;
    BossCameraMode = 0;
    CamReset((struct newcam *)BossCam);
    WindowScaleV = 1.0f;
    WindowScaleH = 1.0f;
#ifdef PLATFORM_PC
    /* online the host can leave while a trigger's camera shows something here: it must not go on in the next level,
       where what it waits for is gone (the view stayed there and the level never started) */
    if (trig_cam_active != 0) {
        TriggerCameraEnd();
        EnablePlayerControls();
        trig_cam_active = 0;
    }
#endif
}

f32 LimitCamVal2(f32 *vel, s32 isang, f32 curval, f32 destval, f32 maxveln, f32 maxvelp, f32 accel, f32 slowstart) {
    f32 dval_abs;
    f32 v_abs;
    f32 v;
    f32 g;
    f32 dvel;
    f32 d;
    f32 n;

    d = destval - curval;
    dvel = accel * SPF;
    if (isang) {
        d = (d > 3.141592654) ? d - 6.283185308 : (d <= -3.141592654) ? 6.283185308 + d : d;
    }
    dval_abs = fabsf_ptr(d);
    n = (g = SPF) * (slowstart * maxvelp);
    v_abs = fabsf_inline(v = *vel);
    if (slowstart > 0.0 && v_abs < n && dval_abs < n) {
        n = 0.0f;
    } else if (dval_abs < g * (v_abs + dvel)) {
        n = d * FPS;
    } else {
        if (v_abs / accel >= dval_abs / v_abs) {
            if (v > 0.0) {
                n = v - dvel;
                if (n < 0.0) {
                    n = 0.0f;
                }
            } else {
                n = v + dvel;
                if (n > 0.0) {
                    n = 0.0f;
                }
            }
        } else if (d > 0.0) {
            n = v + dvel;
        } else {
            n = v - dvel;
        }
        n = (n < maxveln) ? maxveln : (n > maxvelp) ? maxvelp : n;
    }
    *vel = n;
    curval += n * SPF;
    return curval;
}
