/* code/game/camera.c: .text 0x80022734-0x8002EFE8, Xbox CAMERA.OBJ (the game camera).
 * Built with cflags_demo (-O4, -Cpp_exceptions on, -str reuse,readonly).
 *
 * All function names are Xbox CAMERA.OBJ names (PS2 camera.c has the same set). The static
 * ones are placed by signature, size (GC 1.2-1.6x PS2), callers and body, not by position:
 * the GC unit follows neither the Xbox nor its reverse order. change_camera_mode uses the
 * static boss_cam table; move_camera dispatches StandardCamera, FirstPersonCamera,
 * MoveCam_walk (milestone walk, calls cam_turn) and MoveCam_flyby_mode; init_game_cam(skip_initview)
 * is the global called from gamemain/recorder; screen_limitation(i, trans) is the global
 * bosscam calls and calls someone_will_be_off_screen; rotate_camera/receive_yaw(num, div_point)
 * and att_rotate_camera/att_receive_yaw are the two yaw pairs; MoveCam_worldsel calls
 * turn_wsel_cam(c_ptr, desty) (calc_wsel_pos is inlined); MoveCam_event and MoveCam_startstage
 * are the two int-returning level-intro steps; CameraSupervisor calls DiffRate(num, wpos);
 * adjust_position has the Xbox locals sum/scale; debug_camera_pos prints the camera state.
 * set_camera_mode and LockCameraCopy are inlined copies; calc_cam_speed, fix_radius and cam_orient_to are
 * inlined into someone_will_be_off_screen (the PS2 build calls them there, in that order). Xbox statics with
 * no GC body: calc_cam_pyr, calc_wsel_pos, MoveCam_hstable/radius/pyr/forward/orbit/wpos, and others.
 */
#include "common.h"
#include "code/game/items.h"
#include "code/game/camera.h"
#include "game/libc.h"

#include "code/mb/ml_text.h"
#include "code/mb/ml_error.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/ml_mem.h"
#include "code/mb/mb_camera.h"
#include "code/mb/mb_window.h"
#include "code/mb/mb_blit.h"
#include "code/mb/pb_utils.h"
#include "code/mb/pb_frame.h"
#include "code/game/atree.h"
#include "code/game/sounds.h"
#include "code/game/glue.h"
#include "code/game/worldcol.h"
#include "code/game/world.h"
#include "code/game/gauntworld.h"
#include "code/game/sfx.h"
#include "code/game/gamedefs.h"
#include "code/game/clock.h"
#include "code/game/controls.h"
#include "code/game/combat.h"
#include "code/game/boss.h"
#include "code/game/btext.h"
#include "code/game/tutorial.h"
#include "code/game/message.h"
#include "code/game/menu.h"
#include "code/game/options.h"
#include "code/game/attract.h"
#include "code/game/gamemain.h"
#include "game/worlddata.h"
#ifdef PLATFORM_PC
#include "../../../port/host/coop.h"
#endif
/*
 * The camera supervisor block.
 *
 * The original addresses six consecutive .bss variables from the first one,
 * gCameraState (config/GUNE5D/symbols.txt; each ends where the next starts):
 *
 *   0x8023F808  gCameraState             size 0x34    block +0x000
 *   0x8023F83C  SuperWpos                size 0x0C    block +0x034
 *   0x8023F848  lenbuf                   size 0x1C    block +0x040
 *   0x8023F864  posbuf                   size 0x6C    block +0x05C
 *   0x8023F8D0  Cam                      size 0x948   block +0x0C8
 *   0x80240218  target                   size 0x348   block +0xA10
 *
 * CameraStateView (below) describes the whole block; functions reach it through
 * a cast of gCameraState. Which base a function uses matters: receive_yaw
 * works from Cam, and reaching its camera through gCameraState changes its code.
 */

/* offsetof(CameraStateView, cameras) (Cam - gCameraState). Where a sum with it is
 * left, the typed field form (&state->cameras[i]) changes the code (each one tested). */
#define CAMERA_STATE_CAMERAS_OFF 0xC8


/*
 * Evidence for the CameraStateView field names (no Xbox record was found):
 *   yaw_hist       zeroed by InitCamera; rotate_camera and att_rotate_camera
 *                  shift cameras[0].pyr[1] through it, newest first.
 *   start_wpos     set by InitCamera; InitCamera and MoveCam_worldsel seed
 *                  cameras[0].wpos from it (x by sin, z by cos of the yaw).
 *   start_attn     same for cameras[0].attn.
 *   attn_max/min   get_attn_pos clamps the attention point down to
 *                  attn_max and up to attn_min.
 */

#include "code/game/player.h"
#include "code/game/psfx.h"
#include "code/game/enemy.h"
#include "game/vec3f.h"


#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif



typedef struct CameraTarget {
    /* 0x00 */ s32 active;
    /* 0x04 */ OBJGRP* object;
    /* 0x08 */ f32 position[3];
    /* 0x14 */ u8 _pad14[4];
    /* 0x18 */ f32 projectedTop[2];
    /* 0x20 */ f32 projectedBottom[2];
    /* 0x28 */ f32 limitedTop[2];
    /* 0x30 */ f32 limitedBottom[2];
} CameraTarget; /* 0x38 */

/* The camera supervisor block: six consecutive .bss variables that the original addresses
 * from the first one, gCameraState (see the note above for the symbols). */
typedef struct CameraStateView {
    /* 0x000 */ s32 dir_blocked[4];  /* per yaw_mode quadrant: get_cam_wpos */
    /* 0x010 */ f32 yaw_hist[3];
    /* 0x01C */ f32 start_wpos[3];
    /* 0x028 */ f32 start_attn[3];
    /* 0x034 */ f32 recorder_wpos[3];   /* SuperWpos */
    /* 0x040 */ f32 reticle_depth[7];   /* lenbuf */
    /* 0x05C */ f32 reticle_pos[21];    /* posbuf[0..6] */
    /* 0x0B0 */ f32 attn_max[3];        /* posbuf[7] */
    /* 0x0BC */ f32 attn_min[3];        /* posbuf[8] */
    /* 0x0C8 */ Camera cameras[6];      /* Cam */
    /* 0xA10 */ CameraTarget targets[15]; /* target */
} CameraStateView;

/* .bss: the head of the supervisor block. The arrays after it are defined at the end of
 * the file; defining them here changes the .bss layout. */
typedef struct CameraStateHead {
    s32 dir_blocked[4];
    f32 yaw_hist[3];
    f32 start_wpos[3];
    f32 start_attn[3];
} CameraStateHead;
#ifdef PLATFORM_PC
u8 gCameraStateBlock[sizeof(CameraStateView)] __attribute__((aligned(16)));
#define gCameraState (*(CameraStateHead *)gCameraStateBlock)
typedef char camera_block_layout_check[(sizeof(Camera) * 6 == offsetof(CameraStateView, targets) - 0xC8 && offsetof(CameraStateView, cameras) == 0xC8) ? 1 : -1];
#else
CameraStateHead gCameraState;
#endif

/* .sdata */
s32 LockCamEnable = 1; /* do_camera clears it while a player is on a moving object */

/* .sbss */
s32 limit_counter;
s32 posbuf_idx;
s32 last_posbuf_reset;
s32 found_transmitter;
s32 num_targets;
s32 cam_no;
s32 yaw_mode;
f32 yaw_dest;
f32 dest_pitch;
f32 min_radius;
f32 max_radius;
f32 min_pitch;
s32 LLIM;
s32 RLIM;
s32 ULIM;
s32 DLIM;
s32 transmitter1;
s32 transmitter2;
s32 current_transmitter;
f32 current_ratio;
s32 LockCamReq;
s32 lock_this_time;
s32 LockCamTimer;
s32 PreCamOK;
s32 event_num;
s32 event_mode;
f32 ScreenUsageRatio;
s32 TargetOffScreen;
s32 BossCamMode;
s32 SupervisorMode;
f32 HorzOffset;
f32 VertOffset;
s32 SupervisorTimer;
s32 SuperTrans1;
s32 SuperTrans2;
f32 WindowScaleH;
f32 WindowScaleV;
s32 WindowFudge;
s32 WindowBottom;
s32 WindowTop;
s32 WindowRight;
s32 WindowLeft;
s32 WindowBottomLim;
s32 WindowTopLim;
s32 WindowRightLim;
s32 WindowLeftLim;
s32 disp_find_exit;
s32 need_camreset;
s32 stage_info_timer;
f32 shake_rad;
s32 shake_count;
s32 shake_delay;
s32 shake_priority;
s32 shaking;
s32 shake_type;
s32 lock_zoom_in;
s32 lock_transmitter;
s32 prev_transmitter;
f32 ld_max;
f32 trans_speed;
f32 ts_old;
f32 gravity;
f32 att_unit_dp_old;
f32 att_unit_dy_old;
f32 att_unit_dp;
f32 att_unit_dy;
f32 ady;
f32 adp;
f32 att_face_yaw;
f32 att_face_pitch;
f32 att_face_yaw_vel;
f32 att_face_pitch_vel;
f32 att_move_yaw;
f32 att_move_pitch;
f32 att_move_yaw_vel;
f32 att_move_pitch_vel;
s32 attract_timer;
s32 attract_cam_mode;
s32 camhit_edge;
s32 ignore_cam_limit;
f32 stage_scale;
void* stageinst_blit;
f32 default_pitch;
s32 pitch_dir;
s32 rot_dir;
s32 zoom_dir;
s32 yaw_timer;
s32 radius_changed;
s32 camedit_style;






/* The .sdata2 pool holds pi as the 10-digit literal 3.141592654
 * (0x400921FB54524550), not M_PI (0x400921FB54442D18). */
#define CAM_PI  3.141592654
#define CAM_TURN_RATE_1DEG 0.017453292522222223 /* CAM_PI / 180 */

#define gCameraStateRaw ((u8 *)&gCameraState)


f32 get_yaw(f32* to, f32* from);
void CameraSupervisor(s32 num);
f32 get_pitch(f32 *to, f32 *from);
void get_attn_pos(s32 num, f32* pos);
s32 MoveCam_startstage(s32 num);
s32 MoveCam_event(s32 num);
void MoveCam_satellite(s32 num);
void ProcCamera(s32 num, s32 supervisor_on);
void debug_camera_pos(void);
void adjust_position(f32* pos);
void get_rotation_for_multiplayer(s32 num, s32 directly);
void get_cam_wpos(s32 num);
s32 adjust_radius(s32 num);
void CopyCam(void *c1, void *c2);
void init_stage_info(void);
void att_rotate_camera(s32 num);

/* sinf/cosf: the PS2 build calls libm sinf/cosf where GC inlines a call to
 * sin/cos (as MSL's math.h inline sinf does). */
static inline f32 sinf(f32 x) {
    return sin(x);
}

static inline f32 cosf(f32 x) {
    return cos(x);
}

/* PS2 static function; MoveCam_startstage and StandardCamera call it there. */
static inline void del_msgs_at_start(void) {
    if (stageinst_blit != NULL) {
        MBRemoveBlit(stageinst_blit);
        stageinst_blit = NULL;
    }
}

f32 turn_wsel_cam(Camera *c_ptr, f32 desty);
f32 cam_turn(f32 cury, f32 desty);
void rotate_camera(s32 num);
s32 receive_yaw(s32 num, f32 div_point);
void LookInDirection(f32 *lookdir, f32 *mat);
void DoShake(f32* wpos, f32* attn);
void change_camera_mode(s32 num);
void move_camera(s32 num);
void StandardCamera(s32 num);
void FirstPersonCamera(s32 num);
void MoveCam_flyby_mode(s32 num);
void MoveCam_worldsel(s32 num);
void MoveCam_walk(s32 num);
static inline void LevelBoundAdd(f32 *d, f32 *s, f32 x, f32 y, f32 z) {
    d[0] = s[0] + x;
    d[1] = s[1] + y;
    d[2] = s[2] + z;
}

s32 someone_will_be_off_screen(s32 me);




/* .data 0x80118B60: yaw offset per yaw_mode, the name tables debug_camera_pos prints and
 * obj_type_class (0x178 bytes together), then the boss-type camera-mode map (0x80118CD8). */
static f32 yaw_off[4] = { 0.0f, 1.5707964f, 3.1415927f, -1.5707964f };
static char *obj_type_names[14] = {
    "RANDOM", "POWERUP", "CONTAINER", "GENERATOR", "ENEMYINFO", "TRIGGER", "TRAP",
    "DOOR", "DAMAGETILE", "EXIT", "OBSTACLE", "TRANSPORTER", "ROTATOR", "SOUND"
};
static char *obj_sub_names[59] = {
    "RANDOM", "GOLD", "KEY", "FOOD", "POTION", "WEAPON", "ARMOR", "SPEED", "MAGIC", "SPECIAL",
    "RUNESTONE", "", "", "", "", "", "", "", "", "",
    "BRIDGEPAD", "DOORPAD", "BRIDGESW", "DOORSW", "ACTIVESW", "ELEVPAD", "ELEVSW", "LIFTPAD", "LIFTSW", "LIFTEND",
    "", "", "", "", "", "", "", "", "", "",
    "FALLING", "SAFEROCK", "WALL", "BARREL", "EXP BARREL", "POI BARREL", "CHEST", "CHEST GOLD", "CHEST SLVR",
    "FALLING2SECRET", "", "", "", "", "", "", "", "", ""
};
static char *door_status[3] = { "CLOSED", "OPENING", "OPEN" };
static s32 obj_type_class[14] = { 5, 1, 2, 4, 0, 2, 1, 3, 5, 6, 7, 8, 9, 10 };
static s32 boss_cam[8] = { 12, 12, 12, 10, 12, 12, 12, 12 };

typedef struct Vec4f {
    f32 x, y, z, w;
} Vec4f;

void get_screen_text_pos(s32 num, s32 *XXX, s32 *YYY, void *attnpos) {
    Vec4f screen;

    MBWorldToScreen(&screen.x, attnpos);
    *XXX = (s32) screen.x;
    *YYY = (s32) screen.y;
}


void get_screen_pos(s32 num, f32 *XXX, f32 *YYY, f32 *attnpos) {
    s16 point[2];

    MBWindowProject(attnpos, (MBCamNode *)&Cam[num].mat[0][0], 0, point);
    *XXX = point[0];
    *YYY = point[1];
}

typedef struct Vec3 {
    f32 x, y, z;
} Vec3;

void LookInDirection(f32 *lookdir, f32 *mat) {
    Vec3 *dir = (Vec3 *)lookdir;
    Vec3 *right = (Vec3 *)mat;
    Vec3 *up = (Vec3 *)(mat + 4);
    Vec3 *fwd = (Vec3 *)(mat + 8);

    fwd->x = dir->x;
    fwd->y = dir->y;
    fwd->z = dir->z;
    if (SlowNormalVector((f32 *)fwd) < 0.001) {
        CopyMat3(unitmat, mat);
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

static inline void updateCams(Camera *cam) {
    s32 i;
    for (i = 0; i < 6; i++, cam++) {
        if (cam->state == 1) {
            if ((paused | help) == 0) {
                radius_changed = 0;
                change_camera_mode(i);
                move_camera(i);
            }
            if (cam->c_mode != 0) {
                ProcCamera(i, SupervisorMode);
            }
        }
    }
}

/* Inlined copy of get_screen_pos that takes the camera array as a parameter
 * (PS2 do_camera and StandardCamera call get_screen_pos). */
static inline void get_screen_posCopy(Camera* cameras, s32 camIdx, f32* x, f32* y, f32* worldPos) {
    s16 pos[2];

    MBWindowProject(worldPos, (MBCamNode *)&cameras[camIdx].mat[0][0], 0, pos);
    *x = pos[0];
    *y = pos[1];
}

void do_camera(void) {
    CameraStateView *mgr = (CameraStateView *)gCameraStateRaw;
    f32 unused[1];

    LockCamEnable = PlayerOnMovingObject() ? 0 : 1;
    {
        s32 i;
        CameraTarget *ent;
        for (ent = mgr->targets, i = 0; i < 15; i++, ent++) {
            if (__abs(ent->active) == 1) {
                get_screen_posCopy(mgr->cameras, 0, &ent->projectedTop[0], &ent->projectedTop[1], ent->object->attn_pos);
                if (ent->projectedTop[0] < -2000.0) {
                    ent->projectedTop[0] = -2000.0f;
                } else if (ent->projectedTop[0] > 2000.0) {
                    ent->projectedTop[0] = 2000.0f;
                }
                if (ent->projectedTop[1] < -2000.0) {
                    ent->projectedTop[1] = -2000.0f;
                } else if (ent->projectedTop[1] > 2000.0) {
                    ent->projectedTop[1] = 2000.0f;
                }
                get_screen_posCopy(mgr->cameras, 0, &ent->projectedBottom[0], &ent->projectedBottom[1], ent->object->worldmat[3]);
                if (ent->projectedBottom[0] < -2000.0) {
                    ent->projectedBottom[0] = -2000.0f;
                } else if (ent->projectedBottom[0] > 2000.0) {
                    ent->projectedBottom[0] = 2000.0f;
                }
                if (ent->projectedBottom[1] < -2000.0) {
                    ent->projectedBottom[1] = -2000.0f;
                } else if (ent->projectedBottom[1] > 2000.0) {
                    ent->projectedBottom[1] = 2000.0f;
                }
            }
        }
    }
    radius_changed = 0;
    if ((paused | help) == 0 && yaw_timer > 0) {
        yaw_timer -= (s32)vb_elapsed;
    }
    updateCams(mgr->cameras);
    {
        CameraTarget *ent;
        s32 i;
        for (ent = mgr->targets, i = 0; i < 15; i++, ent++) {
            if (__abs(ent->active) == 1) {
                get_screen_posCopy(mgr->cameras, 0, &ent->limitedTop[0], &ent->limitedTop[1], ent->object->attn_pos);
                if (ent->limitedTop[0] < -2000.0) {
                    ent->limitedTop[0] = -2000.0f;
                } else if (ent->limitedTop[0] > 2000.0) {
                    ent->limitedTop[0] = 2000.0f;
                }
                if (ent->limitedTop[1] < -2000.0) {
                    ent->limitedTop[1] = -2000.0f;
                } else if (ent->limitedTop[1] > 2000.0) {
                    ent->limitedTop[1] = 2000.0f;
                }
                get_screen_posCopy(mgr->cameras, 0, &ent->limitedBottom[0], &ent->limitedBottom[1], ent->object->worldmat[3]);
                if (ent->limitedBottom[0] < -2000.0) {
                    ent->limitedBottom[0] = -2000.0f;
                } else if (ent->limitedBottom[0] > 2000.0) {
                    ent->limitedBottom[0] = 2000.0f;
                }
                if (ent->limitedBottom[1] < -2000.0) {
                    ent->limitedBottom[1] = -2000.0f;
                } else if (ent->limitedBottom[1] > 2000.0) {
                    ent->limitedBottom[1] = 2000.0f;
                }
            }
        }
    }
    debug_camera_pos();
    MBCameraUpdate(mgr->cameras[cam_no].mat[3], mgr->cameras[cam_no].mat[0]);
}





#define CAMERA_SET_TABLE_MODE(cam_)                                           \
    do {                                                                      \
        bossIndex = boss_cam[bossIndex];                                  \
        bossType = 0;                                                         \
        if ((CAM_MODE)bossIndex != (cam_)->c_mode) {                          \
            (cam_)->pc_mode = (cam_)->c_mode;                                 \
            bossType |= 1;                                                    \
            (cam_)->c_mode = (CAM_MODE)bossIndex;                             \
        }                                                                     \
        if ((cam_)->a_mode != ATN_TARGET) {                                   \
            (cam_)->pa_mode = (cam_)->a_mode;                                 \
            bossType |= 2;                                                    \
            (cam_)->a_mode = ATN_TARGET;                                      \
        }                                                                     \
        if (bossType != 0) cam_wait = 0;                          \
        return;                                                               \
    } while (0)

#define CAMERA_SET_GAME_MODE(cam_, targetMode_)                              \
    do {                                                                      \
        changed = 0;                                                          \
        if ((cam_)->c_mode != CAM_GAME) {                                     \
            (cam_)->pc_mode = (cam_)->c_mode;                                 \
            changed |= 1;                                                     \
            (cam_)->c_mode = CAM_GAME;                                        \
        }                                                                     \
        if ((cam_)->a_mode != ATN_TARGET) {                                   \
            (cam_)->pa_mode = (cam_)->a_mode;                                 \
            changed |= 2;                                                     \
            (cam_)->a_mode = ATN_TARGET;                                      \
        }                                                                     \
        if (changed == 0) return;                                             \
        if (game_mode == MG_ROUND_START) (cam_)->trans_mode = 3;              \
        else if ((cam_)->pc_mode == CAM_OBJEYE) (cam_)->trans_mode = 0;       \
        else (cam_)->trans_mode = 1;                                          \
        posbuf_idx = 0;                                       \
        last_posbuf_reset = (targetMode_);                                    \
        current_transmitter = -1;                                                    \
        cam_wait = 0;                                             \
        return;                                                               \
    } while (0)

static inline s32 set_camera_mode(CameraStateView* state, s32 num, s32 c, s32 a)
{
    Camera* cam = &state->cameras[num];
    s32 changed = 0;

    if (cam->c_mode != c) {
        cam->pc_mode = cam->c_mode;
        changed |= 1;
        cam->c_mode = (CAM_MODE)c;
    }
    if (a != cam->a_mode) {
        cam->pa_mode = cam->a_mode;
        changed |= 2;
        cam->a_mode = (ATN_MODE)a;
    }
    cam->state = 0;
    return changed;
}

/* Select the camera/attention modes required by the current game state. */
void change_camera_mode(s32 num)
{
    CameraStateView* state = (CameraStateView*)gCameraStateRaw;
    Camera* cam = &state->cameras[num];
    s32 changed;
    s32 bossType;
    s32 bossIndex;

    switch (game_mode) {
    case MG_PLAYER_SELECT:
    case MG_WORLD_SELECT:
    case MG_SHOP:
    case MG_LEVEL_ADVANCE:
    case MG_ENDING:
    case MG_STATS:
    case MG_GWIZ_SPEECH:
    case MA_INSTRUCT:
    case MA_DEMO:
    case MA_HSTABLE:
    case MA_VIEWMENU:
        return;
    case MA_FLYBY:
        if (num == 0) {
            switch (cam->mode) {
            case 0:
            case 1:
                vb_elapsed = 1;
#ifdef PLATFORM_PC
                vb_elapsed_f = 1.0f;
#endif
                cam->mode++;
                break;
            default:
                break;
            }
            cam_wait = 0;
            return;
        }
        if (num != 1) return;
        set_camera_mode(state, 1, CAM_OFF, state->cameras[1].a_mode);
        cam_no = 0;
        return;
    case MG_ROUND_START:
    case MG_PLAY:
    case MG_OVER:
        if (num != 0) return;
        if (start_of_stage != 0) return;
        bossType = BossType;
        if (bossType >= 0 && BossCamMode != 0) {
            bossIndex = bossType - 0x22;
            switch (bossType) {
            default:
                CAMERA_SET_TABLE_MODE(cam); /* returns */
            case 0x22:
            case 0x23:
            case 0x24:
            case 0x25:
            case 0x26:
            case 0x27:
            case 0x2A:
            case 0x2B:
                if (BossCamMode != 0 && num_targets >= 2) {
                    CAMERA_SET_TABLE_MODE(cam);
                }
                CAMERA_SET_GAME_MODE(cam, 8); /* returns */
            }
        }
        CAMERA_SET_GAME_MODE(cam, 5); /* returns */
    default:
        if (num == 0) {
            changed = 0;
            if (cam->c_mode != CAM_FREE) {
                cam->pc_mode = cam->c_mode;
                changed |= 1;
                cam->c_mode = CAM_FREE;
            }
            if (cam->a_mode != ATN_FREE) {
                cam->pa_mode = cam->a_mode;
                changed |= 2;
                cam->a_mode = ATN_FREE;
            }
            if (changed != 0) cam_wait = 0;
            return;
        }
        if (cam->c_mode != CAM_FREE) {
            cam->pc_mode = cam->c_mode;
            cam->c_mode = CAM_FREE;
        }
        if (cam->a_mode != ATN_FREE) {
            cam->pa_mode = cam->a_mode;
            cam->a_mode = ATN_FREE;
        }
        break;
    }
}
#undef CAMERA_SET_GAME_MODE
#undef CAMERA_SET_TABLE_MODE


















/* Used before its definition with the .bss block at the end of the file
 * (P9: the definition stays there). */
#ifdef PLATFORM_PC
#define CAMERA_TARGETS ((CameraTarget *)(gCameraStateBlock + offsetof(CameraStateView, targets)))
#else
extern CameraTarget target[15];
#define CAMERA_TARGETS target
#endif






void recalc_lookat(s32 num, s32 directly);
void init_targets(void);


void att_receive_yaw(s32 num);





void write_stage_info(s32 timer);







void ChangeWindow(void);



/* Xbox/PS2 NextPlayer: the next live player from Cam[no].pn on (move_camera
 * case 4, FirstPersonCamera). */
static inline u8 *NextPlayer(s32 no) {
    s32 i;
    s32 idx = Cam[no].pn;
    for (i = 0; i < MAX_PLAYERS; i++) {
        Player *o = &players[idx];
        if (o->state == 1 || o->state == 4) {
            Cam[no].pn = idx;
            return (u8 *)o->mat;
        }
        idx++;
        if (idx >= MAX_PLAYERS) {
            idx = 0;
        }
    }
    return NULL;
}

static f32 yaw_from_offset(f32 base, f32 d, f32 scale) {
    return FixAngle(base + d / (10.0 * scale));
}

void move_camera(s32 num) {
    Camera *cam = &Cam[num];
    s32 attentionMode = cam->a_mode;
    u8 *playerObject;
    f32 distance;
    f32 scale;
    f32 rate;
    f32 cameraRadius;
    f64 stepDouble;
    f32 divisor;
    f32 *cameraAttention;
    f32 *cameraPosition;
    u8 framePad[8];
    f32 destination[3];
    f32 d[3];
    volatile f32 rootVector;
    u8 rootVectorPad[8];
    f32 normalizeVector[3];
    Vec3f vectorAttention;
    Vec3f vectorPosition;
    Vec3f vectorDirection;
    u8 vectorPad[0x18];
    volatile f32 rootGame;
    f32 normalizeGame[3];
    f32 gameAttention[3];
    f32 gamePosition[3];
    f32 gameDirection[3];
    volatile f32 rootObject;
    f32 objectAttention[3];
    f32 objectPosition[3];
    f32 objectDirection[3];
    u8 objectPad[0x0C];
    f32 normalizeFree[3];
    f32 freeAttention[3];
    f32 freePosition[3];
    f32 freeDirection[3];
    volatile f32 rootGameMode;
    f32 normalizeGameMode[3];
    u8 runModePad[0x1C];

    if (cam->camobj != 0 && (uptr)cam->camobj->node == 0) {
        cam->camobj = 0;
    }
    if (cam->attnobj != 0 && (uptr)cam->attnobj->node == 0) {
        cam->attnobj = 0;
    }

    if (attentionMode != 0) {
        if (attentionMode < 0) {
            return;
        }
        if (attentionMode >= 11) {
            return;
        }

        switch (cam->c_mode) {
        case 5:
            if (cam->trans_mode == 0) {
                if ((f64)cam->radius < 15.0) {
                    stepDouble = 0.08333333 * (15.0 - (f64)cam->radius);
                    rate = (f32)stepDouble;
                    if ((f64)rate < 0.15) {
                        rate = 0.15f;
                    }
                    cam->radius += rate * (f32)VB_SMOOTH(vb_elapsed);
                    if ((f64)cam->radius >= 15.0) {
                        cam->radius = 15.0f;
                    }
                    radius_changed = 1;
                }
                if ((f64)cam->radius >= 15.0) {
                    cam->trans_mode = -1;
                }
            }

            get_attn_pos(num, destination);
            cam->delta[0] = destination[0] - cam->attn[0];
            cam->delta[1] = destination[1] - cam->attn[1];
            cam->delta[2] = destination[2] - cam->attn[2];
            distance = cam->delta[2] * cam->delta[2] +
                       (distance = cam->delta[0] * cam->delta[0] +
                                   cam->delta[1] * cam->delta[1]);
            if (distance > 0.0f) {
                f64 guess = __frsqrte(distance);
                guess = 0.5 * guess * (3.0 - guess * guess * distance);
                guess = 0.5 * guess * (3.0 - guess * guess * distance);
                guess = 0.5 * guess * (3.0 - guess * guess * distance);
                rootVector = (f32)(distance *
                    (0.5 * guess * (3.0 - guess * guess * distance)));
                distance = rootVector;
            }
            stepDouble = 0.3 * (f64)VB_SMOOTH(vb_elapsed);
            divisor = distance;
            if ((f64)distance >= stepDouble) {
                if ((f64)distance > 12.0) {
                    divisor = 12.0f;
                }
                scale = (f32)(stepDouble / divisor);
                cam->delta[0] *= scale;
                cam->delta[1] *= scale;
                cam->delta[2] *= scale;
                cam->wpos[0] += cam->delta[0];
                cam->wpos[1] += cam->delta[1];
                cam->wpos[2] += cam->delta[2];
                cam->attn[0] += cam->delta[0];
                cam->attn[1] += cam->delta[1];
                cam->attn[2] += cam->delta[2];
            } else {
                cam->wpos[0] += cam->delta[0];
                cam->wpos[1] += cam->delta[1];
                cam->wpos[2] += cam->delta[2];
                cam->attn[0] = destination[0];
                cam->attn[1] = destination[1];
                cam->attn[2] = destination[2];
            }
            if (game_mode == 0x8008) {
                MoveCam_flyby_mode(num);
            } else if (game_mode == 0x4010) {
                MoveCam_satellite(num);
            }
            if (radius_changed != 0) {
                cameraRadius = cam->radius;
                normalizeVector[0] = cam->wpos[0] - cam->attn[0];
                normalizeVector[1] = cam->wpos[1] - cam->attn[1];
                normalizeVector[2] = cam->wpos[2] - cam->attn[2];
                SlowNormalVector(normalizeVector);
                cam->wpos[0] = cam->attn[0] + normalizeVector[0] * cameraRadius;
                cam->wpos[1] = cam->attn[1] + normalizeVector[1] * cameraRadius;
                cam->wpos[2] = cam->attn[2] + normalizeVector[2] * cameraRadius;
            }
            cam->pyr[0] = get_pitch(&cam->wpos[0], &cam->attn[0]);
            cam->pyr[1] = get_yaw(&cam->wpos[0], &cam->attn[0]);
            cam->pyr[0] = -cam->pyr[0];
            vectorPosition.x = cam->wpos[0];
            vectorPosition.y = cam->wpos[1];
            vectorPosition.z = cam->wpos[2];
            vectorAttention.x = cam->attn[0];
            vectorAttention.y = cam->attn[1];
            vectorAttention.z = cam->attn[2];
            CameraSupervisor(num);
            DoShake(&vectorPosition.x, &vectorAttention.x);
            vectorDirection.x = vectorAttention.x - vectorPosition.x;
            vectorDirection.y = vectorAttention.y - vectorPosition.y;
            vectorDirection.z = vectorAttention.z - vectorPosition.z;
            LookInDirection(&vectorDirection.x, &cam->mat[0][0]);
            break;

        case 1:
        case 2:
        case 6:
            if (cam->trans_mode == 0) {
                cam->trans_mode = -1;
            }
            if (game_mode == 0x8008) {
                MoveCam_flyby_mode(num);
            } else if (game_mode == 0x8007) {
                if (num == 0) {
                    d[0] = cam->wpos[0] - cam->attn[0];
                    d[1] = cam->wpos[1] - cam->attn[1];
                    d[2] = cam->wpos[2] - cam->attn[2];
                    distance = d[2] * d[2] + (d[0] * d[0] + d[1] * d[1]);
                    if (distance > 0.0f) {
                        f64 guess = __frsqrte(distance);
                        guess = 0.5 * guess * (3.0 - guess * guess * distance);
                        guess = 0.5 * guess * (3.0 - guess * guess * distance);
                        guess = 0.5 * guess * (3.0 - guess * guess * distance);
                        rootGameMode = (f32)(distance *
                            (0.5 * guess * (3.0 - guess * guess * distance)));
                        distance = rootGameMode;
                    }
                    cam->radius = (f32)((f64)distance + 2.0 * (f64)SPF);
                    cameraRadius = cam->radius;
                    cameraPosition = &cam->wpos[0];
                    cameraAttention = &cam->attn[0];
                    normalizeGameMode[0] = cameraPosition[0] - cameraAttention[0];
                    normalizeGameMode[1] = cameraPosition[1] - cameraAttention[1];
                    normalizeGameMode[2] = cameraPosition[2] - cameraAttention[2];
                    SlowNormalVector(normalizeGameMode);
                    cameraPosition[0] = cameraAttention[0] + normalizeGameMode[0] * cameraRadius;
                    cameraPosition[1] = cameraAttention[1] + normalizeGameMode[1] * cameraRadius;
                    cameraPosition[2] = cameraAttention[2] + normalizeGameMode[2] * cameraRadius;
                }
            } else if (game_mode == 0x400D || game_mode == 0x4013 ||
                       game_mode == 0x4017) {
                MoveCam_worldsel(num);
            }

            if (start_of_stage != 0) {
                if (event_num >= 0) {
                    if (MoveCam_event(num) == 0) {
                        break;
                    }
                } else {
                    if (MoveCam_startstage(num) == 0) {
                        break;
                    }
                }
            } else {
                get_attn_pos(num, &cam->attn[0]);
            }

            if (((game_mode != 0x8008 && game_mode != 0x400D &&
                  game_mode != 0x4013 && game_mode != 0x4017)) ||
                cam->c_mode != 2) {
                d[0] = cam->wpos[0] - cam->attn[0];
                d[1] = cam->wpos[1] - cam->attn[1];
                d[2] = cam->wpos[2] - cam->attn[2];
                distance = d[2] * d[2] + (d[0] * d[0] + d[1] * d[1]);
                if (distance > 0.0f) {
                    f64 guess = __frsqrte(distance);
                    guess = 0.5 * guess * (3.0 - guess * guess * distance);
                    guess = 0.5 * guess * (3.0 - guess * guess * distance);
                    guess = 0.5 * guess * (3.0 - guess * guess * distance);
                    rootGame = (f32)(distance *
                        (0.5 * guess * (3.0 - guess * guess * distance)));
                    distance = rootGame;
                }
                cam->radius = distance;
                radius_changed = 1;
                cameraRadius = cam->radius;
                normalizeGame[0] = cam->wpos[0] - cam->attn[0];
                normalizeGame[1] = cam->wpos[1] - cam->attn[1];
                normalizeGame[2] = cam->wpos[2] - cam->attn[2];
                SlowNormalVector(normalizeGame);
                cam->wpos[0] = cam->attn[0] + normalizeGame[0] * cameraRadius;
                cam->wpos[1] = cam->attn[1] + normalizeGame[1] * cameraRadius;
                cam->wpos[2] = cam->attn[2] + normalizeGame[2] * cameraRadius;
                cam->pyr[0] = get_pitch(&cam->wpos[0], &cam->attn[0]);
                cam->pyr[1] = get_yaw(&cam->wpos[0], &cam->attn[0]);
                cam->pyr[0] = -cam->pyr[0];
            }
            gamePosition[0] = cam->wpos[0];
            gamePosition[1] = cam->wpos[1];
            gamePosition[2] = cam->wpos[2];
            gameAttention[0] = cam->attn[0];
            gameAttention[1] = cam->attn[1];
            gameAttention[2] = cam->attn[2];
            CameraSupervisor(num);
            DoShake(gamePosition, gameAttention);
            gameDirection[0] = gameAttention[0] - gamePosition[0];
            gameDirection[1] = gameAttention[1] - gamePosition[1];
            gameDirection[2] = gameAttention[2] - gamePosition[2];
            LookInDirection(gameDirection, &cam->mat[0][0]);
            break;

        case 4:
            if (cam->trans_mode == 0) {
                cam->trans_mode = -1;
            }
            playerObject = NextPlayer(0);
            cam->camobj = (struct OBJGRP *)playerObject;
            if (cam->camobj != 0 && (uptr)cam->camobj->node != 0) {
                cam->wpos[0] = cam->camobj->attn_pos[0];
                cam->wpos[1] = cam->camobj->attn_pos[1];
                cam->wpos[2] = cam->camobj->attn_pos[2];
            }
            if (attentionMode == 3 || (u32)(attentionMode - 5) <= 4) {
                if (cam->attnobj != 0) {
                    cam->attn[0] = cam->attnobj->attn_pos[0];
                    cam->attn[1] = cam->attnobj->attn_pos[1];
                    cam->attn[2] = cam->attnobj->attn_pos[2];
                }
            } else if (attentionMode == 2) {
                get_attn_pos(num, &cam->attn[0]);
            }
            cam->pyr[0] = get_pitch(&cam->wpos[0], &cam->attn[0]);
            cam->pyr[1] = get_yaw(&cam->wpos[0], &cam->attn[0]);
            cam->pyr[1] = AddAngle(cam->pyr[1], (f32)3.141592654);
            d[0] = cam->wpos[0] - cam->attn[0];
            d[1] = cam->wpos[1] - cam->attn[1];
            d[2] = cam->wpos[2] - cam->attn[2];
            distance = d[2] * d[2] + (d[0] * d[0] + d[1] * d[1]);
            if (distance > 0.0f) {
                f64 guess = __frsqrte(distance);
                guess = 0.5 * guess * (3.0 - guess * guess * distance);
                guess = 0.5 * guess * (3.0 - guess * guess * distance);
                guess = 0.5 * guess * (3.0 - guess * guess * distance);
                rootObject = (f32)(distance *
                    (0.5 * guess * (3.0 - guess * guess * distance)));
                distance = rootObject;
            }
            cam->radius = distance;
            objectPosition[0] = cam->wpos[0];
            objectPosition[1] = cam->wpos[1];
            objectPosition[2] = cam->wpos[2];
            objectAttention[0] = cam->attn[0];
            objectAttention[1] = cam->attn[1];
            objectAttention[2] = cam->attn[2];
            CameraSupervisor(num);
            DoShake(objectPosition, objectAttention);
            objectDirection[0] = objectAttention[0] - objectPosition[0];
            objectDirection[1] = objectAttention[1] - objectPosition[1];
            objectDirection[2] = objectAttention[2] - objectPosition[2];
            LookInDirection(objectDirection, &cam->mat[0][0]);
            break;

        case 3:
        case 7:
        case 8:
        case 9:
        case 10:
        case 11:
        case 12:
            StandardCamera(num);
            break;

        case 0:
            cam->state = 0;
            break;

        default:
            break;
        }
        return;
    }

    switch (cam->c_mode) {
    case 1:
    case 2:
    case 6:
        if (cam->trans_mode == 0) {
            cam->pyr[0] = get_pitch(&cam->wpos[0], &cam->attn[0]);
            cam->pyr[1] = get_yaw(&cam->wpos[0], &cam->attn[0]);
            cam->pyr[1] = AddAngle(cam->pyr[1], (f32)3.141592654);
            cam->trans_mode = -1;
        }
        if (game_mode == 0x8008 && flyby_walk != 0) {
            MoveCam_walk(num);
        }
        break;

    case 5:
        if (cam->trans_mode == 0) {
            cam->trans_mode = -1;
        }
        d[0] = cam->wpos[0] - cam->wpos[0];
        d[1] = cam->wpos[1] - cam->wpos[1];
        d[2] = cam->wpos[2] - cam->wpos[2];
        cam->attn[0] += (d[0] = d[0]);
        cam->attn[1] += (d[1] = d[1]);
        cam->attn[2] += (d[2] = d[2]);
        if (game_mode == 0x8008) {
            MoveCam_flyby_mode(num);
        }
        if (radius_changed != 0) {
            cameraRadius = cam->radius;
            normalizeFree[0] = cam->wpos[0] - cam->attn[0];
            normalizeFree[1] = cam->wpos[1] - cam->attn[1];
            normalizeFree[2] = cam->wpos[2] - cam->attn[2];
            SlowNormalVector(normalizeFree);
            cam->wpos[0] = cam->attn[0] + normalizeFree[0] * cameraRadius;
            cam->wpos[1] = cam->attn[1] + normalizeFree[1] * cameraRadius;
            cam->wpos[2] = cam->attn[2] + normalizeFree[2] * cameraRadius;
        }
        cam->pyr[0] = get_pitch(&cam->wpos[0], &cam->attn[0]);
        cam->pyr[1] = get_yaw(&cam->wpos[0], &cam->attn[0]);
        cam->pyr[0] = -cam->pyr[0];
        freePosition[0] = cam->wpos[0];
        freePosition[1] = cam->wpos[1];
        freePosition[2] = cam->wpos[2];
        freeAttention[0] = cam->attn[0];
        freeAttention[1] = cam->attn[1];
        freeAttention[2] = cam->attn[2];
        CameraSupervisor(num);
        DoShake(freePosition, freeAttention);
        freeDirection[0] = freeAttention[0] - freePosition[0];
        freeDirection[1] = freeAttention[1] - freePosition[1];
        freeDirection[2] = freeAttention[2] - freePosition[2];
        LookInDirection(freeDirection, &cam->mat[0][0]);
        break;

    case 4:
        FirstPersonCamera(num);
        break;

    case 0:
        cam->state = 0;
        break;

    case 3:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
        break;

    default:
        break;
    }
}

















#ifdef PLATFORM_PC /* this unit's own static copy, apart from controls.c's sqrtf (controls.h) */
#define sqrtf camera_sqrtf
#endif
static inline f32 sqrtf(f32 x) {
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

/* Inlined at each early-out and transition arm of StandardCamera. */


static inline void cam_orient_toCopy(s32 camIdx, Camera* cam) {
    Vec3f direction;
    Vec3f position;
    Vec3f attention;

    position.x = cam->wpos[0];
    position.y = cam->wpos[1];
    position.z = cam->wpos[2];
    attention.x = cam->attn[0];
    attention.y = cam->attn[1];
    attention.z = cam->attn[2];
    CameraSupervisor(camIdx);
    DoShake(&position.x, &attention.x);
    direction.x = attention.x - position.x;
    direction.y = attention.y - position.y;
    direction.z = attention.z - position.z;
    LookInDirection(&direction.x, &cam->mat[0][0]);
}

static inline void fix_radiusCopy(Camera* cam) {
    f32 radius = cam->radius;
    f32 offset[3];

    offset[0] = cam->wpos[0] - cam->attn[0];
    offset[1] = cam->wpos[1] - cam->attn[1];
    offset[2] = cam->wpos[2] - cam->attn[2];
    SlowNormalVector(offset);
    cam->wpos[0] = cam->attn[0] + offset[0] * radius;
    cam->wpos[1] = cam->attn[1] + offset[1] * radius;
    cam->wpos[2] = cam->attn[2] + offset[2] * radius;
}


#define backup                   (&((CameraStateView*)state)->cameras[5])
#define followPositions          ((f32 (*)[3])(state + offsetof(CameraStateView, reticle_pos[0])))

static f32 cam_turn_rate(f32 diff, f32 rate) {
    diff = diff > 3.141592654 ? diff - 6.283185308 : (diff <= -3.141592654 ? 6.283185308 + diff : diff);
    if (rate < 3.141592654 / 360.0 && diff > 0.0) {
        return rate;
    }
    return diff;
}

/* Main gameplay camera: keeps a short focus history (followPositions), runs the
 * trans_mode transitions, sets the camera speed from ScreenUsageRatio and checks that live
 * players stay inside the viewport. */
void StandardCamera(s32 num)
{
    u8* state = gCameraStateRaw;
    Camera* cam = (Camera*)((u8*)(((CameraStateView*)state)->cameras) + num * sizeof(Camera));
    f32 focus[3];
    f32 oldPos[3];
    f32 oldAttn[3];
    f32 d[3];
    u8 followPad[0x8];
    f32 zeroValue;
    f32 distance;
    f32 desiredSpeed;
    f32 maximumStep;
    f32 scale;
    f32 previousSpeed;
    f32 targetExtent;
    f32 screenY;
    s32 scriptedPlayer;
    s32 resetPlayer;
    s32 offscreen;
    s32 transitionParts;
    Player* playerData;
    s32 viewportPlayer;
    s32 i;
    s32 positionCount;
    f32 savedPitch;
    f32 savedYaw;
    f32 savedTurn;

    if (LockCamReq != 0) {
        LockCamTimer -= vb_elapsed;
        zeroValue = 0.0f;
        cam->delta[0] = zeroValue;
        cam->delta[1] = zeroValue;
        cam->delta[2] = zeroValue;
        cam->pyr_delta[0] = zeroValue;
        cam->pyr_delta[1] = zeroValue;
        cam->pyr_delta[2] = zeroValue;
        cam_orient_toCopy(num, cam);
        return;
    }

    if (num_targets == 0) {
        zeroValue = 0.0f;
        cam->delta[0] = zeroValue;
        cam->delta[1] = zeroValue;
        cam->delta[2] = zeroValue;
        cam->pyr_delta[0] = zeroValue;
        cam->pyr_delta[1] = zeroValue;
        cam->pyr_delta[2] = zeroValue;
        cam_orient_toCopy(num, cam);
        return;
    }

    if (PreCamOK == 0 && LockCamReq == 0 &&
        start_of_stage == 0 && end_of_stage == 0 && num == 0 &&
        cam->trans_mode < 0 && SupervisorMode == 0) {
        if (num == 0) {
            need_camreset += vb_elapsed;
        }
        if (need_camreset >= 90) {
            cam->trans_mode = 1;
            posbuf_idx = 0;
            last_posbuf_reset = 4;
            current_transmitter = -1;
            need_camreset = 0;
        }
    } else {
        need_camreset = 0;
    }

    savedYaw = savedPitch = 0.0f;
    savedTurn = savedPitch;
    if (found_transmitter != 0) {
        { Camera* bk = backup; CopyCam((u8*)cam, (u8*)bk); }
        savedTurn = (f32)rot_dir;
        savedPitch = dest_pitch;
        savedYaw = yaw_dest;
    }

    rotate_camera(num);
    if (cam->trans_mode >= 0) {
        transitionParts = 2;
        switch (cam->trans_mode) {
        case 0:
            cam->attn[0] = cam->wpos[0];
            cam->attn[1] = cam->wpos[1];
            cam->attn[2] = cam->wpos[2];
            cam->radius = 1.0f;
            get_rotation_for_multiplayer(num, 1);
            get_cam_wpos(num);
            zeroValue = 0.0f;
            cam->vel[0] = zeroValue;
            cam->vel[1] = zeroValue;
            cam->vel[2] = zeroValue;
            cam->avel[0] = zeroValue;
            cam->avel[1] = zeroValue;
            cam->avel[2] = zeroValue;
            fix_radiusCopy(cam);
            cam_orient_toCopy(num, cam);
            ProcCamera(num, 0);
            zoom_dir = 0;
            cam->trans_mode = -1;
            break;

        case 1:
            if (cam_wait <= 1) {
                oldPos[0] = cam->wpos[0];
                oldPos[1] = cam->wpos[1];
                oldPos[2] = cam->wpos[2];
                oldAttn[0] = cam->attn[0];
                oldAttn[1] = cam->attn[1];
                oldAttn[2] = cam->attn[2];

                get_rotation_for_multiplayer(num, 1);
                get_attn_pos(num, cam->attn);
                zeroValue = 0.0f;
                cam->delta[0] = zeroValue;
                cam->delta[1] = zeroValue;
                cam->delta[2] = zeroValue;
                if (start_of_stage == 0) {
                    get_cam_wpos(num);
                }
                if (adjust_radius(num) == 0) {
                    return;
                }
                if (radius_changed != 0) {
                    fix_radiusCopy(cam);
                }
                zeroValue = 0.0f;
                cam->vel[0] = zeroValue;
                cam->vel[1] = zeroValue;
                cam->vel[2] = zeroValue;
                cam->avel[0] = zeroValue;
                cam->avel[1] = zeroValue;
                cam->avel[2] = zeroValue;

                d[0] = cam->attn[0] - oldAttn[0];
                d[1] = cam->attn[1] - oldAttn[1];
                d[2] = cam->attn[2] - oldAttn[2];
                distance = sqrtf(d[2] * d[2] + (d[0] * d[0] + d[1] * d[1]));
                if (distance < 0.3) {
                    transitionParts = 1;
                }
                d[0] *= 0.1;
                d[1] *= 0.1;
                d[2] *= 0.1;
                cam->attn[0] = oldAttn[0] + d[0];
                cam->attn[1] = oldAttn[1] + d[1];
                cam->attn[2] = oldAttn[2] + d[2];

                d[0] = cam->wpos[0] - oldPos[0];
                d[1] = cam->wpos[1] - oldPos[1];
                d[2] = cam->wpos[2] - oldPos[2];
                distance = sqrtf(d[2] * d[2] + (d[0] * d[0] + d[1] * d[1]));
                if (distance < 0.3) {
                    transitionParts--;
                }
                d[0] *= 0.1;
                d[1] *= 0.1;
                d[2] *= 0.1;
                cam->wpos[0] = oldPos[0] + d[0];
                cam->wpos[1] = oldPos[1] + d[1];
                cam->wpos[2] = oldPos[2] + d[2];
                cam_orient_toCopy(num, cam);
            } else {
                cam_wait -= vb_elapsed;
                if (cam_wait <= 1) {
                    cam_wait = 1;
                }
                if (cam_wait < 45) {
                    for (scriptedPlayer = 0; scriptedPlayer < MAX_PLAYERS;
                         scriptedPlayer++) {
                        if (players[scriptedPlayer].state == 1 &&
                            (PlayerControl[scriptedPlayer].edges & 0x020000FF) != 0) {
                            cam_wait = 1;
                        }
                    }
                }
            }
            if (transitionParts == 0) {
                cam->trans_mode = -1;
                if (start_of_stage != 0) {
                    del_msgs_at_start();
                    start_of_stage = 0;
                    cam_wait = 0;
                    for (resetPlayer = 0; resetPlayer < MAX_PLAYERS; resetPlayer++) {
                        if (players[resetPlayer].state == 1) {
                            players[resetPlayer].come_to_see = 4;
                        }
                    }
                }
            }
            break;

        default:
            get_rotation_for_multiplayer(num, 1);
            if (num_targets > 0) {
                get_attn_pos(num, cam->attn);
            } else {
                cam->attn[0] = PlayerStartPos[0];
                cam->attn[1] = PlayerStartPos[1];
                cam->attn[2] = PlayerStartPos[2];
                cam->attn_dest[0] = cam->attn[0];
                cam->attn_dest[1] = cam->attn[1];
                cam->attn_dest[2] = cam->attn[2];
                cam->attn_dest_no_offset[0] = cam->attn[0];
                cam->attn_dest_no_offset[1] = cam->attn[1];
                cam->attn_dest_no_offset[2] = cam->attn[2];
            }
            zeroValue = 0.0f;
            cam->delta[0] = zeroValue;
            cam->delta[1] = zeroValue;
            cam->delta[2] = zeroValue;
            get_rotation_for_multiplayer(num, 1);
            get_cam_wpos(num);
            zeroValue = 0.0f;
            cam->vel[0] = zeroValue;
            cam->vel[1] = zeroValue;
            cam->vel[2] = zeroValue;
            cam->avel[0] = zeroValue;
            cam->avel[1] = zeroValue;
            cam->avel[2] = zeroValue;
            fix_radiusCopy(cam);
            cam_orient_toCopy(num, cam);
            ProcCamera(num, 0);
            zoom_dir = 0;
            cam->trans_mode = -1;
            break;
        }
    }

    if (cam->trans_mode >= 0) {
        return;
    }

    offscreen = 0;
    get_attn_pos(num, focus);
    positionCount = posbuf_idx;
    if (positionCount == 6) {
        for (i = 0; i < 6; i++) {
            followPositions[i][0] = followPositions[i + 1][0];
            followPositions[i][1] = followPositions[i + 1][1];
            followPositions[i][2] = followPositions[i + 1][2];
        }
    }
    followPositions[positionCount][0] = focus[0];
    followPositions[positionCount][1] = focus[1];
    followPositions[positionCount][2] = focus[2];
    if (positionCount < 6) {
        posbuf_idx++;
    }

    adjust_position(focus);
    cam->delta[0] = focus[0] - cam->attn[0];
    cam->delta[1] = focus[1] - cam->attn[1];
    cam->delta[2] = focus[2] - cam->attn[2];
    if (adjust_radius(num) == 0) {
        return;
    }

    distance = sqrtf(cam->delta[0] * cam->delta[0] + cam->delta[1] * cam->delta[1] + cam->delta[2] * cam->delta[2]);

    targetExtent = ScreenUsageRatio;
    ts_old = trans_speed;
    if (targetExtent < 0.6) {
        trans_speed = (f32)(0.7 * VB_SMOOTH(vb_elapsed));
        ld_max = 16.0f;
    } else if (targetExtent >= 0.9) {
        trans_speed = (f32)(0.25 * VB_SMOOTH(vb_elapsed));
        ld_max = 24.5f;
    } else {
        f64 extentDelta = 0.9 - targetExtent;
        f64 k = 8.5;
        trans_speed = (f32)(1.4999999999999996 * extentDelta + 0.25);
        ld_max = (f32)(24.5 - 3.33333333 * (extentDelta * k));
    }

    if (OnRotator < 0 && targetExtent >= 1.0) {
        trans_speed = targetExtent * (f32)VB_SMOOTH(vb_elapsed);
        ld_max = 10.0f;
    } else {
        previousSpeed = ts_old;
        desiredSpeed = trans_speed;
        if (previousSpeed < desiredSpeed) {
            if (desiredSpeed - previousSpeed > 0.6) {
                trans_speed = (f32)(0.6 + previousSpeed);
            }
        } else if (previousSpeed - desiredSpeed > 0.6) {
            trans_speed = (f32)(previousSpeed - 0.6);
        }
    }

    if (distance >= trans_speed) {
        maximumStep = ld_max;
        if (distance > maximumStep) {
            distance = maximumStep;
        }
        scale = trans_speed / distance;
        cam->delta[0] *= scale;
        cam->delta[1] *= scale;
        cam->delta[2] *= scale;
    }
    cam->attn[0] += cam->delta[0];
    cam->attn[1] += cam->delta[1];
    cam->attn[2] += cam->delta[2];

    get_rotation_for_multiplayer(num, 0);
    get_cam_wpos(num);
    zeroValue = 0.0f;
    cam->vel[0] = zeroValue;
    cam->vel[1] = zeroValue;
    cam->vel[2] = zeroValue;
    cam->avel[0] = zeroValue;
    cam->avel[1] = zeroValue;
    cam->avel[2] = zeroValue;
    if (radius_changed != 0) {
        fix_radiusCopy(cam);
    }
    cam_orient_toCopy(num, cam);

    if (LockCamEnable != 0 && found_transmitter != 0 &&
        ((cam->radius >= max_radius && OnRotator < 0) ||
         ((f64)cam->radius >= 80.0 && OnRotator >= 0)) &&
        (PreCamOK == 0 || yaw_dest != savedYaw)) {
        playerData = players;
        for (viewportPlayer = 0; viewportPlayer < MAX_PLAYERS;
             viewportPlayer++, playerData++) {
            if (playerData->state == 1) {
                get_screen_posCopy(((CameraStateView*)state)->cameras,
                                   0, &d[0], &screenY,
                                   playerData->col_pos);
                if (d[0] < (f32)(LLIM + 30) ||
                    d[0] > (f32)(RLIM - 30) ||
                    screenY > (f32)(ULIM - 20) ||
                    screenY < (f32)(DLIM + 40)) {
                    offscreen = 1;
                }
            }
        }
        if (offscreen != 0) {
            CopyCam((u8*)backup, (u8*)cam);
            rot_dir = (s32)savedTurn;
            dest_pitch = savedPitch;
            yaw_dest = savedYaw;
        }
        set_camera_mode((CameraStateView*)state, 5, CAM_OFF,
                             ((CameraStateView*)state)->cameras[5].a_mode);
    }
}
#undef backup
#undef followPositions
















void recalc_lookat(s32 num, s32 directly);
void init_targets(void);


void att_receive_yaw(s32 num);



void write_stage_info(s32 timer);









void ChangeWindow(void);




static inline f32 TargetAngle(OBJGRP *obj) {
    f32 z = obj->worldmat[2][2];
    f32 x = obj->worldmat[2][0];
    return atan2(x, z);
}

static inline void fix_radiusCopy2(Camera *cam, f32 dist) {
    f32 d[3];
    d[0] = cam->attn[0] - cam->wpos[0];
    d[1] = cam->attn[1] - cam->wpos[1];
    d[2] = cam->attn[2] - cam->wpos[2];
    SlowNormalVector(d);
    cam->attn[0] = d[0] * dist + cam->wpos[0];
    cam->attn[1] = d[1] * dist + cam->wpos[1];
    cam->attn[2] = d[2] * dist + cam->wpos[2];
}

static inline void cam_orient_toCopy2(s32 camIdx, Camera *cam) {
    f32 dir[3];
    f32 a[3];
    f32 b[3];
    a[0] = cam->wpos[0];
    a[1] = cam->wpos[1];
    a[2] = cam->wpos[2];
    b[0] = cam->attn[0];
    b[1] = cam->attn[1];
    b[2] = cam->attn[2];
    CameraSupervisor(camIdx);
    DoShake(a, b);
    dir[0] = b[0] - a[0];
    dir[1] = b[1] - a[1];
    dir[2] = b[2] - a[2];
    LookInDirection(dir, &cam->mat[0][0]);
}

void FirstPersonCamera(s32 num) {
    Camera *cam = &Cam[num];
    f32 d[4]; /* fourth element: the 8 pad bytes above d */
    f32 delta[3];
    f32 svec[3];
    f32 XYxform[16];
    s32 reset;
    f32 base;
    f32 len;
    f32 spd;
    f32 s;
    f32 diff;
    f32 step;
    f32 turn;

    reset = (cam->camobj == NULL) ? -1 : 0;
    cam->camobj = (struct OBJGRP *)NextPlayer(0);
    if (cam->camobj != NULL && (uptr)cam->camobj->node != 0) {
        if (reset != 0) {
            cam->trans_mode = 0;
        }
        base = TargetAngle(cam->camobj);
        switch (cam->trans_mode) {
        case 0:
            cam->pyr[0] = 0.0f;
            cam->pyr[1] = base;
            cam->pyr[2] = 0.0f;
            cam->trans_mode++;
            /* fallthrough */
        case 1:
            cam->attn[0] = cam->camobj->attn_pos[0];
            cam->attn[1] = cam->camobj->attn_pos[1];
            cam->attn[2] = cam->camobj->attn_pos[2];
            d[0] = cam->attn[0] - cam->wpos[0];
            d[1] = cam->attn[1] - cam->wpos[1];
            d[2] = cam->attn[2] - cam->wpos[2];
            if ((len = d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) > 0.0f) {
                volatile f32 t;
                f64 guess = __frsqrte((f64)len);
                guess = 0.5 * guess * (3.0 - guess * guess * len);
                guess = 0.5 * guess * (3.0 - guess * guess * len);
                guess = 0.5 * guess * (3.0 - guess * guess * len);
                guess = 0.5 * guess * (3.0 - guess * guess * len);
                t = (f32)(len * guess);
                len = t;
            }
            delta[0] = d[0];
            delta[1] = d[1];
            delta[2] = d[2];
            spd = len;
            if (len >= 1.0) {
                if (len >= 15.0) {
                    spd = 15.0f;
                }
                s = 1.0 / spd;
                delta[0] *= s;
                delta[1] *= s;
                delta[2] *= s;
                cam->wpos[0] += delta[0];
                cam->wpos[1] += delta[1];
                cam->wpos[2] += delta[2];
                delta[0] = cam->wpos[0] - cam->attn[0];
                delta[1] = cam->wpos[1] - cam->attn[1];
                delta[2] = cam->wpos[2] - cam->attn[2];
                cam->radius = sqrtf(delta[0] * delta[0] + delta[1] * delta[1] + delta[2] * delta[2]);
                cam->pyr[0] = get_pitch(&cam->wpos[0], &cam->attn[0]);
                cam->pyr[1] = get_yaw(&cam->wpos[0], &cam->attn[0]);
                cam_orient_toCopy2(num, cam);
            } else {
                cam->pyr[1] = AddAngle(cam->pyr[1], 3.141592654);
                cam->radius = 15.0f;
                radius_changed = 1;
                cam->trans_mode++;
            }
            break;
        case 2:
            turn = cam->pyr[0];
            if (0.0 != turn) {
                step = 0.05 * VB_SMOOTH((u32)(s32)vb_elapsed);
                if (turn < 0.0f) {
                    cam->pyr[0] = AddAngle(turn, step);
                    if (cam->pyr[0] >= 0.0) {
                        cam->pyr[0] = 0.0f;
                    }
                } else {
                    cam->pyr[0] = SubAngle(turn, step);
                    if (cam->pyr[0] <= 0.0) {
                        cam->pyr[0] = 0.0f;
                    }
                }
            }
            diff = FixAngle(cam->pyr[1] - base);
            if (0.0 != diff) {
                step = (3.141592654 / 90.0) * VB_SMOOTH((u32)(s32)vb_elapsed);
                if (diff < 0.0f) {
                    cam->pyr[1] = AddAngle(cam->pyr[1], step);
                    if (FixAngle(cam->pyr[1] - base) >= 0.0) {
                        cam->pyr[1] = base;
                    }
                } else {
                    cam->pyr[1] = SubAngle(cam->pyr[1], step);
                    if (FixAngle(cam->pyr[1] - base) <= 0.0) {
                        cam->pyr[1] = base;
                    }
                }
            }
            if (0.0 == cam->pyr[0] && cam->pyr[1] == base) {
                cam->trans_mode = -1;
            }
            break;
        default:
            cam->pyr[1] = base;
            cam->pyr[2] = 0.0f;
            break;
        }
        if (cam->trans_mode != 1) {
            cam->wpos[0] = cam->camobj->attn_pos[0];
            cam->wpos[1] = cam->camobj->attn_pos[1];
            cam->wpos[2] = cam->camobj->attn_pos[2];
            CreateYPRMatrix(XYxform, &cam->pyr[0]);
            svec[0] = 0.0f;
            svec[1] = 0.0f;
            svec[2] = cam->radius;
            WorldVector(svec, delta, XYxform);
            cam->attn[0] = cam->wpos[0] + delta[0];
            cam->attn[1] = cam->wpos[1] + delta[1];
            cam->attn[2] = cam->wpos[2] + delta[2];
            if (radius_changed != 0) {
                fix_radiusCopy2(cam, cam->radius);
            }
            cam_orient_toCopy2(num, cam);
        }
    }
}


static inline f32 sqrtfCopy(f32 x) {
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}

static inline f64 speedRange(void) { return 24.5 - 16.0; }

static inline void calc_cam_speed(void) {
    f64 t;
    if (ScreenUsageRatio < 0.6) {
        trans_speed = 0.7 * VB_SMOOTH(vb_elapsed);
        ld_max = 16.0f;
    } else if (ScreenUsageRatio >= 0.9) {
        trans_speed = 0.25 * VB_SMOOTH(vb_elapsed);
        ld_max = 24.5f;
    } else {
        t = 0.9 - ScreenUsageRatio;
        trans_speed = 1.4999999999999996 * t + 0.25;
        ld_max = 24.5 - 3.33333333 * (t * speedRange());
    }
    if (OnRotator < 0 && ScreenUsageRatio >= 1.0) {
        trans_speed = ScreenUsageRatio * VB_SMOOTH(vb_elapsed);
        ld_max = 10.0f;
    }
}

/* PS2 fix_radius (no GC symbol: always inlined): puts pos2 at distance rad
 * from pos1, along pos2 - pos1. */
static inline void fix_radius(f32 *pos1, f32 *pos2, f32 rad) {
    f32 tmpvec[3];

    tmpvec[0] = pos2[0] - pos1[0];
    tmpvec[1] = pos2[1] - pos1[1];
    tmpvec[2] = pos2[2] - pos1[2];
    SlowNormalVector(tmpvec);
    pos2[0] = tmpvec[0] * rad + pos1[0];
    pos2[1] = tmpvec[1] * rad + pos1[1];
    pos2[2] = tmpvec[2] * rad + pos1[2];
}

static inline void resetView(void) {
    f32 saved = default_pitch;
    get_rotation_for_multiplayer(5, 0);
    default_pitch = saved;
}

static inline void cam_orient_to(Camera *b) {
    f32 look[3];
    f32 wpos[3];
    f32 attn[3];
    wpos[0] = b->wpos[0];
    wpos[1] = b->wpos[1];
    wpos[2] = b->wpos[2];
    attn[0] = b->attn[0];
    attn[1] = b->attn[1];
    attn[2] = b->attn[2];
    CameraSupervisor(5);
    DoShake(wpos, attn);
    look[0] = attn[0] - wpos[0];
    look[1] = attn[1] - wpos[1];
    look[2] = attn[2] - wpos[2];
    LookInDirection(look, b->mat[0]);
}

static inline void checkOnScreen(Player *p, f32 *mtx, s32 cam, s32 i, s32 *ret) {
    f32 v[2];
    s16 pos[2];
    MBWindowProject(p->col_pos, (MBCamNode *)mtx, 0, pos);
    v[0] = pos[0];
    v[1] = pos[1];
    if (pos[0] < (f32)(LLIM + 0x1E) || v[0] > (f32)(RLIM - 0x1E) ||
        v[1] > (f32)(ULIM - 0x14) || v[1] < (f32)(DLIM + 0x28)) {
        PreCamOK = 0;
        *ret = 1;
        if (menu_on == 0) {
            xyprintf(0xA, i + 0xB, "PLR %d WILL BE OUT", i);
        }
    } else if (menu_on == 0) {
        xyprintf(0xA, i + 0xB, "                 ");
    }
    if (menu_on == 0) {
        xyprintf(0x28, i + 0xB, "X=%3d, Y=%3d, C=%d  ", (s32)v[0], (s32)v[1], *ret);
    }
}

/* Inlined copy of set_camera_mode(5, CAM_OFF, a) on the camera pointer (PS2 calls set_camera_mode here). */
static inline void set_camera_modeCopy(Camera *b, s32 mode) {
    if (b->c_mode != 0) {
        b->pc_mode = (s32)b->c_mode;
        b->c_mode = 0;
    }
    if (mode != (s32)b->a_mode) {
        b->pa_mode = (s32)b->a_mode;
        b->a_mode = mode;
    }
    b->state = 0;
}

s32 someone_will_be_off_screen(s32 me) {
    u8 *base = gCameraStateRaw;
    Camera *b = &((CameraStateView *)gCameraStateRaw)->cameras[5];
    Player *p;
    s32 i;
    s32 n = 5;
    s32 ret = 0;
    f32 cur[3];
    f32 len;
    f32 mx;
    f32 sc;
    Camera *cams = ((CameraStateView *)gCameraStateRaw)->cameras;

    CopyCam(cams, b);
    get_attn_pos(5, cur);
    radius_changed = 0;
    adjust_radius(5);
    b->delta[0] = cur[0] - b->attn[0];
    b->delta[1] = cur[1] - b->attn[1];
    b->delta[2] = cur[2] - b->attn[2];
    len = sqrtfCopy(b->delta[2] * b->delta[2] + (b->delta[0] * b->delta[0] + b->delta[1] * b->delta[1]));
    calc_cam_speed();
    if (len >= trans_speed) {
        mx = ld_max;
        if (len > mx) len = mx;
        sc = trans_speed / len;
        b->delta[0] *= sc;
        b->delta[1] *= sc;
        b->delta[2] *= sc;
    }
    b->attn[0] += b->delta[0];
    b->attn[1] += b->delta[1];
    b->attn[2] += b->delta[2];
    resetView();
    get_cam_wpos(5);
    b->vel[0] = 0.0f;
    b->vel[1] = 0.0f;
    b->vel[2] = 0.0f;
    b->avel[0] = 0.0f;
    b->avel[1] = 0.0f;
    b->avel[2] = 0.0f;
    if (radius_changed != 0) {
        fix_radius(b->attn, b->wpos, b->radius);
    }
    cam_orient_to(b);
    ProcCamera(5, 0);
    if (menu_on == 0) {
        xyprintf(0x28, 9, "PRE CAM=(%3d,%3d,%3d)", (s32)b->wpos[0], (s32)b->wpos[1], (s32)b->wpos[2]);
        xyprintf(0x28, 0xA, "PRE ATN=(%3d,%3d,%3d)", (s32)b->attn[0], (s32)b->attn[1], (s32)b->attn[2]);
    }
    for (i = 0, p = players; i <= me; i++, p++) {
        if (p->state == 1) {
            checkOnScreen(p, &((Camera *)(base + CAMERA_STATE_CAMERAS_OFF))[n].mat[0][0], n, i, &ret);
        }
    }
    set_camera_modeCopy(b, ((CameraStateView *)base)->cameras[5].a_mode);
    if (b->radius < max_radius || (b->radius < 80.0 && OnRotator != 0)) {
        ret = 0;
    }
    return ret;
}


static inline f32 fabsf_inline(f32 x) {
    *(u32 *)&x &= 0x7FFFFFFF;
    return x;
}

static inline f32 sqrtfCopy4(f32 x) {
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

static inline void LockCameraCopy(s32 time, s32 mode) {
    if (LockCamEnable != 0) {
        LockCamReq = mode;
        lock_this_time = 1;
        if (LockCamTimer < time) {
            LockCamTimer = time;
        }
        if (mode < 2 && ScreenUsageRatio < 0.9) {
            LockCamTimer = 0;
        }
    }
}

static inline f32 VecLen(f32 *v) { return sqrtfCopy4(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
#define MIN_X (LLIM + 0x1E)
#define MAX_X (RLIM - 0x1E)
#define MIN_Y (DLIM + 0x28)
#define MAX_Y (ULIM - 0x14)

/* Inlined copy of get_screen_pos (MBWindowProject into short point[2]; PS2 screen_limitation calls
 * get_screen_pos here), on the caller's view matrix instead of Cam[num]. */
static inline void get_screen_posCopy2(f32 *view, f32 *XXX, f32 *YYY, f32 *attnpos) {
    s16 point[2];

    MBWindowProject(attnpos, (MBCamNode *)view, 0, point);
    *XXX = point[0];
    *YYY = point[1];
}

s32 screen_limitation(s32 i, f32 *trans) {
    CameraStateView *mgr = (CameraStateView *)gCameraStateRaw;
    Player *p = &players[i];
    s32 Vis_V_Pix = MBScreenHeight();
    s32 Vis_H_Pix = MBScreenWidth();
    f32 tpos[3];
    f32 prev[2];
    f32 tpos2[3];
    f32 oldpos[3];
    f32 newpos[3];
    f32 dn[2];
    f32 oldlen;
    f32 len2;
    f32 sx;
    f32 sy;
    f32 x;
    f32 y;
    f32 *view;
    CameraTarget *e;
    s32 tidx;

    if (p->pmotion == 0x1D) {
        return 0;
    }

    view = &mgr->cameras[0].mat[0][0];
    prev[0] = p->scrnHX;
    prev[1] = p->scrnHY;
    tpos[0] = p->col_pos[0] + trans[0];
    tpos[1] = p->col_pos[1] + trans[1];
    tpos[2] = p->col_pos[2] + trans[2];
    get_screen_posCopy2(view, &x, &y, tpos);

    for (tidx = 0, e = mgr->targets; tidx < 15; tidx++, e++) {
        if (e->object == (OBJGRP *)p->mat) {
            break;
        }
    }
    if (tidx < 15) {
        if (e->limitedTop[1] - e->limitedBottom[1] >= 0.6 * (MAX_Y - MIN_Y)) {
            tpos2[0] = p->pos[0] + trans[0];
            tpos2[1] = p->pos[1] + trans[1];
            tpos2[2] = p->pos[2] + trans[2];
            get_screen_posCopy2(view, &sx, &sy, tpos2);
            if (e->limitedTop[1] - e->limitedBottom[1] <= y - sy) {
                trans[0] = 0.0f;
                trans[1] = 0.0f;
                trans[2] = 0.0f;
            }
        }
    }

    if (x > MIN_X && x < MAX_X && y > MIN_Y && y < MAX_Y) {
        if (num_targets > 1 && (prev[0] <= MIN_X || prev[0] >= MAX_X || prev[1] <= MIN_Y || prev[1] >= MAX_Y) &&
            (mgr->cameras[0].radius >= 80.0 || OnRotator < 0)) {
            LockCameraCopy(60, 1);
        }
        return 1;
    }

    if (prev[0] > MIN_X && prev[0] < MAX_X && x > MIN_X && x < MAX_X &&
        fabsf_inline(prev[1] - MboxWinPtr->vcenter) > fabsf_inline(y - MboxWinPtr->vcenter)) {
        if (num_targets > 1 && (prev[1] <= MIN_Y || prev[1] >= MAX_Y) &&
            (mgr->cameras[0].radius >= 80.0 || OnRotator < 0)) {
            LockCameraCopy(60, 1);
        }
        return 2;
    }

    if (prev[1] > MIN_Y && prev[1] < MAX_Y && y > MIN_Y && y < MAX_Y &&
        fabsf_inline(prev[0] - MboxWinPtr->hcenter) > fabsf_inline(x - MboxWinPtr->hcenter)) {
        if (num_targets > 1 && (prev[0] <= MIN_X || prev[0] >= MAX_X) &&
            (mgr->cameras[0].radius >= 80.0 || OnRotator < 0)) {
            LockCameraCopy(60, 1);
        }
        return 3;
    }

    if (fabsf_inline(prev[1] - MboxWinPtr->vcenter) > fabsf_inline(y - MboxWinPtr->vcenter) &&
        fabsf_inline(prev[0] - MboxWinPtr->hcenter) > fabsf_inline(x - MboxWinPtr->hcenter)) {
        if (num_targets > 1 && (prev[0] <= MIN_X || prev[0] >= MAX_X || prev[1] <= MIN_Y || prev[1] >= MAX_Y) &&
            (mgr->cameras[0].radius >= 80.0 || OnRotator < 0)) {
            LockCameraCopy(60, 1);
        }
        return 4;
    }

    if (x <= MIN_X || x >= MAX_X || y <= MIN_Y || y >= MAX_Y) {
        f32 *attn;
        f32 *attnZ;
        s32 cy;
        s32 cx;
        f32 dpy;
        f32 dpx;
        f32 oldlen2D;
        f32 distNew;

        /* The attention point's z is read through attn and attnZ; reading it
         * through mgr->cameras[0] in either place changes the code. */
        attn = ((CameraStateView *)mgr)->cameras[0].attn;
        attnZ = &mgr->cameras[0].attn[2];
        oldpos[0] = p->pos[0] + p->anchor_pos[0];
        oldpos[1] = p->pos[1] + p->anchor_pos[1];
        oldpos[2] = p->pos[2] + p->anchor_pos[2];
        oldpos[0] -= mgr->cameras[0].attn[0];
        oldpos[1] -= mgr->cameras[0].attn[1];
        oldpos[2] -= attn[2];
        newpos[0] = oldpos[0] + trans[0];
        newpos[1] = oldpos[1] + trans[1];
        newpos[2] = oldpos[2] + trans[2];
        cy = Vis_V_Pix - 0x40;
        cx = Vis_H_Pix / 2;
        dpx = prev[0] - cx;
        dpy = prev[1] - cy;
        dn[0] = x - cx;
        dn[1] = y - cy;
        oldlen2D = dpx * dpx + dpy * dpy;
        distNew = dn[0] * dn[0] + dn[1] * dn[1];
        oldlen = sqrtfCopy4(oldpos[0] * oldpos[0] + oldpos[1] * oldpos[1] + oldpos[2] * oldpos[2]);
        len2 = VecLen(newpos);

        if (BossType < 0) {
            if (len2 > oldlen) {
                if (!((s32)x == (s32)prev[0] && y > MIN_Y && y < MAX_Y) &&
                    !((s32)y == (s32)prev[1] && x > MIN_X && x < MAX_X)) {
                    trans[0] = 0.0f;
                    trans[1] = 0.0f;
                    trans[2] = 0.0f;
                }
            }
        } else if (distNew > oldlen2D) {
            f32 dx = *attn - p->col_pos[0];
            f32 dz = *attnZ - p->col_pos[2];
            f32 old = dx * dx + dz * dz;

            dx -= trans[0];
            dz -= trans[2];
            if (dx * dx + dz * dz > old) {
                if (!((s32)x == (s32)prev[0] && y > MIN_Y && y < MAX_Y) &&
                    !((s32)y == (s32)prev[1] && x > MIN_X && x < MAX_X)) {
                    trans[0] = 0.0f;
                    trans[1] = 0.0f;
                    trans[2] = 0.0f;
                }
            }
        }

        if (prev[0] <= MIN_X || prev[0] >= MAX_X || prev[1] <= MIN_Y || prev[1] >= MAX_Y) {
            TargetOffScreen = 1;
        } else if (BossType >= 0) {
            someone_will_be_off_screen(i);
        }
        if (BossType < 0) {
            someone_will_be_off_screen(i);
        }
        if ((OnRotator < 0 && mgr->cameras[0].radius >= max_radius) || (OnRotator >= 0 && mgr->cameras[0].radius >= 80.0)) {
            if (ScreenUsageRatio >= 0.85) {
                if (BossType >= 0) {
                    if (num_targets > 1) {
                        if (TargetOffScreen == 0) {
                            LockCameraCopy(60, 1);
                        } else {
                            LockCamReq = 0;
                            lock_this_time = 0;
                            LockCamTimer = 0;
                        }
                    }
                } else if (num_targets > 1) {
                    LockCameraCopy(60, 1);
                }
            }
        }
        return 5;
    }

    tpos[0] = p->pos[0];
    tpos[1] = p->pos[1];
    tpos[2] = p->pos[2];
    p->pos[0] += trans[0];
    p->pos[1] += trans[1];
    p->pos[2] += trans[2];
    UpdateObjAttnOffset((struct OBJGRP *)p->mat, p->anchor_pos);
    if (someone_will_be_off_screen(i) != 0) {
        LockCameraCopy(60, 1);
    }
    p->pos[0] = tpos[0];
    p->pos[1] = tpos[1];
    p->pos[2] = tpos[2];
    UpdateObjAttnOffset((struct OBJGRP *)p->mat, p->anchor_pos);
    return 6;
}


void LockCamera(s32 frames, s32 val) {
    if (LockCamEnable != 0) {
        LockCamReq = val;
        lock_this_time = 1;
        if (LockCamTimer < frames) {
            LockCamTimer = frames;
        }
        if (val < 2 && ScreenUsageRatio < 0.9) {
            LockCamTimer = 0;
        }
    }
}

#pragma push


/* The stack locals of the helpers init_game_cam inlines, at the frame offsets
 * of its code (the struct sits at r1+0x18). The PS2 build calls them here:
 * fix_radius (tmpvec), cam_orient_to for cameras 0, 2 and 3 (look, wpos,
 * attn: wpos and attn are copies DoShake offsets, look the view direction)
 * and sqrtf (the stored Newton result, the MSL sqrtf idiom). Written as
 * inlines, without opt_common_subs off, the code matches but the frame needs
 * the 8- and 20-byte slots below, whose owners are not identified. */
typedef struct CameraLevelScratch {
    f32 look3[3];           /* stack +0x18 */
    f32 wpos3[3];           /* stack +0x24 */
    f32 attn3[3];           /* stack +0x30 */
    u8 _pad3C[8];
    f32 look2[3];           /* stack +0x44 */
    f32 wpos2[3];           /* stack +0x50 */
    f32 attn2[3];           /* stack +0x5C */
    u8 _pad68[8];
    f32 dist;               /* stack +0x70 */
    u8 _pad74[8];
    f32 look0[3];           /* stack +0x7C */
    f32 wpos0[3];           /* stack +0x88 */
    f32 attn0[3];           /* stack +0x94 */
    f32 tmpvec[3];          /* stack +0xA0 */
    u8 _padAC[0x14];
} CameraLevelScratch;

/* needs #pragma opt_common_subs off: without it init_game_cam needs one more saved register (stmw r26 instead of r27) and shifts its player/camera pointers down one register ; no pragma-free source found */
#pragma opt_common_subs off
void init_game_cam(s32 skip_initview)
{
    Player *player;
    Camera *cam2;
    Camera *cam0;
    s32 cameraIndex;
    f32 distance;
    CameraStateView *state = (CameraStateView *)gCameraStateRaw;
    f64 wrappedAngle;
    Camera *cam1;
    f32 zeroValue;
    /* XYxform (one per block on Xbox), svec, delta: Xbox PDB locals. margin and d
     * are PS2 stack arrays (the bound offsets, the transmitter-to-start vector);
     * GC keeps their elements in registers but their frame slots. */
    f32 XYxform2[4][4];
    f32 svec[3];
    f32 margin[3];
    f32 delta[3];
    f32 d[3];
    f32 XYxform[4][4];
    CameraLevelScratch scratch;
    Camera *cam3;
    Player *p2;
    s32 tries;
    f32 radius;
    sptr playerIndex;
    f64 root;
    camera_data *cd = level_data->camera;
    s32 *playerNumber;
    struct OBJGRP *playerObject;
    event_num = -1;
    event_mode = -1;
    OnRotator = -1;
    player = players;
    for (tries = 0; tries < MAX_PLAYERS; tries++, player++) {
        if (player->state == 1) {
            UpdatePlayerWorldMat(player, 1);
        }
    }

    NumEnemies = cd->enemax;
#ifdef PLATFORM_PC
    NumEnemies = coop_enemy_slots(NumEnemies);
#endif
    if ((s8)cd->limits_start_event[0] == 0) { /* Xbox char limits: signed */
        margin[0] = 8.0f;
        margin[1] = 0.0f;
        margin[2] = 8.0f;
        cd->min[0] = WorldInfo.worldmin[0] + margin[0];
        cd->min[1] = WorldInfo.worldmin[1] + margin[1];
        cd->min[2] = WorldInfo.worldmin[2] + margin[2];
        margin[0] = -8.0f;
        margin[1] = 4.0f;
        margin[2] = -8.0f;
        cd->max[0] = WorldInfo.worldmax[0] + margin[0];
        cd->max[1] = WorldInfo.worldmax[1] + margin[1];
        cd->max[2] = WorldInfo.worldmax[2] + margin[2];
    }
    state->attn_min[0] = cd->min[0];
    state->attn_min[1] = cd->min[1];
    state->attn_min[2] = cd->min[2];
    state->attn_max[0] = cd->max[0];
    state->attn_max[1] = cd->max[1];
    state->attn_max[2] = cd->max[2];
    ignore_cam_limit = 2;
    cam0 = &state->cameras[0];
    {
        CAM_MODE previousMode = cam0->c_mode;
        if (previousMode != CAM_GAME) {
            cam0->pc_mode = previousMode;
            cam0->c_mode = CAM_GAME;
        }
    }
    if (cam0->a_mode != ATN_TARGET) {
        cam0->pa_mode = cam0->a_mode;
        cam0->a_mode = ATN_TARGET;
    }
    cam0->trans_mode = 3;
    posbuf_idx = 0;
    last_posbuf_reset = 7;
    current_transmitter = -1;
    need_camreset = 0;
    cam_wait = 0;
    zeroValue = 0.0f;
    cam0->vel[0] = zeroValue;
    cam0->vel[1] = zeroValue;
    cam0->vel[2] = zeroValue;
    cam0->avel[0] = zeroValue;
    cam0->avel[1] = zeroValue;
    cam0->avel[2] = zeroValue;
    BossCamMode = 0;
    if (num_targets == 0) {
        cam0->attn[0] = PlayerStartPos[0];
        cam0->attn[1] = PlayerStartPos[1];
        cam0->attn[2] = PlayerStartPos[2];
        cam0->attn_dest[0] = cam0->attn[0];
        cam0->attn_dest[1] = cam0->attn[1];
        cam0->attn_dest[2] = cam0->attn[2];
        cam0->attn_dest_no_offset[0] = cam0->attn[0];
        cam0->attn_dest_no_offset[1] = cam0->attn[1];
        cam0->attn_dest_no_offset[2] = cam0->attn[2];
    } else {
        get_attn_pos(0, cam0->attn);
    }
    yaw_dest = yaw_off[yaw_mode];
    if (found_transmitter != 0) {
        StartTransmitter->active = 0;
        receive_yaw(0, 0.5f);
        default_pitch = dest_pitch;
        cam0->pyr[0] = default_pitch;
        cam0->pyr[1] = yaw_dest;
    }
    get_rotation_for_multiplayer(0, 1);
    get_cam_wpos(0);
    if (radius_changed != 0) {
        radius = cam0->radius;
        scratch.tmpvec[0] = cam0->wpos[0] - cam0->attn[0];
        scratch.tmpvec[1] = cam0->wpos[1] - cam0->attn[1];
        scratch.tmpvec[2] = cam0->wpos[2] - cam0->attn[2];
        SlowNormalVector(scratch.tmpvec);
        cam0->wpos[0] = cam0->attn[0] + (scratch.tmpvec[0] * radius);
        cam0->wpos[1] = cam0->attn[1] + (scratch.tmpvec[1] * radius);
        cam0->wpos[2] = cam0->attn[2] + (scratch.tmpvec[2] * radius);
    }
    cam0->cam_dest[0] = cam0->wpos[0];
    cam0->cam_dest[1] = cam0->wpos[1];
    cam0->cam_dest[2] = cam0->wpos[2];
    cam0->attn_dest[0] = cam0->attn[0];
    cam0->attn_dest[1] = cam0->attn[1];
    cam0->attn_dest[2] = cam0->attn[2];
    scratch.wpos0[0] = cam0->wpos[0];
    scratch.wpos0[1] = cam0->wpos[1];
    scratch.wpos0[2] = cam0->wpos[2];
    scratch.attn0[0] = cam0->attn[0];
    scratch.attn0[1] = cam0->attn[1];
    scratch.attn0[2] = cam0->attn[2];
    CameraSupervisor(0);
    DoShake(scratch.wpos0, scratch.attn0);
    scratch.look0[0] = scratch.attn0[0] - scratch.wpos0[0];
    scratch.look0[1] = scratch.attn0[1] - scratch.wpos0[1];
    scratch.look0[2] = scratch.attn0[2] - scratch.wpos0[2];
    LookInDirection(scratch.look0, cam0->mat[0]);
    cam0->state = 1;
    cam1 = &state->cameras[1];
    {
        CAM_MODE previousMode = cam1->c_mode;
        if (previousMode != CAM_OBJEYE) {
            cam1->pc_mode = previousMode;
            cam1->c_mode = CAM_OBJEYE;
        }
    }
    if (cam1->a_mode != ATN_FREE) {
        cam1->pa_mode = cam1->a_mode;
        cam1->a_mode = ATN_FREE;
    }
    cam1->trans_mode = 0;
    cameraIndex = *(playerNumber = &state->cameras[0].pn);
    for (tries = 0; tries < MAX_PLAYERS; tries++) {
        p2 = players + cameraIndex;
        if (p2->state == 1 || p2->state == 4) {
            *playerNumber = cameraIndex;
            playerObject = (struct OBJGRP *)p2->mat;
            goto level_player_found;
        }
        cameraIndex++;
        if (cameraIndex >= MAX_PLAYERS) {
            cameraIndex = 0;
        }
    }

    playerObject = 0;
level_player_found:
    cam1->camobj = playerObject;

    cam1->state = 1;
    cam2 = &state->cameras[2];
    if (game_mode == MA_DEMO || game_mode == MA_INSTRUCT || skip_initview != 0 || StartTransmitter == 0) {
        cam2->state = 0;
        cam_no = 0;
    } else {
        cam2->wpos[0] = StartTransmitter->pos[0];
        cam2->wpos[1] = StartTransmitter->pos[1];
        cam2->wpos[2] = StartTransmitter->pos[2];
        cam2->pyr[0] = StartTransmitter->pyr[0];
        cam2->pyr[1] = StartTransmitter->pyr[1];
        cam2->pyr[2] = StartTransmitter->pyr[2];
        cam2->pyr[0] = -cam2->pyr[0];
        wrappedAngle = cam2->pyr[1];
        wrappedAngle += 3.141592654;
        cam2->pyr[1] = (f32) wrappedAngle;
        wrappedAngle = cam2->pyr[1];
        if (wrappedAngle > 3.141592654) {
            wrappedAngle -= 6.283185308;
        } else if (wrappedAngle <= -3.141592654) {
            wrappedAngle = 6.283185308 + wrappedAngle;
        }
        cam2->pyr[1] = (f32) wrappedAngle;
        CreateYPRMatrix(XYxform[0], cam2->pyr);
        d[0] = cam2->wpos[0] - PlayerStartPos[0];
        d[1] = cam2->wpos[1] - PlayerStartPos[1];
        d[2] = cam2->wpos[2] - PlayerStartPos[2];
        distance = (d[0] * d[0]) + (d[1] * d[1]) + (d[2] * d[2]);
        if (distance > 0.0f) {
            root = __frsqrte(distance);
            root = (0.5 * root) * (-(((root * root) * distance) - 3.0));
            root = (0.5 * root) * (-(((root * root) * distance) - 3.0));
            root = (0.5 * root) * (-(((root * root) * distance) - 3.0));
            scratch.dist = (f32) (distance * ((0.5 * root) * (-(((root * root) * distance) - 3.0))));
            distance = scratch.dist;
        }
        cam2->radius = distance;
        svec[0] = 0.0f;
        svec[1] = 0.0f;
        svec[2] = cam2->radius;
        WorldVector(svec, delta, XYxform[0]);
        cam2->attn[0] = cam2->wpos[0] + delta[0];
        cam2->attn[1] = cam2->wpos[1] + delta[1];
        cam2->attn[2] = cam2->wpos[2] + delta[2];
        wrappedAngle = cam2->pyr[1];
        wrappedAngle += 3.141592654;
        cam2->pyr[1] = (f32) wrappedAngle;
        wrappedAngle = cam2->pyr[1];
        if (wrappedAngle > 3.141592654) {
            wrappedAngle -= 6.283185308;
        } else if (wrappedAngle <= -3.141592654) {
            wrappedAngle = 6.283185308 + wrappedAngle;
        }
        cam2->pyr[1] = (f32) wrappedAngle;
        if (cam2->c_mode != CAM_LOCK) {
            cam2->pc_mode = cam2->c_mode;
            cam2->c_mode = CAM_LOCK;
        }
        if (cam2->a_mode != ATN_LOCK) {
            cam2->pa_mode = cam2->a_mode;
            cam2->a_mode = ATN_LOCK;
        }
        cam2->trans_mode = 0;
        scratch.wpos2[0] = cam2->wpos[0];
        scratch.wpos2[1] = cam2->wpos[1];
        scratch.wpos2[2] = cam2->wpos[2];
        scratch.attn2[0] = cam2->attn[0];
        scratch.attn2[1] = cam2->attn[1];
        scratch.attn2[2] = cam2->attn[2];
        CameraSupervisor(2);
        DoShake(scratch.wpos2, scratch.attn2);
        scratch.look2[0] = scratch.attn2[0] - scratch.wpos2[0];
        scratch.look2[1] = scratch.attn2[1] - scratch.wpos2[1];
        scratch.look2[2] = scratch.attn2[2] - scratch.wpos2[2];
        LookInDirection(scratch.look2, cam2->mat[0]);
        cam_wait = 91;
        start_of_stage = 1;
        init_stage_info();
        cam_no = 2;
        cam2->state = 1;
    }
    cam3 = &state->cameras[3];
    {
        CAM_MODE previousMode = cam3->c_mode;
        if (cam3->c_mode != CAM_VECDIST) {
            cam3->pc_mode = previousMode;
            cam3->c_mode = CAM_VECDIST;
        }
    }
    if (cam3->a_mode != ATN_TARGET) {
        cam3->pa_mode = cam3->a_mode;
        cam3->a_mode = ATN_TARGET;
    }
    cameraIndex = 0;
    cam3->trans_mode = 0;
    {
        cam3->vel[0] = 0.0f;
        cam3->vel[1] = 0.0f;
        cam3->vel[2] = 0.0f;
        cam3->avel[0] = 0.0f;
        cam3->avel[1] = 0.0f;
        cam3->avel[2] = 0.0f;
        cam3->attn[0] = state->cameras[0].attn[0];
        cam3->attn[1] = state->cameras[0].attn[1];
        cam3->attn[2] = state->cameras[0].attn[2];
        cam3->radius = 80.0f;
        cam3->pyr[0] = 1.134464f;
        cam3->pyr[1] = 0.0f;
        cam3->pyr[2] = 0.0f;
        CreateYPRMatrix(XYxform2[0], cam3->pyr);
    }
    svec[0] = 0.0f;
    svec[1] = 0.0f;
    svec[2] = cam3->radius;
    WorldVector(svec, delta, XYxform2[0]);
    cam3->wpos[0] = cam3->attn[0] + delta[0];
    cam3->wpos[1] = cam3->attn[1] + delta[1];
    cam3->wpos[2] = cam3->attn[2] + delta[2];
    scratch.wpos3[0] = cam3->wpos[0];
    scratch.wpos3[1] = cam3->wpos[1];
    scratch.wpos3[2] = cam3->wpos[2];
    scratch.attn3[0] = cam3->attn[0];
    scratch.attn3[1] = cam3->attn[1];
    scratch.attn3[2] = cam3->attn[2];
    CameraSupervisor(3);
    DoShake(scratch.wpos3, scratch.attn3);
    scratch.look3[0] = scratch.attn3[0] - scratch.wpos3[0];
    scratch.look3[1] = scratch.attn3[1] - scratch.wpos3[1];
    scratch.look3[2] = scratch.attn3[2] - scratch.wpos3[2];
    LookInDirection(scratch.look3, cam3->mat[0]);
    cam3->state = 1;
    /* &state->cameras[cameraIndex] here moves the camera base into another
     * register and shifts the frame by 4 bytes. */
    tries = cameraIndex;
    zeroValue = 0.0f;
    do {
        Camera *cam;
        playerIndex = (sptr) state + tries;
        cam = (Camera *) (playerIndex += 0xC8);
        ProcCamera(cameraIndex, 0);
        cam->limit_pos[0] = cam->mat[3][0];
        cam->limit_pos[1] = cam->mat[3][1];
        cam->limit_pos[2] = cam->mat[3][2];
        cam->limit_vel[0] = zeroValue;
        cam->limit_vel[1] = zeroValue;
        cam->limit_vel[2] = zeroValue;
        cameraIndex++;
        tries += sizeof(Camera);
    } while (cameraIndex <= 3);
}














void recalc_lookat(s32 num, s32 directly);
void init_targets(void);


void att_receive_yaw(s32 num);



void write_stage_info(s32 timer);







void ChangeWindow(void);


#pragma pop

void DoShake(f32 *wpos, f32 *attn) {
    f32 ang;

    if (shaking == 0) {
        return;
    }
    switch (paused | help) {
    case 0:
        break;
    default:
        return;
    }
    if ((shake_count -= (s32)vb_elapsed) < 0) {
        shaking = 0;
        shake_priority = 0;
    }
    if ((shake_delay -= (s32)vb_elapsed) < 0) {
        shake_delay = 0;
    }
    switch (shake_type) {
    case 0:
        if (shake_delay <= 0) {
            ang = FixAngle(0.6632251158444444 * shake_count);
            attn[0] += shake_rad * cos(ang);
            attn[2] += shake_rad * sin(ang);
        }
        break;
    case 1:
        if (shake_delay <= 0) {
            ang = FixAngle(0.6632251158444444 * shake_count);
            wpos[0] += shake_rad * cos(ang);
            wpos[2] += shake_rad * sin(ang);
        }
        break;
    case 2:
        if (shake_delay <= 0) {
            ang = FixAngle(0.6632251158444444 * shake_count);
            attn[0] += shake_rad * cos(ang);
            attn[2] += shake_rad * sin(ang);
            wpos[0] += shake_rad * cos(ang);
            wpos[2] += shake_rad * sin(ang);
        }
        break;
    }
}


void ShakeCamera(s32 type, s32 delay, s32 time, s32 pri, f32 val) {
    if (((s32) shaking == 0) || (pri >= (s32) shake_priority)) {
        shake_type = type;
        shaking = 1;
        shake_delay = delay;
        shake_count = time;
        shake_rad = val;
        shake_priority = pri;
    }
}

#pragma push


/* needs #pragma opt_lifetimes off: without it rotate_camera splits cam, forming the slot pointer in r4 and the cams pointer in r30 instead of reusing r30 for both ; no pragma-free source found */
#pragma opt_lifetimes off
static f32 nearest_dist(f32 *a, f32 *b) {
    f32 best = 100000.0f;
    f32 d = a[0] - b[0];
    if (d < best) {
        best = d;
    }
    return best;
}

void rotate_camera(s32 num) {
    f32 *tbl = yaw_off;
    CameraStateView *mgr = (CameraStateView *)gCameraStateRaw;
    f32 old;

    if (found_transmitter == 0) {
        old = yaw_dest;
        if (cam_wait == 0 || start_of_stage != 0) {
            return;
        }
        if (rot_dir > 0) {
            yaw_dest = old + 0.05235987756666667 * VB_SMOOTH(vb_elapsed);
            if (old < tbl[yaw_mode] && yaw_dest >= tbl[yaw_mode]) {
                yaw_dest = tbl[yaw_mode];
                cam_wait = 0;
            }
        } else {
            yaw_dest = old - 0.05235987756666667 * VB_SMOOTH(vb_elapsed);
            switch (yaw_mode) {
            case 2:
                if (old > -3.141592654 && yaw_dest <= -3.141592654) {
                    yaw_dest = tbl[yaw_mode];
                    cam_wait = 0;
                }
                break;
            default:
                if (old > tbl[yaw_mode] && yaw_dest <= tbl[yaw_mode]) {
                    yaw_dest = tbl[yaw_mode];
                    cam_wait = 0;
                }
                break;
            }
        }
        yaw_dest = FixAngle(yaw_dest);
        return;
    }

    {
        Camera *cam = (Camera *)((u8 *)mgr + num * sizeof(Camera));
        f32 prev = ((CameraStateView *)cam)->cameras[0].pyr[1];
        f32 *hist;
        f32 diff;
        f32 step;

        cam = ((CameraStateView *)cam)->cameras;
        if (start_of_stage != 0 || TargetOffScreen != 0) {
            return;
        }
        hist = &mgr->yaw_hist[1];
        mgr->yaw_hist[2] = mgr->yaw_hist[1];
        mgr->yaw_hist[1] = mgr->yaw_hist[0];
        mgr->yaw_hist[0] = prev;
        receive_yaw(num, 0.33333334f);
        diff = fabsf_inline(yaw_dest - cam->pyr[1]);
        if (diff > 3.141592654) {
            diff = 6.283185308 - diff;
        }
        diff *= 0.0125;
        if (diff < 0.004363323130555556) {
            diff = 0.004363323f;
        }
        step = diff * VB_SMOOTH(vb_elapsed);
        if (rot_dir > 0 && cam->pyr[1] != yaw_dest) {
            cam->pyr[1] += step;
            cam->pyr[1] = cam->pyr[1] > 3.141592654 ? cam->pyr[1] - 6.283185308
                             : cam->pyr[1] <= -3.141592654 ? 6.283185308 + cam->pyr[1]
                             : cam->pyr[1];
            if (prev > cam->pyr[1]) {
                if (yaw_dest > prev || yaw_dest <= cam->pyr[1]) {
                    cam->pyr[1] = yaw_dest;
                    rot_dir = 0;
                }
            } else if (cam->pyr[1] - yaw_dest < 3.141592654 && cam->pyr[1] >= yaw_dest) {
                cam->pyr[1] = yaw_dest;
                rot_dir = 0;
            }
        } else if (rot_dir < 0 && cam->pyr[1] != yaw_dest) {
            cam->pyr[1] -= step;
            cam->pyr[1] = cam->pyr[1] > 3.141592654 ? cam->pyr[1] - 6.283185308
                             : cam->pyr[1] <= -3.141592654 ? 6.283185308 + cam->pyr[1]
                             : cam->pyr[1];
            if (prev < cam->pyr[1]) {
                if (yaw_dest < prev || yaw_dest >= cam->pyr[1]) {
                    cam->pyr[1] = yaw_dest;
                    rot_dir = 0;
                }
            } else if (yaw_dest - cam->pyr[1] < 3.141592654 && cam->pyr[1] <= yaw_dest) {
                cam->pyr[1] = yaw_dest;
                rot_dir = 0;
            }
        } else {
            cam->pyr[1] = yaw_dest;
            rot_dir = 0;
        }
        if ((cam->pyr[1] > 0.0f && hist[0] > 0.0f && mgr->yaw_hist[0] < 0.0f) ||
            (cam->pyr[1] < 0.0f && hist[0] < 0.0f && mgr->yaw_hist[0] > 0.0f)) {
            cam->pyr[1] = yaw_dest;
            rot_dir = 0;
        }
    }
}
#pragma pop






















static inline f32 cam_sqrtf(f32 x) {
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

static inline f32 cam_fabsf(f32 x) {
    *(u32 *)&x &= 0x7FFFFFFF;
    return x;
}

static inline f64 cam_fabs(f64 x) {
    return __fabs(x);
}


/* Pick the two active trigger cameras (Transmitters) nearest the attention
 * destination and blend between them. */
s32 receive_yaw(s32 num, f32 div_point)
{
    Camera* cam = &Cam[num];
    f32 yd1 = 0.0f;
    f32 nearestDist = 100000.0f;
    f32 mindist2 = 100000.0f;
    f32 yd2 = 0.0f;
    f32 pd1 = 0.0f;
    f32 pd2 = 0.0f;
    s32 count = 0;
    s32 reload_supertrans = 0;
    s32 current;
    s32 i;
    TRANSMITTER* node;
    TRANSMITTER* bestTrigger;
    TRANSMITTER* selectedTrigger;
    f32 delta[3];
    f32 ptemp[3];

    if (current_transmitter < 0) {
        div_point = 0.5f;
    } else if (num == 0 && SupervisorMode != 0 && cam->c_mode == 3 &&
               ScreenUsageRatio >= 0.625 &&
               SuperTrans1 != transmitter1 &&
               SuperTrans1 != transmitter2 &&
               SuperTrans2 != transmitter1 &&
               SuperTrans2 != transmitter2) {
        div_point = 0.5f;
        reload_supertrans = 1;
    }

    for (i = 0; i < NumTransmitters; i++) {
        node = &Transmitters[i];
        if (node->attract == 0 && node->active != 0) {
            f32 d;
            delta[0] = cam->attn_dest_no_offset[0] - node->pos[0];
            delta[1] = cam->attn_dest_no_offset[1] - node->pos[1];
            delta[2] = cam->attn_dest_no_offset[2] - node->pos[2];
            d = cam_sqrtf(delta[0] * delta[0] + delta[1] * delta[1] + delta[2] * delta[2]) + cam_fabsf(delta[1]);

            current = current_transmitter;
            if (current < 0) {
                if (d < nearestDist) {
                    transmitter2 = transmitter1;
                    mindist2 = nearestDist;
                    yd2 = yd1;
                    count++;
                    pd2 = pd1;
                    transmitter1 = i;
                    nearestDist = d;
                    yd1 = node->pyr[1];
                    pd1 = node->pyr[0];
                } else if (d < mindist2) {
                    transmitter2 = i;
                    mindist2 = d;
                    count++;
                    yd2 = node->pyr[1];
                    pd2 = node->pyr[0];
                }
            } else if (i == current) {
                transmitter2 = i;
                mindist2 = d;
                count++;
                yd2 = node->pyr[1];
                pd2 = node->pyr[0];
            } else if (d < nearestDist) {
                transmitter1 = i;
                nearestDist = d;
                count++;
                yd1 = node->pyr[1];
                pd1 = node->pyr[0];
            }
        }
    }

    if (current_transmitter >= 0 && nearestDist > mindist2) {
        f32 tPitch;
        f32 tYaw;
        s32 tIdx;
        f32 tDist;

        tDist = nearestDist;
        tIdx = transmitter1;
        tYaw = yd1;
        tPitch = pd1;
        nearestDist = mindist2;
        transmitter1 = transmitter2;
        yd1 = yd2;
        pd1 = pd2;
        transmitter2 = tIdx;
        mindist2 = tDist;
        yd2 = tYaw;
        pd2 = tPitch;
    }

    if (count == 1) {
        transmitter2 = transmitter1;
        mindist2 = nearestDist;
        yd2 = yd1;
        pd2 = pd1;
    }

    if (count != 0) {
        f32 segLen;
        f32 ratio;
        f32 diff;

        bestTrigger = &Transmitters[transmitter1];
        selectedTrigger = &Transmitters[transmitter2];
        if (0.0 == nearestDist + mindist2) {
            return 0;
        }
        if (count == 1) {
            return 0;
        }

        PointLineColl(cam->attn, bestTrigger->pos, selectedTrigger->pos, ptemp);
        delta[0] = bestTrigger->pos[0] - selectedTrigger->pos[0];
        delta[1] = bestTrigger->pos[1] - selectedTrigger->pos[1];
        delta[2] = bestTrigger->pos[2] - selectedTrigger->pos[2];
        segLen = cam_sqrtf(delta[0] * delta[0] + delta[1] * delta[1] + delta[2] * delta[2]);
        delta[0] = bestTrigger->pos[0] - ptemp[0];
        delta[1] = bestTrigger->pos[1] - ptemp[1];
        delta[2] = bestTrigger->pos[2] - ptemp[2];
        ratio = cam_sqrtf(delta[0] * delta[0] + delta[1] * delta[1] + delta[2] * delta[2]) / segLen;
        current_ratio = ratio;
        if ((lock_transmitter -= vb_elapsed) < 0) {
            lock_transmitter = 0;
        }

        if (ratio <= div_point) {
            i = 0;
            current = i;
            if (current_transmitter == transmitter2 && prev_transmitter == transmitter1) {
                current = 1;
            }
            if (current != 0 && lock_transmitter > 0) {
                i = 1;
            }
            if (i == 0) {
                yaw_dest = yd1;
                dest_pitch = pd1;
                current_transmitter = transmitter1;
                lock_transmitter = 120;
            }
            if ((num_targets > 1 || Options.players >= 2) &&
                dest_pitch < min_pitch) {
                dest_pitch = min_pitch;
            }
            if (dest_pitch > default_pitch) {
                pitch_dir = 1;
            } else {
                pitch_dir = -1;
            }
        } else if (ratio > 1.0 - div_point) {
            i = 0;
            current = i;
            if (current_transmitter == transmitter1 && prev_transmitter == transmitter2) {
                current = 1;
            }
            if (current != 0 && lock_transmitter > 0) {
                i = 1;
            }
            if (i == 0) {
                yaw_dest = yd2;
                dest_pitch = pd2;
                current_transmitter = transmitter2;
                lock_transmitter = 120;
            }
            if ((num_targets > 1 || Options.players >= 2) &&
                dest_pitch < min_pitch) {
                dest_pitch = min_pitch;
            }
            if (dest_pitch > default_pitch) {
                pitch_dir = 1;
            } else {
                pitch_dir = -1;
            }
        }

        diff = yaw_dest - cam->pyr[1];
        if (diff < -CAM_PI) {
            rot_dir = 1;
        } else if (diff < 0.0) {
            rot_dir = -1;
        } else if (diff < CAM_PI) {
            rot_dir = 1;
        } else {
            rot_dir = -1;
        }

        diff = cam_fabs(CAM_PI - cam_fabsf(FixAngle(dest_pitch - default_pitch)));
        if (reload_supertrans != 0) {
            SuperTrans1 = transmitter1;
            SuperTrans2 = transmitter2;
        }
        if (diff < CAM_TURN_RATE_1DEG) {
            return -1;
        }
    }
    return 0;
}














void recalc_lookat(s32 num, s32 directly);
void init_targets(void);


void att_receive_yaw(s32 num);



void write_stage_info(s32 timer);







void ChangeWindow(void);





static inline f32 sqrtfCopy2(f32 x) {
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

static inline void MoveCamBy(Camera *e, f32 x, f32 y, f32 z) {
    e->wpos[0] += x;
    e->wpos[1] += y;
    e->wpos[2] += z;
    e->attn[0] += x;
    e->attn[1] += y;
    e->attn[2] += z;
}

/* No caller (get_rotation_for_multiplayer computes the step itself, as the PS2
 * build does). The function stays: camera.o has its out-of-line copy (the link
 * drops it from main.dol), and without it its 0.02 moves in .sdata2. */
static f32 pitch_step(f32 diff, f32 rate) {
    diff = 0.02 * diff;
    if (diff < rate) {
        diff = rate;
    }
    return diff;
}

void MoveCam_worldsel(s32 num) {
    CameraStateView *w = (CameraStateView *)gCameraStateRaw;
    Camera *e = (Camera *)((u8 *)w + CAMERA_STATE_CAMERAS_OFF) + num;
    f32 ang;
    f32 s, c;
    f32 d[3];

    if (num == 0 && (game_mode == 0x400D || game_mode == 0x4013 || game_mode == 0x4017)) {
        e->pyr[1] = turn_wsel_cam(e, e->num1);
        e = &w->cameras[0];
        ang = w->cameras[0].pyr[1];
        s = sinf(ang);
        c = cosf(ang);
        w->cameras[0].wpos[0] = s * w->start_wpos[0];
        w->cameras[0].wpos[1] = w->start_wpos[1];
        w->cameras[0].wpos[2] = c * w->start_wpos[2];
        w->cameras[0].attn[0] = s * w->start_attn[0];
        w->cameras[0].attn[1] = w->start_attn[1];
        w->cameras[0].attn[2] = c * w->start_attn[2];
        d[0] = w->cameras[0].wpos[0] - w->cameras[0].attn[0];
        d[1] = w->cameras[0].wpos[1] - w->cameras[0].attn[1];
        d[2] = w->cameras[0].wpos[2] - w->cameras[0].attn[2];
        e->radius = sqrtfCopy2(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        d[0] = s * e->num2;
        d[1] = 0.0f;
        d[2] = c * e->num2;
        MoveCamBy(e, d[0], d[1], d[2]);
    }
}

#pragma push



/* needs #pragma opt_propagation off: without it turn_wsel_cam swaps f4/f5, keeping the current yaw in f4 and the wrapped delta in f5 ; no pragma-free source found */
#pragma opt_propagation off
f32 turn_wsel_cam(Camera *c_ptr, f32 desty) {
    s32 snap;
    s32 direction;
    f32 delta;
    f32 current;
    f32 maxdy;
    f64 raw;
    f64 wrapped;
    f64 result;

    snap = 0;
    current = c_ptr->pyr[1];
    raw = (f32)(desty - current);
    if (raw > 3.141592654) {
        wrapped = raw - 6.283185308;
    } else if (raw <= -3.141592654) {
        wrapped = 6.283185308 + raw;
    } else {
        wrapped = raw;
    }
    delta = (f32)wrapped;
    maxdy = (f32)(0.034906585044444445 * (f64)VB_SMOOTH(vb_elapsed));
    if ((f64)delta >= 0.0) {
        if ((f64)delta <= (f64)maxdy) {
            snap = 1;
        }
        direction = 1;
    } else {
        if ((f64)delta >= -(f64)maxdy) {
            snap = 1;
        }
        direction = -1;
    }
    result = desty;
    switch (snap) {
    case 0:
        if (direction > 0) {
            result = (f32)(current + maxdy);
        } else {
            result = (f32)(current - maxdy);
        }
        break;
    }
    if (result > 3.141592654) {
        result = result - 6.283185308;
    } else if (result <= -3.141592654) {
        result = 6.283185308 + result;
    }
    return (f32)result;
}
#pragma pop



static inline f32 getCos(f32 angle) {
    return cos(angle);
}

static inline MILESTONE *getMilestone(s32 idx) {
    MILESTONE *nodes = Milestones;
    return &nodes[idx];
}

void MoveCam_walk(s32 num) {
    Camera *cam = &Cam[num];
    f32 XYxform[16];
    f32 svec[3];
    f32 delta[3];
    /* PS2 keeps this vector at sp+0x60 (milestone minus camera position, the
     * fqdist arguments; y is stored and never read); the Xbox PDB's one
     * other float[3] local here is `temp`. */
    f32 temp[3];
    f32 unused[4];
    f32 d[3];
    f32 b[3];
    f32 a[3];
    f32 dir[3];
    f32 dist;
    f32 y;
    f32 c;
    f32 s;
    f64 step;
    MILESTONE *node;

    if (num == 0) {
        s = sin(cam->num1);
        y = 0.0f;
        c = getCos(cam->num1);
        step = 0.1 * VB_SMOOTH(vb_elapsed);
        s *= step;
        y *= step;
        c *= step;
        cam->wpos[0] += s;
        cam->wpos[1] += y;
        cam->wpos[2] += c;
        cam->wpos[1] = 4.5 + FloorPos(&cam->wpos[0], 0, cam->wpos[1] - 4.5, 0.1f);
        node = Milestones;
        node += cam->mode;
        temp[0] = node->objgrp.worldmat[3][0] - cam->wpos[0];
        temp[1] = node->objgrp.worldmat[3][1] - cam->wpos[1];
        temp[2] = node->objgrp.worldmat[3][2] - cam->wpos[2];
        if (fqdist(temp[0], temp[2]) <= 1.5) {
            cam->mode = find_next_milestone(cam->mode, 0.17453292f);
        }
        cam->num1 = get_yaw(getMilestone(cam->mode)->objgrp.worldmat[3], &cam->wpos[0]);
        cam->pyr[1] = cam_turn(cam->pyr[1], cam->num1);
        CreateYPRMatrix(XYxform, &cam->pyr[0]);
        svec[0] = 0.0f;
        svec[1] = 0.0f;
        svec[2] = cam->radius;
        WorldVector(svec, delta, XYxform);
        cam->attn[0] = cam->wpos[0] + delta[0];
        cam->attn[1] = cam->wpos[1] + delta[1];
        cam->attn[2] = cam->wpos[2] + delta[2];
        dist = cam->radius;
        d[0] = cam->attn[0] - cam->wpos[0];
        d[1] = cam->attn[1] - cam->wpos[1];
        d[2] = cam->attn[2] - cam->wpos[2];
        SlowNormalVector(d);
        cam->attn[0] = d[0] * dist + cam->wpos[0];
        cam->attn[1] = d[1] * dist + cam->wpos[1];
        cam->attn[2] = d[2] * dist + cam->wpos[2];
        a[0] = cam->wpos[0];
        a[1] = cam->wpos[1];
        a[2] = cam->wpos[2];
        b[0] = cam->attn[0];
        b[1] = cam->attn[1];
        b[2] = cam->attn[2];
        CameraSupervisor(num);
        DoShake(a, b);
        dir[0] = b[0] - a[0];
        dir[1] = b[1] - a[1];
        dir[2] = b[2] - a[2];
        LookInDirection(dir, &cam->mat[0][0]);
    }
}



f32 cam_turn(f32 cury, f32 desty) {
    s32 done = 0;
    s32 dir = 1;
    f32 d;
    f32 maxdy = 0.0f;
    f32 diff = desty - cury;
    f64 t;

    if (diff > 3.141592654) {
        t = diff - 6.283185308;
    } else if (diff <= -3.141592654) {
        t = 6.283185308 + diff;
    } else {
        t = diff;
    }
    d = t;
    if (fabsf_inline(d) <= 0.017453292522222223) {
        done = 1;
    } else {
        maxdy = 0.017453292522222223 * VB_SMOOTH(vb_elapsed);
        if (d >= 0.0f) {
            if (d <= maxdy) {
                done = 1;
            }
            dir = 1;
        } else {
            if (d >= -maxdy) {
                done = 1;
            }
            dir = -1;
        }
    }
    switch (done) {
    case 0:
        if (dir > 0) {
            desty = cury + maxdy;
        } else {
            desty = cury - maxdy;
        }
        break;
    }
    t = desty;
    if (desty > 3.141592654) {
        t = desty - 6.283185308;
    } else if (desty <= -3.141592654) {
        t = 6.283185308 + desty;
    }
    return t;
}

#define WRAP_PI(x)                                  \
    ((x) > CAM_PI ? (x) - 2.0 * CAM_PI             \
                       : (x) <= -CAM_PI ? 2.0 * CAM_PI + (x) : (x))
#define RAD2DEG(x) ((1.0 / CAM_PI) * (180.0 * (x)))

static inline f32 sqrtfL(f32 x) {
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

static inline void SetCamDistCopy(Camera *cam, f32 dist) {
    f32 d[3];
    d[0] = cam->attn[0] - cam->wpos[0];
    d[1] = cam->attn[1] - cam->wpos[1];
    d[2] = cam->attn[2] - cam->wpos[2];
    SlowNormalVector(d);
    cam->attn[0] = d[0] * dist + cam->wpos[0];
    cam->attn[1] = d[1] * dist + cam->wpos[1];
    cam->attn[2] = d[2] * dist + cam->wpos[2];
}

void MoveCam_flyby_mode(s32 num) {
    Camera *cam = &Cam[num];
    f32 XYxform[16];
    f32 svec[3];
    f32 delta[3];
    f32 unused[3];
    f32 yaw;
    f32 pitch;
    f32 pyr[3];
    f32 spd;
    f32 dist;
    f32 len;
    f32 diff;
    f32 step;
    s32 done;
    s32 stop;

    if (num != 0) {
        return;
    }
    cam->avel[2] = cam->avel[1] = cam->avel[0] =
        cam->vel[2] = cam->vel[1] = cam->vel[0] = 0.0f;
    if (cam->mode < 2) {
        return;
    }
    switch (attract_cam_mode) {
    case 0:
        spd = 0.2 * VB_SMOOTH(vb_elapsed);
        cam->radius -= (f32)(VB_SMOOTH(vb_elapsed) * (0.00833333 * (cam->radius - cam->num1)));
        radius_changed = 1;
        cam->vel[0] = -spd;
        if (cam->wpos[1] < cam->num2) {
            cam->vel[1] = 0.1 * spd;
        } else if (cam->wpos[1] > cam->num3) {
            cam->vel[1] = 0.1 * -spd;
        }
        if ((attract_timer -= vb_elapsed) <= 0) {
            flyby_seq_done += vb_elapsed;
        }
        break;
    case 1:
        cam->pyr[1] += (f32)(0.0026179938783333335 * VB_SMOOTH(vb_elapsed));
        cam->pyr[1] = WRAP_PI(cam->pyr[1]);
        svec[0] = 0.0f;
        svec[1] = 0.0f;
        svec[2] = cam->radius;
        CreateYPRMatrix(XYxform, &cam->pyr[0]);
        WorldVector(svec, delta, XYxform);
        cam->attn[0] = cam->wpos[0] + delta[0];
        cam->attn[1] = cam->wpos[1] + delta[1];
        cam->attn[2] = cam->wpos[2] + delta[2];
        SetCamDistCopy(cam, cam->radius);
        if ((attract_timer -= vb_elapsed) <= 0) {
            flyby_seq_done += vb_elapsed;
        }
        break;
    case -1:
    default:
        stop = 0;
        spd = 0.2 * VB_SMOOTH(vb_elapsed);
        cam->pyr[0] = -cam->pyr[0];
        att_rotate_camera(num);
        cam->pyr[0] = -cam->pyr[0];
        if (transmitter1 != transmitter2) {
            f32 a;
            adp = get_pitch(&cam->wpos[0], Transmitters[transmitter2].pos);
            ady = get_yaw(&cam->wpos[0], Transmitters[transmitter2].pos);
            a = RAD2DEG(FixAngle(2.0 * CAM_PI - ady));
            if (a < 0.0f) {
                a += 360.0;
            }
            if (a > 359.95) {
                a = 0.0f;
            }
            if (menu_on == 0) {
                xyprintf(2, 3, "DEST P=%d, Y=%4.1f", (s32)RAD2DEG(adp), a);
            }
        }
        if (transmitter1 != transmitter2) {
            delta[0] = Transmitters[transmitter1].pos[0] - cam->wpos[0];
            delta[1] = Transmitters[transmitter1].pos[1] - cam->wpos[1];
            delta[2] = Transmitters[transmitter1].pos[2] - cam->wpos[2];
            delta[0] *= gravity;
            delta[1] *= gravity;
            delta[2] *= gravity;
            svec[0] = Transmitters[transmitter2].pos[0] - cam->wpos[0];
            svec[1] = Transmitters[transmitter2].pos[1] - cam->wpos[1];
            svec[2] = Transmitters[transmitter2].pos[2] - cam->wpos[2];
            svec[0] *= 1.0 - gravity;
            svec[1] *= 1.0 - gravity;
            svec[2] *= 1.0 - gravity;
            delta[0] += svec[0];
            delta[1] += svec[1];
            delta[2] += svec[2];
        } else {
            delta[0] = 0.0f;
            delta[1] = 0.0f;
            delta[2] = 0.0f;
            flyby_seq_done += vb_elapsed;
        }
        len = sqrtfL(delta[0] * delta[0] + delta[1] * delta[1] + delta[2] * delta[2]);
        if (len >= 4.0 || transmitter1 != transmitter2) {
            if (att_move_pitch < adp) {
                if (att_move_pitch_vel < CAM_PI / 360.0) {
                    att_move_pitch_vel += 0.05 * CAM_PI / 180.0;
                }
                att_move_pitch += att_move_pitch_vel * VB_SMOOTH(vb_elapsed);
                if (att_move_pitch >= adp) {
                    stop = 1;
                }
            } else if (att_move_pitch > adp) {
                if (att_move_pitch_vel > -CAM_PI / 360.0) {
                    att_move_pitch_vel -= 0.05 * CAM_PI / 180.0;
                }
                att_move_pitch += att_move_pitch_vel * VB_SMOOTH(vb_elapsed);
                if (att_move_pitch <= adp) {
                    stop = 1;
                }
            } else {
                stop = 1;
            }
            if (stop) {
                if (att_move_pitch_vel > 0.0) {
                    att_move_pitch_vel -= 0.05 * CAM_PI / 180.0;
                } else if (att_move_pitch_vel < 0.0) {
                    att_move_pitch_vel += 0.05 * CAM_PI / 180.0;
                }
            }
            done = 0;
            diff = ady - att_move_yaw;
            diff = WRAP_PI(diff);
            step = att_move_yaw_vel * VB_SMOOTH(vb_elapsed);
            if (diff > 0.0f) {
                if (att_move_yaw_vel < CAM_PI / 360.0) {
                    att_move_yaw_vel += 0.05 * CAM_PI / 180.0;
                }
                if (step >= 0.0f && diff <= step) {
                    done = 1;
                }
            } else if (diff < 0.0f) {
                if (att_move_yaw_vel > -CAM_PI / 360.0) {
                    att_move_yaw_vel -= 0.05 * CAM_PI / 180.0;
                }
                if (step <= 0.0f && diff >= step) {
                    done = 1;
                }
            } else if (att_move_yaw_vel > 0.0f) {
                att_move_yaw_vel -= 0.05 * CAM_PI / 180.0;
            } else if (att_move_yaw_vel < 0.0f) {
                att_move_yaw_vel += 0.05 * CAM_PI / 180.0;
            }
            if (done) {
                if (att_move_yaw_vel > 0.0f) {
                    att_move_yaw_vel -= 0.05 * CAM_PI / 180.0;
                } else if (att_move_yaw_vel < 0.0f) {
                    att_move_yaw_vel += 0.05 * CAM_PI / 180.0;
                }
            }
            att_move_yaw += step;
            att_move_yaw = WRAP_PI(att_move_yaw);
            pyr[0] = att_move_pitch;
            pyr[1] = WRAP_PI(CAM_PI + att_move_yaw);
            pyr[2] = 0.0f;
            CreateYPRMatrix(XYxform, pyr);
            svec[0] = 0.0f;
            svec[1] = 0.0f;
            svec[2] = spd;
            WorldVector(svec, delta, XYxform);
            cam->wpos[0] += delta[0];
            cam->wpos[1] += delta[1];
            cam->wpos[2] += delta[2];
        }
        cam->pyr_delta[0] = 0.0f;
        cam->pyr_delta[1] = 0.0f;
        cam->pyr_delta[2] = 0.0f;
        step = att_unit_dp * VB_SMOOTH(vb_elapsed);
        if (dest_pitch - default_pitch > 0.0f) {
            default_pitch += step;
            if (dest_pitch <= default_pitch) {
                default_pitch = dest_pitch;
            }
        } else {
            default_pitch -= step;
            if (dest_pitch >= default_pitch) {
                default_pitch = dest_pitch;
            }
        }
        cam->pyr[0] = default_pitch;
        CreateYPRMatrix(XYxform, &cam->pyr[0]);
        svec[0] = 0.0f;
        svec[1] = 0.0f;
        svec[2] = cam->radius;
        WorldVector(svec, delta, XYxform);
        cam->attn[0] = cam->wpos[0] + delta[0];
        cam->attn[1] = cam->wpos[1] + delta[1];
        cam->attn[2] = cam->wpos[2] + delta[2];
        SetCamDistCopy(cam, cam->radius);
        break;
    }
}

#pragma push
void att_receive_yaw(s32 num);

static inline f32 fabsf_inline2(f32 x) {
    f32 y = x;
    *(u32 *)&y &= 0x7FFFFFFF;
    return y;
}

#pragma push
/* needs #pragma opt_lifetimes off: without it att_rotate_camera splits cam, forming the slot pointer in r4 and the cams pointer in r30 instead of reusing r29 for both ; no pragma-free source found */
#pragma opt_lifetimes off
void att_rotate_camera(s32 num) {
    CameraStateView *mgr = (CameraStateView *)gCameraStateRaw;
    f32 *hist = &mgr->yaw_hist[1];
    Camera *cam = (Camera *)((u8 *)mgr + num * sizeof(Camera));
    f32 prev = ((CameraStateView *)cam)->cameras[0].pyr[1];
    f32 diff;
    f32 step;

    cam = ((CameraStateView *)cam)->cameras;
    mgr->yaw_hist[2] = mgr->yaw_hist[1];
    mgr->yaw_hist[1] = mgr->yaw_hist[0];
    mgr->yaw_hist[0] = prev;
    att_receive_yaw(num);
    diff = fabsf_inline2(yaw_dest - cam->pyr[1]);
    step = att_unit_dy * VB_SMOOTH(vb_elapsed);
    if (rot_dir > 0 && cam->pyr[1] != yaw_dest) {
        cam->pyr[1] += step;
        cam->pyr[1] = cam->pyr[1] > 3.141592654 ? cam->pyr[1] - 6.283185308
                         : cam->pyr[1] <= -3.141592654 ? 6.283185308 + cam->pyr[1]
                         : cam->pyr[1];
        if (prev > cam->pyr[1]) {
            if (yaw_dest > prev || yaw_dest <= cam->pyr[1]) {
                cam->pyr[1] = yaw_dest;
                rot_dir = 0;
            }
        } else if (cam->pyr[1] - yaw_dest < 3.141592654 && cam->pyr[1] >= yaw_dest) {
            cam->pyr[1] = yaw_dest;
            rot_dir = 0;
        }
    } else if (rot_dir < 0 && cam->pyr[1] != yaw_dest) {
        cam->pyr[1] -= step;
        cam->pyr[1] = cam->pyr[1] > 3.141592654 ? cam->pyr[1] - 6.283185308
                         : cam->pyr[1] <= -3.141592654 ? 6.283185308 + cam->pyr[1]
                         : cam->pyr[1];
        if (prev < cam->pyr[1]) {
            if (yaw_dest < prev || yaw_dest >= cam->pyr[1]) {
                cam->pyr[1] = yaw_dest;
                rot_dir = 0;
            }
        } else if (yaw_dest - cam->pyr[1] < 3.141592654 && cam->pyr[1] <= yaw_dest) {
            cam->pyr[1] = yaw_dest;
            rot_dir = 0;
        }
    } else {
        cam->pyr[1] = yaw_dest;
        rot_dir = 0;
    }
    if ((cam->pyr[1] > 0.0f && hist[0] > 0.0f && mgr->yaw_hist[0] < 0.0f) ||
        (cam->pyr[1] < 0.0f && hist[0] < 0.0f && mgr->yaw_hist[0] > 0.0f)) {
        cam->pyr[1] = yaw_dest;
        rot_dir = 0;
    }
}
#pragma pop
#pragma pop

static inline f32 sqrtf_l(f32 x) {
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}

static inline f32 dist_l(f32 *a, f32 *b) {
    volatile f32 y;
    f32 dx = a[0] - b[0];
    f32 dy = a[1] - b[1];
    f32 dz = a[2] - b[2];
    f32 x = dx * dx + dy * dy + dz * dz;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}

void att_receive_yaw(s32 num) {
    Camera *c_ptr = &Cam[num];
    f32 sum;
    f32 mindist1 = 100000.0f;
    f32 yd1 = 0.0f;
    f32 yd2 = 0.0f;
    f32 mindist2 = 100000.0f;
    f32 pd1 = 0.0f;
    f32 pd2 = 0.0f;
    s32 prev = current_transmitter;
    s32 old = transmitter1;
    s32 n = 0, i;
    f32 d0, d1, ratio, diff, d;
    TRANSMITTER *p, *p1, *p2;
    f32 dir[2];
    f32 ptemp[3];
    f32 len[1];

    for (i = 0; i < NumTransmitters; i++) {
        p = &Transmitters[i];
        if (p->attract == 1 && p->active != 0) {
            d = dist_l(&c_ptr->wpos[0], p->pos);
            if (d < mindist1) {
                mindist2 = mindist1;
                yd2 = yd1;
                n++;
                transmitter2 = transmitter1;
                pd2 = pd1;
                transmitter1 = i;
                mindist1 = d;
                yd1 = p->pyr[1];
                pd1 = p->pyr[0];
            } else if (d < mindist2) {
                transmitter2 = i;
                mindist2 = d;
                n++;
                yd2 = p->pyr[1];
                pd2 = p->pyr[0];
            }
        }
    }
    if (n == 1) {
        mindist2 = mindist1;
        yd2 = yd1;
        pd2 = pd1;
        transmitter2 = transmitter1;
    }
    if (n != 0) {
        sum = mindist1 + mindist2;
        p1 = &Transmitters[transmitter1];
        p2 = &Transmitters[transmitter2];
        if (n == 1 || 0.0 == sum) {
            flyby_seq_done += (s32)vb_elapsed;
            return;
        }
        PointLineColl(&c_ptr->wpos[0], p1->pos, p2->pos, ptemp);
        d0 = dist_l(p1->pos, p2->pos);
        d1 = dist_l(p1->pos, ptemp);
        gravity = mindist1 / sum;
        ratio = d1 / d0;
        if (gravity >= 0.3) {
            gravity = 1.0f;
        } else if (gravity >= 0.2) {
            gravity = 1.0 - 8.0 * (gravity - 0.3);
        }
        if (ratio <= 0.5) {
            yaw_dest = yd1;
            dest_pitch = pd1;
            current_transmitter = transmitter1;
            if (pd1 > default_pitch) {
                pitch_dir = 1;
            } else {
                pitch_dir = -1;
            }
        } else if (ratio > 0.5) {
            yaw_dest = yd2;
            dest_pitch = pd2;
            current_transmitter = transmitter2;
            if (pd2 > default_pitch) {
                pitch_dir = 1;
            } else {
                pitch_dir = -1;
            }
        }
        diff = yaw_dest - c_ptr->pyr[1];
        if (diff < -3.141592654) {
            rot_dir = 1;
        } else if (diff < 0.0) {
            rot_dir = -1;
        } else if (diff < 3.141592654) {
            rot_dir = 1;
        } else {
            rot_dir = -1;
        }
        if (prev != current_transmitter) {
            TRANSMITTER *q = &Transmitters[current_transmitter];
            f32 ex = c_ptr->wpos[0] - q->pos[0];
            f32 ey = c_ptr->wpos[1] - q->pos[1];
            f32 ez = c_ptr->wpos[2] - q->pos[2];
            f32 range = sqrtf_l(ex * ex + ey * ey + ez * ez);
            range *= 5.0f;
            if (0.0 != range) {
                if (range < 1.0) {
                    range = 1.0f;
                }
                diff = yaw_dest - c_ptr->pyr[1];
                if (diff > 3.141592654) {
                    diff = 6.283185308 - diff;
                }
                att_unit_dy = fabsf_inline(diff / range);
                if (att_unit_dy >= 0.010471975513333334) {
                    att_unit_dy = 0.010471975511965976f;
                }
                if (fabsf_inline(att_unit_dy - att_unit_dy_old) >= 0.0008726646261111113) {
                    if (att_unit_dy > att_unit_dy_old) {
                        att_unit_dy = 0.0008726646261111113 + att_unit_dy_old;
                    } else {
                        att_unit_dy = att_unit_dy_old - 0.0008726646261111113;
                    }
                }
                att_unit_dp = fabsf_inline((dest_pitch - default_pitch) / range);
                if (att_unit_dp >= 0.006283185308) {
                    att_unit_dp = 0.006283185307179587f;
                }
                if (fabsf_inline(att_unit_dp - att_unit_dp_old) >= 0.0005235987756666666) {
                    if (att_unit_dp > att_unit_dp_old) {
                        att_unit_dp = 0.0005235987756666666 + att_unit_dp_old;
                    } else {
                        att_unit_dp = att_unit_dp_old - 0.0005235987756666666;
                    }
                }
                att_unit_dy_old = att_unit_dy;
                att_unit_dp_old = att_unit_dp;
            } else {
                att_unit_dy = 0.0f;
                att_unit_dy_old = 0.0f;
                att_unit_dp = 0.0f;
                att_unit_dp_old = 0.0f;
            }
        }
    }
    if (old >= 0 && old == transmitter2) {
        Transmitters[old].active = 0;
    }
}


static f32 nonzero_dist(f32 z) {
    if (z <= 0.001) {
        z = 0.001f;
    }
    return z;
}

void MoveCam_satellite(s32 num) {
    f32 XYxform[16];
    f32 svec[3];
    f32 delta[3];
    CameraStateView *mgr = (CameraStateView *)gCameraStateRaw;
    Camera *cam = (Camera *)((u8 *)(mgr + 0) + CAMERA_STATE_CAMERAS_OFF) + num;

    if (start_of_stage != 0 || end_of_stage != 0 || found_transmitter == 0) {
        return;
    }
    if (num == 3) {
        cam->pyr[1] += 0.0017453292522222226;
        cam->pyr[1] = cam->pyr[1] > 3.141592654 ? cam->pyr[1] - 6.283185308
                         : cam->pyr[1] <= -3.141592654 ? 6.283185308 + cam->pyr[1]
                         : cam->pyr[1];
        cam->radius /= 0.98;
        if (cam->radius < 4.0) {
            cam->radius = 4.0f;
        } else if (cam->radius > 80.0) {
            cam->radius = 8e+01f;
        }
        cam->avel[2] = cam->avel[1] = cam->avel[0] =
            cam->vel[2] = cam->vel[1] = cam->vel[0] = 0.0f;
        cam->attn[0] = mgr->cameras[0].attn[0];
        cam->attn[1] = mgr->cameras[0].attn[1];
        cam->attn[2] = mgr->cameras[0].attn[2];
        CreateYPRMatrix(XYxform, cam->pyr);
        svec[0] = 0.0f;
        svec[1] = 0.0f;
        svec[2] = cam->radius;
        WorldVector(svec, delta, XYxform);
        cam->wpos[0] = cam->attn[0] + delta[0];
        cam->wpos[1] = cam->attn[1] + delta[1];
        cam->wpos[2] = cam->attn[2] + delta[2];
        cam_no = 0;
    }
}



s32 MoveCam_event(s32 num) {
    s32 a;
    s32 b;
    Camera *cam = &Cam[num];
    s32 ok;

    switch (event_num) {
    case 1: {
        Player *q = players;
        s32 i;

        ok = 1;
        for (i = 0; i < MAX_PLAYERS; i++) {
            if (q->state == 1 && q->pmotion != 1) {
                ok = 0;
            }
            q++;
        }
        break;
    }
    default:
        ok = 1;
        break;
    }
    if (ok) {
        start_of_stage = 0;
        event_num = -1;
        event_mode = -1;
        cam_wait = 0;
        cam_no = 0;
        a = cam->c_mode;
        b = cam->a_mode;
        if (a != 0) {
            cam->pc_mode = a;
            cam->c_mode = 0;
        }
        if (b != cam->a_mode) {
            cam->pa_mode = cam->a_mode;
            cam->a_mode = b;
        }
        cam->state = 0;
        if (AuxLevels & 4) {
            AuxEdges |= 4;
        }
    }
    return ok == 0;
}

void write_stage_info(s32 timer);
typedef struct CameraBlob {
    u8 data[sizeof(Camera)];
} CameraBlob;
static inline f32 Length(f32 x, f32 y, f32 z) {
    f32 r = sqrtf(x * x + y * y + z * z);
    return r;
}

static inline void SetState1(Camera *p, s32 b) {
    if (b != *(s32 *)&p->a_mode) {
        *(s32 *)&p->pa_mode = *(s32 *)&p->a_mode;
        *(s32 *)&p->a_mode = b;
    }
}

s32 MoveCam_startstage(s32 num) {
    s32 unused[1];
    CameraStateView *base;
    s32 old;
    Camera *p;
    camera_data *obj;
    s32 n;
    s32 i;
    f32 len;
    f32 dist, t;
    f32 dx, dy, dz;
    f32 ex, ey, ez;
    s32 b;

    n = 2;
    obj = level_data->camera;
    base = (CameraStateView *)gCameraStateRaw;
    p = (Camera *)&((CameraBlob *)((u8 *)base + 0xC8))[num];
    if (num != 2) {
        return -1;
    }
    old = cam_wait;
    if (old > 2) {
        cam_wait = old - vb_elapsed;
        if (cam_wait < 2) {
            cam_wait = 2;
        }
        if (cam_wait < 0x2D) {
            for (i = 0; i < MAX_PLAYERS; i++) {
                if (players[i].state == 1 &&
                    (PlayerControl[i].edges & 0x020000FF)) {
                    cam_wait = 2;
                }
            }
        }
    }
    stage_info_timer = cam_wait;
    write_stage_info(cam_wait);
    if (old > 1 && cam_wait == 1) {
        for (i = 0; i < MAX_PLAYERS; i++) {
            if (players[i].state == 1) {
                players[i].come_to_see = 4;
            }
        }
    }
    if (cam_wait == 1) {
        dy = base->cameras[0].wpos[1] - p->wpos[1];
        dx = base->cameras[0].wpos[0] - p->wpos[0];
        dz = base->cameras[0].wpos[2] - p->wpos[2];
        dist = Length(dx, dy, dz);
        if (dist >= 0.3) {
            if (dist > 200.0f) {
                dist = 200.0f;
            }
            t = VB_SMOOTH(vb_elapsed) / (f64)dist;
            if (t > 1.0) {
                t = 1.0f;
            }
            dx *= t;
            dy *= t;
            dz *= t;
        } else {
            n -= 1;
        }
        p->wpos[0] += dx;
        p->wpos[1] += dy;
        p->wpos[2] += dz;

        ey = base->cameras[0].attn[1] - p->attn[1];
        ex = base->cameras[0].attn[0] - p->attn[0];
        ez = base->cameras[0].attn[2] - p->attn[2];
        len = Length(ex, ey, ez);
        if (len >= 0.3) {
            len = len > 20.0 ? 20.0f : len;
            t = VB_SMOOTH(vb_elapsed) / (f64)len;
            if (t > 1.0) {
                t = 1.0f;
            }
            ex *= t;
            ey *= t;
            ez *= t;
        } else {
            n--;
        }
        p->attn[0] += ex;
        p->attn[1] += ey;
        p->attn[2] += ez;

        if (n <= 0) {
            del_msgs_at_start();
            event_num = *(s8 *)&obj->limits_start_event[1];
            if (event_num >= 0) {
                event_mode = 0;
                start_of_stage = 2;
                if (*(s32 *)&p->c_mode != 2) {
                    *(s32 *)&p->pc_mode = *(s32 *)&p->c_mode;
                    *(s32 *)&p->c_mode = 2;
                }
                if (*(s32 *)&p->a_mode != 2) {
                    *(s32 *)&p->pa_mode = *(s32 *)&p->a_mode;
                    *(s32 *)&p->a_mode = 2;
                }
                cam_no = 0;
            } else {
                cam_no = cam_wait = start_of_stage = 0;
                b = *(s32 *)&p->a_mode;
                if (*(s32 *)&p->c_mode != 0) {
                    *(s32 *)&p->pc_mode = *(s32 *)&p->c_mode;
                    *(s32 *)&p->c_mode = 0;
                }
                SetState1(p, b);
                p->state = 0;
                if (AuxLevels & 4) {
                    AuxEdges |= 4;
                }
                return 0;
            }
        }
    }
    return -1;
}

void write_stage_info(s32 timer) {
    f32 scale;
    u32 flags;

    scale = stage_scale;
    stage_scale = 0.025 * VB_SMOOTH(vb_elapsed) + scale;
    if (timer <= 1 || stage_scale > 2.0) {
        stage_scale = 2.0f;
    }
    if (timer <= 0) {
        if (stageinst_blit != NULL) {
            MBRemoveBlit(stageinst_blit);
            stageinst_blit = NULL;
        }
    } else {
        DrawTextScaled(-0x100, 0x30 - (s32)(16.0 * stage_scale), 6, 0xFFFFFF, stage_scale, level_data->title);
        flags = level_data->flags;
        if (flags & 1) {
            DrawStringText(-0x100, 0x106C, -1, 0x160C03, 0xAF, 0);
            if (scale != stage_scale && 2.0 == stage_scale) {
                AudioStunPlayers();
            }
        } else if (flags & 4) {
            DrawStringText(-0x100, 0x106C, -1, 0x160C03, 0xB0, 0);
            if (scale != stage_scale && 2.0 == stage_scale) {
                AudioGrabGold();
            }
        } else if (disp_find_exit != 0 && CurLevel == 0) {
            DrawStringText(-0x100, 0x106C, -1, 0x160C03, 0xB1, 0);
            if (scale != stage_scale && 2.0 == stage_scale) {
                AudioFindExit();
            }
        }
    }
}

void init_stage_info(void) {
    s32 h;
    s32 w;
    s32 flags;
    s32 pos[2];

    h = 0;
    w = 0;
    stage_info_timer = 0x5B;
    stage_scale = 0.025f;
    flags = level_data->flags;
    if (flags & 1) {
        w = StringTextWidth(0xAF, -1, 1.0f);
        h = StringTextHeight(0xAF, -1, 0, 1.0f);
    } else if (flags & 4) {
        w = StringTextWidth(0xB0, -1, 1.0f);
        h = StringTextHeight(0xB0, -1, 0, 1.0f);
    } else if (CurLevel == 0) {
        disp_find_exit = 0;
    }
    if (w > 0) {
        w += 0x3C;
        h += 0x10;
        pos[0] = 0x100 - w / 2;
        pos[1] = 0x6C - h / 2;
        stageinst_blit = MBOX_NewBlit("SCROLL_A", pos[0], pos[1]);
        MBBlitSetSize(stageinst_blit, w, h);
    }
}


void adjust_position(f32 *pos) {
    s32 n = posbuf_idx;
    s32 i;
    s32 j;
    f32 sum[3];
    f32 scale;


    if (n > 0) {
        sum[0] = 0.0f;
        sum[1] = 0.0f;
        sum[2] = 0.0f;
        for (i = 0; i < n; i++) {
            for (j = 0; j < 3; j++) {
                sum[j] += posbuf[i][j];
            }
        }
        scale = 1.0 / n;
        sum[0] *= scale;
        sum[1] *= scale;
        sum[2] *= scale;
        pos[0] = sum[0];
        pos[1] = sum[1];
        pos[2] = sum[2];
    }
}
void CameraNewPos(s32 tag) {
    last_posbuf_reset = tag;
    posbuf_idx = 0;
}

void get_rotation_for_multiplayer(s32 num, s32 directly) {
    Camera *cam = &Cam[num];
    f32 target;
    f32 step;
    f32 d;
    f32 base;
    f32 cen_z;
    f32 scale;
    f32 len_z;
    f32 rate;
    f32 unused[2];

    cam->pyr[2] = 0.0f;
    if (directly != 0) {
        cam->pyr_delta[0] = 0.0f;
        cam->pyr_delta[1] = 0.0f;
        cam->pyr_delta[2] = 0.0f;
    }
    if (WorldInfo.wobjs == NULL) {
        cam->pyr[0] = 0.7f;
        cam->pyr[1] = 0.0f;
        cam->pyr[2] = 0.0f;
    } else {
        if (found_transmitter != 0) {
            target = dest_pitch;
            rate = 0.0020943951026666666 * VB_SMOOTH(vb_elapsed);
            step = 0.02 * cam_fabsf(target - default_pitch);
            if (step < rate) {
                step = rate;
            }
            if (target > default_pitch) {
                default_pitch += step;
                if (target <= default_pitch) {
                    default_pitch = target;
                }
            } else {
                default_pitch -= step;
                if (target >= default_pitch) {
                    default_pitch = target;
                }
            }
        }
        cam->pyr[0] = default_pitch;
        if (found_transmitter == 0) {
            scale = WorldInfo.worldsize[0];
            d = WorldInfo.worldcenter[0];
            len_z = WorldInfo.worldsize[2];
            cen_z = WorldInfo.worldcenter[2];
            switch (yaw_mode) {
            default:
            case 0:
                d = cam->attn[0] - d;
                break;
            case 2:
                d = d - cam->attn[0];
                break;
            case 1:
                scale = len_z;
                d = cen_z - cam->attn[2];
                break;
            case 3:
                scale = len_z;
                d = cam->attn[2] - cen_z;
                break;
            }
            if (cam_wait != 0) {
                base = yaw_dest;
            } else {
                base = yaw_off[yaw_mode];
            }
            cam->pyr[1] = yaw_from_offset(base, d, scale);
        }
    }
    if (found_transmitter == 0) {
        if (cam->pyr[0] + cam->pyr_delta[0] >= 1.5673056684955555) {
            cam->pyr[0] = 1.5673056684955555 - cam->pyr_delta[0];
        }
        cam->pyr[0] += cam->pyr_delta[0];
        cam->pyr[1] += cam->pyr_delta[1];
        cam->pyr[2] += cam->pyr_delta[2];
    }
}

#pragma push

static const f64 kMaxPitch = 89.8 * CAM_PI / 180.0;
static const f32 kStep = 0.02f;

static inline void OrbitPosition(Camera *cam, f32 *m, f32 *in, f32 *out) {
    CreateYPRMatrix(m, cam->pyr);
    in[0] = 0.0f;
    in[1] = 0.0f;
    in[2] = cam->radius;
    WorldVector(in, out, m);
    cam->wpos[0] = cam->attn[0] + out[0];
    cam->wpos[1] = cam->attn[1] + out[1];
    cam->wpos[2] = cam->attn[2] + out[2];
}

/* Xbox CAMERA.OBJ static cam_collide_to_all_targets (next to get_cam_wpos there; inlined into get_cam_wpos here). */
static inline BOOL cam_collide_to_all_targets(CameraStateView *g, Camera *cam) {
    CameraTarget *slot;
    s32 i;
    BOOL hit = FALSE;
    for (i = 0, slot = g->targets; i < 15; i++, slot++) {
        if (slot->active > 0 && CameraCollide(cam->wpos, slot->object->attn_pos)) {
            hit = TRUE;
            break;
        }
    }
    return hit;
}

static inline void TurnToOpenDir(CameraStateView *g) {
    s32 found;
    s32 i;
    s32 j;
    found = FALSE;
    for (i = 0, j = (yaw_mode - 1) & 3; i < 4; i++) {
        if (j != yaw_mode && g->dir_blocked[j] == 0) {
            found = TRUE;
            break;
        }
        j = j-- & 3;
    }
    if (found) {
        found = j - yaw_mode;
        cam_wait = 1;
        if (found == 1 || found == -3) {
            rot_dir = 1;
        } else {
            rot_dir = -1;
        }
        yaw_dest = yaw_off[yaw_mode];
        yaw_mode += rot_dir;
        yaw_mode &= 3;
        if (found == 2 || found == -2) {
            yaw_timer = 0;
        } else {
            yaw_timer = 0x168;
        }
    }
}

/* needs #pragma opt_lifetimes off: without it get_cam_wpos splits cam, copying old_wpos through r3 instead of r30, and swaps r4/r5 in the yaw_mode turn search ; no pragma-free source found */
#pragma opt_lifetimes off
void get_cam_wpos(s32 num) {
    CameraStateView *g = (CameraStateView *)gCameraStateRaw;
    Camera *cam;
    f32 XYxform[16];
    f32 svec[3];
    f32 delta[3];
    f32 bak[3];
    f32 pos[3];
    s32 i;
    s32 sel;
    s32 n;
    f32 pitch_bak;
    f32 step;

    cam = (Camera *)((u8 *)g + num * sizeof(Camera));
    ((CameraStateView *)cam)->cameras[0].old_wpos[0] = ((CameraStateView *)cam)->cameras[0].wpos[0];
    ((CameraStateView *)cam)->cameras[0].old_wpos[1] = ((CameraStateView *)cam)->cameras[0].wpos[1];
    ((CameraStateView *)cam)->cameras[0].old_wpos[2] = ((CameraStateView *)cam)->cameras[0].wpos[2];
    cam = ((CameraStateView *)cam)->cameras;
    if (found_transmitter == 0 && yaw_timer <= 0) {
        for (i = 0; i < 4; i++) {
            g->dir_blocked[i] = 0;
        }
        for (n = 0, sel = yaw_mode; n < 4; n++) {
            OrbitPosition(cam, XYxform, svec, delta);
            g->dir_blocked[sel] = cam_collide_to_all_targets(g, cam);
            cam->pyr[1] += 0.5 * CAM_PI;
            cam->pyr[1] = WRAP_PI(cam->pyr[1]);
            sel = sel++ & 3;
        }
        if (g->dir_blocked[yaw_mode] != 0) {
            TurnToOpenDir(g);
        }
    }
    OrbitPosition(cam, XYxform, svec, delta);
    bak[0] = cam->wpos[0];
    bak[1] = cam->wpos[1];
    bak[2] = cam->wpos[2];
    pitch_bak = cam->pyr_delta[0];
    if (found_transmitter == 0) {
        if (!cam_collide_to_all_targets(g, cam)) {
            if (cam->timer >= 0) {
                cam->timer -= (s32)vb_elapsed;
            }
            if (cam->timer < 0) {
                if (pitch_dir > 0) {
                    if (cam->pyr_delta[0] > 0.0) {
                        cam->pyr_delta[0] -= 0.02f;
                        if (cam->pyr_delta[0] < 0.0) {
                            cam->pyr_delta[0] = 0.0f;
                        }
                        cam->pyr[0] -= 0.02f;
                        OrbitPosition(cam, XYxform, svec, delta);
                        if (cam_collide_to_all_targets(g, cam)) {
                            cam->pyr_delta[0] = pitch_bak;
                            cam->wpos[0] = bak[0];
                            cam->wpos[1] = bak[1];
                            cam->wpos[2] = bak[2];
                        }
                    } else {
                        cam->pyr_delta[0] = 0.0f;
                    }
                } else {
                    if (cam->pyr_delta[0] < 0.0) {
                        cam->pyr_delta[0] += 0.02f;
                        if (cam->pyr_delta[0] > 0.0) {
                            cam->pyr_delta[0] = 0.0f;
                        }
                        cam->pyr[0] += 0.02f;
                        OrbitPosition(cam, XYxform, svec, delta);
                        if (cam_collide_to_all_targets(g, cam)) {
                            cam->pyr_delta[0] = pitch_bak;
                            cam->wpos[0] = bak[0];
                            cam->wpos[1] = bak[1];
                            cam->wpos[2] = bak[2];
                        }
                    } else {
                        cam->pyr_delta[0] = 0.0f;
                    }
                }
            }
        } else {
            cam->timer += (s32)vb_elapsed;
            if (cam->timer > 0xb4) {
                cam->timer = 0xb4;
            }
            if (pitch_dir > 0) {
                step = 0.02f;
                if (cam->pyr[0] <= 89.8 * CAM_PI / 180.0 - step) {
                    cam->pyr_delta[0] += 0.02f;
                    cam->pyr[0] += 0.02f;
                    OrbitPosition(cam, XYxform, svec, delta);
                }
            } else {
                if (cam->pyr[0] >= 0.02f) {
                    cam->pyr_delta[0] -= 0.02f;
                    cam->pyr[0] -= 0.02f;
                    OrbitPosition(cam, XYxform, svec, delta);
                }
            }
        }
    }
}
#pragma pop

f32 get_cam_dist(s32 num);

s32 adjust_radius(s32 num) {
    Camera *cam = &Cam[num];
    camera_data *obj;
    f32 target;
    f32 diff;
    f32 step;
    f32 k;

    target = get_cam_dist(num);
    obj = level_data->camera;
    if (0.0 == target) {
        return 0;
    }
    if (target < cam->radius && zoom_dir > 0) {
        zoom_dir = 0;
        target = cam->radius;
    }
    if (target > cam->radius && zoom_dir < 0) {
        zoom_dir = 0;
        target = cam->radius;
    }
    if (OnRotator < 0 && target > cam->radius && cam->radius > max_radius) {
        target = cam->radius;
    }
    k = 0.2f;
    diff = fabsf_inline(target - cam->radius);
    if (diff < k) {
        cam->radius = target;
        radius_changed = 1;
    } else {
        step = 0.2 * (diff - k) + k;
        if (step > 2.0f && TargetOffScreen == 0) {
            step = 2.0f;
        }
        if (target > cam->radius) {
            cam->radius += step;
            radius_changed = 1;
        } else if (target < cam->radius) {
            if (camhit_edge == 0 || obj->special_radius != 0) {
                cam->radius -= step;
                radius_changed = 1;
            }
        }
    }
    return -1;
}


f32 get_cam_dist(s32 num) {
    Camera *obj;
    CameraTarget *box;
    s32 i;
    f32 result;
    f32 ZoomOut;
    f32 scale;
    f32 ZoomIn;
    f32 sx, sz;
    f32 z1, z0;
    f32 minx, maxx;
    f32 minZ, maxZ;
    f32 x;
    f32 hi;
    f32 lo;
    f32 ofs;
    s32 locked;

    obj = &Cam[num];
    ofs = (BossType >= 0) ? 0.3 : 0.0;
    hi = 0.55 + ofs;
    if (OnRotator >= 0) {
        hi += 0.3;
    }
    lo = 0.6 + ofs;
    if (OnRotator >= 0) {
        lo += 0.3;
    }
    if (CurWorld < 0 || num_targets == 0) {
        return 0.0f;
    }
    if (num_targets == 1) {
        ScreenUsageRatio = 0.55f;
        return min_radius;
    }
    minx = minZ = 10000000.0f;
    maxx = maxZ = -10000000.0f;
    result = obj->radius;
    box = CAMERA_TARGETS;
    for (i = 0; i < 15; i++, box++) {
        if (box->active > 0) {
            x = box->projectedTop[0];
            z1 = box->projectedTop[1];
            z0 = box->projectedBottom[1];
            if (x < minx) {
                minx = x;
            }
            if (x > maxx) {
                maxx = x;
            }
            if (z0 < minZ) {
                minZ = z0;
            }
            if (z1 > maxZ) {
                maxZ = z1;
            }
        }
    }
    sx = (maxx - minx) / (f32)((RLIM - 30) - (LLIM + 30));
    sz = (maxZ - minZ) / (f32)((ULIM - 20) - (DLIM + 40));
    scale = sx;
    if (sz > sx) {
        scale = sz;
    }
    if (scale < 0.4) {
        ZoomIn = 0.93f;
    } else if (scale >= 0.5 + ofs) {
        ZoomIn = 0.98f;
    } else {
        ZoomIn = 5.0f;
        ZoomIn = 0.93 + (0.5 + ofs - scale) / ZoomIn;
    }
    if (scale > 0.8) {
        ZoomOut = TargetOffScreen ? 3.0 : 1.07;
    } else if (scale <= 0.6 + ofs) {
        ZoomOut = 1.02f;
    } else {
        ZoomOut = 4.0f;
        ZoomOut = 1.07 - (scale - (0.6 + ofs)) / ZoomOut;
    }
    ScreenUsageRatio = scale;
    if (TargetOffScreen && zoom_dir >= 0) {
        camhit_edge = 0;
    }
    locked = camhit_edge;
    if (locked && zoom_dir < 0) {
        zoom_dir = 0;
    } else if (zoom_dir != 0) {
        if ((zoom_dir < 0 && scale >= 0.55 + ofs) || (zoom_dir > 0 && scale <= hi)) {
            zoom_dir = 0;
        } else if (zoom_dir > 0) {
            result = obj->radius * ZoomOut;
        } else {
            result = obj->radius * ZoomIn;
        }
    } else {
        if (scale < 0.5 + ofs && !locked) {
            zoom_dir = -1;
            result = obj->radius * ZoomIn;
        }
        if (scale > lo || (PreCamOK == 0 && ((OnRotator < 0 && obj->radius < max_radius) || (OnRotator >= 0 && obj->radius < 80.0)))) {
            zoom_dir = 1;
            result = obj->radius * ZoomOut;
        }
    }
    if (result < min_radius) {
        return min_radius;
    }
    if (OnRotator < 0) {
        if (result > max_radius && !TargetOffScreen) {
            return result - 0.1 * (result - max_radius);
        }
        return result;
    }
    if (result > 80.0) {
        return obj->radius + 0.05 * (80.0 - obj->radius);
    }
    return result;
}


static inline void decay(f32* x, f32 step) {
    if (*x > 0.0) {
        if ((*x -= step) <= 0.0) *x = 0.0f;
    } else if (*x < 0.0) {
        if ((*x += step) >= 0.0) *x = 0.0f;
    }
    if (fabsf_inline(*x) < step) *x = 0.0f;
}

static inline void PushOffset(f32 ang, f32* v, f32* ox, f32* oy) {
    f32 s;

    s = sin(ang);
    *ox += s * fabsf_inline(*v);
    s = cos(ang);
    *oy += s * fabsf_inline(*v);
}


/* sets the distance of a point from (cx, cy, cz) to k times the normalised offset */
static inline void fix_radiusCopy3(f32* x, f32* y, f32* z, f32 cx, f32 cy, f32 cz, f32 k) {
    f32 v[3];

    v[0] = *x - cx;
    v[1] = *y - cy;
    v[2] = *z - cz;
    SlowNormalVector(v);
    *x = v[0] * k + cx;
    *y = v[1] * k + cy;
    *z = v[2] * k + cz;
}


void CameraSupervisor(s32 num) {
    CameraStateView *mgr = (CameraStateView *)gCameraStateRaw;
    Camera *cp = (Camera *)((u8 *)mgr + CAMERA_STATE_CAMERAS_OFF) + num;
    s32 oldmode = SupervisorMode;
    s32 h;
    s32 Vis_H_Pix;
    f32 tx;
    f32 ox;
    f32 oy;
    f32 oz;
    f32 dx;
    f32 dy;
    f32 maxX;
    f32 minX;
    f32 tz;
    f32 ang1;
    f32 ang2;
    f32 ty;
    f32 maxY;
    f32 minY;
    f32 pos[3];
    f32 tgt[3];

    h = (minX = 1000.0f, maxX = -1000.0f, dx = 0.0f, (0, minY = 1000.0f), maxY = -1000.0f, dy = 0.0f, MBScreenHeight());
    Vis_H_Pix = MBScreenWidth();
    if (level_data != NULL) {
        mbnode *p = (mbnode *)((u8 *)level_data->camera);
        if (num == 0 && cam_no == 0 && cp->c_mode == 3) {
            if (BossType >= 0) { (void)Vis_H_Pix; } else if (BossType == 0x22) { } else {
                ox = 0.0f;
                oy = 0.0f;
                oz = 0.0f;
                if (0.0 != HorzOffset || 0.0 != VertOffset) {
                    SupervisorMode = 1;
                    SupervisorTimer += (s32)vb_elapsed;
                } else {
                    SupervisorMode = 0;
                    SupervisorTimer = 0;
                    max_radius = p->mat[3][0];
                }
                if (num_targets > 0) {
                    CameraTarget * e;
                    s32 i;
                    for (e = mgr->targets, i = 0; i < 15; i++, e++) {
                        if (e->active != 0) {
                            if (minX > e->limitedTop[0]) minX = e->limitedTop[0];
                            if (maxX < e->limitedTop[0]) maxX = e->limitedTop[0];
                            if (maxY < e->limitedTop[1]) maxY = e->limitedTop[1];
                            if (minY > e->limitedBottom[1]) minY = e->limitedBottom[1];
                        }
                    }
                    if (num_targets == 1) minY = maxY;
                    dx = (f32)(0.5 * (minX + maxX)) - (f32)(Vis_H_Pix / 2);
                    dy = (f32)(0.5 * (maxY + minY)) - (f32)(h - (h - 0x40) / 2);
                }
                if (num_targets < 1 || cp->radius <= p->mat[3][0] || (LockCamReq == 0 && PreCamOK != 0 && SupervisorMode == 0) || ScreenUsageRatio < 0.6) {
                    if (dx >= 6.0) {
                        decay(&HorzOffset, 0.02f);
                    }
                    if (dy >= 6.0) {
                        decay(&VertOffset, 0.02f);
                    }
                } else {
                    if ((fabsf_inline(dx) >= 16.0 && 0.0 == HorzOffset) || (fabsf_inline(dx) >= 6.0 && 0.0 != HorzOffset)) {
                        if (dx >= 0.0) HorzOffset += 0.02;
                        else HorzOffset -= 0.02;
                    } else if (fabsf_inline(dx) < 4.0) {
                        decay(&HorzOffset, 0.01f);
                    }
                    if ((fabsf_inline(dy) >= 16.0 && 0.0 == VertOffset) || (fabsf_inline(dy) >= 6.0 && 0.0 != VertOffset)) {
                        if (dy >= 0.0) VertOffset -= 0.02;
                        else VertOffset += 0.02;
                    } else if (fabsf_inline(dy) < 4.0) {
                        decay(&VertOffset, 0.01f);
                    }
                }
                if (0.0 != HorzOffset) {
                    f32 a = cp->pyr[1];
                    f64 d;
                    if (HorzOffset > 0.0) a -= 1.570796327;
                    else a += 1.570796327;
                    d = a;
                    if (d > 3.141592654) d -= 6.283185308;
                    else if (d <= -3.141592654) d = 6.283185308 + d;
                    a = d;
                    ang1 = a;
                    PushOffset(ang1, &HorzOffset, &ox, &oy);
                    SupervisorMode = 1;
                }
                if (0.0 != VertOffset) {
                    f32 a = cp->pyr[1];
                    f64 d;
                    if (!(VertOffset > 0.0)) a += 3.141592654;
                    d = a;
                    if (d > 3.141592654) d -= 6.283185308;
                    else if (d <= -3.141592654) d = 6.283185308 + d;
                    a = d;
                    ang2 = a;
                    PushOffset(ang2, &VertOffset, &ox, &oy);
                    SupervisorMode = 1;
                }
                if (0.0 == HorzOffset && 0.0 == VertOffset) {
                    SupervisorMode = 0;
                    SupervisorTimer = 0;
                } else {
                    f32 lo = 10000000.0f, hi = -10000000.0f;
                    CameraTarget * e;
                    s32 i;
                    f32* py;
                    f32* pz;
                    for (e = mgr->targets, i = 0; i < 15; i++, e++) {
                        if (e->active > 0) {
                            f32 z = e->object->attn_pos[1];
                            if (z < lo) lo = z;
                            if (z > hi) hi = z;
                        }
                    }
                    py = &mgr->recorder_wpos[1];
                    pz = &mgr->recorder_wpos[2];
                    mgr->recorder_wpos[0] = ox + cp->wpos[0];
                    *py = oz + cp->wpos[1];
                    *pz = oy + cp->wpos[2];
                    tx = ox + cp->attn[0];
                    ty = 0.5 * (hi + lo);
                    tz = oy + cp->attn[2];
                    cp->attn[1] = ty;
                    cp->attn_dest[1] = ty;
                    fix_radiusCopy3(&mgr->recorder_wpos[0], py, pz, tx, ty, tz, cp->radius);
                }
                if (SupervisorMode != 0) {
                    f32 a = DiffRate(num, &cp->wpos[0]);
                    if (a < DiffRate(num, &mgr->recorder_wpos[0])) {
                        SupervisorMode = 0;
                        SupervisorTimer = 0;
                        HorzOffset = 0.0f;
                        VertOffset = 0.0f;
                        mgr->recorder_wpos[0] = cp->wpos[0];
                        mgr->recorder_wpos[1] = cp->wpos[1];
                        mgr->recorder_wpos[2] = cp->wpos[2];
                    } else {
                        cp->wpos[0] = mgr->recorder_wpos[0];
                        cp->wpos[1] = mgr->recorder_wpos[1];
                        cp->wpos[2] = mgr->recorder_wpos[2];
                        cp->attn[0] += ox;
                        cp->attn[1] += oz;
                        cp->attn[2] += oy;
                    }
                }
                if (oldmode == 0 && SupervisorMode == 1) {
                    SuperTrans1 = transmitter1;
                    SuperTrans2 = transmitter2;
                }
            }
        }
    }
}


f32 DiffRate(s32 num, f32 *wpos) {
    s32 h;
    s32 w;
    CameraStateView *mgr = (CameraStateView *)gCameraStateRaw;
    CameraTarget *ent;
    s32 i;
    f32 minX;
    f32 maxX;
    f32 maxY;
    f32 minY;
    f32 x;
    f32 y;
    f32 cx;
    f32 cy;
    f32 mx;
    f32 my;
    f32 sx;
    f32 sy;
    s32 hw;
    s32 hh;
    f32 old[3];
    s16 sc0[2];
    s16 sc1[2];

    minX = 1000.0f;
    maxX = -1000.0f;
    minY = minX;
    maxY = maxX;
    h = MBScreenHeight();
    w = MBScreenWidth();
    old[0] = mgr->cameras[num].mat[3][0];
    old[1] = mgr->cameras[num].mat[3][1];
    old[2] = mgr->cameras[num].mat[3][2];
    mgr->cameras[num].mat[3][0] = wpos[0];
    mgr->cameras[num].mat[3][1] = wpos[1];
    mgr->cameras[num].mat[3][2] = wpos[2];
    for (i = 0, ent = mgr->targets; i < 15; i++, ent++) {
        if (ent->active != 0) {
            MBWindowProject(ent->object->attn_pos, (MBCamNode *)&((CameraStateView *)gCameraStateRaw)->cameras[num].mat[0][0], 0, sc0);
            x = sc0[0];
            y = sc0[1];
            if (x < minX) {
                minX = x;
            }
            if (x > maxX) {
                maxX = x;
            }
            if (y < minY) {
                minY = y;
            }
            if (y > maxY) {
                maxY = y;
            }
            MBWindowProject(ent->object->worldmat[3], (MBCamNode *)&((CameraStateView *)gCameraStateRaw)->cameras[num].mat[0][0], 0, sc1);
            x = sc1[0];
            y = sc1[1];
            if (x < minX) {
                minX = x;
            }
            if (x > maxX) {
                maxX = x;
            }
            if (y < minY) {
                minY = y;
            }
            if (y > maxY) {
                maxY = y;
            }
        }
    }
    hw = w / 2;
    hh = (h - 0x40) / 2;
    cx = hw;
    cy = h - hh;
    mx = fabsf_inline(minX - cx);
    if (mx < fabsf_inline(maxX - cx)) {
        mx = fabsf_inline(maxX - cx);
    }
    sx = mx / hw;
    my = fabsf_inline(minY - cy);
    if (my < fabsf_inline(maxY - cy)) {
        my = fabsf_inline(maxY - cy);
    }
    sy = my / hh;
    if (sx < sy) {
        sx = sy;
    }
    mgr->cameras[num].mat[3][0] = old[0];
    mgr->cameras[num].mat[3][1] = old[1];
    mgr->cameras[num].mat[3][2] = old[2];
    return sx;
}


void recalc_lookat(s32 num, s32 directly);

void del_target(void *gp) {
    CameraTarget *p;
    s32 i;
    s32 found = 0;

    if (num_targets != 0) {
        for (i = 0, p = CAMERA_TARGETS; i < 15; i++, p++) {
            if (p->active != 0 && (struct OBJGRP *)gp == p->object) {
                p->active = 0;
                found = 1;
                p->object = NULL;
                p->position[0] = 0.0f;
                p->position[1] = 0.0f;
                p->position[2] = 0.0f;
                num_targets--;
                break;
            }
        }
        if (found) {
            recalc_lookat(0, 0);
        }
    }
}


void recalc_lookat(s32 num, s32 directly);

void add_target(void *gp) {
    CameraStateView *base = (CameraStateView *)gCameraStateRaw;
    CameraTarget *p;
    s32 i;
    s32 found = 0;

    if (num_targets < 15) {
        if (num_targets == 0) {
            f32 zero = 0.0f;
            for (i = 0, p = base->targets; i < 15; i++, p++) {
                p->active = 0;
                p->object = NULL;
                p->position[0] = zero;
                p->position[1] = zero;
                p->position[2] = zero;
            }
            num_targets = 0;
        }
        for (i = 0, p = base->targets; i < 15; i++, p++) {
            if ((struct OBJGRP *)gp == p->object) {
                return;
            }
        }
        for (i = 0, p = base->targets; i < 15; i++, p++) {
            if (p->active == 0) {
                p->active = 1;
                found = 1;
                p->object = gp;
                num_targets++;
                break;
            }
        }
        if (found) {
            posbuf_idx = 0;
            last_posbuf_reset = 3;
            recalc_lookat(0, num_targets == 1);
        }
    }
}



void init_targets(void) {
    CameraTarget *p;
    s32 i;

    for (i = 0, p = CAMERA_TARGETS; i < 15; i++, p++) {
        p->active = 0;
        p->object = NULL;
        p->position[0] = 0.0f;
        p->position[1] = 0.0f;
        p->position[2] = 0.0f;
    }
    num_targets = 0;
}

static inline f32 sqrtfCopy3(f32 x) {
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        x = y;
    }
    return x;
}

void recalc_lookat(s32 num, s32 directly) {
    Camera *cam = &Cam[num];
    f32 d[3];
    f32 pos[3];

    if (cam->a_mode == 0 || cam->a_mode == 1 || cam->a_mode == 4) {
        return;
    }
    get_attn_pos(num, pos);
    if (directly) {
        cam->attn[0] = pos[0];
        cam->attn[1] = pos[1];
        cam->attn[2] = pos[2];
        cam->delta[0] = 0.0f;
        cam->delta[1] = 0.0f;
        cam->delta[2] = 0.0f;
        posbuf_idx = 0;
        last_posbuf_reset = 2;
        current_transmitter = -1;
    }
    d[0] = cam->wpos[0] - pos[0];
    d[1] = cam->wpos[1] - pos[1];
    d[2] = cam->wpos[2] - pos[2];
    if (directly) {
        cam->radius = sqrtfCopy3(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    }
}

static inline f32 atan2f(f32 y, f32 x) {
    return atan2(y, x);
}

f32 get_yaw(f32 *to, f32 *from) {
    f32 d[3];
    f32 z;
    f32 yaw;

    d[0] = to[0] - from[0];
    d[1] = to[1] - from[1];
    d[2] = to[2] - from[2];
    z = fabsf_inline(d[2]);
    if (z <= 0.001) {
        z = 0.001f;
    }
    yaw = atan2f(fabsf_inline(d[0]), z);
    if (d[2] >= 0.0) {
        if (d[0] >= 0.0) {
            yaw = yaw; /* needed: without it the branch layout changes */
        } else {
            yaw = -yaw;
        }
    } else if (d[0] >= 0.0) {
        yaw = 3.141592654 - yaw;
    } else {
        yaw = 3.141592654 + yaw;
    }
    return FixAngle(yaw);
}


f32 get_pitch(f32 *to, f32 *from) {
    f32 d[3];
    volatile f32 y;
    f32 len;
    f32 x;

    d[0] = to[0] - from[0];
    d[1] = to[1] - from[1];
    d[2] = to[2] - from[2];

    if ((len = d[0] * d[0] + d[2] * d[2]) > 0.0f) {
        f64 guess = __frsqrte((f64)len);
        guess = 0.5 * guess * (3.0 - guess * guess * len);
        guess = 0.5 * guess * (3.0 - guess * guess * len);
        guess = 0.5 * guess * (3.0 - guess * guess * len);
        guess = 0.5 * guess * (3.0 - guess * guess * len);
        y = (f32)(len * guess);
        len = y;
    }

    x = len;
    if (len <= 0.001) {
        x = 0.001f;
    }
    len = atan2f(fabsf_inline(d[1]), x);
    if (d[1] >= 0.0) {
        len = -len;
    }
    return FixAngle(len);
}




static inline void CopyVec(f32 *dst, f32 *src) {
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
}


void get_attn_pos(s32 num, f32 *pos)
{
  CameraStateView *mgr = (CameraStateView *)gCameraStateRaw;
  Camera *c_ptr = (Camera *)((u8 *)mgr + CAMERA_STATE_CAMERAS_OFF) + num;
  CameraTarget *tp;
  s32 i;
  s32 a_mode;
  f32 minx;
  f32 maxx;
  f32 minz;
  f32 maxz;
  f32 x;
  f32 y;
  f32 z;
  f32 miny;
  f32 maxy;
  f32 bak[3];
  f32 d[3];
  f32 mid[3];
  u8 unused[0x20];

  CopyVec(c_ptr->old_attn, c_ptr->attn);
  a_mode = c_ptr->a_mode;
  if (CurWorld < 0)
  {
    if (a_mode != 1)
    {
      c_ptr->attn[0] = 0.0f;
      c_ptr->attn[1] = 0.0f;
      c_ptr->attn[2] = 0.0f;
      CopyVec(pos, c_ptr->attn);
    }
    CopyVec(c_ptr->attn_dest, pos);
    CopyVec(c_ptr->attn_dest_no_offset, pos);
    return;
  }
  if ((a_mode == 1) || ((game_mode & 0x4000) && (active_players == 0)))
  {
    CopyVec(pos, c_ptr->attn);
    CopyVec(c_ptr->attn_dest, pos);
    CopyVec(c_ptr->attn_dest_no_offset, pos);
    return;
  }
  if ((a_mode == 3) || (((u32) (a_mode - 5)) <= 4))
  {
    if (c_ptr->attnobj != ((void *) 0))
    {
      pos[0] = c_ptr->attnobj->attn_pos[0];
      pos[1] = c_ptr->attnobj->attn_pos[1];
      pos[2] = c_ptr->attnobj->attn_pos[2];
    }
    else
    {
      CopyVec(pos, c_ptr->attn);
    }
    CopyVec(c_ptr->attn_dest, pos);
    CopyVec(c_ptr->attn_dest_no_offset, pos);
    return;
  }
  if (a_mode == 10)
  {
    if (Transmitters[c_ptr->cn].active != 0)
    {
      pos[0] = Transmitters[c_ptr->cn].pos[0];
      pos[1] = Transmitters[c_ptr->cn].pos[1];
      pos[2] = Transmitters[c_ptr->cn].pos[2];
    }
    else
    {
      CopyVec(pos, c_ptr->attn);
    }
    CopyVec(c_ptr->attn_dest, pos);
    CopyVec(c_ptr->attn_dest_no_offset, pos);
    return;
  }
  if (PreCamOK == 0)
  {
    c_ptr->unvib = 0;
  }
  if ((c_ptr->unvib >= 180) && (OnRotator >= 0))
  {
    pos[0] = Items[OnRotator].data.trigger.target->nodeptr->mat[3][0];
    pos[1] = Items[OnRotator].data.trigger.target->nodeptr->mat[3][1];
    pos[2] = Items[OnRotator].data.trigger.target->nodeptr->mat[3][2];
    CopyVec(c_ptr->attn_dest, pos);
    CopyVec(c_ptr->attn_dest_no_offset, pos);
    return;
  }
  minx = (miny = (minz = 10000000.0f));
  maxx = (maxy = (maxz = -10000000.0f));
  for (i = 0, tp = mgr->targets; i < 15; i++, tp++)
  {
    if (tp->active > 0)
    {
      x = tp->object->attn_pos[0];
      y = tp->object->attn_pos[1];
      z = tp->object->attn_pos[2];
      if (x < minx)
      {
        minx = x;
      }
      if (x > maxx)
      {
        maxx = x;
      }
      if (y < miny)
      {
        miny = y;
      }
      if (y > maxy)
      {
        maxy = y;
      }
      if (z < minz)
      {
        minz = z;
      }
      if (z > maxz)
      {
        maxz = z;
      }
    }
  }

  mid[0] = 0.5 * (minx + maxx);
  mid[1] = 0.5 * (miny + maxy);
  mid[2] = 0.5 * (minz + maxz);
  CopyVec(pos, mid);
  CopyVec(c_ptr->attn_dest_no_offset, pos);
  if (c_ptr->c_mode == 3)
  {
    if (found_transmitter == 0)
    {
      pos[2] += 0.5 * ((0.5 * (maxz - minz)) * cosf(c_ptr->pyr[0]));
    }
    else
    {
      pos[0] += (((f32) (0.75 * (0.5 * (maxx - minx)))) * cosf(c_ptr->pyr[0])) * sinf(c_ptr->pyr[1]);
      pos[2] += (((f32) (0.75 * (0.5 * (maxz - minz)))) * cosf(c_ptr->pyr[0])) * cosf(c_ptr->pyr[1]);
    }
  }
  CopyVec(c_ptr->attn_dest, pos);
  bak[0] = pos[0];
  bak[1] = pos[1];
  bak[2] = pos[2];
  camhit_edge = 0;
  if ((start_of_stage == 0) && (ignore_cam_limit < 2))
  {
    for (i = 0; i < 3; i++)
    {
      if (pos[i] < ((f32 *)&mgr->attn_min)[i])
      {
        pos[i] = ((f32 *)&mgr->attn_min)[i];
        camhit_edge = 1;
      }
      else if (pos[i] > ((f32 *)&mgr->attn_max)[i])
      {
        pos[i] = ((f32 *)&mgr->attn_max)[i];
        camhit_edge = 1;
      }
    }
  }
  if (ignore_cam_limit != 0)
  {
    d[0] = bak[0] - pos[0];
    d[1] = bak[1] - pos[1];
    d[2] = bak[2] - pos[2];
    if (((0.0f == d[0]) && (0.0f == d[1])) && (0.0f == d[2]))
    {
      ignore_cam_limit = 0;
    }
    else
    {
      pos[0] = bak[0];
      pos[1] = bak[1];
      pos[2] = bak[2];
    }
  }
  c_ptr->unvib += (s32)vb_elapsed;
}




void recalc_lookat(s32 num, s32 directly);
void init_targets(void);


void att_receive_yaw(s32 num);



void write_stage_info(s32 timer);







void ChangeWindow(void);

static inline f32 Length3(f32 x, f32 y, f32 z) { f32 r = sqrtfCopy4(x * x + y * y + z * z); return r; }

#define CAM_SET_CMODE(camp, m)                                                \
    if (*(s32*)&((CameraStateView*)cs)->cameras[0].c_mode != (m)) {                                           \
        (camp)->pc_mode = (camp)->c_mode;                                     \
        (camp)->c_mode = (m);                                                 \
    }
#define CAM_SET_AMODE(camp, m)                                                \
    if ((camp)->a_mode != (m)) {                                              \
        (camp)->pa_mode = (camp)->a_mode;                                     \
        (camp)->a_mode = (m);                                                 \
    }

/* A field of cameras[0], reached from the start of the statics (cs). */
#define CAM0(field) (((CameraStateView*)cs)->cameras[0].field)

static inline Camera* GetCamN(u8* cs, s32 n) { return (Camera*)(cs + CAMERA_STATE_CAMERAS_OFF) + n; }
void InitCamera(s32 lock)
{
    f32 XYxform[16];
    Camera* cam;
    Camera* c0;
    u8* cs = (u8*)gCameraStateRaw;
    s32 i;
    f32 svec[3];
    s32 scrH = MBScreenHeight();
    f32 delta[3];
    s32 scrW = MBScreenWidth();
    s32 uiFov = 0;
    CameraStateView* layout = (CameraStateView*)0;
    f32 zero;
    s32 zi;
    f32 m2[16];
    f32 pitch;
    f32 z0;
    u8* row4;
    MBWINDOW* win;
    f32 zf;
    f32 zv;
    Camera* dc;

    {
        disp_find_exit = 0;
        SupervisorMode = 0;
        SupervisorTimer = 0;
        VertOffset = 0.0f;
        HorzOffset = 0.0f;
        OnRotator = -1;
        event_num = -1;
        cam_no = 0;
        BossCamMode = 0;
        LockCamReq = 0;
        LockCamTimer = 0;
        PreCamOK = 1;
        TargetOffScreen = 0;
        lock_transmitter = 0;
        lock_zoom_in = 0;
        posbuf_idx = 0;
        last_posbuf_reset = 0;
        current_transmitter = -1;
        prev_transmitter = -1;
        need_camreset = 0;
        ts_old = 0.0f;
        trans_speed = 0.0f;
        camedit_style = 0;
        yaw_timer = 600;
        yaw_mode = 0;
        rot_dir = 1;
        cam_wait = 0;
        min_radius = 26.0f;
        max_radius = 32.0f;
        default_pitch = 0.7f;
        dest_pitch = 0.7f;
        pitch_dir = 1;
        end_of_stage = 0;
        start_of_stage = 0;
        limit_counter = 0;
        shake_type = 0;
        shaking = 0;
        shake_delay = 0;
        shake_count = 0;
        shake_rad = 0.0f;
        shake_priority = 0;

        cam = ((CameraStateView*)cs)->cameras;
        for (i = 0; i < 6; i++, cam++) {
            cam->state = 0;
            CopyMat4((f32*)unitmat, &cam->mat[0][0]);
            cam->limit_pos[0] = 0.0f;
            cam->limit_pos[1] = 0.0f;
            cam->limit_pos[2] = 0.0f;
            cam->limit_vel[0] = 0.0f;
            cam->limit_vel[1] = 0.0f;
            cam->limit_vel[2] = 0.0f;
            cam->wpos[0] = 0.0f;
            cam->wpos[1] = 0.0f;
            cam->wpos[2] = 0.0f;
            cam->old_wpos[0] = 0.0f;
            cam->old_wpos[1] = 0.0f;
            cam->old_wpos[2] = 0.0f;
            cam->vel[0] = 0.0f;
            cam->vel[1] = 0.0f;
            cam->vel[2] = 0.0f;
            cam->avel[0] = 0.0f;
            cam->avel[1] = 0.0f;
            cam->avel[2] = 0.0f;
            cam->pyr[0] = 0.0f;
            cam->pyr[1] = 0.0f;
            cam->pyr[2] = 0.0f;
            cam->pyr_delta[0] = 0.0f;
            cam->pyr_delta[1] = 0.0f;
            cam->pyr_delta[2] = 0.0f;
            cam->offset[0] = 0.0f;
            cam->offset[1] = 0.0f;
            cam->offset[2] = 0.0f;
            cam->attn[0] = 0.0f;
            cam->attn[1] = 0.0f;
            cam->attn[2] = 0.0f;
            cam->old_attn[0] = 0.0f;
            cam->old_attn[1] = 0.0f;
            cam->old_attn[2] = 0.0f;
            cam->delta[0] = 0.0f;
            cam->delta[1] = 0.0f;
            cam->delta[2] = 0.0f;
            cam->attn_dest[0] = 0.0f;
            cam->attn_dest[1] = 0.0f;
            cam->attn_dest[2] = 0.0f;
            cam->attn_dest_no_offset[0] = 0.0f;
            cam->attn_dest_no_offset[1] = 0.0f;
            cam->attn_dest_no_offset[2] = 0.0f;
            cam->cam_dest[0] = 0.0f;
            cam->cam_dest[1] = 0.0f;
            cam->cam_dest[2] = 0.0f;
            cam->unvib = 0;
            cam->radius = 50.0f;
            cam->trans_mode = -1;
            cam->flags = 0;
            cam->mode = 0;
            cam->timer = 0;
            cam->num3 = 0.0f;
            cam->num2 = 0.0f;
            cam->num1 = 0.0f;
            cam->value = 0.0f;
            cam->pc_mode = (CAM_MODE)-1;
            cam->c_mode = (CAM_MODE)-1;
            cam->camobj = 0;
            cam->pa_mode = (ATN_MODE)-1;
            cam->a_mode = (ATN_MODE)-1;
            cam->attnobj = 0;
            cam->cn = 0;
            cam->ln = 0;
            cam->mn = 0;
            cam->gn = 0;
            cam->en = 0;
            cam->pn = 0;
        }
    }

    c0 = (Camera*)(cs + CAMERA_STATE_CAMERAS_OFF);
    if (lock != 0) {
        CAM_SET_CMODE(c0, 2);
        CAM_SET_AMODE(c0, 1);
        c0->wpos[0] = 0.0f;
        c0->wpos[1] = 0.0f;
        c0->wpos[2] = 0.0f;
        c0->attn[0] = 0.0f;
        c0->attn[1] = 0.0f;
        c0->attn[2] = -1.0f;
        c0->state = 1;
    } else {
        s32 mode = game_mode;
        if (mode == 0x400B) {
            f32 z;
            CAM_SET_CMODE(c0, 2);
            CAM_SET_AMODE(c0, 1);
            z = 0.0f;
            c0->wpos[0] = z;
            c0->wpos[1] = 6.0f;
            c0->wpos[2] = 2e+01f;
            c0->attn[0] = z;
            c0->attn[1] = 2.0f;
            c0->attn[2] = z;
            c0->state = 1;
        } else if (mode == 0x400D || mode == 0x4013 || mode == 0x4017) {
            f32 dy;
            f32 dx;
            f32 dz;
            Camera* k;
            f32 ang;
            Camera* cm = ((CameraStateView*)cs)->cameras;
            f32 s;
            f32 wxz;
            f32 axz;
            f32 c;
            CAM_SET_CMODE(cm, 2);
            CAM_SET_AMODE(cm, 1);
            k = GetCamN(cs, 0);
            c0->num1 = 3.1415927f;
            c0->pyr[1] = c0->num1;
            c0->num2 = 0.0f;
            wxz = -22.6f;
            *(f32*)&((CameraStateView*)cs)->start_wpos[0] = wxz;
            ((CameraStateView*)cs)->start_wpos[1] = 8.2f;
            ((CameraStateView*)cs)->start_wpos[2] = wxz;
            axz = 32.8f;
            *(f32*)&((CameraStateView*)cs)->start_attn[0] = axz;
            ((CameraStateView*)cs)->start_attn[1] = 1.1f;
            ((CameraStateView*)cs)->start_attn[2] = axz;
            ang = CAM0(pyr[1]);
            s = sin(ang);
            c = cos(ang);
            /* start_wpos[0] and start_attn[0]: through the CameraStateView field the code changes */
            CAM0(wpos[0]) = s * *(f32*)(cs + ((uptr)&layout->start_wpos[0]));
            CAM0(wpos[1]) = ((CameraStateView*)cs)->start_wpos[1];
            CAM0(wpos[2]) = c * ((CameraStateView*)cs)->start_wpos[2];
            CAM0(attn[0]) = s * *(f32*)(cs + offsetof(CameraStateView, start_attn[0]));
            CAM0(attn[1]) = ((CameraStateView*)cs)->start_attn[1];
            CAM0(attn[2]) = c * ((CameraStateView*)cs)->start_attn[2];
            dx = CAM0(wpos[0]) - CAM0(attn[0]);
            dy = CAM0(wpos[1]) - CAM0(attn[1]);
            dz = CAM0(wpos[2]) - CAM0(attn[2]);
            k->radius = Length3(dx, dy, dz);
            {
                f32 ox = s * k->num2;
                f32 oz = c * k->num2;
                LevelBoundAdd(k->wpos, k->wpos, ox, 0.0f, oz);
                LevelBoundAdd(k->attn, k->attn, ox, 0.0f, oz);
            }
            c0->mode = 0;
            c0->timer = 0;
            c0->state = 1;
        } else if (mode == 0x8007) {
            CAM_SET_CMODE(c0, 2);
            CAM_SET_AMODE(c0, 1);
            c0->wpos[0] = -28.74f;
            c0->wpos[1] = 53.01f;
            c0->wpos[2] = 79.0f;
            c0->attn[0] = -26.96f;
            c0->attn[1] = 48.56f;
            c0->attn[2] = 64.65f;
            c0->state = 1;
        } else if (mode == 0x8008) {
            if (flyby_walk != 0) {
                Camera* k;
                f32 yaw;
                f32 d[3];
                f32 saveA[3];
                f32 saveW[3];
                f32 r;
                f32 look[3];
                f32* dpp;
                CAM_SET_CMODE(c0, 2);
                CAM_SET_AMODE(c0, 0);
                dpp = PlayerStartPos;
                c0->wpos[0] = dpp[0];
                c0->wpos[1] = dpp[1];
                c0->wpos[2] = dpp[2];
                c0->wpos[1] = (f32)(4.5 +
                    FloorPos(c0->wpos, 0, WldBtm, 0.1f));
                c0->mode = find_closest_milestone(c0->wpos);
                c0->pyr[0] = 0.0f;
                yaw = get_yaw(Milestones[c0->mode].objgrp.worldmat[3],
                              c0->wpos);
                c0->num1 = yaw;
                c0->pyr[1] = yaw;
                c0->pyr[2] = 0.0f;
                c0->radius = 15.0f;
                CreateYPRMatrix(XYxform, c0->pyr);
                svec[0] = 0.0f;
                svec[1] = 0.0f;
                svec[2] = c0->radius;
                WorldVector(svec, delta, XYxform);
                c0->attn[0] = c0->wpos[0] + delta[0];
                c0->attn[1] = c0->wpos[1] + delta[1];
                c0->attn[2] = c0->wpos[2] + delta[2];
                r = c0->radius;
                d[0] = c0->attn[0] - c0->wpos[0];
                d[1] = c0->attn[1] - c0->wpos[1];
                d[2] = c0->attn[2] - c0->wpos[2];
                SlowNormalVector(d);
                k = GetCamN(cs, 0);
                c0->attn[0] = d[0] * r + c0->wpos[0];
                c0->attn[1] = d[1] * r + c0->wpos[1];
                c0->attn[2] = d[2] * r + c0->wpos[2];
                saveW[0] = k->wpos[0];
                saveW[1] = k->wpos[1];
                saveW[2] = k->wpos[2];
                saveA[0] = c0->attn[0];
                saveA[1] = c0->attn[1];
                saveA[2] = c0->attn[2];
                CameraSupervisor(0);
                DoShake((f32*)saveW, (f32*)saveA);
                look[0] = saveA[0] - saveW[0];
                look[1] = saveA[1] - saveW[1];
                look[2] = saveA[2] - saveW[2];
                LookInDirection(look, &k->mat[0][0]);
                c0->trans_mode = -1;
                c0->state = 1;
            } else {
                camera_data* hdr = level_data->camera;
                NumEnemies = hdr->enemax;
#ifdef PLATFORM_PC
                NumEnemies = coop_enemy_slots(NumEnemies);
#endif
                attract_cam_mode = hdr->attcam;
                if (attract_cam_mode < 0 && StartAttTransmitter == 0) {
                    attract_cam_mode = 0;
                    hdr->attcam = 0;
                }
                switch (attract_cam_mode) {
                case 0: {
                    Camera* cm = (Camera*)((void*)(cs + CAMERA_STATE_CAMERAS_OFF));
                    f32 d[3];
                    f32 g;
                    f32 r;
                    CAM_SET_CMODE(cm, 5);
                    CAM_SET_AMODE(cm, 1);
                    CAM0(attn[0]) = WorldInfo.worldcenter[0];
                    CAM0(attn[1]) = WorldInfo.worldcenter[1];
                    CAM0(attn[2]) = WorldInfo.worldcenter[2];
                    CAM0(attn[1]) = WorldInfo.worldmax[1];
                    {
                        do {
                            g = FloorPos(&CAM0(attn[0]), 0, WldBtm, 0.1f);
                            if (g != WldBtm) {
                                break;
                            }
                            if (g <= WorldInfo.worldmin[1]) {
                                break;
                            }
                            CAM0(attn[1]) = (f32)(CAM0(attn[1]) - 10.0);
                        } while (1);
                    }
                    if (g != WldBtm) {
                        CAM0(attn[1]) = (f32)(5.0 + g);
                    } else {
                        CAM0(attn[1]) = WorldInfo.worldcenter[1];
                    }
                    if (CAM0(attn[1]) < PlayerStartPos[1]) {
                        CAM0(attn[1]) = PlayerStartPos[1];
                    }
                    CAM0(radius) = hdr->att_data;
                    CAM0(num1) = (f32)(0.666667 * CAM0(radius));
                    CAM0(num2) = (f32)(10.0 + WorldInfo.worldcenter[1]);
                    CAM0(num3) = (f32)(1.0 + CAM0(num2));
                    CAM0(pyr[0]) = 0.9075712f;
                    CAM0(pyr[2]) = CAM0(pyr[1]) = 0.0f;
                    CreateYPRMatrix(XYxform, &CAM0(pyr[0]));
                    svec[0] = 0.0f;
                    svec[1] = 0.0f;
                    svec[2] = CAM0(radius);
                    WorldVector(svec, delta, XYxform);
                    CAM0(wpos[0]) = CAM0(attn[0]) + delta[0];
                    CAM0(wpos[1]) = CAM0(attn[1]) + delta[1];
                    CAM0(wpos[2]) = CAM0(attn[2]) + delta[2];
                    r = CAM0(radius);
                    d[0] = CAM0(wpos[0]) - CAM0(attn[0]);
                    d[1] = CAM0(wpos[1]) - CAM0(attn[1]);
                    d[2] = CAM0(wpos[2]) - CAM0(attn[2]);
                    SlowNormalVector(d);
                    CAM0(wpos[0]) = d[0] * r + CAM0(attn[0]);
                    CAM0(wpos[1]) = d[1] * r + CAM0(attn[1]);
                    CAM0(wpos[2]) = d[2] * r + CAM0(attn[2]);
                    ((CameraStateView*)cs)->cameras[0].state = 1;
                    attract_timer = 1800;
                    break;
                }
                case 1: {
                    f32 r;
                    f32* dpp;
                    Camera* cm = (Camera*)((void*)(cs + CAMERA_STATE_CAMERAS_OFF));
                    f32 d[3];
                    WORLDINFO* wi;
                    CAM_SET_CMODE(cm, 2);
                    CAM_SET_AMODE(cm, 1);
                    wi = &WorldInfo;
                    dpp = PlayerStartPos;
                    CAM0(wpos[0]) = wi->worldcenter[0];
                    CAM0(wpos[1]) = wi->worldcenter[1];
                    CAM0(wpos[2]) = wi->worldcenter[2];
                    CAM0(wpos[1]) = (f32)(25.0 + dpp[1]);
                    CAM0(radius) = 1e+02f;
                    CAM0(pyr[0]) = hdr->att_data;
                    CAM0(pyr[2]) = CAM0(pyr[1]) = 0.0f;
                    CreateYPRMatrix(XYxform, &CAM0(pyr[0]));
                    svec[0] = 0.0f;
                    svec[1] = 0.0f;
                    svec[2] = CAM0(radius);
                    WorldVector(svec, delta, XYxform);
                    CAM0(attn[0]) = CAM0(wpos[0]) + delta[0];
                    CAM0(attn[1]) = CAM0(wpos[1]) + delta[1];
                    CAM0(attn[2]) = CAM0(wpos[2]) + delta[2];
                    r = CAM0(radius);
                    d[0] = CAM0(attn[0]) - CAM0(wpos[0]);
                    d[1] = CAM0(attn[1]) - CAM0(wpos[1]);
                    d[2] = CAM0(attn[2]) - CAM0(wpos[2]);
                    SlowNormalVector(d);
                    CAM0(attn[0]) = d[0] * r + CAM0(wpos[0]);
                    CAM0(attn[1]) = d[1] * r + CAM0(wpos[1]);
                    CAM0(attn[2]) = d[2] * r + CAM0(wpos[2]);
                    ((CameraStateView*)cs)->cameras[0].state = 1;
                    attract_timer = 1500;
                    break;
                }
                case -1:
                default: {
                    f32 saveA[3];
                    f32 saveW[3];
                    f32 d2[3];
                    TRANSMITTER* st = StartAttTransmitter;
                    Camera* k;
                    dc = ((CameraStateView*)cs)->cameras;
                    CAM0(wpos[0]) = st->pos[0];
                    CAM0(wpos[1]) = st->pos[1];
                    CAM0(wpos[2]) = st->pos[2];
                    CAM0(pyr[0]) = st->pyr[0];
                    CAM0(pyr[1]) = st->pyr[1];
                    CAM0(pyr[2]) = st->pyr[2];
                    CreateYPRMatrix(m2, dc->pyr);
                    CAM0(radius) = 2e+01f;
                    svec[0] = 0.0f;
                    svec[1] = 0.0f;
                    svec[2] = CAM0(radius);
                    WorldVector(svec, delta, m2);
                    CAM0(attn[0]) = CAM0(wpos[0]) + delta[0];
                    CAM0(attn[1]) = CAM0(wpos[1]) + delta[1];
                    CAM0(attn[2]) = CAM0(wpos[2]) + delta[2];
                    CAM_SET_CMODE(dc, 2);
                    CAM_SET_AMODE(dc, 1);
                    dc->trans_mode = 0;
                    k = GetCamN(cs, 0);
                    saveW[0] = k->wpos[0];
                    saveW[1] = k->wpos[1];
                    saveW[2] = k->wpos[2];
                    saveA[0] = dc->attn[0];
                    saveA[1] = dc->attn[1];
                    saveA[2] = dc->attn[2];
                    CameraSupervisor(0);
                    DoShake((f32*)saveW, (f32*)saveA);
                    d2[0] = saveA[0] - saveW[0];
                    d2[1] = saveA[1] - saveW[1];
                    d2[2] = saveA[2] - saveW[2];
                    LookInDirection(d2, &k->mat[0][0]);
                    dc->state = 1;
                    att_move_yaw_vel = 0.0f;
                    att_move_pitch_vel = 0.0f;
                    att_face_yaw_vel = 0.0f;
                    att_face_pitch_vel = 0.0f;
                    att_unit_dy_old = 0.0f;
                    att_unit_dy = 0.0f;
                    att_unit_dp_old = 0.0f;
                    att_unit_dp = 0.0f;
                    att_receive_yaw(0);
                    if (transmitter1 != transmitter2) {
                        f32 v;
                        TRANSMITTER* tp;
                        tp = &Transmitters[transmitter2];
                        adp = get_pitch(k->wpos, tp->pos);
                        tp = &Transmitters[transmitter2];
                        ady = get_yaw(k->wpos, tp->pos);
                        v = 0.31830988614222805 * (180.0 *
                            (f64)FixAngle((f32)(6.283185308 -
                                                (f64)ady)));
                        if (v < 0.0f) {
                            v += 360.0;
                        }
                        if (v > 359.95) {
                            v = 0.0f;
                        }
                        if (menu_on == 0) {
                            xyprintf(2, 3, "DEST P=%d, Y=%4.1f",
                                (s32)(0.31830988614222805 * (180.0 *
                                                     (f64)adp)),
                                v);
                        }
                    }
                    att_move_pitch = adp;
                    att_move_yaw = ady;
                    {
                        att_face_pitch = dest_pitch = dc->pyr[0];
                        pitch = dest_pitch;
                        att_face_yaw = yaw_dest = dc->pyr[1];
                        default_pitch = pitch;
                    }
                    break;
                }
                }
            }
        } else if (level_data != 0) {
            camera_data* hdr = level_data->camera;
            zero = 0.0f;
            CAM_SET_CMODE(c0, 1);
            CAM_SET_AMODE(c0, 0);
            CAM0(attn[0]) = 0.0f;
            CAM0(attn[1]) = zero;
            CAM0(attn[2]) = zero;
            CAM0(radius) = 35.0f;
            CAM0(wpos[0]) = zero;
            CAM0(wpos[1]) = zero;
            CAM0(wpos[2]) = zero;
            yaw_mode = hdr->dir;
            {
                f32 t = hdr->dp;
                default_pitch = t;
                dest_pitch = t;
            }
            pitch_dir = hdr->pitch_dir;
            min_pitch = hdr->minpitch;
            min_radius = hdr->minrad;
            max_radius = hdr->maxrad;
            AutoUnlockReset = 18000;
            NumEnemies = hdr->enemax;
#ifdef PLATFORM_PC
            NumEnemies = coop_enemy_slots(NumEnemies);
#endif
            uiFov = scrH == 256 ? 42 : 64;
            ((CameraStateView*)cs)->cameras[0].state = 1;
        }
    }

    yaw_dest = yaw_off[yaw_mode];
    for (i = 0; i < 6; i++) {
        u8* row = cs + i * (s32)sizeof(Camera);
        ((CameraStateView*)row)->cameras[0].mat[3][0] = ((CameraStateView*)row)->cameras[0].wpos[0];
        ((CameraStateView*)row)->cameras[0].mat[3][1] = ((CameraStateView*)row)->cameras[0].wpos[1];
        ((CameraStateView*)row)->cameras[0].mat[3][2] = ((CameraStateView*)row)->cameras[0].wpos[2];
    }
    {
        z0 = 0.0f;
        for (i = 0; i < 3; i++) {
            row4 = cs + i * 4;
            /* yaw_hist[i]; through the field the code changes */
            *(f32*)(row4 + ((uptr)&layout->yaw_hist[0])) = z0;
        }
    }
    {
        f32* q20;
        CameraTarget* t;
        f32* q8;
        f32* q24;
        f32* q12;
        zi = 0;
        WindowLeftLim = zi;
        WindowRightLim = scrW;
        WindowTopLim = scrH;
        WindowBottomLim = uiFov;
        WindowScaleV = 1.0f;
        WindowScaleH = 1.0f;
        WindowFudge = zi;
        ChangeWindow();
        MBWindowZoom(1.0471976f);
        win = MboxWinPtr;
        q20 = &win->width;
        q8 = &win->hcenter;
        q24 = &win->height;
        q12 = &win->vcenter;
        zf = 0.0f;
        LLIM = (s32)(*q8 - *q20 / 2.0f);
        RLIM = (s32)(*q20 / 2.0f + *q8);
        ULIM = (s32)(*q24 / 2.0f + *q12);
        DLIM = (s32)(*q12 - *q24 / 2.0f);
        t = ((CameraStateView*)cs)->targets;
        for (i = 0; i < 15; i++, t++) {
            t->active = zi;
            t->object = NULL;
            t->position[0] = zf;
            t->position[1] = zf;
            t->position[2] = zf;
        }
    }
    num_targets = 0;
    ProcCamera(0, 0);
    {
        zv = 0.0f;
        cam = ((CameraStateView*)cs)->cameras;
        for (i = 0; i < 6; i++, cam++) {
            cam->limit_pos[0] = cam->mat[3][0];
            cam->limit_pos[1] = cam->mat[3][1];
            cam->limit_pos[2] = cam->mat[3][2];
            cam->limit_vel[0] = zv;
            cam->limit_vel[1] = zv;
            cam->limit_vel[2] = zv;
        }
    }
}


void ChangeWindow(void) {
    s32 w = 0.5 * (WindowRightLim - WindowLeftLim);
    s32 cx = 0.5 * (WindowRightLim + WindowLeftLim);
    s32 h = 0.5 * (WindowTopLim - WindowBottomLim);
    s32 cy = 0.5 * (WindowTopLim + WindowBottomLim);

    WindowLeft = cx - w * WindowScaleH;
    WindowRight = cx + w * WindowScaleH;
    WindowTop = cy + h * WindowScaleV;
    WindowBottom = cy - h * WindowScaleV;
    if (WindowLeft < WindowLeftLim) {
        WindowLeft = WindowLeftLim;
    }
    if (WindowRight > WindowRightLim) {
        WindowRight = WindowRightLim;
    }
    if (WindowTop > WindowTopLim) {
        WindowTop = WindowTopLim;
    }
    if (WindowBottom < WindowBottomLim) {
        WindowBottom = WindowBottomLim;
    }
    MBWindowSetRegion(WindowLeft, WindowRight, WindowTop, WindowBottom, WindowFudge);
}


void CopyCam(void *c1, void *c2) {
    Camera *src = c1;
    Camera *dst = c2;
    CopyMat4(src->mat[0], dst->mat[0]);
    dst->wpos[0] = src->wpos[0];
    dst->wpos[1] = src->wpos[1];
    dst->wpos[2] = src->wpos[2];
    dst->old_wpos[0] = src->old_wpos[0];
    dst->old_wpos[1] = src->old_wpos[1];
    dst->old_wpos[2] = src->old_wpos[2];
    dst->vel[0] = src->vel[0];
    dst->vel[1] = src->vel[1];
    dst->vel[2] = src->vel[2];
    dst->avel[0] = src->avel[0];
    dst->avel[1] = src->avel[1];
    dst->avel[2] = src->avel[2];
    dst->pyr[0] = src->pyr[0];
    dst->pyr[1] = src->pyr[1];
    dst->pyr[2] = src->pyr[2];
    dst->pyr_delta[0] = src->pyr_delta[0];
    dst->pyr_delta[1] = src->pyr_delta[1];
    dst->pyr_delta[2] = src->pyr_delta[2];
    dst->unvib = src->unvib;
    dst->radius = src->radius;
    dst->trans_mode = src->trans_mode;
    dst->timer = src->timer;
    dst->mode = src->mode;
    dst->flags = src->flags;
    dst->value = src->value;
    dst->num1 = src->num1;
    dst->num2 = src->num2;
    dst->num3 = src->num3;
    dst->c_mode = src->c_mode;
    dst->pc_mode = src->pc_mode;
    dst->camobj = src->camobj;
    dst->a_mode = src->a_mode;
    dst->pa_mode = src->pa_mode;
    dst->pn = src->pn;
    dst->en = src->en;
    dst->gn = src->gn;
    dst->mn = src->mn;
    dst->ln = src->ln;
    dst->cn = src->cn;
    dst->attnobj = src->attnobj;
    dst->offset[0] = src->offset[0];
    dst->offset[1] = src->offset[1];
    dst->offset[2] = src->offset[2];
    dst->attn[0] = src->attn[0];
    dst->attn[1] = src->attn[1];
    dst->attn[2] = src->attn[2];
    dst->old_attn[0] = src->old_attn[0];
    dst->old_attn[1] = src->old_attn[1];
    dst->old_attn[2] = src->old_attn[2];
    dst->delta[0] = src->delta[0];
    dst->delta[1] = src->delta[1];
    dst->delta[2] = src->delta[2];
    dst->attn_dest[0] = src->attn_dest[0];
    dst->attn_dest[1] = src->attn_dest[1];
    dst->attn_dest[2] = src->attn_dest[2];
    dst->attn_dest_no_offset[0] = src->attn_dest_no_offset[0];
    dst->attn_dest_no_offset[1] = src->attn_dest_no_offset[1];
    dst->attn_dest_no_offset[2] = src->attn_dest_no_offset[2];
    dst->cam_dest[0] = src->cam_dest[0];
    dst->cam_dest[1] = src->cam_dest[1];
    dst->cam_dest[2] = src->cam_dest[2];
}


static inline void camAddVec3(f32 *dst, f32 *a, f32 *b) {
    dst[0] = a[0] + b[0];
    dst[1] = a[1] + b[1];
    dst[2] = a[2] + b[2];
}

static inline void camCopyVec3(f32 *dst, f32 *src) {
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
}

void ProcCamera(s32 num, s32 supervisor_on) {
    CameraStateView *mgr = (CameraStateView *)gCameraStateRaw;
    u8 *p = (u8 *)&((Camera *)mgr)[num];
    Camera *cam;
    f32 m[4];
    f32 v[3];
    f32 v2[3];

    /* cameras[num].state, from the statics base; typed, the code changes */
    if (*(s32 *)(p += 0xC8) != 0) {
        cam = (Camera *)p;
        if (cam->a_mode == 0 && cam->c_mode != 4 && cam->c_mode != 5) {
            CreateYPRMatrix(cam->mat[0], cam->pyr);
        }
        if ((paused | help) == 0) {
            WorldVector(cam->vel, v, cam->mat[0]);
            camAddVec3(cam->wpos, cam->wpos, v);
            WorldVector(cam->avel, v, cam->mat[0]);
            camAddVec3(cam->attn, cam->attn, v);
        }
        if (supervisor_on == 0 || num != 0 || cam->c_mode != 3) {
            camCopyVec3(cam->mat[3], cam->wpos);
        } else {
            camCopyVec3(cam->mat[3], mgr->recorder_wpos);
        }
    }
}


static inline f64 radToDeg(f32 x) {
    return (1.0 / 3.141592654) * (180.0 * x);
}

void debug_camera_pos(void) {

    if (AuxLevels & 1) {
        Item *obj;
        Camera *cam;
        int n;
        int row;
        s32 h;
        f32 deg;

        cam = &Cam[cam_no];
        h = MBScreenHeight();
        MBScreenWidth();
        row = h / 8;
        if (row != 32) {
            row -= 2;
        }
        deg = radToDeg(FixAngle(2.0 * 3.141592654 - cam->pyr[1]));
        if (deg < 0.0f) {
            deg += 360.0;
        }
        if (deg > 359.95) {
            deg = 0.0f;
        }
        text_set_color(0xFF00);
        xyprintf(1, row - 12, "CAM: %.2f %.2f %.2f    ", cam->wpos[0], cam->wpos[1], cam->wpos[2]);
        xyprintf(1, row - 11, "ATN: %.2f %.2f %.2f    ", cam->attn[0], cam->attn[1], cam->attn[2]);
        xyprintf(1, row - 10, "YAW=%.1f(%.2f)    ", deg, cam->pyr[1]);
        xyprintf(1, row - 9, "PITCH=%d    ", (s32)((1.0 / 3.141592654) * (180.0 * cam->pyr[0])));
        xyprintf(1, row - 8, "DISTANCE:  %.2f    ", cam->radius);
        xyprintf(1, row - 7, "CAM=");
        switch (cam->c_mode) {
        case 0: xyprintf(5, row - 7, "OFF    "); break;
        case 1: xyprintf(5, row - 7, "FREE   "); break;
        case 2: xyprintf(5, row - 7, "LOCK   "); break;
        case 3: xyprintf(5, row - 7, "GAME   "); break;
        case 4: xyprintf(5, row - 7, "OBJEYE "); break;
        case 5: xyprintf(5, row - 7, "VECDIST"); break;
        case 6: xyprintf(5, row - 7, "POINT  "); break;
        case 7: xyprintf(5, row - 7, "DRAGON "); break;
        case 8: xyprintf(5, row - 7, "CHIMERA"); break;
        case 9: xyprintf(5, row - 7, "GENIE  "); break;
        case 10: xyprintf(5, row - 7, "DRIDER "); break;
        case 11: xyprintf(5, row - 7, "DEMON  "); break;
        case 12: xyprintf(5, row - 7, "BOSS   "); break;
        default: xyprintf(5, row - 7, "UNKNOWN"); break;
        }
        xyprintf(14, row - 7, "ATN=");
        switch (cam->a_mode) {
        case 0:
            xyprintf(18, row - 7, "FREE        ");
            xyprintf(14, row - 6, "                               ");
            break;
        case 1:
            xyprintf(18, row - 7, "LOCK        ");
            xyprintf(14, row - 6, "                               ");
            break;
        case 3:
            xyprintf(18, row - 7, "OBJECT      ");
            xyprintf(14, row - 6, "                               ");
            break;
        case 2:
            xyprintf(18, row - 7, "TARGET      ");
            xyprintf(14, row - 6, "                               ");
            break;
        case 4:
            xyprintf(18, row - 7, "POINT       ");
            xyprintf(14, row - 6, "                               ");
            break;
        case 5:
            xyprintf(18, row - 7, "PLAYER %02X   ", cam->pn);
            xyprintf(14, row - 6, "                               ");
            break;
        case 6: {
            Enemy *p = (Enemy *)((u8 *)enemies + cam->en * sizeof(Enemy));
            xyprintf(18, row - 7, "ENEMY %02X    ", cam->en);
            xyprintf(14, row - 6, "%s (AI=%d)                     ", enemy_names[p->type], p->algorithm);
            break;
        }
        case 8:
            xyprintf(18, row - 7, "MILESTONE %02X", cam->mn);
            xyprintf(14, row - 6, "                               ");
            break;
        case 9:
            xyprintf(18, row - 7, "LOOKOUT %02X  ", cam->ln);
            xyprintf(14, row - 6, "                               ");
            break;
        case 10:
            xyprintf(18, row - 7, "CAMERA %02X   ", cam->cn);
            xyprintf(14, row - 6, "                               ");
            break;
        case 7:
            obj = &Items[cam->gn];
            xyprintf(18, row - 7, "ITEM %02X (%dP)", cam->gn, obj->minplayers);
            n = obj->info->type;
            if (n < 0) {
                n = 0;
            }
            switch (n) {
            case 2: {
                iteminfo *e = &WorldInfo.iteminfo[obj->data.container.index];
                int k = e->type;
                if (k < 0) {
                    k = 0;
                }
                switch (k) {
                case 4: {
                    int item = EnemyDescType(e->info.desc);
                    xyprintf(14, row - 6, "%s (%s)                        ", obj_type_names[n], enemy_names[item]);
                    break;
                }
                case 1: {
                    int sub = e->info.subtype;
                    xyprintf(14, row - 6, "%s (%s)                        ", obj_type_names[n], obj_sub_names[sub]);
                    break;
                }
                default:
                    if (obj->info->info.subtype == 0x30) {
                        xyprintf(14, row - 6, "%s (%s)                        ", obj_type_names[n], obj_type_names[k]);
                    } else {
                        int link = e->info.coltype;
                        xyprintf(14, row - 6, "%s (%s)                        ", obj_type_names[n],
                                    obj_sub_names[WorldInfo.iteminfo[link].info.subtype]);
                    }
                    break;
                }
                break;
            }
            case 3: {
                char *name = obj_type_names[n];
                char *item = enemy_names[obj->data.gen.etype];
                int count = obj->data.gen.ai;
                xyprintf(14, row - 6, "%s (%s-%d) Lv%d Max=%d   ", name, item,
                            count, obj->data.gen.strength, obj->data.gen.maxenemies);
                break;
            }
            case 7:
                xyprintf(14, row - 6, "%s (%s)                      ", obj_type_names[n], door_status[obj->action]);
                break;
            case 11:
                xyprintf(14, row - 6, "%s (%d)                      ", obj_type_names[n], obj->data.trans.id);
                break;
            case 8:
            case 9:
                xyprintf(14, row - 6, "%s                          ", obj_type_names[n]);
                break;
            case 10:
                if (obj->armor >= 0) {
                    xyprintf(14, row - 6, "%s (HP=%d)                    ", obj_type_names[n], obj->health);
                } else {
                    xyprintf(14, row - 6, "%s (%s)            ", obj_type_names[n], obj->info->info.desc);
                }
                break;
            case 12:
                xyprintf(14, row - 6, "%s (GRP=%d)                  ", obj_type_names[n], obj->info->info.subtype);
                break;
            case 13:
                xyprintf(14, row - 6, "%s (%s: RAD=%d)             ", obj_type_names[n], obj->info->info.desc, (s32)obj->data.sound.radius);
                break;
            case -1: {
                int k = obj->info->info.subtype;
                if (k < 0) {
                    k = 0;
                }
                xyprintf(14, row - 6, "%s (%s)                      ", obj_type_names[n], obj_sub_names[k]);
                break;
            }
            default: {
                int k = obj->info->info.subtype;
                if (k < 0) {
                    k = 0;
                }
                xyprintf(14, row - 6, "%s (%s)                      ", obj_type_names[n], obj_sub_names[k]);
                break;
            }
            }
            break;
        default:
            xyprintf(18, row - 7, "UNKNOWN     ");
            xyprintf(14, row - 6, "                               ");
            break;
        }
        xyprintf(1, row - 6, "MODE=%d ", cam->mode);
        text_set_color(-1);
    }
}

/* .bss: the rest of the supervisor block, defined in reverse address order. */
#ifndef PLATFORM_PC /* PC: part of gCameraStateBlock */
CameraTarget target[15];
Camera Cam[6];
f32 posbuf[9][3];
f32 lenbuf[7];
f32 SuperWpos[3];
#endif
