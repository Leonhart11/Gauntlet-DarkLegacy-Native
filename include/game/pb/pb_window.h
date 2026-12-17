#ifndef GAME_PB_PB_WINDOW_H
#define GAME_PB_PB_WINDOW_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* pb window / camera / projection state (Xbox pb_window.obj).
 *
 * PBWINDOW matches the Xbox struct PBWINDOW (misc.h, size 0x3C0) field for
 * field, names included. The one difference is the 8 bytes at 0x10: Xbox has
 * `struct sceGsScissor scissor` (a PS2 GS register); here it is four 16-bit
 * FIX115 halfwords that pbProjCalc fills one by one (lhz/rlwimi/sth at
 * 0x10/0x12/0x14/0x16).
 */

/* One 16-bit scissor coordinate: the per-coordinate half of Xbox ps2.h sceGsScissor
 * (SCAX0:11 then pad11:5), an integer pixel and 5 pad bits, not 11.5 fixed point.
 * MWCC allocates bitfields from the MSB, so `i` is the high 11 bits: pbProjCalc
 * inserts the integer with rlwimi ...,5,16,26. Nothing reads the scissor on GC. */
typedef struct FIX115 {
    u16 i : 11;
    u16 pad : 5;
} FIX115; /* 0x2 */

typedef struct PBWINDOW {
    /* 0x000 */ u16 flags;
    /* 0x002 */ u8 cam_dirty;
    /* 0x003 */ u8 proj_dirty;
    /* 0x004 */ u32 pad;
    /* 0x008 */ f32 clip_width;
    /* 0x00C */ f32 clip_height;
    /* 0x010 */ FIX115 scissor[4]; /* Xbox: sceGsScissor (0x8) */
    /* 0x018 */ f32 cam_pos[4];
    /* 0x028 */ f32 cam_look[4];
    /* 0x038 */ f32 cam_up[4];
    /* 0x048 */ f32 cam_pitch;
    /* 0x04C */ f32 cam_yaw;
    /* 0x050 */ f32 view_angle_horiz;
    /* 0x054 */ f32 aspect;
    /* 0x058 */ f32 near_z;
    /* 0x05C */ f32 far_z;
    /* 0x060 */ f32 hva_sin_x;
    /* 0x064 */ f32 hva_cos_x;
    /* 0x068 */ f32 hva_sin_y;
    /* 0x06C */ f32 hva_cos_y;
    /* 0x070 */ f32 left;
    /* 0x074 */ f32 right;
    /* 0x078 */ f32 top;
    /* 0x07C */ f32 bottom;
    /* 0x080 */ f32 projection[4][4];
    /* 0x0C0 */ f32 viewport[4][4];
    /* 0x100 */ f32 view_screen[4][4];
    /* 0x140 */ f32 clipport[4][4];
    /* 0x180 */ f32 view_clip[4][4];
    /* 0x1C0 */ f32 clip_screen[4][4];
    /* 0x200 */ f32 camera[4][4];
    /* 0x240 */ f32 icamera[4][4];
    /* 0x280 */ f32 world_npc[4][4];
    /* 0x2C0 */ f32 world_screen[4][4];
    /* 0x300 */ f32 world_clip[4][4];
    /* 0x340 */ f32 npc2clip[4];
    /* 0x350 */ f32 clip2npc[4];
    /* 0x360 */ f32 npc2screen[2][4];
    /* 0x380 */ f32 clip2screen[2][4];
    /* 0x3A0 */ f32 screen2clip[2][4];
} PBWINDOW; /* 0x3C0 */

/* Window list held by PBGLOBAL::window_p (pb_global_window, 0x802C9B78). */
typedef struct PBGLOBAL_WINDOW { /* Xbox name */
    /* 0x0 */ PBWINDOW* list;
    /* 0x4 */ s32 count;
    /* 0x8 */ s32 current_vu0_code;
    /* 0xC */ s32 current_vu1_code;
} PBGLOBAL_WINDOW; /* 0x10 */

/* View of the .bss from window_list (0x802C93F8) to the end of gPerspProjMtx
 * (0x802C9C08): the window, five packet objects (pb_scrn/pb_gard_clip_mtx_ref,
 * pb_scrn/pb_gard_clip_mtx_pkt, vinit_static), then the matrices that follow
 * in address order. The packets are PS2 DMA/VIF-tagged data that pbWinSetup
 * builds. */
typedef struct PBWINSTATIC {
    /* 0x000 */ PBWINDOW win;
    /* 0x3C0 */ u32 hdr0[4];         /* 0x802C97B8 pb_scrn_clip_mtx_ref: DMA ref tag -> quad0 */
    /* 0x3D0 */ u32 hdr1[4];         /* 0x802C97C8 pb_gard_clip_mtx_ref: DMA ref tag -> quad1 */
    /* 0x3E0 */ u32 quad0[40];       /* 0x802C97D8 pb_scrn_clip_mtx_pkt: MTXPACKET (0xA0), setupMatrices p1 */
    /* 0x480 */ u32 quad1[40];       /* 0x802C9878 pb_gard_clip_mtx_pkt: MTXPACKET (0xA0), setupMatrices p2 */
    /* 0x520 */ u32 pkt[0x78];       /* 0x802C9918 vinit_static: pbWinSetup's packet unless pb_use_dma_scheduler_obj_safe */
    /* 0x700 */ f32 lightInv[4][4];  /* 0x802C9AF8 gLightColorMtx */
    /* 0x740 */ f32 lightRows[4][4]; /* 0x802C9B38 gLightDirMtx */
    /* 0x780 */ PBGLOBAL_WINDOW list;      /* 0x802C9B78 pb_global_window */
    /* 0x790 */ f32 camera[4][4];    /* 0x802C9B88 gCameraMtx */
    /* 0x7D0 */ f32 projD3D[4][4];   /* 0x802C9BC8 gPerspProjMtx (GXSetProjection) */
} PBWINSTATIC;

/* Window debug switches (wdb, reached through pb_window_debug). */
typedef struct PBWINDEBUG {
    s32 enable;     /* 0x00 */
    s32 no_view_cull;    /* 0x04 */
    s32 scissor_fullscreen;  /* 0x08 */
    f32 win_scrn_scale;     /* 0x0C */
    f32 clip_scrn_scale; /* 0x10 */
    u32 win_box_color;   /* 0x14 */
    u32 clip_box_color;  /* 0x18 */
    s32 enable_clip_box; /* 0x1C */
    f32 x_scale;    /* 0x20 */
    f32 y_scale;    /* 0x24 */
    f32 x_offset;   /* 0x28 */
    f32 y_offset;   /* 0x2C */
} PBWINDEBUG;

extern f32 blacklight[8];
extern f32 unit_vec4[4];
extern PBWINDEBUG wdb;
extern PBWINDEBUG* pb_window_debug;
extern f32 gVpScaleY;
extern int cnt;
extern int pb_print_cam_ang;
extern f32 gPerspProjMtx[4][4];
extern f32 gCameraMtx[4][4];
extern PBGLOBAL_WINDOW pb_global_window;
extern f32 gLightDirMtx[4][4];
extern f32 gLightColorMtx[4][4];
extern PBWINDOW window_list[1];

void pbResetUtils(void);
void pbInitUtils(void);
void pbUpdateMatricies(void);
void pbProjCalc(void);
void pbWinSetup(void);
void pbCameraUpdate(u32 *pkt);
void pbCameraCalc(void);
void pbInitCamera(f32* pos, f32* look);
void MBWindowClip(f32 clip_width, f32 clip_height, f32 near_z, f32 far_z);
void MBWindowProjection(f32 view_angle_horiz, f32 aspect);
void MBWindowViewport(f32 left, f32 right, f32 top, f32 bottom);
void MBSetCurrentWindow(void);
void pbInitWindow(void);

#ifdef __cplusplus
}
#endif

#endif
