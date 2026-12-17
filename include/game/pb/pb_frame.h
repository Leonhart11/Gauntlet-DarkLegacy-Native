#ifndef GAME_PB_PB_FRAME_H
#define GAME_PB_PB_FRAME_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* PS2 GS register layouts: Xbox ps2.h tGS_PMODE, tGS_DISPFB1, tGS_DISPLAY1,
 * and the FBP/ZBP fields of sceGsFrame/sceGsZbuf. Fields are declared in the
 * Xbox order; MWCC allocates them from the most significant bit. */
typedef struct PbGSFrame { u32 FBP : 9; u32 p0 : 23; u32 p1; } PbGSFrame;
typedef struct PbGSZbuf { u32 ZBP : 9; u32 p0 : 23; u32 p1; } PbGSZbuf;
typedef struct PbGSPmode {
    u32 EN1 : 1;
    u32 EN2 : 1;
    u32 CRTMD : 3;
    u32 MMOD : 1;
    u32 AMOD : 1;
    u32 SLBG : 1;
    u32 ALP : 8;
    u32 p0 : 16;
    u32 p1;
} PbGSPmode;
typedef struct PbGSDispfb {
    u32 FBP : 9;
    u32 FBW : 6;
    u32 PSM : 5;
    u32 p0 : 12;
    u32 DBX : 11;
    u32 DBY : 11;
    u32 p1 : 10;
} PbGSDispfb;
typedef struct PbGSDisplay {
    u32 DX : 12;
    u32 DY : 11;
    u32 MAGH : 4;
    u32 MAGV : 2;
    u32 p0 : 3;
    u32 DW : 12;
    u32 DH : 11;
    u32 p1 : 9;
} PbGSDisplay;

typedef struct P8 { u32 a; u32 b; } P8;
typedef union PBGSReg {
    u64 d;
    P8 words;
    u32 w[2];
    u16 h[4];
    u8 b[8];
    f64 f; /* o__pmode[1] = o__pmode[0] copies through f (lfd/stfd); .d changes the code */
    PbGSFrame frame;
    PbGSZbuf zbuf;
    PbGSPmode pmode;
    PbGSDispfb dispfb;
    PbGSDisplay display;
} PBGSReg;
/* Xbox struct PBFRAMEBUF (0x200), field for field: a DMA tag, a GIF tag, an
 * A+D register list (each [2] entry is {data, GS register address}, e.g.
 * c1_frame[1] = 76 = FRAME_1), then the privileged-register values
 * (o__pmode .. o2_display) that ipbSwapBuffer copies to the GS. */
typedef struct PBFRAMEBUF {
    PBGSReg dma_tag;
    PBGSReg pad;
    PBGSReg gif_tag[2];
    PBGSReg c1_frame[2];
    PBGSReg c1_zbuf[2];
    PBGSReg c1_xyoffset[2];
    PBGSReg c1_scissor[2];
    PBGSReg c1_fba[2];
    PBGSReg c2_frame[2];
    PBGSReg c2_zbuf[2];
    PBGSReg c2_xyoffset[2];
    PBGSReg c2_scissor[2];
    PBGSReg c2_fba[2];
    PBGSReg prmodecont[2];
    PBGSReg colclamp[2];
    PBGSReg dthe[2];
    PBGSReg dimx[2];
    PBGSReg scanmsk[2];
    PBGSReg fogcol[2];
    PBGSReg pabe[2];
    PBGSReg texa[2];
    PBGSReg clr_test[2];
    PBGSReg clr_prim[2];
    PBGSReg clr_rgbaq[2];
    PBGSReg clr_xyz2a[2];
    PBGSReg clr_xyz2b[2];
    PBGSReg c1_test[2];
    PBGSReg c2_test[2];
    PBGSReg end_packet[2];
    PBGSReg o__pmode[2];
    PBGSReg o__smode2;
    PBGSReg o__bgcolor;
    PBGSReg o1_dispfb;
    PBGSReg o1_display;
    PBGSReg o2_dispfb;
    PBGSReg o2_display;
} PBFRAMEBUF;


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
/* Not declared here: fdb, pb_frame_debug, pb_frame_unused8 and double_buf;
 * no other file uses them. */
extern u32* gCurFrameMirror;

void pbFrameMode(s32 mode, s32 doreset);
void pbSetupFrameSize(void);
void pbFrameDebugSet(void);
void pbFrameDebugGrab(void);
void ipbSwapBuffer(s32 new_buf);
void pbSetupFrame(void);
void pbScreenSetAdjust(u32 dx, u32 dy);
void pbSetVirtualScreenSize(f32 virtual_width, f32 virtual_height);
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
