#include "common.h"
#include "code/game/newcam.h"
#include "code/game/camera.h"
#include "game/worlddata.h"
#include "code/mb/ml_text.h"
#include "game/gamemode.h"
#include "code/mb/ml_error.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/mb_camera.h"
#include "code/mb/mb_window.h"
#include "code/mb/mb_tree.h"
#include "code/mb/pb_window.h"
#ifdef PLATFORM_PC
#include "../../../port/host/party.h"
#include "../../../port/host/net_game.h"
#endif
#include "code/game/gauntworld.h"
#include "code/game/items.h"
#include "code/game/clock.h"
#include "code/game/controls.h"
#include "code/game/pmotion.h"
#include "code/game/player.h"
#include "code/game/gamemain.h"
#include "code/game/gamedefs.h"
#include "code/game/worldcol.h"
#include "game/libc.h"
#ifdef PLATFORM_PC
#include <string.h>
#include "../../../port/host/settings.h"
int gfx_game_fps(void);
#endif

/* code/game/newcam.c: Xbox NEWCAM.OBJ, .text 0x8006DC2C-0x80070A60 (23 functions).
 *
 * The play camera (StdCam -> StdCamera) and the debug camera (DebugCam ->
 * DebugCamera), both struct newcam (Xbox). code/game/camera.c
 * (CAMERA.OBJ) is the other camera module. All 23 names are Xbox NEWCAM.OBJ
 * functions; the Xbox object has 34, and the 11 missing here (CalcLookdir,
 * LimitTranslate, CamUpdate, CamMinMaxAvgPos, CamIsPlayerValid, LimitDist,
 * CurTransmitterBlink, StdCamMoveAvgArrow, TransGetYawPitch, CalcDestination,
 * StdCamStartStage) have no GC symbol; several appear below as inlines.
 * CurTransmitterBlink (0x2F on Xbox) and StdCamMoveAvgArrow (0x2E) are the
 * transmitter-alpha step and the CamAvgPosArrow move inside UpdateCam.
 *
 *   StdCamLimitPlayerDpos  NewCamLimitPlayerDpos on StdCam [bosscam]
 *   NewCamLimitPlayerDpos  zeroes or slides a player's move that would leave
 *                          the view frustum; 5 if clipped, else 1 [bosscam]
 *   UpdateCam              one play-camera step: history rings, yaw/pitch
 *                          toward the nearest transmitter, CalcDist, view and
 *                          projection; nonzero while still moving
 *   StdCamUpdate           per-frame entry [main.c]: only in MG_PLAY; scripted
 *                          state 1 runs StdCamStartUpdate, a frozen StdCam
 *                          re-applies its projection once, else UpdateCam
 *   StdCamStartUpdate      level-start move from the current view to the
 *                          StartTransmitter view over MAX_ZOOM_FRAMES
 *   StdCamAddAvgArrow      show (arg != 0) or remove the CamAvgPosArrow arrow
 *                          [items.c ShowCameras]
 *   StdCamReturn           re-applies StdCam's view and projection [bosscam]
 *   StdCamFreeze           resetStdCam = 1 [bosscam]
 *   CalcDist               distance that keeps all live players in the frustum
 *   CalcFrustrumNormals    the 4 frustum plane normals [CalcDist, bosscam]
 *   StdCamInit             StdCam = &StdCamera, then reset and place it
 *                          [StdCamUpdate, gamemain]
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
 *   DebugCamControlInputs  joycam_levels bits -> debug camera motion
 *   DebugCamInit           DebugCam = &DebugCamera, reset [view.c]
 *   CamReset               zero a camera; yaw pi, zoom pi/3
 *
 * .rodata: sZeroLook, then the "CAM Y:" debug HUD format (0x801137D0) and
 * CalcDist's FatalErrorC text (0x80113808).
 */


typedef NcVec3 Vec3;


/* View of Player (code/game/player.h, 0x335C): the fields the camera reads.
 * 0x14..0x74 of Player is an OBJGRP (worldmat, attn_pos, coll_pos). */
#ifdef PC_PTR8 /* Player's own places */
#include <stddef.h>
typedef struct NcPlayer {
    u8  _000[offsetof(Player, pos)];
    f32 pos[3];
    u8  _050[offsetof(Player, col_pos) - offsetof(Player, pos) - 12];
    f32 campos[3];
    u8  _060[offsetof(Player, effectpos) - offsetof(Player, col_pos) - 12];
    Vec3 clip_pos;
    u8  _070[offsetof(Player, saved_pos) - offsetof(Player, effectpos) - 12];
    f32 altpos[3];
    s32 state;
    u8  _0EC[offsetof(Player, col_radius) - offsetof(Player, state) - 4];
    f32 collision_radius;
    f32 collision_height;
    u8  _858[offsetof(Player, floor_base) - offsetof(Player, col_height) - 4];
    f32 floor_y;
    u8  _8B8[offsetof(Player, floor_cur) - offsetof(Player, floor_base) - 4];
    f32 camera_floor_y;
    u8  _8D0[offsetof(Player, hud_flags) - offsetof(Player, floor_cur) - 4];
    s16 ncflags;
    u8  _966[sizeof(Player) - offsetof(Player, hud_flags) - 2];
} __attribute__((aligned(8))) NcPlayer;
typedef char nc_player_check[offsetof(NcPlayer, state) == offsetof(Player, state) && offsetof(NcPlayer, collision_height) == offsetof(Player, col_height) &&
                             offsetof(NcPlayer, ncflags) == offsetof(Player, hud_flags) && sizeof(NcPlayer) == sizeof(Player) ? 1 : -1];
#else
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
#endif

/* .bss (Xbox NEWCAM.OBJ statics) */
static struct newcam  DebugCamera;
static struct newcam  StdCamera;

typedef struct NcBlk16 { u32 w[4]; } NcBlk16;
static const NcBlk16 sZeroLook = {{0, 0, 0, 0}};  /* zero position passed to add_arrow for CamAvgPosArrow */

/* .sdata (definition order) */
s32 CAM_HIST_SIZE = 9; /* history ring length; also the stationary updates CalcDestination waits for */
s32 MAX_ZOOM_FRAMES = 10;
f32 ZOOM_ADJUST = 10.0f;
f32 MAX_ZOOM_ADJUST = 4.0f;
s32 ADJUST_SPF = 1;
f32 ADJUST_MAX_RAD = 0.9375f; /* scales camera_data maxrad in UpdateCam */
f32 ADJUST_MAX_RAD_1PLAYER = 0.8f;
s32 CAM_ROT_FRAMES = 50; /* LimitYawPitch turns over this many frames */
f32 CAM_EPSILON = 0.0001f; /* NewCamLimitPlayerDpos drops a slid move with |vel.n| > CAM_EPSILON*|vel| */
s32 CurTransmitter = -1; /* GetTransmitter (XZ) choice */
s32 Cur3DTransmitter = -1; /* GetTransmitter3D choice; its arrow blinks */
f32 spfmul = 0.5f; /* debug-camera speed ramp factor */

/* .sbss (emitted in reverse definition order) */
s32       resetStdCam; /* StdCam freeze flag */
s32       camPerformanceTest;
u32       oldlevels; /* previous input bitmask (accel ramp) */
u32       joycam_levels; /* debug-camera input bitmask */
s32       newcam_mode; /* debug-camera controls enable */
s32       newcam_inited; /* DebugCam set up */
void*     CamAvgPosArrow; /* debug arrow at the players' center (StdCamAddAvgArrow) */
u8        curTransAlpha;
s32       ZOOM_FRAMES;
struct newcam* StdCam;
struct newcam* DebugCam; /* pointer to the live debug camera */

s32 StdCamLimitPlayerDpos(NcPlayer* pp, f32* dpos, s32 slideok) {
    return NewCamLimitPlayerDpos(StdCam, pp, dpos, slideok);
}

s32 NewCamLimitPlayerDpos(struct newcam *cam, NcPlayer *pp, f32 *dpos, s32 slideok) {
    f32 relNextPos[3];
    f32 relFeetPos[3];
    f32 c[3];
    f32 end[3];
    f32 hit[3];
    f32 n[3];
    f32 pl[3]; /* frame space: removing it shrinks the frame by 16 */
    f32 *pos;
    f32 dy;
    s32 res;
    s32 i;
    f32 *ap;

    /* c = camera eye = attn - lookdir * cur_max_dist */
    dy = dpos[1];
    c[0] = cam->lookdir.x * -cam->cur_max_dist + cam->attn.x;
    c[1] = cam->lookdir.y * -cam->cur_max_dist + cam->attn.y;
    c[2] = cam->lookdir.z * -cam->cur_max_dist + cam->attn.z;
    ap = pp->pos;
    relNextPos[0] = ap[0] + dpos[0];
    relNextPos[1] = (ap[1] + dpos[1]) - c[1];
    relNextPos[2] = (ap[2] + dpos[2]) - c[2];
    relNextPos[0] -= c[0];
    pos = &pp->clip_pos.x;
    relFeetPos[0] = pos[0] + dpos[0];
    relFeetPos[1] = (pos[1] + dpos[1]) - c[1];
    relFeetPos[0] -= c[0];
    relFeetPos[2] = (pos[2] + dpos[2]) - c[2];
    res = 1;
    for (i = 0; i < 4; i++) {
        if (i == 3) {
            relFeetPos[0] = relNextPos[0];
            relFeetPos[1] = relNextPos[1];
            relFeetPos[2] = relNextPos[2];
        }
        if (relFeetPos[0] * cam->normal[i].normal.x + relFeetPos[1] * cam->normal[i].normal.y + relFeetPos[2] * cam->normal[i].normal.z > 0.0) {
            res = 5;
            n[0] = cam->normal[i].normal.x;
            n[1] = 0.0f;
            n[2] = cam->normal[i].normal.z;
            NormalVector(n);
            if (dpos[0] * cam->normal[i].normal.x + dpos[1] * cam->normal[i].normal.y + dpos[2] * cam->normal[i].normal.z > 0.0) {
                dy = 0.0f;
                if (slideok == 0) {
                    dpos[0] = dy;
                    dpos[1] = dy;
                    dpos[2] = dy;
                } else {
                    f32 t = -(dpos[0] * n[0] + dpos[1] * n[1] + dpos[2] * n[2]);
                    dpos[0] = n[0] * t + dpos[0];
                    dpos[1] = n[1] * t + dpos[1];
                    dpos[2] = n[2] * t + dpos[2];
                    end[0] = pos[0] + dpos[0];
                    end[1] = pos[1] + dpos[1];
                    end[2] = pos[2] + dpos[2];
                    if (PlayerWallCollide(pos, end, hit, pp->collision_radius) != 0 ||
                        PlayerCollideFloor((Player *)pp, pos, dpos, 1, pp->collision_radius, pp->collision_height) <= 0) {
                        dpos[0] = 0.0f;
                        dpos[1] = 0.0f;
                        dpos[2] = 0.0f;
                    }
                    {
                        f32 dot = dpos[0] * cam->normal[i].normal.x + dpos[1] * cam->normal[i].normal.y + dpos[2] * cam->normal[i].normal.z;
                        if (dot * dot > CAM_EPSILON * CAM_EPSILON * (dpos[0] * dpos[0] + dpos[1] * dpos[1] + dpos[2] * dpos[2])) {
                            dpos[0] = 0.0f;
                            dpos[1] = 0.0f;
                            dpos[2] = 0.0f;
                        }
                    }
                    if (player_water_wobj != 0) {
                        pp->camera_floor_y = player_water_y;
                    } else {
                        pp->camera_floor_y = pp->floor_y;
                    }
                }
            }
        }
    }
    dpos[1] = dy;
    return res;
}


static inline void TransGetYawPitch(TRANSMITTER *transmitter, f32 *yaw, f32 *pitch) {
    f64 a;
    f32 lim;

    if (transmitter != NULL) {
        a = transmitter->pyr[1];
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
    if (transmitter != NULL) {
        *pitch = -transmitter->pyr[0];
    } else {
        *pitch = 0.0f;
    }
    if (NumInGamePlayers > 1) {
        lim = -level_data->camera->minpitch;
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

static inline void CalcLookdirCopy(f32 yaw, Vec3 *lookdir, f32 pitch) {
    YawVec3(fvector, (f32 *)lookdir, -yaw);
    PitchVec3((f32 *)lookdir, (f32 *)lookdir, -pitch);
}

/* PS2/Xbox CamUpdate (no GC symbol: inlined; same calls in the same order). */
static inline void CamUpdate(struct newcam *cam) {
    CalcLookdirCopy(cam->yaw, &cam->lookdir, cam->pitch);
    DoShake((f32 *)&cam->pos, (f32 *)&cam->attn);
    cam->pos.x = cam->lookdir.x * -cam->dist + cam->attn.x;
    cam->pos.y = cam->lookdir.y * -cam->dist + cam->attn.y;
    cam->pos.z = cam->lookdir.z * -cam->dist + cam->attn.z;
    CamLookInDir(&cam->lookdir.x, cam);
    CopyMat4((f32 *)cam, &Cam[0].mat[0][0]);
    Cam[0].wpos[0] = cam->pos.x;
    Cam[0].wpos[1] = cam->pos.y;
    Cam[0].wpos[2] = cam->pos.z;
    Cam[0].attn[0] = cam->attn.x;
    Cam[0].attn[1] = cam->attn.y;
    Cam[0].attn[2] = cam->attn.z;
    MBCameraUpdate(&cam->pos.x, (f32 *)cam);
    MBWindowZoom(cam->hang);
    if (cam->aspect > 0.0) {
        MBWindowProjection(0.31830988614222805 * (180.0 * cam->hang), 1.0 / cam->aspect);
    }
    if (AuxLevels & 1) {
        xyprintfc(0xFFFF00, 1, 0x20, "CAM Y:%.0f P:%.0f D:%.2f(%.2f)  ATN:%.1f %.1f %.1f  ",
                    0.31830988614222805 * (180.0 * cam->yaw),
                    0.31830988614222805 * (180.0 * cam->pitch),
                    cam->dist, cam->viewdist, cam->attn.x, cam->attn.y, cam->attn.z);
    }
}


/* PS2/Xbox LimitTranslate (no GC symbol: inlined). accl is not read. */
static inline s32 LimitTranslate(struct newcam *cam, f32 *accl) {
    f32 vel[3];
    f32 desiredVel[3];
    s8 i;

    vel[0] = 0.0f;
    vel[1] = 0.0f;
    vel[2] = 0.0f;
    for (i = cam->histIndex; i < cam->histIndex + CAM_HIST_SIZE; i++) {
        desiredVel[0] = cam->histAttnPos[i % CAM_HIST_SIZE].x - cam->attn.x;
        desiredVel[1] = cam->histAttnPos[i % CAM_HIST_SIZE].y - cam->attn.y;
        desiredVel[2] = cam->histAttnPos[i % CAM_HIST_SIZE].z - cam->attn.z;
        vel[0] += desiredVel[0];
        vel[1] += desiredVel[1];
        vel[2] += desiredVel[2];
    }
    SetScaledVec3(vel, vel[0], vel[1], vel[2], 1.0 / CAM_HIST_SIZE);
    cam->attn.x += vel[0];
    cam->attn.y += vel[1];
    cam->attn.z += vel[2];
    return 0.0 != vel[0] || 0.0 != vel[1] || 0.0 != vel[2];
}

/* PS2/Xbox LimitDist (no GC symbol: inlined). accl is not read. */
static inline s32 LimitDist(struct newcam *cam, f32 accl) {
    f32 sum;
    s8 i;

    sum = 0.0f;
    for (i = cam->histIndex; i < cam->histIndex + CAM_HIST_SIZE; i++) {
        sum += cam->histDist[i % CAM_HIST_SIZE] - cam->dist;
    }
    sum *= 1.0 / CAM_HIST_SIZE;
    cam->dist += sum;
    return 0.0 != sum;
}

#ifdef PLATFORM_PC
/* ---- the original's camera at every frame rate ----
 * The GameCube's camera stands at the average of its last nine frames' targets, a quarter of a second at 30 fps but far
 * less with shorter frames. Here the targets are kept with their times, and the camera averages the same length of time.
 * The game's own ring of nine stays filled in, one entry per GameCube frame: whoever writes to it (the start of a level,
 * party.c) is followed from there. */
#define TRAIL_SIZE 256
#define TRAIL_TICKS 16.0   /* from the first to the last of nine frames, in 60 Hz ticks */
typedef struct TrailPoint { f64 at; f32 v[4]; } TrailPoint;   /* target x y z, distance */
static TrailPoint pc_trail[TRAIL_SIZE];
static s32 pc_trail_n;             /* points so far; the newest is at (n - 1) % TRAIL_SIZE */
static f64 pc_trail_now;
static struct { NcVec3 pos[9]; f32 dist[9]; s32 index; } pc_trail_ring;   /* the game's ring as left here */
static s32 pc_trail_on;            /* set around StdCamUpdate's own update: the only one that takes a frame's time */
static f32 pc_zoom_done;           /* StdCamStartUpdate's frames so far, with the fraction */

static s32 pc_cam_original(void) {
    return gfx_game_fps() != 30;
}

static TrailPoint *pc_trail_point(s32 back) {   /* 0: the newest */
    return &pc_trail[(pc_trail_n - 1 - back) % TRAIL_SIZE];
}

/* before UpdateCam puts the new target in the ring */
static void pc_trail_begin(struct newcam *cam) {
    s32 i;
    if (pc_trail_n > 0 && memcmp(pc_trail_ring.pos, cam->histAttnPos, sizeof pc_trail_ring.pos) == 0 &&
        memcmp(pc_trail_ring.dist, cam->histDist, sizeof pc_trail_ring.dist) == 0 && pc_trail_ring.index == cam->histIndex) {
        return;
    }
    pc_trail_n = 0;
    pc_trail_now = 0.0;
    for (i = 1; i <= CAM_HIST_SIZE; i++) {   /* the oldest first */
        s32 k = (cam->histIndex + i) % CAM_HIST_SIZE;
        TrailPoint *p = &pc_trail[pc_trail_n++];
        p->at = 2.0 * (i - CAM_HIST_SIZE);
        p->v[0] = cam->histAttnPos[k].x;
        p->v[1] = cam->histAttnPos[k].y;
        p->v[2] = cam->histAttnPos[k].z;
        p->v[3] = cam->histDist[k];
    }
}

static void pc_trail_add(const f32 *target) {
    TrailPoint *p;
    f32 dist = pc_trail_point(0)->v[3];
    pc_trail_now += vb_elapsed_f;
    if (pc_trail_now - pc_trail_point(1)->at >= 0.1) {   /* closer together than that, the newest one moves on */
        pc_trail_n++;
        if (pc_trail_n > 2 * TRAIL_SIZE) {
            pc_trail_n -= TRAIL_SIZE;
        }
    }
    p = pc_trail_point(0);
    p->at = pc_trail_now;
    p->v[0] = target[0];
    p->v[1] = target[1];
    p->v[2] = target[2];
    p->v[3] = dist;
}

static s32 pc_trail_count(void) {
    return pc_trail_n < TRAIL_SIZE ? pc_trail_n : TRAIL_SIZE;
}

/* value c at a time; before the first point: the first */
static f32 pc_trail_at(s32 c, f64 at) {
    s32 i, n = pc_trail_count();
    for (i = 0; i + 1 < n; i++) {
        const TrailPoint *b = pc_trail_point(i), *a = pc_trail_point(i + 1);
        if (at >= a->at) {
            return b->at > a->at ? a->v[c] + (b->v[c] - a->v[c]) * (f32)((at - a->at) / (b->at - a->at)) : b->v[c];
        }
    }
    return pc_trail_point(n - 1)->v[c];
}

/* value c's average over the last TRAIL_TICKS */
static f32 pc_trail_average(s32 c) {
    f64 from = pc_trail_now - TRAIL_TICKS, sum = 0.0, t1 = pc_trail_now;
    f32 v1 = pc_trail_point(0)->v[c];
    s32 i, n = pc_trail_count();
    for (i = 1; i < n && t1 > from; i++) {
        const TrailPoint *a = pc_trail_point(i);
        f64 t0 = a->at < from ? from : a->at;
        f32 v0 = a->at < from ? pc_trail_at(c, from) : a->v[c];
        sum += 0.5 * (v0 + v1) * (t1 - t0);
        t1 = t0;
        v1 = v0;
    }
    if (t1 > from) {
        sum += v1 * (t1 - from);
    }
    return (f32)(sum / TRAIL_TICKS);
}

/* the game's ring as the GameCube would have filled it */
static void pc_trail_end(struct newcam *cam) {
    s32 i;
    for (i = 0; i < CAM_HIST_SIZE; i++) {
        f64 at = pc_trail_now - 2.0 * (CAM_HIST_SIZE - 1 - i);
        cam->histAttnPos[i].x = pc_trail_at(0, at);
        cam->histAttnPos[i].y = pc_trail_at(1, at);
        cam->histAttnPos[i].z = pc_trail_at(2, at);
        cam->histDist[i] = pc_trail_at(3, at);
    }
    cam->histIndex = CAM_HIST_SIZE - 1;
    memcpy(pc_trail_ring.pos, cam->histAttnPos, sizeof pc_trail_ring.pos);
    memcpy(pc_trail_ring.dist, cam->histDist, sizeof pc_trail_ring.dist);
    pc_trail_ring.index = cam->histIndex;
}
#endif

s32 UpdateCam(struct newcam *cam) {
    f32 avgpos[4];
    TRANSMITTER *src;
    f32 yaw;
    f32 pitch;
    s32 turning;
    s32 moved;
    s32 zoomed;
    camera_data *inner;

    if (!CamGetPlayerAvgPos(avgpos, 5)) {
        return 1;
    }
#ifdef PLATFORM_PC
    if (pc_trail_on) {
        pc_trail_begin(cam);
        pc_trail_add(avgpos);
    }
#endif
    cam->histIndex = (cam->histIndex + 1) % CAM_HIST_SIZE;
    cam->histAttnPos[cam->histIndex].x = avgpos[0];
    cam->histAttnPos[cam->histIndex].y = avgpos[1];
    cam->histAttnPos[cam->histIndex].z = avgpos[2];
    CamGetPlayerAvgPos(avgpos, 2);
    src = GetTransmitter3D(avgpos);
    MBTreeSetAlpha(Transmitters[Cur3DTransmitter].node, curTransAlpha, 0);
    curTransAlpha += 8;
    if (CamAvgPosArrow != NULL) {
        CopyMat4(unitmat, CamAvgPosArrow);
        ((f32 *)CamAvgPosArrow)[12] = avgpos[0];
        ((f32 *)CamAvgPosArrow)[13] = avgpos[1];
        ((f32 *)CamAvgPosArrow)[14] = avgpos[2];
    }
    TransGetYawPitch(src, &yaw, &pitch);
    turning = LimitYawPitch(yaw, pitch, cam);

    /* PS2 passes &MAX_ATTN_ACCL and MAX_DIST_ACCL; neither is read and GC has
     * neither variable, so NULL and 0.0f stand in for them */
#ifdef PLATFORM_PC
    if (pc_trail_on) {
        cam->attn.x = pc_trail_average(0);
        cam->attn.y = pc_trail_average(1);
        cam->attn.z = pc_trail_average(2);
        moved = 1;
    } else
#endif
    moved = LimitTranslate(cam, NULL);

    inner = level_data->camera;
    if (inner->minrad >= inner->maxrad) {
        cam->cur_max_dist = inner->minrad;
    } else if (NumInGamePlayers == 1 && camPerformanceTest == 0) {
        cam->cur_max_dist = inner->minrad * ADJUST_MAX_RAD_1PLAYER;
#ifdef PLATFORM_PC
    /* the tower's realm areas (delay 20 and 25) bring the camera closer with several heroes: here they keep the
     * distance of the rest of the tower */
    } else if (src->delay == 0 || CurWorld == 13) {
#else
    } else if (src->delay == 0) {
#endif
        cam->cur_max_dist = inner->maxrad * ADJUST_MAX_RAD;
    } else {
        cam->cur_max_dist = src->delay;
    }
    cam->histDist[cam->histIndex] =
        CalcDist(&cam->lookdir, &cam->histAttnPos[cam->histIndex], cam->normal, cam->yaw, cam->cur_max_dist);

#ifdef PLATFORM_PC
    if (pc_trail_on) {
        pc_trail_point(0)->v[3] = cam->histDist[cam->histIndex];
        cam->dist = pc_trail_average(3);
        zoomed = 1;
        pc_trail_end(cam);
    } else
#endif
    zoomed = LimitDist(cam, 0.0f);

    CamUpdate(cam);
    return zoomed || turning || moved;
}


s32 StdCamUpdate(void) {
    s32 skipUpdate;

    if (paused != 0 || VB_SMOOTH(vb_elapsed) == 0) {
        return 1;
    }
    if (StdCam == NULL) {
        StdCamInit(0);
    }
    if (game_mode != 0x4010) {
        skipUpdate = 1;
    } else {
        if (cam_wait > 2) {
            cam_wait = 2;
        }
        write_stage_info(cam_wait);
        if (cam_wait == 1) {
            StdCamStartUpdate();
        }
        skipUpdate = cam_wait > 0;
    }
    if (skipUpdate != 0) {
        return 1;
    }
    if (resetStdCam != 0) {
        resetStdCam = 0;
        MBCameraUpdate(&StdCam->pos.x, (f32 *)StdCam);
        MBWindowZoom(StdCam->hang);
        if (StdCam->aspect > 0.0) {
            MBWindowProjection(0.31830988614222805 * (180.0 * StdCam->hang), 1.0 / StdCam->aspect);
        }
        return 1;
    }
#ifdef PLATFORM_PC
    pc_trail_on = pc_cam_original();
#endif
    UpdateCam(StdCam);
#ifdef PLATFORM_PC
    pc_trail_on = 0;
    party_frame();
#endif
    return 1;
}


/* Xbox CalcDestination (an outlined local there; inlined here, and copied as
 * CalcDestinationCopy for StdCamInit): run UpdateCam until CAM_HIST_SIZE
 * updates in a row report no movement, at most 100 times. */
static inline void CalcDestination(struct newcam* cam)
{
    s32 result;
    s32 iterations;
    s32 successes;

    iterations = 0;
    successes = 0;

    while (successes < CAM_HIST_SIZE && iterations < 100) {
        result = UpdateCam(cam);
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
 * StdCamStartUpdate -- scripted-camera-path update (StdCamUpdate's game_mode 0x4010
 * sub-state 1).  On the first frame (ZOOM_FRAMES == MAX_ZOOM_FRAMES) it builds a
 * scratch camera at StartTransmitter, converges it, and derives the
 * per-frame yaw/pitch/distance/attention rates to walk the live camera over
 * MAX_ZOOM_FRAMES frames; every frame it integrates those rates, re-rings the
 * history, and pushes the result out.  When ZOOM_FRAMES reaches 0 it
 * runs 9 more UpdateCam ticks and clears start_of_stage and
 * cam_wait.
 * [caller: StdCamUpdate]
 */
void StdCamStartUpdate(void) {
    struct newcam dCam;
    u8 unused[52];
    f64 d;
    s32 i;
#ifdef PLATFORM_PC
    f32 part = 1.0f;   /* of one of the original's 11 steps */
#define ZOOM_STEP(v) (v) * part
#else
#define ZOOM_STEP(v) v
#endif

#ifdef PLATFORM_PC
    if (ZOOM_FRAMES == MAX_ZOOM_FRAMES) {
        pc_zoom_done = 0.0f;
    }
    if (pc_cam_original()) {
        part = pc_frames30;
        if (part > MAX_ZOOM_FRAMES + 1 - pc_zoom_done) {
            part = MAX_ZOOM_FRAMES + 1 - pc_zoom_done;
        }
    }
#endif
    if (ZOOM_FRAMES == MAX_ZOOM_FRAMES) {
        CamReset(&dCam);
        CamInit(&dCam, StartTransmitter);

        CalcDestination(&dCam);

        if ((d = dCam.yaw - StdCam->yaw) > 3.141592654) {
            d -= 6.283185308;
        } else if (d <= -3.141592654) {
            d = 6.283185308 + d;
        }
        StdCam->yaw_vel = d / MAX_ZOOM_FRAMES;

        if ((d = dCam.pitch - StdCam->pitch) > 3.141592654) {
            d -= 6.283185308;
        } else if (d <= -3.141592654) {
            d = 6.283185308 + d;
        }
        StdCam->pitch_vel = d / MAX_ZOOM_FRAMES;

        StdCam->dist_vel =
            (dCam.dist - StdCam->dist) / MAX_ZOOM_FRAMES;

        StdCam->attn_vel_dir.x =
            dCam.attn.x - StdCam->attn.x;
        StdCam->attn_vel_dir.y =
            dCam.attn.y - StdCam->attn.y;
        StdCam->attn_vel_dir.z =
            dCam.attn.z - StdCam->attn.z;
        StdCam->attn_vel_dir.x =
            StdCam->attn_vel_dir.x * (1.0 / MAX_ZOOM_FRAMES);
        StdCam->attn_vel_dir.y =
            StdCam->attn_vel_dir.y * (1.0 / MAX_ZOOM_FRAMES);
        StdCam->attn_vel_dir.z =
            StdCam->attn_vel_dir.z * (1.0 / MAX_ZOOM_FRAMES);
    }

    if ((d = StdCam->yaw + ZOOM_STEP(StdCam->yaw_vel)) > 3.141592654) {
        d -= 6.283185308;
    } else if (d <= -3.141592654) {
        d = 6.283185308 + d;
    }
    StdCam->yaw = d;

    if ((d = StdCam->pitch + ZOOM_STEP(StdCam->pitch_vel)) > 3.141592654) {
        d -= 6.283185308;
    } else if (d <= -3.141592654) {
        d = 6.283185308 + d;
    }
    StdCam->pitch = d;

    StdCam->dist += ZOOM_STEP(StdCam->dist_vel);
    StdCam->attn.x =
        StdCam->attn.x + ZOOM_STEP(StdCam->attn_vel_dir.x);
    StdCam->attn.y =
        StdCam->attn.y + ZOOM_STEP(StdCam->attn_vel_dir.y);
    StdCam->attn.z =
        StdCam->attn.z + ZOOM_STEP(StdCam->attn_vel_dir.z);

    StdCam->histIndex =
        (StdCam->histIndex + 1) % CAM_HIST_SIZE;
    StdCam->histAttnPos[StdCam->histIndex].x =
        StdCam->attn.x;
    StdCam->histAttnPos[StdCam->histIndex].y =
        StdCam->attn.y;
    StdCam->histAttnPos[StdCam->histIndex].z =
        StdCam->attn.z;
    StdCam->histDist[StdCam->histIndex] =
        StdCam->dist;

    CamUpdate(StdCam);

#ifdef PLATFORM_PC
    pc_zoom_done += part;
    if (pc_cam_original()) {   /* the frame the original would be at; its first one only once */
        s32 left = MAX_ZOOM_FRAMES - (s32)pc_zoom_done;
        ZOOM_FRAMES = pc_zoom_done >= MAX_ZOOM_FRAMES + 0.999f ? 0 : left > 1 ? left : 1;
    }
#endif
    if (ZOOM_FRAMES <= 0) {
        for (i = 0; i < 9; i++) {
            UpdateCam(StdCam);
            pbUpdateMatricies();
        }
        ZOOM_FRAMES--;
        start_of_stage = 0;
        cam_wait = 0;
    }
    ZOOM_FRAMES--;
}


#define NC_DOT(a, b) \
    ((a)->x * (b)->x + (a)->y * (b)->y + (a)->z * (b)->z)


#undef NC_DOT


void StdCamAddAvgArrow(s32 cam_arrows_on) {
    u8 buf[0x40];
    NcBlk16 sp;

    sp = sZeroLook;
    if (cam_arrows_on != 0) {
        if (CamAvgPosArrow == NULL) {
            CamAvgPosArrow = add_arrow(2, 1, 0, fvector, (f32 *)&sp, (f32 *)buf);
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
    MBCameraUpdate(&StdCam->pos.x, (f32 *)StdCam);
    MBWindowZoom(StdCam->hang);
    t = StdCam->aspect;
    if (t > 0.0) {
        MBWindowProjection(0.31830988614222805 * (180.0 * StdCam->hang), 1.0 / t);
    }
}

void StdCamFreeze(void) {
    resetStdCam = 1;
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
#ifdef PLATFORM_PC
    if (party_apart(p - (NcPlayer *)players) || net_camera_skips(p - (NcPlayer *)players)) {
        return 0;
    }
#endif
    if (!(p->ncflags & 0x20) && CalcDistPlayerStateLive(p)) {
        ok = 1;
    }
    return ok;
}

f32 CalcDist(Vec3 *lookdir, Vec3 *attn, NcPlane *normal, f32 yaw, f32 maxDist) {
    f32 dist;
    f32 invDenom;
    f32 nDotAttn;
    f32 c;
    f32 t;
    f32 u;
    f32 *hi;
    f32 *lo;
    NcPlayer *e;
    s32 i;
    s32 j;

    CalcFrustrumNormals(lookdir, attn, normal, yaw);
    if (level_data->camera->minrad == level_data->camera->maxrad) {
        return level_data->camera->minrad;
    }
    if (NumInGamePlayers == 1) {
        if (camPerformanceTest != 0) {
            return maxDist + MAX_ZOOM_ADJUST;
        }
        return level_data->camera->minrad;
    }
    dist = 0.0f;
    for (i = 0; i < 4; i++) {
        invDenom = 1.0f / CalcDistDotVec(*lookdir, normal[i].normal);
        nDotAttn = CalcDistDotVec(*attn, normal[i].normal);
        for (j = 0; j < MAX_PLAYERS; j++) {
            e = &((NcPlayer *)players)[j];
            if (CalcDistPlayerValid(e)) {
                hi = e->campos;
                lo = e->pos;
                t = CalcDistPlaneDist(hi, &normal[i].normal, nDotAttn, invDenom);
                t = dist > t ? dist : t;
                u = invDenom * (nDotAttn - CalcDistDotPt(lo, normal[i].normal));
                t = t > u ? t : u;
                dist = t;
            }
        }
    }
    if (level_data == NULL || level_data->camera == NULL) {
        FatalErrorC("level_data or level_data->camera NULL", 0x800000);
    }
    c = level_data->camera->minrad;
    if (dist <= c - ZOOM_ADJUST && c < maxDist) {
        return c;
    }
    if (dist <= maxDist - ZOOM_ADJUST) {
        return dist + ZOOM_ADJUST;
    }
    if (dist <= maxDist - MAX_ZOOM_ADJUST) {
        return maxDist;
    }
    return dist + MAX_ZOOM_ADJUST;
}

/* lookdir is the look direction, yaw the camera yaw: v = lvector turned by
 * -yaw (right), c = lookdir x v (up); scaled by tan(hviewang/2) and
 * tan(vviewang/2) of MboxWinPtr they give the 4 frustum edge directions,
 * whose neighbouring cross products are the plane normals. */
void CalcFrustrumNormals(Vec3 *lookdir, Vec3 *attn, NcPlane *normal, f32 yaw) {
    Vec3 v;
    Vec3 c;
    Vec3 a;
    Vec3 b;
    Vec3 d;
    Vec3 e;
    f32 sx, sy;

    YawVec3(lvector, (f32 *)&v, -yaw);
    c.x = lookdir->y * v.z - lookdir->z * v.y;
    c.y = lookdir->z * v.x - lookdir->x * v.z;
    c.z = lookdir->x * v.y - lookdir->y * v.x;
    sx = tan(MboxWinPtr->hviewang / 2.0);
    sy = tan(MboxWinPtr->vviewang / 2.0);
    v.x *= sx;
    v.y *= sx;
    v.z *= sx;
    c.x *= sy;
    c.y *= sy;
    c.z *= sy;

    a.x = lookdir->x + v.x;
    a.y = lookdir->y + v.y;
    a.z = lookdir->z + v.z;
    a.x += c.x;
    a.y += c.y;
    a.z += c.z;
    b.x = lookdir->x - v.x;
    b.y = lookdir->y - v.y;
    b.z = lookdir->z - v.z;
    b.x += c.x;
    b.y += c.y;
    b.z += c.z;
    d.x = lookdir->x + v.x;
    d.y = lookdir->y + v.y;
    d.z = lookdir->z + v.z;
    d.x -= c.x;
    d.y -= c.y;
    d.z -= c.z;
    e.x = lookdir->x - v.x;
    e.y = lookdir->y - v.y;
    e.z = lookdir->z - v.z;
    e.x -= c.x;
    e.y -= c.y;
    e.z -= c.z;

    normal[0].normal.x = b.y * a.z - b.z * a.y;
    normal[0].normal.y = b.z * a.x - b.x * a.z;
    normal[0].normal.z = b.x * a.y - b.y * a.x;
    normal[1].normal.x = a.y * d.z - a.z * d.y;
    normal[1].normal.y = a.z * d.x - a.x * d.z;
    normal[1].normal.z = a.x * d.y - a.y * d.x;
    normal[2].normal.x = e.y * b.z - e.z * b.y;
    normal[2].normal.y = e.z * b.x - e.x * b.z;
    normal[2].normal.z = e.x * b.y - e.y * b.x;
    normal[3].normal.x = d.y * e.z - d.z * e.y;
    normal[3].normal.y = d.z * e.x - d.x * e.z;
    normal[3].normal.z = d.x * e.y - d.y * e.x;
}


static inline void TransGetYawPitchCopy(TRANSMITTER *transmitter, f32 *yaw, f32 *pitch) {
    f64 a;
    f32 lim;

    if (transmitter != NULL) {
        a = transmitter->pyr[1];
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
    if (transmitter != NULL) {
        *pitch = -transmitter->pyr[0];
    } else {
        *pitch = 0.0f;
    }
    if (NumInGamePlayers > 1) {
        lim = -level_data->camera->minpitch;
        *pitch = *pitch < lim ? *pitch : lim;
    }
}

static inline void CalcLookdir(f32 yaw, Vec3 *lookdir, f32 pitch) {
    YawVec3(fvector, (f32 *)lookdir, -yaw);
    PitchVec3((f32 *)lookdir, (f32 *)lookdir, -pitch);
}

static inline void StdCamUpdateProjection(void) {
    MBCameraUpdate(&StdCam->pos.x, (f32 *)StdCam);
    MBWindowZoom(StdCam->hang);
    if (StdCam->aspect > 0.0) {
        MBWindowProjection(0.31830988614222805 * (180.0 * StdCam->hang), 1.0 / StdCam->aspect);
    }
}

static inline void CalcDestinationCopy(struct newcam *cam) {
    s32 i;
    s32 n;
    s32 r;

    i = 0;
    n = 0;
    while (n < CAM_HIST_SIZE && i < 100) {
        r = UpdateCam(cam);
        pbUpdateMatricies();
        if (r != 0) {
            n = 0;
        } else {
            n++;
        }
        i++;
    }
}

void StdCamInit(s32 comeback) {
    f32 avgpos[5];
    TRANSMITTER *src;

    StdCam = &StdCamera;
    if (comeback != 0) {
        CamReset(StdCam);
        CamGetPlayerAvgPos(avgpos, 2);
        src = GetTransmitter3D(avgpos);
        TransGetYawPitchCopy(src, &StdCam->yaw, &StdCam->pitch);
        CalcLookdir(StdCam->yaw, &StdCam->lookdir, StdCam->pitch);
        StdCam->attn.x = avgpos[0];
        StdCam->attn.y = avgpos[1];
        StdCam->attn.z = avgpos[2];
        StdCam->dist = level_data->camera->minrad;
        StdCam->cur_max_dist = level_data->camera->maxrad;
        StdCam->pos.x = StdCam->lookdir.x * -StdCam->dist + StdCam->attn.x;
        StdCam->pos.y = StdCam->lookdir.y * -StdCam->dist + StdCam->attn.y;
        StdCam->pos.z = StdCam->lookdir.z * -StdCam->dist + StdCam->attn.z;
        CamLookInDir(&StdCam->lookdir.x, StdCam);
        StdCamUpdateProjection();
        pbUpdateMatricies();
        CalcDestinationCopy(StdCam);
    } else {
        CamReset(StdCam);
        CamInit(StdCam, StartTransmitter);
    }
}


#ifdef PLATFORM_PC /* this unit's own static copy, apart from controls.c's sqrtf (controls.h) */
#define sqrtf newcam_sqrtf
#endif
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

void CamInit(struct newcam *cam, TRANSMITTER *transmitter) {
    f32 yaw;
    f32 pitch;
    f32 avgpos[10];
    f32 dx, dy, dz;
    f32 lim;
    camera_data *inner;

    if (transmitter != NULL) {
        f64 a = transmitter->pyr[1];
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
    if (transmitter != NULL) {
        pitch = -transmitter->pyr[0];
    } else {
        pitch = 0.0f;
    }
    if (NumInGamePlayers > 1) {
        lim = -level_data->camera->minpitch;
        pitch = pitch < lim ? pitch : lim;
    }
    YawVec3(fvector, (f32 *)&cam->lookdir, -yaw);
    PitchVec3(&cam->lookdir.x, &cam->lookdir.x, -pitch);
    cam->yaw = yaw;
    cam->pitch = pitch;
    if (transmitter != NULL) {
        cam->pos.x = transmitter->pos[0];
        cam->pos.y = transmitter->pos[1];
        cam->pos.z = transmitter->pos[2];
    }
    inner = level_data->camera;
    cam->cur_max_dist = inner->maxrad;
    CamLookInDir(&cam->lookdir.x, cam);
    MBCameraUpdate(&cam->pos.x, (f32 *)cam);
    MBWindowZoom(cam->hang);
    if (cam->aspect > 0.0) {
        MBWindowProjection(0.31830988614222805 * (180.0 * cam->hang), 1.0 / cam->aspect);
    }
    CamGetPlayerAvgPos(avgpos, 4);
    dx = cam->pos.x - avgpos[0];
    dy = cam->pos.y - avgpos[1];
    dz = cam->pos.z - avgpos[2];
    cam->dist = sqrtf(dx * dx + dy * dy + dz * dz);
    cam->attn.x = cam->lookdir.x * cam->dist + cam->pos.x;
    cam->attn.y = cam->lookdir.y * cam->dist + cam->pos.y;
    cam->attn.z = cam->lookdir.z * cam->dist + cam->pos.z;
}

f32 GetPlayerAvgPos(f32 *avgpos, f32 *minp, f32 *maxp, s32 mode) {
    f32 count;
    f32 min[3];
    f32 max[3];
    s32 i;
    s32 j;
    f32 *pos;

    avgpos[2] = avgpos[1] = avgpos[0] = count = 0.0f;
    max[0] = -1e20f;
    max[1] = -1e20f;
    max[2] = -1e20f;
    min[0] = 1e20f;
    min[1] = 1e20f;
    min[2] = 1e20f;
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (((NcPlayer *)players)[i].state == 1) {
            if (((NcPlayer *)players)[i].ncflags & 0x20) {
                pos = ((NcPlayer *)players)[i].altpos;
            } else {
                pos = ((NcPlayer *)players)[i].campos;
            }
            if (mode == 0) {
                avgpos[0] = pos[0] + avgpos[0];
                avgpos[1] = pos[1] + avgpos[1];
                avgpos[2] = pos[2] + avgpos[2];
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
        avgpos[0] = PlayerStartPos[0];
        avgpos[1] = PlayerStartPos[1];
        avgpos[2] = PlayerStartPos[2];
    } else {
        count = 1.0 / count;
        if (mode == 0) {
            avgpos[0] *= count;
            avgpos[1] *= count;
            avgpos[2] *= count;
        } else {
            for (j = 0; j < 3; j++) {
                avgpos[j] = 0.5 * (min[j] + max[j]);
            }
        }
    }
    if (minp != NULL) {
        minp[0] = min[0];
        minp[1] = min[1];
        minp[2] = min[2];
    }
    if (maxp != NULL) {
        maxp[0] = max[0];
        maxp[1] = max[1];
        maxp[2] = max[2];
    }
    if (mode == 2 && level_data != NULL && level_data->camera != NULL) {
        for (j = 0; j < 3; j++) {
            avgpos[j] = avgpos[j] < level_data->camera->min[j] ? level_data->camera->min[j]
                   : (avgpos[j] > level_data->camera->max[j] ? level_data->camera->max[j] : avgpos[j]);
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

inline s32 CamIsPlayerValid(NcPlayer *pp) {
    s32 ok = 0;
#ifdef PLATFORM_PC
    if (party_apart(pp - (NcPlayer *)players) || net_camera_skips(pp - (NcPlayer *)players)) {
        return 0;
    }
#endif
    if (!(pp->ncflags & 0x20) && CamIsPlayerStateLive(pp->state)) {
        ok = 1;
    }
    return ok;
}

inline s32 CamIsPlayerIndexValid(s32 i) {
    return CamIsPlayerValid(&((NcPlayer *)players)[i]);
}

s32 CamGetPlayerAvgPos(f32 *avgpos, s32 flags) {
    f32 pos[4];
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
    for (i = 0; i < MAX_PLAYERS; i++) {
        e = &((NcPlayer *)players)[i];
        if (CamIsPlayerIndexValid(i)) {
            count++;
            if (flags & 2) {
                if (flags & 1) {
                    MBWorldToScreen(a, e->pos);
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
                    MBWorldToScreen(b, e->campos);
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
        pos[j] = 0.5 * (min[j] + max[j]);
    }
    if (flags & 1) {
        MBScreenToWorld(avgpos, pos);
    } else {
        avgpos[0] = pos[0];
        avgpos[1] = pos[1];
        avgpos[2] = pos[2];
    }
    for (j = 0; j < 3; j++) {
        avgpos[j] = avgpos[j] < level_data->camera->min[j] ? level_data->camera->min[j]
               : (avgpos[j] > level_data->camera->max[j] ? level_data->camera->max[j] : avgpos[j]);
    }
    return count > 0;
}


static inline f32 EntDist(f32 *pos, TRANSMITTER *e) {
    f32 dx = pos[0] - e->pos[0];
    f32 dz = pos[2] - e->pos[2];
    f32 dist = fqdist(dx, dz);

    return dist;
}

TRANSMITTER *GetTransmitter(f32 *pos) {
    s32 i;
    s32 best = -1;
    f32 mindist = 0.0f;
    if (NumTransmitters <= 0) return NULL;
    for (i = 0; i < NumTransmitters; i++) {
        if (Transmitters[i].attract == 0 && i != CurTransmitter) {
            f32 d = EntDist(pos, &Transmitters[i]);
            if (best < 0 || d < mindist) {
                mindist = d;
                best = i;
            }
        }
    }
    if (CurTransmitter < 0) {
        CurTransmitter = best;
    } else {
        if (mindist <= 0.667 * EntDist(pos, &Transmitters[CurTransmitter])) {
            CurTransmitter = best;
        }
    }
    return &Transmitters[CurTransmitter];
}


static inline f32 EntDistSq(f32 *p, TRANSMITTER *e) {
    f32 dx = p[0] - e->pos[0];
    f32 dy = p[1] - e->pos[1];
    f32 dz = p[2] - e->pos[2];
    return dx * dx + dy * dy + dz * dz;
}


TRANSMITTER *GetTransmitter3D(f32 *pos) {
    f32 dx, dy, dz;
    s32 best = -1;
    f32 mindist2 = 0.0f;
    s32 cur;
    s32 i;
    if (NumTransmitters <= 0) {
        return NULL;
    }
    cur = Cur3DTransmitter;
    for (i = 0; i < NumTransmitters; i++) {
        if (Transmitters[i].attract == 0 && i != cur) {
            f32 d = EntDistSq(pos, &Transmitters[i]);
            if (best < 0 || d < mindist2) {
                mindist2 = d;
                best = i;
            }
        }
    }
    if (cur < 0) {
        Cur3DTransmitter = best;
    } else {
        TRANSMITTER *c = &Transmitters[cur];
        dx = pos[0] - c->pos[0];
        dy = pos[1] - c->pos[1];
        dz = pos[2] - c->pos[2];
        if (mindist2 <= 0.4444444444444444 * (dx * dx + dy * dy + dz * dz)) {
            MBTreeSetAlpha(c->node, 100, 0);
            Cur3DTransmitter = best;
        }
    }
    return &Transmitters[Cur3DTransmitter];
}


void DebugCamExtract(void) {
    if (newcam_inited == 0) {
        DebugCam = &DebugCamera;
        CamReset(DebugCam);
        newcam_inited = 1;
    }
    CopyMat3(MboxWinPtr->worldcammat.mat, (f32 *)DebugCam);
    DebugCam->pos.x = MboxWinPtr->worldcammat.pos[0];
    DebugCam->pos.y = MboxWinPtr->worldcammat.pos[1];
    DebugCam->pos.z = MboxWinPtr->worldcammat.pos[2];
    DebugCam->lookdir.x = ((f32 *)DebugCam)[8];
    DebugCam->lookdir.y = ((f32 *)DebugCam)[9];
    DebugCam->lookdir.z = ((f32 *)DebugCam)[10];
    DebugCam->attn.x = DebugCam->pos.x;
    DebugCam->attn.y = DebugCam->pos.y;
    DebugCam->attn.z = DebugCam->pos.z;
    DebugCam->dist = 0.0f;
    GetYawPitch(&DebugCam->lookdir.x, &DebugCam->yaw, &DebugCam->pitch);
}

s32 DebugCamUpdate(void) {
    struct newcam *cam;
    f32 pitch;

    if (newcam_inited == 0) {
        DebugCam = &DebugCamera;
        CamReset(DebugCam);
        newcam_inited = 1;
    }
    MBTreeSetAlpha(Transmitters[Cur3DTransmitter].node, curTransAlpha, 0);
    curTransAlpha += 8;
    DebugCamControlInputs();
    pitch = (cam = DebugCam)->pitch;
    YawVec3(fvector, (f32 *)&cam->lookdir, -cam->yaw);
    PitchVec3(&cam->lookdir.x, &cam->lookdir.x, -pitch);
    DoShake((f32 *)&cam->pos, (f32 *)&cam->attn);
    cam->pos.x = cam->lookdir.x * -cam->dist + cam->attn.x;
    cam->pos.y = cam->lookdir.y * -cam->dist + cam->attn.y;
    cam->pos.z = cam->lookdir.z * -cam->dist + cam->attn.z;
    CamLookInDir(&cam->lookdir.x, cam);
    CopyMat4((f32 *)cam, &Cam[0].mat[0][0]);
    Cam[0].wpos[0] = cam->pos.x;
    Cam[0].wpos[1] = cam->pos.y;
    Cam[0].wpos[2] = cam->pos.z;
    Cam[0].attn[0] = cam->attn.x;
    Cam[0].attn[1] = cam->attn.y;
    Cam[0].attn[2] = cam->attn.z;
    MBCameraUpdate(&cam->pos.x, (f32 *)cam);
    MBWindowZoom(cam->hang);
    if (cam->aspect > 0.0) {
        MBWindowProjection(0.31830988614222805 * (180.0 * cam->hang), 1.0 / cam->aspect);
    }
    if (AuxLevels & 1) {
        xyprintfc(0xFFFF00, 1, 0x20, "CAM Y:%.0f P:%.0f D:%.2f(%.2f)  ATN:%.1f %.1f %.1f  ",
                    0.31830988614222805 * (180.0 * cam->yaw),
                    0.31830988614222805 * (180.0 * cam->pitch),
                    cam->dist, cam->viewdist, cam->attn.x, cam->attn.y, cam->attn.z);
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

s32 LimitYawPitch(f32 yaw, f32 pitch, struct newcam *cam) {
    f32 step;

    if (ADJUST_SPF != 0) {
        if (SPF <= 0.0) {
            step = 1.0f;
        } else {
            step = 30.0 * SPF;
        }
    } else {
        step = 1.0f;
    }
    if (Cur3DTransmitter != cam->lastTransmitter) {
        cam->lastTransmitter = Cur3DTransmitter;
        cam->yaw_vel = wrapAngle(yaw - cam->yaw) / CAM_ROT_FRAMES;
        cam->pitch_vel = wrapAngle(pitch - cam->pitch) / CAM_ROT_FRAMES;
        cam->frameCount = 0.0f;
    }
    if (cam->frameCount < (f32)CAM_ROT_FRAMES) {
        cam->yaw = wrapAngle(cam->yaw_vel * step + cam->yaw);
        cam->pitch = wrapAngle(cam->pitch_vel * step + cam->pitch);
    } else {
        return 0;
    }
    cam->frameCount += step;
    return 1;
}

void CamLookInDir(f32 *lookdir, struct newcam *mat) {
    Vec3 *right = (Vec3 *)mat;
    Vec3 *up = (Vec3 *)((f32 *)mat + 4);
    Vec3 *fwd = (Vec3 *)((f32 *)mat + 8);

    fwd->x = lookdir[0];
    fwd->y = lookdir[1];
    fwd->z = lookdir[2];
    if (SlowNormalVector((f32 *)fwd) < 0.001) {
        CopyMat3(unitmat, (f32 *)mat);
        return;
    }
    if (fwd->x * fwd->x + fwd->z * fwd->z < 0.0001) {
        if (fwd->y > 0.0f) {
            up->x = fvector[0];
            up->y = fvector[1];
            up->z = fvector[2];
        } else {
            up->x = bvector[0];
            up->y = bvector[1];
            up->z = bvector[2];
        }
    } else {
        up->x = uvector[0];
        up->y = uvector[1];
        up->z = uvector[2];
    }
    right->x = up->y * fwd->z - up->z * fwd->y;
    right->y = up->z * fwd->x - up->x * fwd->z;
    right->z = up->x * fwd->y - up->y * fwd->x;
    SlowNormalVector((f32 *)right);
    up->x = fwd->y * right->z - fwd->z * right->y;
    up->y = fwd->z * right->x - fwd->x * right->z;
    up->z = fwd->x * right->y - fwd->y * right->x;
}

/* Xbox ML_FMATH cosfyb/sinfyb (no GC symbol; inlined, as in ml_fmath.c):
 * their parameters take the frame slots. */
static inline f32 cosfyb(f32 angle) {
    return cos(angle);
}

static inline f32 sinfyb(f32 angle) {
    return sin(angle);
}

void DebugCamControlInputs(void) {
    f32 t;
    f32 cosyaw;
    f32 sinyaw;
    f32 cospitch;
    f32 sinpitch;

    t = (SPF > 0.0333) ? SPF : 0.0333;
    cosyaw = cosfyb(DebugCam->yaw);
    sinyaw = sinfyb(DebugCam->yaw);
    cospitch = cosfyb(DebugCam->pitch);
    sinpitch = sinfyb(DebugCam->pitch);
    if (newcam_mode != 0) {
        if (joycam_levels & 0x40000) {
            CamReset(DebugCam);
        }
        if (joycam_levels == oldlevels) {
            spfmul += 0.05;
        } else {
            spfmul = 0.5f;
        }
        oldlevels = joycam_levels;
        t *= spfmul;
        if (joycam_levels & 0xC) {
            DebugCam->yaw += 0.3490658504444445 * t;
        }
        if (joycam_levels & 0x3) {
            DebugCam->yaw -= 0.3490658504444445 * t;
        }
        if (joycam_levels & 0xC0) {
            DebugCam->pitch += 0.3490658504444445 * t;
        }
        if (joycam_levels & 0x30) {
            DebugCam->pitch -= 0.3490658504444445 * t;
        }
        if (joycam_levels & 0x4000000) {
            DebugCam->attn.x -= 10.0 * cosyaw * t;
            DebugCam->attn.z += 10.0 * sinyaw * t;
        }
        if (joycam_levels & 0x1000000) {
            DebugCam->attn.x += 10.0 * cosyaw * t;
            DebugCam->attn.z -= 10.0 * sinyaw * t;
        }
        if (joycam_levels & 0x8000000) {
            DebugCam->attn.x += 10.0 * sinyaw * t;
            DebugCam->attn.y += 10.0 * sinpitch * t;
            DebugCam->attn.z += 10.0 * cosyaw * t;
        }
        if (joycam_levels & 0x2000000) {
            DebugCam->attn.x -= 10.0 * sinyaw * t;
            DebugCam->attn.y -= 10.0 * sinpitch * t;
            DebugCam->attn.z -= 10.0 * cosyaw * t;
        }
        if (joycam_levels & 0x400000) {
            DebugCam->attn.x -= t * (10.0 * sinyaw * sinpitch);
            DebugCam->attn.y += 10.0 * cospitch * t;
            DebugCam->attn.z -= t * (10.0 * cosyaw * sinpitch);
        }
        if (joycam_levels & 0x800000) {
            DebugCam->attn.x += t * (10.0 * sinyaw * sinpitch);
            DebugCam->attn.y -= 10.0 * cospitch * t;
            DebugCam->attn.z += t * (10.0 * cosyaw * sinpitch);
        }
        if (joycam_levels & 0x100000) {
            DebugCam->hang += 1.0 * t;
        }
        if (joycam_levels & 0x200000) {
            DebugCam->hang -= 1.0 * t;
        }
        DebugCam->attn_ref.x = DebugCam->attn.x;
        DebugCam->attn_ref.y = DebugCam->attn.y;
        DebugCam->attn_ref.z = DebugCam->attn.z;
        DebugCam->yaw = wrapAngle(DebugCam->yaw);
        DebugCam->pitch = wrapAngle(DebugCam->pitch);
    }
}


void DebugCamInit(void) {
    DebugCam = &DebugCamera;
    CamReset(DebugCam);
    newcam_inited = 1;
}


void CamReset(struct newcam *cam) {
    s32 i;
    f32 zero;

    cam->yaw = 3.1415927f;
    zero = 0.0f;
    cam->yaw_vel = zero;
    cam->pitch = zero;
    cam->pitch_vel = zero;
    cam->dist = zero;
    cam->dist_vel = zero;
    cam->lookdir.x = zero;
    cam->lookdir.y = zero;
    cam->lookdir.z = zero;
    cam->attn.x = zero;
    cam->attn.y = zero;
    cam->attn.z = zero;
    cam->attn_vel_dir.x = zero;
    cam->attn_vel_dir.y = zero;
    cam->attn_vel_dir.z = zero;
    cam->attn_vel_dir_vel.x = zero;
    cam->attn_vel_dir_vel.y = zero;
    cam->attn_vel_dir_vel.z = zero;
    cam->normal[0].normal.x = zero;
    cam->normal[0].normal.y = zero;
    cam->normal[0].normal.z = zero;
    cam->normal[1].normal.x = zero;
    cam->normal[1].normal.y = zero;
    cam->normal[1].normal.z = zero;
    cam->normal[2].normal.x = zero;
    cam->normal[2].normal.y = zero;
    cam->normal[2].normal.z = zero;
    cam->normal[3].normal.x = zero;
    cam->normal[3].normal.y = zero;
    cam->normal[3].normal.z = zero;
    for (i = 0; i < 9; i++) {
        cam->histAttnPos[i].x = zero;
        cam->histAttnPos[i].y = zero;
        cam->histAttnPos[i].z = zero;
        cam->histDist[i] = zero;
    }
    cam->histIndex = 0;
    zero = 0.0f;
    cam->attn_dist = zero;
    cam->attn_dist_vel = zero;
    cam->viewdist = zero;
    cam->hang = 1.0471976f;
    cam->aspect = zero;
    resetStdCam = 0;
    ZOOM_FRAMES = MAX_ZOOM_FRAMES;
    cam->lastTransmitter = -1;
    cam->frameCount = zero;
    CamAvgPosArrow = NULL;
}
