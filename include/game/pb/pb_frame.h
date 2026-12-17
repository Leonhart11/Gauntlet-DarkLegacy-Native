#ifndef GAME_PB_PB_FRAME_H
#define GAME_PB_PB_FRAME_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern u32 pb_global_geom;
extern u8 pb_colclamp_on;
extern u32 pb_scrn_adjust_y;
extern u32 pb_scrn_adjust_x;
extern s32 pb_scrn_border_y;
extern s32 pb_scrn_border_x;
extern s32 pb_scrn_smode;
extern volatile u32 pb_swap_ok;
extern volatile u32 pb_swapping;
extern char* MB_frame_mode_string_list[8];
extern char* MB_frame_mode_string;
extern s32 pb_gs_omode;
extern s32 pb_screen_width;
extern s32 pb_fb_height;
extern s32 pb_screen_height;
extern struct PBWINDOW** gCurWindowMirror;
/* Not declared here: fdb, pb_frame_debug, pb_frame_unused8 and double_buf,
 * whose types are local to pb_frame.c; no other file uses them. */
extern u32* gCurFrameMirror;

void pbFrameMode(s32 mode, s32 flag);
void pbSetupFrameSize(void);
void pbFrameDebugSet(void);
void pbFrameDebugGrab(void);
void ipbSwapBuffer(s32 which);
void pbSetupFrame(void);
void pbScreenSetAdjust(u32 x, u32 y);
void pbSetVirtualScreenSize(f32 w, f32 h);
s32 MBScreenHeight(void);
s32 MBScreenWidth(void);
void pbResetFrame(void);
void pbInitFrame(void);
void pbResetGeom(void);
void pbInitGeom(void);

#ifdef __cplusplus
}
#endif

#endif
