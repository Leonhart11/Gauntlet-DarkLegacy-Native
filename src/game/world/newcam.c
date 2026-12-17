#include "common.h"
#include "game/world/newcam.h"
#include "game/world/camera.h"
#include "game/worlddata.h"
#include "game/ps2/ml_text.h"
#include "game/gamemode.h"
#include "game/ps2/ml_error.h"
#include "game/ps2/ml_fmath.h"
#include "game/mb/mb_camera.h"
#include "game/mb/mb_window.h"
#include "game/mb/mb_tree.h"
#include "game/pb/pb_window.h"
#include "game/world/gauntworld.h"
#include "game/world/items.h"
#include "game/game/clock.h"
#include "game/game/controls.h"
#include "game/game/pmotion.h"
#include "game/game/player.h"
#include "game/game/gamemain.h"
#include "game/world/worldcol.h"

/* game/world/newcam.c: Xbox NEWCAM.OBJ, .text 0x8006DC2C-0x80070A60 (23 functions).
 *
 * The play camera (StdCam -> StdCamera) and the debug camera (DebugCam ->
 * DebugCamera), both NcCamera (Xbox struct newcam). game/world/camera.c
 * (CAMERA.OBJ) is the other camera module. All 23 names are Xbox NEWCAM.OBJ
 * functions; the Xbox object has 34, and the 11 missing here (CalcLookdir,
 * LimitTranslate, CamUpdate, CamMinMaxAvgPos, CamIsPlayerValid, LimitDist,
 * StdCamAddAvgArrow, StdCamMoveAvgArrow, TransGetYawPitch, CalcDestination,
 * StdCamStartStage) have no GC symbol; several appear below as inlines.
 *
 *   StdCamLimitPlayerDpos  NewCamLimitPlayerDpos on StdCam [bosscam]
 *   NewCamLimitPlayerDpos  zeroes or slides a player's move that would leave
 *                          the view frustum; 5 if clipped, else 1 [bosscam]
 *   StdCamUpdate           one play-camera step: history rings, yaw/pitch
 *                          toward the nearest transmitter, CalcDist, view and
 *                          projection; nonzero while still moving
 *   UpdateCam              per-frame entry [main.c]: only in MG_PLAY; scripted
 *                          state 1 runs StdCamStartUpdate, a frozen StdCam
 *                          re-applies its projection once, else StdCamUpdate
 *   StdCamStartUpdate      level-start move from the current view to the
 *                          gStartTransmitter view over MAX_ZOOM_FRAMES
 *   CurTransmitterBlink    show (arg != 0) or remove the CamAvgPosArrow arrow
 *                          [items.c ShowCameras]
 *   StdCamReturn           re-applies StdCam's view and projection [bosscam]
 *   StdCamFreeze           StdCamFrozen = 1 [bosscam]
 *   CalcDist               distance that keeps all live players in the frustum
 *   CalcFrustrumNormals    the 4 frustum plane normals [CalcDist, bosscam]
 *   StdCamInit             StdCam = &StdCamera, then reset and place it
 *                          [UpdateCam, gamemain]
 *   CamInit                place a camera at a transmitter, looking along its
 *                          yaw/pitch toward the players
 *   GetPlayerAvgPos        players' average or bounding-box center [bosscam, tower]
 *   CamGetPlayerAvgPos     players' bounding-box center, clamped to the level's
 *                          camera bounds; returns whether any player counted
 *                          [gauntworld]
 *   GetTransmitter         nearest trigger camera in XZ, with hysteresis [bosscam]
 *   GetTransmitter3D       nearest trigger camera in 3D, with hysteresis
 *   DebugCamExtract        copy the current window camera into DebugCam [main.c]
 *   DebugCamUpdate         one debug-camera step [main.c]
 *   LimitYawPitch          turn yaw/pitch toward a target over CAM_ROT_FRAMES
 *   CamLookInDir           build a camera's 3x3 basis from a direction
 *   DebugCamControlInputs  debugcam_levels bits -> debug camera motion
 *   DebugCamInit           DebugCam = &DebugCamera, reset [pb_diag]
 *   CamReset               zero a camera; yaw pi, zoom pi/3
 *
 * .rodata: sZeroLook, then the "CAM Y:" debug HUD format (lbl_801137D0) and
 * CalcDist's FatalError text (lbl_80113808).
 */


typedef NcVec3 Vec3;


/* View of Player (game/game/player.h, 0x335C): the fields the camera reads.
 * 0x14..0x74 of Player is an OBJGRP (worldmat, attn_pos, coll_pos). */
typedef struct NcPlayer {
    u8  _000[0x044];
    f32 pos[3];        /* 0x044 world position (OBJGRP worldmat[3]) */
    u8  _050[0x054 - 0x050];
    f32 campos[3];     /* 0x054 OBJGRP attn_pos: camera follow point */
    u8  _060[0x064 - 0x060];
    Vec3 clip_pos;     /* 0x064 OBJGRP coll_pos: origin NewCamLimitPlayerDpos clips */
    u8  _070[0x0DC - 0x070];
    f32 altpos[3];     /* 0x0DC GetPlayerAvgPos uses it instead of campos when ncflags & 0x20 */
    s32 state;         /* 0x0E8 CalcDist/CamGetPlayerAvgPos count states 1 and 4, GetPlayerAvgPos only 1 */
    u8  _0EC[0x850 - 0x0EC];
    f32 collision_radius; /* 0x850 */
    f32 collision_height; /* 0x854 */
    u8  _858[0x8B4 - 0x858];
    f32 floor_y;       /* 0x8B4 */
    u8  _8B8[0x8CC - 0x8B8];
    f32 camera_floor_y; /* 0x8CC */
    u8  _8D0[0x964 - 0x8D0];
    s16 ncflags;       /* 0x964 Player hud_flags; 0x20 (attached) excludes the player from CalcDist/CamGetPlayerAvgPos and selects altpos in GetPlayerAvgPos */
    u8  _966[0x335C - 0x966];
} NcPlayer;            /* 0x335C */

/* .bss (Xbox NEWCAM.OBJ statics) */
static NcCamera  DebugCamera;
static NcCamera  StdCamera;

/* MSL tan (s_tan.c) and the f32 cos/sin of sincos.c; __frsqrte is the intrinsic. */
extern double tan(double);
extern f32 cos(f32);
extern f32 sin(f32);
extern double __frsqrte(double);
typedef struct NcBlk16 { u32 w[4]; } NcBlk16;
static const NcBlk16 sZeroLook = {{0, 0, 0, 0}};  /* zero position passed to add_arrow for CamAvgPosArrow */

/* .sdata (definition order) */
s32 CAM_HIST_SIZE = 9; /* history ring length; also the stationary updates CalcDestination waits for */
s32 MAX_ZOOM_FRAMES = 10;
f32 ZOOM_ADJUST = 10.0f;
f32 MAX_ZOOM_ADJUST = 4.0f;
s32 ADJUST_SPF = 1;
f32 ADJUST_MAX_RAD = 0.9375f; /* scales camera_data maxrad in StdCamUpdate */
f32 ADJUST_MAX_RAD_1PLAYER = 0.8f;
s32 CAM_ROT_FRAMES = 50; /* LimitYawPitch turns over this many frames */
f32 CAM_EPSILON = 0.0001f; /* NewCamLimitPlayerDpos drops a slid move with |vel.n| > CAM_EPSILON*|vel| */
s32 CurTransmitter = -1; /* GetTransmitter (XZ) choice */
s32 Cur3DTransmitter = -1; /* GetTransmitter3D choice; its arrow blinks */
f32 spfmul = 0.5f; /* debug-camera speed ramp factor */

/* .sbss (emitted in reverse definition order) */
s32       StdCamFrozen; /* StdCam freeze flag */
s32       camPerformanceTest;
u32       oldlevels; /* previous input bitmask (accel ramp) */
u32       debugcam_levels; /* debug-camera input bitmask */
s32       debugcam_mode; /* debug-camera controls enable */
s32       newcam_inited; /* DebugCam set up */
void*     CamAvgPosArrow; /* debug arrow at the players' center (CurTransmitterBlink) */
u8        curTransAlpha;
s32       ZOOM_FRAMES;
NcCamera* StdCam;
NcCamera* DebugCam; /* pointer to the live debug camera */

s32 StdCamLimitPlayerDpos(NcPlayer* player, f32* vel, s32 slide) {
    return NewCamLimitPlayerDpos(StdCam, player, vel, slide);
}

s32 NewCamLimitPlayerDpos(NcCamera *cam, NcPlayer *obj, f32 *vel, s32 slide) {
    f32 a[3];
    f32 b[3];
    f32 c[3];
    f32 end[3];
    f32 hit[3];
    f32 n[3];
    f32 pl[3]; /* frame space: removing it shrinks the frame by 16 */
    f32 *pos;
    f32 vy;
    s32 ret;
    s32 i;
    f32 *ap;

    /* c = camera eye = attention - direction * dist_current */
    vy = vel[1];
    c[0] = cam->direction.x * -cam->dist_current + cam->attention.x;
    c[1] = cam->direction.y * -cam->dist_current + cam->attention.y;
    c[2] = cam->direction.z * -cam->dist_current + cam->attention.z;
    ap = obj->pos;
    a[0] = ap[0] + vel[0];
    a[1] = (ap[1] + vel[1]) - c[1];
    a[2] = (ap[2] + vel[2]) - c[2];
    a[0] -= c[0];
    pos = &obj->clip_pos.x;
    b[0] = pos[0] + vel[0];
    b[1] = (pos[1] + vel[1]) - c[1];
    b[0] -= c[0];
    b[2] = (pos[2] + vel[2]) - c[2];
    ret = 1;
    for (i = 0; i < 4; i++) {
        if (i == 3) {
            b[0] = a[0];
            b[1] = a[1];
            b[2] = a[2];
        }
        if (b[0] * cam->planes[i].normal.x + b[1] * cam->planes[i].normal.y + b[2] * cam->planes[i].normal.z > 0.0) {
            ret = 5;
            n[0] = cam->planes[i].normal.x;
            n[1] = 0.0f;
            n[2] = cam->planes[i].normal.z;
            NormalVector(n);
            if (vel[0] * cam->planes[i].normal.x + vel[1] * cam->planes[i].normal.y + vel[2] * cam->planes[i].normal.z > 0.0) {
                vy = 0.0f;
                if (slide == 0) {
                    vel[0] = vy;
                    vel[1] = vy;
                    vel[2] = vy;
                } else {
                    f32 t = -(vel[0] * n[0] + vel[1] * n[1] + vel[2] * n[2]);
                    vel[0] = n[0] * t + vel[0];
                    vel[1] = n[1] * t + vel[1];
                    vel[2] = n[2] * t + vel[2];
                    end[0] = pos[0] + vel[0];
                    end[1] = pos[1] + vel[1];
                    end[2] = pos[2] + vel[2];
                    if (PlayerWallCollide(pos, end, hit, obj->collision_radius) != 0 ||
                        PlayerCollideFloor((Player *)obj, pos, vel, 1, obj->collision_radius, obj->collision_height) <= 0) {
                        vel[0] = 0.0f;
                        vel[1] = 0.0f;
                        vel[2] = 0.0f;
                    }
                    {
                        f32 dot = vel[0] * cam->planes[i].normal.x + vel[1] * cam->planes[i].normal.y + vel[2] * cam->planes[i].normal.z;
                        if (dot * dot > CAM_EPSILON * CAM_EPSILON * (vel[0] * vel[0] + vel[1] * vel[1] + vel[2] * vel[2])) {
                            vel[0] = 0.0f;
                            vel[1] = 0.0f;
                            vel[2] = 0.0f;
                        }
                    }
                    if (last_floor_obj != 0) {
                        obj->camera_floor_y = last_floor_y;
                    } else {
                        obj->camera_floor_y = obj->floor_y;
                    }
                }
            }
        }
    }
    vel[1] = vy;
    return ret;
}


static inline void TransGetYawPitch(Transmitter *src, f32 *yaw, f32 *pitch) {
    f64 a;
    f32 lim;

    if (src != NULL) {
        a = src->pyr[1];
        a -= 3.141592654;
        if (a > 3.141592654) {
            a -= 6.283185308;
        } else if (a <= -3.141592654) {
            a = 6.283185308 + a;
        }
        *yaw = a;
    } else {
        *yaw = 0.0f;
    }
    if (src != NULL) {
        *pitch = -src->pyr[0];
    } else {
        *pitch = 0.0f;
    }
    if (num_live_players > 1) {
        lim = -gCurLevel->camera->minpitch;
        *pitch = *pitch < lim ? *pitch : lim;
    }
}

static inline void SetScaledVec3(f32 *v, f32 x, f32 y, f32 z, f64 s) {
    f32 b;
    f32 a;
    f32 c;

    a = x * s;
    b = y * s;
    c = z * s;
    v[0] = a;
    v[1] = b;
    v[2] = c;
}

static inline void StdCamAvgAttnDelta(NcCamera *cam, f32 *d) {
    f32 z;
    f32 y;
    f32 x;
    s8 i;

    x = 0.0f;
    y = 0.0f;
    z = 0.0f;
    for (i = cam->histIndex; i < cam->histIndex + CAM_HIST_SIZE; i++) {
        x += cam->ring_pos[i % CAM_HIST_SIZE].x - cam->attention.x;
        y += cam->ring_pos[i % CAM_HIST_SIZE].y - cam->attention.y;
        z += cam->ring_pos[i % CAM_HIST_SIZE].z - cam->attention.z;
    }
    SetScaledVec3(d, x, y, z, 1.0 / CAM_HIST_SIZE);
}

static inline f32 StdCamAvgDistDelta(NcCamera *cam) {
    f32 sum;
    s8 i;

    sum = 0.0f;
    for (i = cam->histIndex; i < cam->histIndex + CAM_HIST_SIZE; i++) {
        sum += cam->ring_dist[i % CAM_HIST_SIZE] - cam->distance;
    }
    sum *= 1.0 / CAM_HIST_SIZE;
    return sum;
}

static inline void CalcLookdirUpdate(f32 yaw, Vec3 *dir, f32 pitch) {
    YawVec3(gZAxis, (f32 *)dir, -yaw);
    PitchVec3((f32 *)dir, (f32 *)dir, -pitch);
}

static inline void StdCamApplyView(NcCamera *cam) {
    CalcLookdirUpdate(cam->yaw, &cam->direction, cam->pitch);
    DoShake((f32 *)&cam->position, (f32 *)&cam->attention);
    cam->position.x = cam->direction.x * -cam->distance + cam->attention.x;
    cam->position.y = cam->direction.y * -cam->distance + cam->attention.y;
    cam->position.z = cam->direction.z * -cam->distance + cam->attention.z;
    CamLookInDir(&cam->direction.x, cam);
    CopyMat4((f32 *)cam, &gCameras[0].mat[0][0]);
    gCameras[0].wpos[0] = cam->position.x;
    gCameras[0].wpos[1] = cam->position.y;
    gCameras[0].wpos[2] = cam->position.z;
    gCameras[0].attn[0] = cam->attention.x;
    gCameras[0].attn[1] = cam->attention.y;
    gCameras[0].attn[2] = cam->attention.z;
    MBCameraUpdate(&cam->position.x, (f32 *)cam);
    MBWindowZoom(cam->zoom);
    if (cam->aspect > 0.0) {
        MBWindowProjection(0.31830988614222805 * (180.0 * cam->zoom), 1.0 / cam->aspect);
    }
    if (gControllerButtons & 1) {
        dbgTextPrintfCell(0xFFFF00, 1, 0x20, "CAM Y:%.0f P:%.0f D:%.2f(%.2f)  ATN:%.1f %.1f %.1f  ",
                    0.31830988614222805 * (180.0 * cam->yaw),
                    0.31830988614222805 * (180.0 * cam->pitch),
                    cam->distance, cam->viewdist, cam->attention.x, cam->attention.y, cam->attention.z);
    }
}


s32 StdCamUpdate(NcCamera *cam) {
    f32 v[5];
    u8 unused[12];
    f32 d[3];
    Transmitter *src;
    f32 yaw;
    f32 pitch;
    s32 turning;
    s32 moved;
    s32 zoomed;
    f32 total;
    camera_data *inner;

    if (!CamGetPlayerAvgPos(v, 5)) {
        return 1;
    }
    cam->histIndex = (cam->histIndex + 1) % CAM_HIST_SIZE;
    cam->ring_pos[cam->histIndex].x = v[0];
    cam->ring_pos[cam->histIndex].y = v[1];
    cam->ring_pos[cam->histIndex].z = v[2];
    CamGetPlayerAvgPos(v, 2);
    src = GetTransmitter3D(v);
    MBTreeSetAlpha(sTriggerCameras[Cur3DTransmitter].node, curTransAlpha, 0);
    curTransAlpha += 8;
    if (CamAvgPosArrow != NULL) {
        CopyMat4(gIdentityMatrix, CamAvgPosArrow);
        ((f32 *)CamAvgPosArrow)[12] = v[0];
        ((f32 *)CamAvgPosArrow)[13] = v[1];
        ((f32 *)CamAvgPosArrow)[14] = v[2];
    }
    TransGetYawPitch(src, &yaw, &pitch);
    turning = LimitYawPitch(yaw, pitch, cam);

    StdCamAvgAttnDelta(cam, d);
    cam->attention.x += d[0];
    cam->attention.y += d[1];
    cam->attention.z += d[2];
    moved = 0.0 != d[0] || 0.0 != d[1] || 0.0 != d[2];

    inner = gCurLevel->camera;
    if (inner->minrad >= inner->maxrad) {
        cam->dist_current = inner->minrad;
    } else if (num_live_players == 1 && camPerformanceTest == 0) {
        cam->dist_current = inner->minrad * ADJUST_MAX_RAD_1PLAYER;
    } else if (src->delay == 0) {
        cam->dist_current = inner->maxrad * ADJUST_MAX_RAD;
    } else {
        cam->dist_current = src->delay;
    }
    cam->ring_dist[cam->histIndex] =
        CalcDist(&cam->direction, &cam->ring_pos[cam->histIndex], cam->planes, cam->yaw, cam->dist_current);

    total = StdCamAvgDistDelta(cam);
    cam->distance += total;
    zoomed = 0.0 != total;

    StdCamApplyView(cam);
    return zoomed || turning || moved;
}


s32 UpdateCam(void) {
    s32 skipUpdate;

    if (gGameBusy != 0 || gFrameTicks == 0) {
        return 1;
    }
    if (StdCam == NULL) {
        StdCamInit(0);
    }
    if (gGameMode != 0x4010) {
        skipUpdate = 1;
    } else {
        if (gScriptedCameraState > 2) {
            gScriptedCameraState = 2;
        }
        write_stage_info(gScriptedCameraState);
        if (gScriptedCameraState == 1) {
            StdCamStartUpdate();
        }
        skipUpdate = gScriptedCameraState > 0;
    }
    if (skipUpdate != 0) {
        return 1;
    }
    if (StdCamFrozen != 0) {
        StdCamFrozen = 0;
        MBCameraUpdate(&StdCam->position.x, (f32 *)StdCam);
        MBWindowZoom(StdCam->zoom);
        if (StdCam->aspect > 0.0) {
            MBWindowProjection(0.31830988614222805 * (180.0 * StdCam->zoom), 1.0 / StdCam->aspect);
        }
        return 1;
    }
    StdCamUpdate(StdCam);
    return 1;
}


#pragma push

/* Xbox CalcDestination (an outlined local there; inlined here, and copied as
 * CalcDestinationInit for StdCamInit): run StdCamUpdate until CAM_HIST_SIZE
 * updates in a row report no movement, at most 100 times. */
static inline void CalcDestination(NcCamera* camera)
{
    s32 result;
    s32 iterations;
    s32 successes;

    iterations = 0;
    successes = 0;

    while (successes < CAM_HIST_SIZE && iterations < 100) {
        result = StdCamUpdate(camera);
        pbUpdateMatricies();
        if (result != 0) {
            successes = 0;
        } else {
            successes++;
        }
        iterations++;
    }
}


/*
 * StdCamStartUpdate -- scripted-camera-path update (UpdateCam's gGameMode 0x4010
 * sub-state 1).  On the first frame (ZOOM_FRAMES == MAX_ZOOM_FRAMES) it builds a
 * scratch camera at gStartTransmitter, converges it, and derives the
 * per-frame yaw/pitch/distance/attention rates to walk the live camera over
 * MAX_ZOOM_FRAMES frames; every frame it integrates those rates, re-rings the
 * history, and pushes the result out.  When ZOOM_FRAMES reaches 0 it
 * runs 9 more StdCamUpdate ticks and clears level_intro_state and
 * gScriptedCameraState.
 * [caller: UpdateCam]
 */
/* needs #pragma opt_propagation off: without it StdCamStartUpdate places tmp at sp+64 instead of sp+60, copies StdCam via r4 before r29, and stores 0 to level_intro_state/gScriptedCameraState from r4 after the ZOOM_FRAMES store ; no pragma-free source found */
#pragma opt_propagation off
void StdCamStartUpdate(void) {
    NcCamera tmp;
    u8 unused[52];
    f64 d;
    f32 pitch;
    s32 result;
    s32 i;
    NcCamera* cam;

    if (ZOOM_FRAMES == MAX_ZOOM_FRAMES) {
        CamReset(&tmp);
        CamInit(&tmp, gStartTransmitter);

        CalcDestination(&tmp);

        if ((d = tmp.yaw - StdCam->yaw) > 3.141592654) {
            d -= 6.283185308;
        } else if (d <= -3.141592654) {
            d = 6.283185308 + d;
        }
        StdCam->yaw_rate = d / MAX_ZOOM_FRAMES;

        d = tmp.pitch - StdCam->pitch;
        if (d > 3.141592654) {
            d -= 6.283185308;
        } else if (d <= -3.141592654) {
            d = 6.283185308 + d;
        }
        StdCam->pitch_rate = d / MAX_ZOOM_FRAMES;

        StdCam->dist_rate =
            (tmp.distance - StdCam->distance) / MAX_ZOOM_FRAMES;

        StdCam->velocity.x =
            tmp.attention.x - StdCam->attention.x;
        StdCam->velocity.y =
            tmp.attention.y - StdCam->attention.y;
        StdCam->velocity.z =
            tmp.attention.z - StdCam->attention.z;
        StdCam->velocity.x =
            StdCam->velocity.x * (1.0 / MAX_ZOOM_FRAMES);
        StdCam->velocity.y =
            StdCam->velocity.y * (1.0 / MAX_ZOOM_FRAMES);
        StdCam->velocity.z =
            StdCam->velocity.z * (1.0 / MAX_ZOOM_FRAMES);
    }

    d = StdCam->yaw + StdCam->yaw_rate;
    if (d > 3.141592654) {
        d -= 6.283185308;
    } else if (d <= -3.141592654) {
        d = 6.283185308 + d;
    }
    StdCam->yaw = d;

    d = StdCam->pitch + StdCam->pitch_rate;
    if (d > 3.141592654) {
        d -= 6.283185308;
    } else if (d <= -3.141592654) {
        d = 6.283185308 + d;
    }
    StdCam->pitch = d;

    StdCam->distance += StdCam->dist_rate;
    StdCam->attention.x =
        StdCam->attention.x + StdCam->velocity.x;
    StdCam->attention.y =
        StdCam->attention.y + StdCam->velocity.y;
    StdCam->attention.z =
        StdCam->attention.z + StdCam->velocity.z;

    StdCam->histIndex =
        (StdCam->histIndex + 1) % CAM_HIST_SIZE;
    StdCam->ring_pos[StdCam->histIndex].x =
        StdCam->attention.x;
    StdCam->ring_pos[StdCam->histIndex].y =
        StdCam->attention.y;
    StdCam->ring_pos[StdCam->histIndex].z =
        StdCam->attention.z;
    StdCam->ring_dist[StdCam->histIndex] =
        StdCam->distance;

    cam = StdCam;
    pitch = cam->pitch;
    YawVec3(gZAxis, (f32 *)&cam->direction, -cam->yaw);
    PitchVec3((f32*)&cam->direction, (f32*)&cam->direction, -pitch);
    DoShake((f32 *)&cam->position, (f32 *)&cam->attention);

    cam->position.x = cam->direction.x * -cam->distance + cam->attention.x;
    cam->position.y = cam->direction.y * -cam->distance + cam->attention.y;
    cam->position.z = cam->direction.z * -cam->distance + cam->attention.z;
    CamLookInDir((f32*)&cam->direction, cam);

    CopyMat4((f32*)cam, &gCameras[0].mat[0][0]);
    gCameras[0].wpos[0] = cam->position.x;
    gCameras[0].wpos[1] = cam->position.y;
    gCameras[0].wpos[2] = cam->position.z;
    gCameras[0].attn[0] = cam->attention.x;
    gCameras[0].attn[1] = cam->attention.y;
    gCameras[0].attn[2] = cam->attention.z;
    MBCameraUpdate((f32*)&cam->position, (f32*)cam);
    MBWindowZoom(cam->zoom);
    if (cam->aspect > 0.0) {
        MBWindowProjection(
            0.31830988614222805 * (180.0 * cam->zoom),
            1.0 / cam->aspect);
    }

    if ((gControllerButtons & 1) != 0) {
        dbgTextPrintfCell(
            0xFFFF00, 1, 0x20, "CAM Y:%.0f P:%.0f D:%.2f(%.2f)  ATN:%.1f %.1f %.1f  ",
            0.31830988614222805 * (180.0 * cam->yaw),
            0.31830988614222805 * (180.0 * cam->pitch),
            cam->distance, cam->viewdist,
            cam->attention.x, cam->attention.y, cam->attention.z);
    }

    if (ZOOM_FRAMES <= 0) {
        for (i = 0; i < 9; i++) {
            StdCamUpdate(StdCam);
            pbUpdateMatricies();
        }
        result = ZOOM_FRAMES;
        level_intro_state = 0;
        result--;
        ZOOM_FRAMES = result;
        gScriptedCameraState = 0;
    }
    ZOOM_FRAMES--;
}


#define NC_DOT(a, b) \
    ((a)->x * (b)->x + (a)->y * (b)->y + (a)->z * (b)->z)


#undef NC_DOT


#pragma pop


void CurTransmitterBlink(s32 arg0) {
    u8 buf[0x40];
    NcBlk16 sp;

    sp = sZeroLook;
    if (arg0 != 0) {
        if (CamAvgPosArrow == NULL) {
            CamAvgPosArrow = add_arrow(2, 1, 0, gZAxis, (f32 *)&sp, (f32 *)buf);
            MBTreeSetAlpha(CamAvgPosArrow, 0, 0);
        }
        MBTreeClearFlags(CamAvgPosArrow, 2, 0);
    } else if (CamAvgPosArrow != NULL) {
        MBRemoveNode(CamAvgPosArrow, 1);
        CamAvgPosArrow = NULL;
    }
}

void StdCamReturn(void) {
    f32 t;
    MBCameraUpdate(&StdCam->position.x, (f32 *)StdCam);
    MBWindowZoom(StdCam->zoom);
    t = StdCam->aspect;
    if (t > 0.0) {
        MBWindowProjection(0.31830988614222805 * (180.0 * StdCam->zoom), 1.0 / t);
    }
}

void StdCamFreeze(void) {
    StdCamFrozen = 1;
}


#define CalcDistDotPt(p, n) ((p)[0] * (n).x + (p)[1] * (n).y + (p)[2] * (n).z)
#define CalcDistDotVec(a, n) ((a).x * (n).x + (a).y * (n).y + (a).z * (n).z)

inline s32 CalcDistPlayerStateLive(NcPlayer *p) {
    return p->state == 1 || p->state == 4;
}

inline f32 CalcDistPlaneDist(f32 *p, NcVec3 *n, f32 bd, f32 inv) {
    return inv * (bd - CalcDistDotPt(p, *n));
}

inline s32 CalcDistPlayerValid(NcPlayer *p) {
    s32 ok = 0;
    if (!(p->ncflags & 0x20) && CalcDistPlayerStateLive(p)) {
        ok = 1;
    }
    return ok;
}

f32 CalcDist(Vec3 *a, Vec3 *b, NcPlane *planes, f32 angle, f32 z) {
    f32 best;
    f32 inv;
    f32 bd;
    f32 c;
    f32 t;
    f32 u;
    f32 *hi;
    f32 *lo;
    NcPlayer *e;
    s32 i;
    s32 j;

    CalcFrustrumNormals(a, b, planes, angle);
    if (gCurLevel->camera->minrad == gCurLevel->camera->maxrad) {
        return gCurLevel->camera->minrad;
    }
    if (num_live_players == 1) {
        if (camPerformanceTest != 0) {
            return z + MAX_ZOOM_ADJUST;
        }
        return gCurLevel->camera->minrad;
    }
    best = 0.0f;
    for (i = 0; i < 4; i++) {
        inv = 1.0f / CalcDistDotVec(*a, planes[i].normal);
        bd = CalcDistDotVec(*b, planes[i].normal);
        for (j = 0; j < 4; j++) {
            e = &((NcPlayer *)gPlayers)[j];
            if (CalcDistPlayerValid(e)) {
                hi = e->campos;
                lo = e->pos;
                t = CalcDistPlaneDist(hi, &planes[i].normal, bd, inv);
                t = best > t ? best : t;
                u = inv * (bd - CalcDistDotPt(lo, planes[i].normal));
                t = t > u ? t : u;
                best = t;
            }
        }
    }
    if (gCurLevel == NULL || gCurLevel->camera == NULL) {
        FatalError("level_data or level_data->camera NULL", 0x800000);
    }
    c = gCurLevel->camera->minrad;
    if (best <= c - ZOOM_ADJUST && c < z) {
        return c;
    }
    if (best <= z - ZOOM_ADJUST) {
        return best + ZOOM_ADJUST;
    }
    if (best <= z - MAX_ZOOM_ADJUST) {
        return z;
    }
    return best + MAX_ZOOM_ADJUST;
}

/* pos is the look direction, angle the camera yaw: v = gNegXAxis turned by
 * -yaw (right), c = pos x v (up); scaled by tan(hviewang/2) and
 * tan(vviewang/2) of gMBCurWindow they give the 4 frustum edge directions,
 * whose neighbouring cross products are the plane normals. */
void CalcFrustrumNormals(Vec3 *pos, Vec3 *unused, NcPlane *out, f32 angle) {
    Vec3 v;
    Vec3 c;
    Vec3 a;
    Vec3 b;
    Vec3 d;
    Vec3 e;
    f32 sx, sy;

    YawVec3(gNegXAxis, (f32 *)&v, -angle);
    c.x = pos->y * v.z - pos->z * v.y;
    c.y = pos->z * v.x - pos->x * v.z;
    c.z = pos->x * v.y - pos->y * v.x;
    sx = tan(gMBCurWindow->hviewang / 2.0);
    sy = tan(gMBCurWindow->vviewang / 2.0);
    v.x *= sx;
    v.y *= sx;
    v.z *= sx;
    c.x *= sy;
    c.y *= sy;
    c.z *= sy;

    a.x = pos->x + v.x;
    a.y = pos->y + v.y;
    a.z = pos->z + v.z;
    a.x += c.x;
    a.y += c.y;
    a.z += c.z;
    b.x = pos->x - v.x;
    b.y = pos->y - v.y;
    b.z = pos->z - v.z;
    b.x += c.x;
    b.y += c.y;
    b.z += c.z;
    d.x = pos->x + v.x;
    d.y = pos->y + v.y;
    d.z = pos->z + v.z;
    d.x -= c.x;
    d.y -= c.y;
    d.z -= c.z;
    e.x = pos->x - v.x;
    e.y = pos->y - v.y;
    e.z = pos->z - v.z;
    e.x -= c.x;
    e.y -= c.y;
    e.z -= c.z;

    out[0].normal.x = b.y * a.z - b.z * a.y;
    out[0].normal.y = b.z * a.x - b.x * a.z;
    out[0].normal.z = b.x * a.y - b.y * a.x;
    out[1].normal.x = a.y * d.z - a.z * d.y;
    out[1].normal.y = a.z * d.x - a.x * d.z;
    out[1].normal.z = a.x * d.y - a.y * d.x;
    out[2].normal.x = e.y * b.z - e.z * b.y;
    out[2].normal.y = e.z * b.x - e.x * b.z;
    out[2].normal.z = e.x * b.y - e.y * b.x;
    out[3].normal.x = d.y * e.z - d.z * e.y;
    out[3].normal.y = d.z * e.x - d.x * e.z;
    out[3].normal.z = d.x * e.y - d.y * e.x;
}


static inline void TransGetYawPitchInit(Transmitter *src, f32 *yaw, f32 *pitch) {
    f64 a;
    f32 lim;

    if (src != NULL) {
        a = src->pyr[1];
        a -= 3.141592654;
        if (a > 3.141592654) {
            a -= 6.283185308;
        } else if (a <= -3.141592654) {
            a = 6.283185308 + a;
        }
        *yaw = a;
    } else {
        *yaw = 0.0f;
    }
    if (src != NULL) {
        *pitch = -src->pyr[0];
    } else {
        *pitch = 0.0f;
    }
    if (num_live_players > 1) {
        lim = -gCurLevel->camera->minpitch;
        *pitch = *pitch < lim ? *pitch : lim;
    }
}

static inline void CalcLookdirInit(f32 yaw, Vec3 *dir, f32 pitch) {
    YawVec3(gZAxis, (f32 *)dir, -yaw);
    PitchVec3((f32 *)dir, (f32 *)dir, -pitch);
}

static inline void StdCamUpdateProjection(void) {
    MBCameraUpdate(&StdCam->position.x, (f32 *)StdCam);
    MBWindowZoom(StdCam->zoom);
    if (StdCam->aspect > 0.0) {
        MBWindowProjection(0.31830988614222805 * (180.0 * StdCam->zoom), 1.0 / StdCam->aspect);
    }
}

static inline void CalcDestinationInit(NcCamera *cam) {
    s32 i;
    s32 n;
    s32 r;

    i = 0;
    n = 0;
    while (n < CAM_HIST_SIZE && i < 100) {
        r = StdCamUpdate(cam);
        pbUpdateMatricies();
        if (r != 0) {
            n = 0;
        } else {
            n++;
        }
        i++;
    }
}

void StdCamInit(s32 arg0) {
    f32 v[5];
    Transmitter *src;

    StdCam = &StdCamera;
    if (arg0 != 0) {
        CamReset(StdCam);
        CamGetPlayerAvgPos(v, 2);
        src = GetTransmitter3D(v);
        TransGetYawPitchInit(src, &StdCam->yaw, &StdCam->pitch);
        CalcLookdirInit(StdCam->yaw, &StdCam->direction, StdCam->pitch);
        StdCam->attention.x = v[0];
        StdCam->attention.y = v[1];
        StdCam->attention.z = v[2];
        StdCam->distance = gCurLevel->camera->minrad;
        StdCam->dist_current = gCurLevel->camera->maxrad;
        StdCam->position.x = StdCam->direction.x * -StdCam->distance + StdCam->attention.x;
        StdCam->position.y = StdCam->direction.y * -StdCam->distance + StdCam->attention.y;
        StdCam->position.z = StdCam->direction.z * -StdCam->distance + StdCam->attention.z;
        CamLookInDir(&StdCam->direction.x, StdCam);
        StdCamUpdateProjection();
        pbUpdateMatricies();
        CalcDestinationInit(StdCam);
    } else {
        CamReset(StdCam);
        CamInit(StdCam, gStartTransmitter);
    }
}


static inline f32 sqrtf(f32 x) {
    static const f64 _half = .5;
    static const f64 _three = 3.0;
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = _half * guess * (_three - guess * guess * x);
        guess = _half * guess * (_three - guess * guess * x);
        guess = _half * guess * (_three - guess * guess * x);
        guess = _half * guess * (_three - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}

void CamInit(NcCamera *cam, Transmitter *src) {
    f32 yaw;
    f32 pitch;
    f32 v[10];
    f32 dx, dy, dz;
    f32 lim;
    camera_data *inner;

    if (src != NULL) {
        f64 a = src->pyr[1];
        a -= 3.141592654;
        if (a > 3.141592654) {
            a -= 6.283185308;
        } else if (a <= -3.141592654) {
            a = 6.283185308 + a;
        }
        yaw = a;
    } else {
        yaw = 0.0f;
    }
    if (src != NULL) {
        pitch = -src->pyr[0];
    } else {
        pitch = 0.0f;
    }
    if (num_live_players > 1) {
        lim = -gCurLevel->camera->minpitch;
        pitch = pitch < lim ? pitch : lim;
    }
    YawVec3(gZAxis, (f32 *)&cam->direction, -yaw);
    PitchVec3(&cam->direction.x, &cam->direction.x, -pitch);
    cam->yaw = yaw;
    cam->pitch = pitch;
    if (src != NULL) {
        cam->position.x = src->pos[0];
        cam->position.y = src->pos[1];
        cam->position.z = src->pos[2];
    }
    inner = gCurLevel->camera;
    cam->dist_current = inner->maxrad;
    CamLookInDir(&cam->direction.x, cam);
    MBCameraUpdate(&cam->position.x, (f32 *)cam);
    MBWindowZoom(cam->zoom);
    if (cam->aspect > 0.0) {
        MBWindowProjection(0.31830988614222805 * (180.0 * cam->zoom), 1.0 / cam->aspect);
    }
    CamGetPlayerAvgPos(v, 4);
    dx = cam->position.x - v[0];
    dy = cam->position.y - v[1];
    dz = cam->position.z - v[2];
    cam->distance = sqrtf(dx * dx + dy * dy + dz * dz);
    cam->attention.x = cam->direction.x * cam->distance + cam->position.x;
    cam->attention.y = cam->direction.y * cam->distance + cam->position.y;
    cam->attention.z = cam->direction.z * cam->distance + cam->position.z;
}

f32 GetPlayerAvgPos(f32 *out, f32 *outMin, f32 *outMax, s32 mode) {
    f32 count;
    f32 min[3];
    f32 max[3];
    s32 i;
    s32 j;
    f32 *pos;

    out[2] = out[1] = out[0] = count = 0.0f;
    max[0] = -1e20f;
    max[1] = -1e20f;
    max[2] = -1e20f;
    min[0] = 1e20f;
    min[1] = 1e20f;
    min[2] = 1e20f;
    for (i = 0; i < 4; i++) {
        if (((NcPlayer *)gPlayers)[i].state == 1) {
            if (((NcPlayer *)gPlayers)[i].ncflags & 0x20) {
                pos = ((NcPlayer *)gPlayers)[i].altpos;
            } else {
                pos = ((NcPlayer *)gPlayers)[i].campos;
            }
            if (mode == 0) {
                out[0] = pos[0] + out[0];
                out[1] = pos[1] + out[1];
                out[2] = pos[2] + out[2];
            } else {
                for (j = 0; j < 3; j++) {
                    min[j] = min[j] < pos[j] ? min[j] : pos[j];
                    max[j] = max[j] > pos[j] ? max[j] : pos[j];
                }
            }
            count += 1.0;
        }
    }
    if (0.0 == count) {
        out[0] = gDefaultPlayerPosition[0];
        out[1] = gDefaultPlayerPosition[1];
        out[2] = gDefaultPlayerPosition[2];
    } else {
        count = 1.0 / count;
        if (mode == 0) {
            out[0] *= count;
            out[1] *= count;
            out[2] *= count;
        } else {
            for (j = 0; j < 3; j++) {
                out[j] = 0.5 * (min[j] + max[j]);
            }
        }
    }
    if (outMin != NULL) {
        outMin[0] = min[0];
        outMin[1] = min[1];
        outMin[2] = min[2];
    }
    if (outMax != NULL) {
        outMax[0] = max[0];
        outMax[1] = max[1];
        outMax[2] = max[2];
    }
    if (mode == 2 && gCurLevel != NULL && gCurLevel->camera != NULL) {
        for (j = 0; j < 3; j++) {
            out[j] = out[j] < gCurLevel->camera->min[j] ? gCurLevel->camera->min[j]
                   : (out[j] > gCurLevel->camera->max[j] ? gCurLevel->camera->max[j] : out[j]);
        }
    }
    return count;
}


inline s32 CamIsPlayerStateLive(s32 t) {
    s32 r = 1;
    if (t != 1 && t != 4) {
        r = 0;
    }
    return r;
}

inline s32 CamIsPlayerValid(NcPlayer *e) {
    s32 ok = 0;
    if (!(e->ncflags & 0x20) && CamIsPlayerStateLive(e->state)) {
        ok = 1;
    }
    return ok;
}

inline s32 CamIsPlayerIndexValid(s32 i) {
    return CamIsPlayerValid(&((NcPlayer *)gPlayers)[i]);
}

s32 CamGetPlayerAvgPos(f32 *out, s32 flags) {
    f32 mid[4];
    f32 min[4];
    f32 max[4];
    f32 a[4];
    f32 b[4];
    NcPlayer *e;
    s32 i;
    s32 count;
    s32 j;

    count = 0;
    max[0] = -1e20f;
    min[0] = 1e20f;
    max[1] = -1e20f;
    min[1] = 1e20f;
    max[2] = -1e20f;
    min[2] = 1e20f;
    for (i = 0; i < 4; i++) {
        e = &((NcPlayer *)gPlayers)[i];
        if (CamIsPlayerIndexValid(i)) {
            count++;
            if (flags & 2) {
                if (flags & 1) {
                    MBWorldToScreen((f32 *)a, (f32 *)e->pos);
                } else {
                    a[0] = e->pos[0];
                    a[1] = e->pos[1];
                    a[2] = e->pos[2];
                }
                for (j = 0; j < 3; j++) {
                    min[j] = min[j] < a[j] ? min[j] : a[j];
                    max[j] = max[j] > a[j] ? max[j] : a[j];
                }
            }
            if (flags & 4) {
                if (flags & 1) {
                    MBWorldToScreen((f32 *)b, (f32 *)e->campos);
                } else {
                    b[0] = e->campos[0];
                    b[1] = e->campos[1];
                    b[2] = e->campos[2];
                }
                for (j = 0; j < 3; j++) {
                    min[j] = min[j] < b[j] ? min[j] : b[j];
                    max[j] = max[j] > b[j] ? max[j] : b[j];
                }
            }
        }
    }
    for (j = 0; j < 3; j++) {
        mid[j] = 0.5 * (min[j] + max[j]);
    }
    if (flags & 1) {
        MBWorldToScreen3D((f32 *)out, (f32 *)mid);
    } else {
        out[0] = mid[0];
        out[1] = mid[1];
        out[2] = mid[2];
    }
    for (j = 0; j < 3; j++) {
        out[j] = out[j] < gCurLevel->camera->min[j] ? gCurLevel->camera->min[j]
               : (out[j] > gCurLevel->camera->max[j] ? gCurLevel->camera->max[j] : out[j]);
    }
    return count > 0;
}


static inline f32 EntDist(f32 *pos, Transmitter *e) {
    f32 dx = pos[0] - e->pos[0];
    f32 dz = pos[2] - e->pos[2];
    f32 dist = fqdist(dx, dz);

    return dist;
}

Transmitter *GetTransmitter(f32 *pos) {
    s32 i;
    s32 best = -1;
    f32 bestDist = 0.0f;
    if (sNumTriggerCameras <= 0) return NULL;
    for (i = 0; i < sNumTriggerCameras; i++) {
        if (sTriggerCameras[i].attract == 0 && i != CurTransmitter) {
            f32 d = EntDist(pos, &sTriggerCameras[i]);
            if (best < 0 || d < bestDist) {
                bestDist = d;
                best = i;
            }
        }
    }
    if (CurTransmitter < 0) {
        CurTransmitter = best;
    } else {
        if (bestDist <= 0.667 * EntDist(pos, &sTriggerCameras[CurTransmitter])) {
            CurTransmitter = best;
        }
    }
    return &sTriggerCameras[CurTransmitter];
}


static inline f32 EntDistSq(f32 *p, Transmitter *e) {
    f32 dx = p[0] - e->pos[0];
    f32 dy = p[1] - e->pos[1];
    f32 dz = p[2] - e->pos[2];
    return dx * dx + dy * dy + dz * dz;
}


Transmitter *GetTransmitter3D(f32 *p) {
    f32 dx, dy, dz;
    s32 best = -1;
    f32 bestd = 0.0f;
    s32 cur;
    s32 i;
    if (sNumTriggerCameras <= 0) {
        return NULL;
    }
    cur = Cur3DTransmitter;
    for (i = 0; i < sNumTriggerCameras; i++) {
        if (sTriggerCameras[i].attract == 0 && i != cur) {
            f32 d = EntDistSq(p, &sTriggerCameras[i]);
            if (best < 0 || d < bestd) {
                bestd = d;
                best = i;
            }
        }
    }
    if (cur < 0) {
        Cur3DTransmitter = best;
    } else {
        Transmitter *c = &sTriggerCameras[cur];
        dx = p[0] - c->pos[0];
        dy = p[1] - c->pos[1];
        dz = p[2] - c->pos[2];
        if (bestd <= 0.4444444444444444 * (dx * dx + dy * dy + dz * dz)) {
            MBTreeSetAlpha(c->node, 100, 0);
            Cur3DTransmitter = best;
        }
    }
    return &sTriggerCameras[Cur3DTransmitter];
}


void DebugCamExtract(void) {
    if (newcam_inited == 0) {
        DebugCam = &DebugCamera;
        CamReset(DebugCam);
        newcam_inited = 1;
    }
    CopyMat3(gMBCurWindow->worldcammat.mat, (f32 *)DebugCam);
    DebugCam->position.x = gMBCurWindow->worldcammat.pos[0];
    DebugCam->position.y = gMBCurWindow->worldcammat.pos[1];
    DebugCam->position.z = gMBCurWindow->worldcammat.pos[2];
    DebugCam->direction.x = ((f32 *)DebugCam)[8];
    DebugCam->direction.y = ((f32 *)DebugCam)[9];
    DebugCam->direction.z = ((f32 *)DebugCam)[10];
    DebugCam->attention.x = DebugCam->position.x;
    DebugCam->attention.y = DebugCam->position.y;
    DebugCam->attention.z = DebugCam->position.z;
    DebugCam->distance = 0.0f;
    GetYawPitch(&DebugCam->direction.x, &DebugCam->yaw, &DebugCam->pitch);
}

s32 DebugCamUpdate(void) {
    NcCamera *cam;
    f32 pitch;

    if (newcam_inited == 0) {
        DebugCam = &DebugCamera;
        CamReset(DebugCam);
        newcam_inited = 1;
    }
    MBTreeSetAlpha(sTriggerCameras[Cur3DTransmitter].node, curTransAlpha, 0);
    curTransAlpha += 8;
    DebugCamControlInputs();
    pitch = (cam = DebugCam)->pitch;
    YawVec3(gZAxis, (f32 *)&cam->direction, -cam->yaw);
    PitchVec3(&cam->direction.x, &cam->direction.x, -pitch);
    DoShake((f32 *)&cam->position, (f32 *)&cam->attention);
    cam->position.x = cam->direction.x * -cam->distance + cam->attention.x;
    cam->position.y = cam->direction.y * -cam->distance + cam->attention.y;
    cam->position.z = cam->direction.z * -cam->distance + cam->attention.z;
    CamLookInDir(&cam->direction.x, cam);
    CopyMat4((f32 *)cam, &gCameras[0].mat[0][0]);
    gCameras[0].wpos[0] = cam->position.x;
    gCameras[0].wpos[1] = cam->position.y;
    gCameras[0].wpos[2] = cam->position.z;
    gCameras[0].attn[0] = cam->attention.x;
    gCameras[0].attn[1] = cam->attention.y;
    gCameras[0].attn[2] = cam->attention.z;
    MBCameraUpdate(&cam->position.x, (f32 *)cam);
    MBWindowZoom(cam->zoom);
    if (cam->aspect > 0.0) {
        MBWindowProjection(0.31830988614222805 * (180.0 * cam->zoom), 1.0 / cam->aspect);
    }
    if (gControllerButtons & 1) {
        dbgTextPrintfCell(0xFFFF00, 1, 0x20, "CAM Y:%.0f P:%.0f D:%.2f(%.2f)  ATN:%.1f %.1f %.1f  ",
                    0.31830988614222805 * (180.0 * cam->yaw),
                    0.31830988614222805 * (180.0 * cam->pitch),
                    cam->distance, cam->viewdist, cam->attention.x, cam->attention.y, cam->attention.z);
    }
    return 1;
}


static inline f64 wrapAngle(f64 a) {
    if (a > 3.141592654) {
        return a - 6.283185308;
    } else if (a <= -3.141592654) {
        return 6.283185308 + a;
    }
    return a;
}

s32 LimitYawPitch(f32 farg0, f32 farg1, NcCamera *arg0) {
    f32 step;

    if (ADJUST_SPF != 0) {
        if (gClockFrameStep <= 0.0) {
            step = 1.0f;
        } else {
            step = 30.0 * gClockFrameStep;
        }
    } else {
        step = 1.0f;
    }
    if (Cur3DTransmitter != arg0->lastTransmitter) {
        arg0->lastTransmitter = Cur3DTransmitter;
        arg0->yaw_rate = wrapAngle(farg0 - arg0->yaw) / CAM_ROT_FRAMES;
        arg0->pitch_rate = wrapAngle(farg1 - arg0->pitch) / CAM_ROT_FRAMES;
        arg0->frameCount = 0.0f;
    }
    if (arg0->frameCount < (f32)CAM_ROT_FRAMES) {
        arg0->yaw = wrapAngle(arg0->yaw_rate * step + arg0->yaw);
        arg0->pitch = wrapAngle(arg0->pitch_rate * step + arg0->pitch);
    } else {
        return 0;
    }
    arg0->frameCount += step;
    return 1;
}

void CamLookInDir(f32 *dir, NcCamera *camera) {
    Vec3 *right = (Vec3 *)camera;
    Vec3 *up = (Vec3 *)((f32 *)camera + 4);
    Vec3 *fwd = (Vec3 *)((f32 *)camera + 8);

    fwd->x = dir[0];
    fwd->y = dir[1];
    fwd->z = dir[2];
    if (SlowNormalVector((f32 *)fwd) < 0.001) {
        CopyMat3(gIdentityMatrix, (f32 *)camera);
        return;
    }
    if (fwd->x * fwd->x + fwd->z * fwd->z < 0.0001) {
        if (fwd->y > 0.0f) {
            up->x = gZAxis[0];
            up->y = gZAxis[1];
            up->z = gZAxis[2];
        } else {
            up->x = gNegZAxis[0];
            up->y = gNegZAxis[1];
            up->z = gNegZAxis[2];
        }
    } else {
        up->x = gYAxis[0];
        up->y = gYAxis[1];
        up->z = gYAxis[2];
    }
    right->x = up->y * fwd->z - up->z * fwd->y;
    right->y = up->z * fwd->x - up->x * fwd->z;
    right->z = up->x * fwd->y - up->y * fwd->x;
    SlowNormalVector((f32 *)right);
    up->x = fwd->y * right->z - fwd->z * right->y;
    up->y = fwd->z * right->x - fwd->x * right->z;
    up->z = fwd->x * right->y - fwd->y * right->x;
}

void DebugCamControlInputs(void) {
    f32 t;
    f32 s0, c0, s1, c1;
    f32 move[4]; /* frame space: removing it shrinks the frame by 16 */
    f32 rot[4];

    t = (gClockFrameStep > 0.0333) ? gClockFrameStep : 0.0333;
    s0 = cos(DebugCam->yaw);
    c0 = sin(DebugCam->yaw);
    s1 = cos(DebugCam->pitch);
    c1 = sin(DebugCam->pitch);
    if (debugcam_mode != 0) {
        if (debugcam_levels & 0x40000) {
            CamReset(DebugCam);
        }
        if (debugcam_levels == oldlevels) {
            spfmul += 0.05;
        } else {
            spfmul = 0.5f;
        }
        oldlevels = debugcam_levels;
        t *= spfmul;
        if (debugcam_levels & 0xC) {
            DebugCam->yaw += 0.3490658504444445 * t;
        }
        if (debugcam_levels & 0x3) {
            DebugCam->yaw -= 0.3490658504444445 * t;
        }
        if (debugcam_levels & 0xC0) {
            DebugCam->pitch += 0.3490658504444445 * t;
        }
        if (debugcam_levels & 0x30) {
            DebugCam->pitch -= 0.3490658504444445 * t;
        }
        if (debugcam_levels & 0x4000000) {
            DebugCam->attention.x -= 10.0 * s0 * t;
            DebugCam->attention.z += 10.0 * c0 * t;
        }
        if (debugcam_levels & 0x1000000) {
            DebugCam->attention.x += 10.0 * s0 * t;
            DebugCam->attention.z -= 10.0 * c0 * t;
        }
        if (debugcam_levels & 0x8000000) {
            DebugCam->attention.x += 10.0 * c0 * t;
            DebugCam->attention.y += 10.0 * c1 * t;
            DebugCam->attention.z += 10.0 * s0 * t;
        }
        if (debugcam_levels & 0x2000000) {
            DebugCam->attention.x -= 10.0 * c0 * t;
            DebugCam->attention.y -= 10.0 * c1 * t;
            DebugCam->attention.z -= 10.0 * s0 * t;
        }
        if (debugcam_levels & 0x400000) {
            DebugCam->attention.x -= t * (10.0 * c0 * c1);
            DebugCam->attention.y += 10.0 * s1 * t;
            DebugCam->attention.z -= t * (10.0 * s0 * c1);
        }
        if (debugcam_levels & 0x800000) {
            DebugCam->attention.x += t * (10.0 * c0 * c1);
            DebugCam->attention.y -= 10.0 * s1 * t;
            DebugCam->attention.z += t * (10.0 * s0 * c1);
        }
        if (debugcam_levels & 0x100000) {
            DebugCam->zoom += 1.0 * t;
        }
        if (debugcam_levels & 0x200000) {
            DebugCam->zoom -= 1.0 * t;
        }
        DebugCam->attn_prev.x = DebugCam->attention.x;
        DebugCam->attn_prev.y = DebugCam->attention.y;
        DebugCam->attn_prev.z = DebugCam->attention.z;
        DebugCam->yaw = wrapAngle(DebugCam->yaw);
        DebugCam->pitch = wrapAngle(DebugCam->pitch);
    }
}


void DebugCamInit(void) {
    DebugCam = &DebugCamera;
    CamReset(DebugCam);
    newcam_inited = 1;
}


void CamReset(NcCamera *p) {
    s32 i;
    f32 zero;

    p->yaw = 3.1415927f;
    zero = 0.0f;
    p->yaw_rate = zero;
    p->pitch = zero;
    p->pitch_rate = zero;
    p->distance = zero;
    p->dist_rate = zero;
    p->direction.x = zero;
    p->direction.y = zero;
    p->direction.z = zero;
    p->attention.x = zero;
    p->attention.y = zero;
    p->attention.z = zero;
    p->velocity.x = zero;
    p->velocity.y = zero;
    p->velocity.z = zero;
    p->attn_vel_dir_vel.x = zero;
    p->attn_vel_dir_vel.y = zero;
    p->attn_vel_dir_vel.z = zero;
    p->planes[0].normal.x = zero;
    p->planes[0].normal.y = zero;
    p->planes[0].normal.z = zero;
    p->planes[1].normal.x = zero;
    p->planes[1].normal.y = zero;
    p->planes[1].normal.z = zero;
    p->planes[2].normal.x = zero;
    p->planes[2].normal.y = zero;
    p->planes[2].normal.z = zero;
    p->planes[3].normal.x = zero;
    p->planes[3].normal.y = zero;
    p->planes[3].normal.z = zero;
    for (i = 0; i < 9; i++) {
        p->ring_pos[i].x = zero;
        p->ring_pos[i].y = zero;
        p->ring_pos[i].z = zero;
        p->ring_dist[i] = zero;
    }
    p->histIndex = 0;
    zero = 0.0f;
    p->attn_dist = zero;
    p->attn_dist_vel = zero;
    p->viewdist = zero;
    p->zoom = 1.0471976f;
    p->aspect = zero;
    StdCamFrozen = 0;
    ZOOM_FRAMES = MAX_ZOOM_FRAMES;
    p->lastTransmitter = -1;
    p->frameCount = zero;
    CamAvgPosArrow = NULL;
}
