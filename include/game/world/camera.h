#ifndef GAME_WORLD_CAMERA_H
#define GAME_WORLD_CAMERA_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Camera -- game camera / view descriptor.
 *
 * Source of field names + offsets: shell3D.pdb "struct CAMERA" (Id=2249,
 * Size=0x18c), see research/xbox_symbols/misc.h.  The GameCube (GUNE5D) port
 * kept the layout byte-identical: the global camera array
 *
 *     CAMERA gCameras[6];   // @0x8023F8D0, stride 0x18C (already named)
 *
 * has a 0x18C element stride, matching the Xbox struct size exactly.
 *
 * GC offsets verified against camera.c (CAMERA.OBJ) target disassembly:
 *   get_actual_screen_pos: mulli r_,r_,396 (0x18C stride) + cam+4 -> mat
 *   field loads/stores on &gCameras[i]:
 *     0x04 mat   0x64 wpos  0xA4 pyr  0xC4 radius  0xC8 trans_mode
 *     0xD0 mode  0xE0 num1  0xE4 num2 0xE8 num3    0xEC c_mode
 *     0xF4 camobj (struct OBJGRP*)  0xF8 a_mode  0x100 pn 0x118 attnobj (OBJGRP*)
 *     0x12C attn 0x14C delta 0x16C attn_dest_no_offset
 *   Every offset < 0x18C matches the Xbox layout; no GC deltas found.
 *
 * The struct is naturally 4-byte packed to exactly 0x18C -- no padding needed.
 */

struct OBJGRP; /* forward decl -- game object group (defined elsewhere) */

/* Camera control mode (shell3D.pdb enum CAM_MODE). */
typedef enum CAM_MODE {
    CAM_OFF     = 0,
    CAM_FREE    = 1,
    CAM_LOCK    = 2,
    CAM_GAME    = 3,
    CAM_OBJEYE  = 4,
    CAM_VECDIST = 5,
    CAM_POINT   = 6,
    CAM_DRAGON  = 7,
    CAM_CHIMERA = 8,
    CAM_DJINN   = 9,
    CAM_DRIDER  = 10,
    CAM_DEMON   = 11,
    CAM_BOSS    = 12
} CAM_MODE;

/* Attention / look-at target mode (shell3D.pdb enum ATN_MODE). */
typedef enum ATN_MODE {
    ATN_FREE      = 0,
    ATN_LOCK      = 1,
    ATN_TARGET    = 2,
    ATN_OBJECT    = 3,
    ATN_POINT     = 4,
    ATN_PLAYER    = 5,
    ATN_ENEMY     = 6,
    ATN_ITEM      = 7,
    ATN_MILESTONE = 8,
    ATN_LOOKOUT   = 9,
    ATN_CAMERA    = 10
} ATN_MODE;

typedef struct Camera {
    /* 0x000 */ s32              state;         /* shell3D: enum state (INACTIVE/ACTIVE/...) */
    /* 0x004 */ f32              mat[4][4];     /* camera transform matrix */
    /* 0x044 */ f32              limit_pos[4];
    /* 0x054 */ f32              limit_vel[4];
    /* 0x064 */ f32              wpos[4];       /* world position */
    /* 0x074 */ f32              old_wpos[4];
    /* 0x084 */ f32              vel[4];        /* linear velocity */
    /* 0x094 */ f32              avel[4];       /* angular velocity */
    /* 0x0A4 */ f32              pyr[4];        /* pitch/yaw/roll */
    /* 0x0B4 */ f32              pyr_delta[4];
    /* 0x0C4 */ f32              radius;
    /* 0x0C8 */ s32              trans_mode;
    /* 0x0CC */ s32              timer;
    /* 0x0D0 */ s32              mode;
    /* 0x0D4 */ s32              flags;
    /* 0x0D8 */ s32              unvib;
    /* 0x0DC */ f32              value;
    /* 0x0E0 */ f32              num1;
    /* 0x0E4 */ f32              num2;
    /* 0x0E8 */ f32              num3;
    /* 0x0EC */ CAM_MODE         c_mode;        /* current camera mode */
    /* 0x0F0 */ CAM_MODE         pc_mode;       /* previous camera mode */
    /* 0x0F4 */ struct OBJGRP*   camobj;
    /* 0x0F8 */ ATN_MODE         a_mode;        /* current attention mode */
    /* 0x0FC */ ATN_MODE         pa_mode;       /* previous attention mode */
    /* 0x100 */ s32              pn;            /* player index */
    /* 0x104 */ s32              en;            /* enemy index */
    /* 0x108 */ s32              gn;
    /* 0x10C */ s32              mn;
    /* 0x110 */ s32              ln;
    /* 0x114 */ s32              cn;
    /* 0x118 */ struct OBJGRP*   attnobj;
    /* 0x11C */ f32              offset[4];
    /* 0x12C */ f32              attn[4];       /* current attention point */
    /* 0x13C */ f32              old_attn[4];
    /* 0x14C */ f32              delta[4];
    /* 0x15C */ f32              attn_dest[4];
    /* 0x16C */ f32              attn_dest_no_offset[4];
    /* 0x17C */ f32              cam_dest[4];
} Camera; /* sizeof == 0x18C */

/* The engine's camera array: 6 views, @0x8023F8D0 (GC). */
extern Camera gCameras[6];

extern f32 gCameraTargetDepths[7];
extern s32 camera_change_enabled;
extern s32 lbl_80344550;
extern s32 gCameraTargetPositionCount;
extern s32 gCameraTargetMode;
extern s32 gNumTransmitters;
extern s32 gCameraTargetCount;
extern s32 cur_cam_idx;
extern s32 cam_dir;
extern f32 supervisor_yaw;
extern f32 supervisor_pitch;
extern f32 cam_min_rad;
extern f32 cam_max_rad;
extern f32 cam_min_pitch;
extern s32 cam_screen_min_x;
extern s32 cam_screen_max_x;
extern s32 cam_screen_max_y;
extern s32 cam_screen_min_y;
extern s32 closest_trans1;
extern s32 closest_trans2;
extern s32 lock_transmitter;
extern f32 trans_ratio;
extern s32 camreset_mode;
extern s32 need_camreset;
extern s32 camreset_timer;
extern s32 lock_zoom_in;
extern s32 cam_start_event;
extern s32 cam_start_event_step;
extern f32 cam_spd;
extern s32 ignore_cam_limit;
extern s32 boss_target_added;
extern s32 SupervisorMode;
extern f32 HorzOffset;
extern f32 VertOffset;
extern s32 SupervisorTimer;
extern s32 supervisor_trans1;
extern s32 supervisor_trans2;
extern f32 gCameraWindowScaleX;
extern f32 gCameraWindowScaleY;
extern s32 WindowFudge;
extern s32 WindowBottom;
extern s32 WindowTop;
extern s32 WindowRight;
extern s32 WindowLeft;
extern s32 WindowBottomLim;
extern s32 WindowTopLim;
extern s32 WindowRightLim;
extern s32 WindowLeftLim;
extern s32 disp_find_exit;
extern s32 retarget_timer;
extern s32 stage_info_timer;
extern f32 shake_rad;
extern s32 shake_delay;
extern s32 shake_count;
extern s32 shake_priority;
extern s32 shaking;
extern s32 shake_type;
extern s32 lbl_80344474;
extern s32 trans_lock_timer;
extern s32 prev_transmitter;
extern f32 ld_max;
extern f32 trans_speed;
extern f32 ts_old;
extern f32 att_blend_ratio;
extern f32 att_unit_dp_old;
extern f32 att_unit_dy_old;
extern f32 att_unit_dp;
extern f32 att_unit_dy;
extern f32 ady;
extern f32 adp;
extern f32 att_move_yaw;
extern f32 att_move_pitch;
extern f32 att_move_yaw_vel;
extern f32 att_move_pitch_vel;
extern f32 att_face_yaw;
extern f32 att_face_pitch;
extern f32 att_face_yaw_vel;
extern f32 att_face_pitch_vel;
extern s32 attract_timer;
extern s32 attract_cam_mode;
extern s32 camhit_edge;
extern s32 camhit_edge_skip;
extern f32 stage_scale;
extern void* stageinst_blit;
extern f32 game_cam_pitch;
extern s32 pitch_dir;
extern s32 rot_dir;
extern s32 zoom_dir;
extern s32 yaw_timer;
extern s32 radius_changed;
extern s32 lbl_803443F0;
extern f32 gCameraTargetPositions[9][3];
extern f32 gRecorderCameraPosition[3];

void get_attn_pos_8002C9A8(s32 arg0, f32 *out);
s32 MoveCam_walk_8002A024(s32 arg0);
void cam_orient_to_80029E8C(s32 arg0);
void AverageCameraTargetPosition_8002A890(f32 *out);
void calc_cam_pyr_8002A97C(s32 arg0, s32 arg1);
void get_cam_wpos_8002ABE0(s32 arg0);
s32 adjust_radius_8002B2D4(s32 arg0);
void init_stage_info(void);
s32 camera_collide_step(s32 camIdx, f32 blendThreshold);
void camera_init_for_gamemode(s32 camIndex);
void camera_run_mode(s32 camIdx);
void camera_mode_follow(s32 camIdx);
void get_screen_pos(s32 arg0, s32 *arg1, s32 *arg2, void *arg3);
void get_actual_screen_pos(s32 arg0, f32 *arg1, f32 *arg2, f32 *arg3);
void LookInDirection(f32 *d, f32 *mtx);
void do_camera(void);
void init_targets(void);
void ChangeWindow(void);
void camera_mode_target(s32 arg0);
void camera_request_change(s32 arg0, s32 arg1);
void DoShake(f32 *arg0, f32 *arg1);
void ShakeCamera(s32 arg0, s32 arg1, s32 arg2, s32 arg3, f32 farg0);
void camera_orbit_update(s32 arg0);
void camera_mode_spin(s32 idx);
void camera_mode_orbit(s32 arg0);
f32 camera_lerp_yaw(f32 from, f32 to);
void camera_mode_dest(s32 arg0);
void CameraSupervisor(s32 arg0);
void DiffRate_8002951C(s32 arg0);
s32 init_game_cam(s32 arg0);
void write_stage_info(s32 arg0);
void chg_target_state(s32 arg0);
f32 get_cam_dist(s32 idx);
f32 someone_will_be_off_screen(s32 arg0, f32 *pos);
void del_target(void *arg0);
void add_target(void *arg0);
void recalc_lookat(s32 idx, s32 flag);
f32 get_yaw(f32 *to, f32 *from);
f32 get_pitch(f32 *a, f32 *b);
void InitCamera(s32 resetAll);
void CopyCam(void *s, void *d);
void ProcCamera_8002E548(s32 arg0, s32 arg1);
/* MISSING: StandardCamera_8002B828 camera_approach_yaw camera_debug_supervisor camera_mode_level debug_camera_pos screen_limitation */

#ifdef __cplusplus
}
#endif

#endif
