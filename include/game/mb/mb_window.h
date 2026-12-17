#ifndef GAME_MB_MB_WINDOW_H
#define GAME_MB_MB_WINDOW_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct MBCamNode {
    /* 0x00 */ f32 mat[12];   /* 3x4 camera matrix */
    /* 0x30 */ f32 pos[3];    /* camera position */
} MBCamNode;

typedef struct MBWINDOW {
    /* 0x000 */ f32 wwidth;       /* px per unit of x/z */
    /* 0x004 */ f32 wheight;
    /* 0x008 */ f32 hcenter;      /* px */
    /* 0x00C */ f32 vcenter;
    /* 0x010 */ f32 invunitscale;        /* 1.0f */
    /* 0x014 */ f32 width;
    /* 0x018 */ f32 height;
    /* 0x01C */ f32 hviewang;
    /* 0x020 */ f32 vviewang;
    /* 0x024 */ f32 hvam;       /* tan(hviewang/2) */
    /* 0x028 */ f32 vvam;
    /* 0x02C */ f32 rhvam;       /* 1/tan */
    /* 0x030 */ f32 rvvam;
    /* 0x034 */ f32 hcos;       /* cos(hviewang/2) */
    /* 0x038 */ f32 vcos;
    /* 0x03C */ f32 left;          /* clip rect: screen rect widened by SetRegion's e */
    /* 0x040 */ f32 right;
    /* 0x044 */ f32 top;
    /* 0x048 */ f32 bot;
    /* 0x04C */ f32 sleft;         /* screen rect */
    /* 0x050 */ f32 sright;
    /* 0x054 */ f32 stop;
    /* 0x058 */ f32 sbot;
    /* 0x05C */ f32 frontclip;        /* 1.0f */
    /* 0x060 */ f32 backclip;         /* 16776960.0f */
    /* 0x064 */ MBCamNode worldcammat; /* Xbox: f32 worldcammat[16] */
    /* 0x0A0 */ u8 unkA0[4];        /* worldcammat[15]; MBCameraUpdate writes 1.0f */
    /* 0x0A4 */ f32 invcammat[16];  /* inverse camera, MBCameraUpdate */
    /* 0x0E4 */ f32 cammat[16];     /* identity (MBWindowInit, MBCameraUpdate) */
    /* 0x124 */ u8 startobj[0x128 - 0x124];
    /* 0x128 */ s32 zmod;
    /* 0x12C */ f32 zmodfactor;       /* 32.0f */
    /* 0x130 */ u8 grDepthBufferFunc[4];
    /* 0x134 */ f32 lightmultiplier;       /* 1.0f */
    /* 0x138 */ f32 lodbias;       /* -0.5f */
    /* 0x13C */ s32 widx;        /* window index */
    /* 0x140 */ s32 active;
    /* 0x144 */ f32 xscale;   /* cot(hviewang / 2) */
    /* 0x148 */ f32 yscale;
    /* 0x14C */ f32 zscale;       /* 1.0f */
    /* 0x150 */ u8 pmat[0x190 - 0x150];
    /* 0x190 */ f32 vp_xoffset;        /* 0.5*width */
    /* 0x194 */ f32 vp_yoffset;       /* 0.5*height (+sbot in SetAng) */
    /* 0x198 */ f32 vp_zoffset;       /* 0.0f */
    /* 0x19C */ f32 vp_xscale;       /* 0.5*width */
    /* 0x1A0 */ f32 vp_yscale;        /* 0.5*height */
    /* 0x1A4 */ f32 vp_zscale;       /* = invunitscale */
} MBWINDOW;

extern MBWINDOW* MboxWinPtr;
extern MBWINDOW MboxWindow[4];
extern f32 mbWindowAspect;

MBWINDOW* MBWindowInit(f32 hang, f32 vang);
void MBWindowSetAng(f32 hang, f32 vang);
void MBWindowTo3D(s16* screen, MBCamNode* mat, f32* point, f32 zdist);
void MBWindowProject(f32* point, MBCamNode* mat, f32* body, s16* screen);
void MBWindowZoom(f32 zoom);
void MBWindowSetRegion(f32 left, f32 right, f32 top, f32 bottom, f32 fudge);
void MBInitWindows(void);

#ifdef __cplusplus
}
#endif

#endif
