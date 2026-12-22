#ifndef CODE_GAME_CAMERA_H
#define CODE_GAME_CAMERA_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Camera: names, offsets and size (0x18C) are Xbox shell3D.pdb "struct
 * CAMERA" (research/xbox_symbols/misc.h). Cam (.bss 0x8023F8D0,
 * size 0x948 = 6 * 0x18C) has the same stride on GameCube.
 */

struct OBJGRP; /* game/objgrp.h */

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
    /* 0x000 */ s32              state;         /* Xbox: enum state (INACTIVE/ACTIVE/...) */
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

/* 6 cameras, .bss 0x8023F8D0. */
extern Camera Cam[6];

extern f32 lenbuf[7];
extern s32 LockCamEnable;
extern s32 limit_counter;
extern s32 posbuf_idx;
extern s32 last_posbuf_reset;
extern s32 found_transmitter;
extern s32 num_targets;
extern s32 cam_no;
extern s32 yaw_mode;
extern f32 yaw_dest;
extern f32 dest_pitch;
extern f32 min_radius;
extern f32 max_radius;
extern f32 min_pitch;
extern s32 LLIM;
extern s32 RLIM;
extern s32 ULIM;
extern s32 DLIM;
extern s32 transmitter1;
extern s32 transmitter2;
extern s32 current_transmitter;
extern f32 current_ratio;
extern s32 LockCamReq;
extern s32 lock_this_time;
extern s32 LockCamTimer;
extern s32 PreCamOK;
extern s32 event_num;
extern s32 event_mode;
extern f32 ScreenUsageRatio;
extern s32 TargetOffScreen;
extern s32 BossCamMode;
extern s32 SupervisorMode;
extern f32 HorzOffset;
extern f32 VertOffset;
extern s32 SupervisorTimer;
extern s32 SuperTrans1;
extern s32 SuperTrans2;
extern f32 WindowScaleH;
extern f32 WindowScaleV;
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
extern s32 need_camreset;
extern s32 stage_info_timer;
extern f32 shake_rad;
extern s32 shake_count;
extern s32 shake_delay;
extern s32 shake_priority;
extern s32 shaking;
extern s32 shake_type;
extern s32 lock_zoom_in;
extern s32 lock_transmitter;
extern s32 prev_transmitter;
extern f32 ld_max;
extern f32 trans_speed;
extern f32 ts_old;
extern f32 gravity;
extern f32 att_unit_dp_old;
extern f32 att_unit_dy_old;
extern f32 att_unit_dp;
extern f32 att_unit_dy;
extern f32 ady;
extern f32 adp;
extern f32 att_face_yaw;
extern f32 att_face_pitch;
extern f32 att_face_yaw_vel;
extern f32 att_face_pitch_vel;
extern f32 att_move_yaw;
extern f32 att_move_pitch;
extern f32 att_move_yaw_vel;
extern f32 att_move_pitch_vel;
extern s32 attract_timer;
extern s32 attract_cam_mode;
extern s32 camhit_edge;
extern s32 ignore_cam_limit;
extern f32 stage_scale;
extern void* stageinst_blit;
extern f32 default_pitch;
extern s32 pitch_dir;
extern s32 rot_dir;
extern s32 zoom_dir;
extern s32 yaw_timer;
extern s32 radius_changed;
extern s32 camedit_style;
extern f32 posbuf[9][3];
extern f32 SuperWpos[3];

void get_attn_pos(s32 num, f32 *pos);
s32 MoveCam_event(s32 num);
void MoveCam_satellite(s32 num);
void adjust_position(f32 *pos);
void get_rotation_for_multiplayer(s32 num, s32 directly);
void get_cam_wpos(s32 num);
s32 adjust_radius(s32 num);
void init_stage_info(void);
s32 receive_yaw(s32 num, f32 div_point);
void change_camera_mode(s32 num);
void move_camera(s32 num);
void StandardCamera(s32 num);
void get_screen_text_pos(s32 num, s32 *XXX, s32 *YYY, void *attnpos);
void get_screen_pos(s32 num, f32 *XXX, f32 *YYY, f32 *attnpos);
void LookInDirection(f32 *lookdir, f32 *mat);
void do_camera(void);
void init_targets(void);
void ChangeWindow(void);
void FirstPersonCamera(s32 num);
void LockCamera(s32 frames, s32 val);
void DoShake(f32 *wpos, f32 *attn);
void ShakeCamera(s32 type, s32 delay, s32 time, s32 pri, f32 val);
void rotate_camera(s32 num);
void MoveCam_worldsel(s32 num);
void MoveCam_walk(s32 num);
f32 cam_turn(f32 cury, f32 desty);
void MoveCam_flyby_mode(s32 num);
void att_receive_yaw(s32 num);
void att_rotate_camera(s32 num);
s32 MoveCam_startstage(s32 num);
void write_stage_info(s32 timer);
void CameraNewPos(s32 tag);
f32 get_cam_dist(s32 num);
f32 DiffRate(s32 num, f32 *wpos);
void del_target(void *gp);
void add_target(void *gp);
void recalc_lookat(s32 num, s32 directly);
f32 get_yaw(f32 *to, f32 *from);
f32 get_pitch(f32 *to, f32 *from);
void InitCamera(s32 lock);
void CopyCam(void *c1, void *c2);
void ProcCamera(s32 num, s32 supervisor_on);
void init_game_cam(s32 skip_initview);
s32 screen_limitation(s32 i, f32 *trans);

#ifdef PLATFORM_PC
/* PC: camera.c reaches these through one block (CameraStateView), so they live
 * at fixed offsets in gCameraStateBlock instead of as separate globals. */
extern u8 gCameraStateBlock[];
#define SuperWpos (*(f32(*)[3])(gCameraStateBlock + 0x034))
#define lenbuf (*(f32(*)[7])(gCameraStateBlock + 0x040))
#define posbuf (*(f32(*)[9][3])(gCameraStateBlock + 0x05C))
#define Cam (*(Camera(*)[6])(gCameraStateBlock + 0x0C8))
#endif

#ifdef __cplusplus
}
#endif

#endif
