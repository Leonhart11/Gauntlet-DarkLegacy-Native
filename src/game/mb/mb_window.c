/* game/mb/mb_window.c: 0x800BB804-0x800BC2EC. From sabishii-bit's Gauntlet decomp (game/mb/mb_window.c), names mapped to this project's symbols. */
/*
 * mb_window.c - MB viewport/window layer (mb_window.obj).
 *
 * The MB window: a 4-entry window array (gMBWindows, stride 0x1A8) with a
 * current-window pointer (gMBCurWindow, this TU's .sbss). Angles are radians;
 * MBWindowSetAng builds the tan/cotan/cos projection params, MBWindowZoom
 * derives (ang, hang) from a vertical FOV + aspect, MBWindowProject /
 * MBWindowTo3D map 3D<->screen through an ml_fmath matrix transform.
 * MBWindowInit is the full view setup (sizes from gWinGlobals' display info,
 * default 640x448) shared by MBInitWindows.
 *
 * Range 0x800BB804..0x800BC2EC (7 fns). PDB roster (mb_window.obj):
 * MBWindowSetAng/SetHang/Init/Zoom/Project/To3D/SetRegion. GC keeps 6 publics
 * + MBWindowInit (setup helper; SetHang not emitted on GC).
 * cflags_demo, C++ exceptions on.
 */

#include "types.h"
#include "game/ml_fmath.h"

typedef struct MBCamNode {
    /* 0x00 */ f32 mat[12];   /* 3x4 camera matrix */
    /* 0x30 */ f32 pos[3];    /* camera position */
} MBCamNode;

typedef struct MBWINDOW {
    /* 0x000 */ f32 wwidth;       /* px per eye-unit */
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
    /* 0x03C */ f32 left;          /* clip rect (screen rect padded by the guard band) */
    /* 0x040 */ f32 right;
    /* 0x044 */ f32 top;
    /* 0x048 */ f32 bot;
    /* 0x04C */ f32 sleft;         /* screen rect */
    /* 0x050 */ f32 sright;
    /* 0x054 */ f32 stop;
    /* 0x058 */ f32 sbot;
    /* 0x05C */ f32 frontclip;        /* 1.0f */
    /* 0x060 */ f32 backclip;         /* 16776960.0f */
    /* 0x064 */ MBCamNode worldcammat; /* camera node (Xbox: f32 worldcammat[16]) */
    /* 0x0A0 */ u8 unkA0[0xE4 - 0xA0]; /* worldcammat tail + invcammat (0xA4) */
    /* 0x0E4 */ f32 cammat[16];     /* 4x4, CopyMat4'd from gIdentityMatrix */
    /* 0x124 */ u8 startobj[0x128 - 0x124];
    /* 0x128 */ s32 zmod;
    /* 0x12C */ f32 zmodfactor;       /* 32.0f */
    /* 0x130 */ u8 grDepthBufferFunc[4];
    /* 0x134 */ f32 lightmultiplier;       /* 1.0f */
    /* 0x138 */ f32 lodbias;       /* -0.5f */
    /* 0x13C */ s32 widx;        /* window index */
    /* 0x140 */ s32 active;
    /* 0x144 */ f32 xscale;   /* cos/sin of hviewang*0.5f */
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

typedef struct PBGLOBAL_FRAME {
    u8 _pad[32];
    /* 0x20 */ s32 width;
    /* 0x24 */ s32 height;
} PBGLOBAL_FRAME;

typedef struct PBGLOBAL {
    u8 _pad[16];
    /* 0x10 */ PBGLOBAL_FRAME* frame_p;
} PBGLOBAL;

extern f32 sin(f32);        /* PS2-port math shim: float trig */
extern f32 cos(f32);
extern double tan(double);
extern double __atan(double);

extern void MBCameraUpdate(f32* position, f32* matrix);    /* mb_camera.c */
extern void MBWindowProjection(f32 angle, f32 aspect);     /* pb_window.c */
extern void MBWindowViewport(f32 x, f32 w, f32 h, f32 y);  /* pb_window.c */

extern PBGLOBAL* gWinGlobals;

MBWINDOW* gMBCurWindow;                 /* current window (this TU's .sbss) */
MBWINDOW gMBWindows[4];               /* window array (.bss) */
extern s32 mb_blit_page[4];             /* dirty flags; [2]/[3] cleared here */
extern s32 pb_screen_width;                /* default screen w (640) */
extern s32 pb_screen_height;                /* default screen h (448) */
f32 mbWindowAspect = 1.0f;                /* projection aspect (.sdata) */
extern f32 gZeroVector[];              /* default camera position */
extern f32 gIdentityMatrix[];              /* identity matrix */

MBWINDOW* MBWindowInit(f32 ang, f32 hang);
void MBWindowSetAng(f32 ang, f32 hang);

/* 0x800BB804 - screen (s16 x,y) + depth -> 3D world point */
void MBWindowTo3D(s16* scr, MBCamNode* node, f32* out, f32 depth) {
    f32 tmp[3];
    f32 in[3];
    MBWINDOW* w = gMBCurWindow;

    if (node == 0) {
        node = &w->worldcammat;
    }
    in[0] = (((f32)scr[0] - w->hcenter) * depth) / w->wwidth;
    in[1] = (((f32)scr[1] - w->vcenter) * depth) / w->wheight;
    in[2] = depth;
    WorldVector(in, tmp, node->mat);
    out[0] = tmp[0] + node->pos[0];
    out[1] = tmp[1] + node->pos[1];
    out[2] = tmp[2] + node->pos[2];
}

/* 0x800BB8E8 - 3D world point -> screen (s16 x,y), optional eye-space out */
/* needs opt_propagation off: without it MBWindowProject copies sx to f0 (extra fmr) before clamping it and creates one more temporary, shifting later @N labels ; no pragma-free source found */
#pragma opt_propagation off
void MBWindowProject(f32* pt, MBCamNode* node, f32* outEye, s16* outScr) {
    f32 rel[3];
    u8 unusedd[8];
    f32 eye[3];
    MBWINDOW* w = gMBCurWindow;
    f32 persp;
    f32 sx;
    f32 sy;

    rel[0] = pt[0] - node->pos[0];
    rel[1] = pt[1] - node->pos[1];
    rel[2] = pt[2] - node->pos[2];
    BodyVector(rel, eye, node->mat);

    if (eye[2] < 3.0) {
        eye[2] = 3.0f;
    }
    persp = 1.0 / eye[2];
    sx = w->wwidth * (eye[0] * persp) + w->hcenter;
    sy = w->wheight * (eye[1] * persp) + w->vcenter;

    outScr[0] = (s16)(sx < -32767.0 ? -32767.0 :
                      sx > 32767.0 ? 32767.0 : sx);
    outScr[1] = (s16)(sy < -32767.0 ? -32767.0 :
                      sy > 32767.0 ? 32767.0 : sy);

    if (outEye != 0) {
        outEye[0] = eye[0];
        outEye[1] = eye[1];
        outEye[2] = eye[2];
    }
}
#pragma opt_propagation reset

/* Seed MWCC's private literal pool in the order used by the retail object. */
static double mbWindowHalf(void) {
    return 0.5;
}

static f32 mbWindowOne(void) {
    return 1.0f;
}

/* 0x800BBA34 - full view setup: sizes from the display info, rects, angles,
 * clip planes, identity transform. Returns the current window. */
MBWINDOW* MBWindowInit(f32 ang, f32 hang) {
    MBWINDOW* w = gMBCurWindow;
    s32 wpx;
    s32 hpx;
    u8 unused[16];

    wpx = gWinGlobals->frame_p->width;
    hpx = gWinGlobals->frame_p->height;
    if (wpx == 0 || hpx == 0) {
        wpx = pb_screen_width;
        hpx = pb_screen_height;
    }
    w->width = (f32)wpx;
    w->height = (f32)hpx;
    w->vp_xoffset = 0.5 * w->width;
    w->vp_yoffset = 0.5 * w->height;
    w->vp_zoffset = 0.0f;
    w->left = 0.0f;
    w->sleft = 0.0f;
    w->sright = w->right = (f32)wpx;
    w->stop = w->top = (f32)hpx;
    w->bot = 0.0f;
    w->sbot = 0.0f;
    MBWindowSetAng(ang, hang);
    w->frontclip = 1.0f;
    w->backclip = 16776960.0f;
    w->zmod = 0;
    w->zmodfactor = 32.0f;
    w->invunitscale = 1.0f;
    w->lightmultiplier = 1.0f;
    w->lodbias = -0.5f;
    CopyMat4(gIdentityMatrix, w->cammat);
    return w;
}

/* 0x800BBB70 - set zoom: vertical FOV -> (ang, hang) via aspect, then
 * projection. Negative zoom uses the raw display aspect. */
/* fmuls operand-order escape: with both operands opaque params the inliner
 * preserves text order (MWCC canonicalizes visible-const mults const-first). */
static f32 mulf(f32 a, f32 b) {
    return a * b;
}

static double muld(double a, double b) {
    return a * b;
}

/* needs opt_lifetimes off, opt_propagation off: without them MBWindowZoom uses zoom (f31) directly in the then-branch tan argument instead of its copy z (fmr f30,f31 first), and creates 3 more temporaries, shifting later @N labels ; no pragma-free source found */
#pragma opt_lifetimes off
#pragma opt_propagation off
void MBWindowZoom(f32 zoom) {
    PBGLOBAL* g = gWinGlobals;
    MBWINDOW* w = gMBCurWindow;
    f32 z;
    f32 aspect;
    f32 hang;

    aspect = 0.75 * (w->height / (f32)g->frame_p->height);
    if (zoom > 0.0f) {
        z = zoom;
        hang = 2.0 * __atan(aspect * tan(muld(z, 0.5)));
        MBWindowSetAng(z, hang);
    } else {
        z = -zoom;
        hang = 2.0 * __atan(((f32)g->frame_p->height / (f32)g->frame_p->width) * tan(muld(z, 0.5)));
        MBWindowSetAng(z, hang);
    }
    MBWindowProjection(0.31830988614222805 * (180.0 * zoom), mbWindowAspect);
}
#pragma opt_propagation reset
#pragma opt_lifetimes reset

/* 0x800BBCA8 - set view angles (radians): tan/cotan/cos of the half angles,
 * pixel scale/center, half-angle cotans. */
void MBWindowSetAng(f32 ang, f32 hang) {
    MBWINDOW* w = gMBCurWindow;
    f32 half;
    f32 c;
    f32 s;

    mb_blit_page[2] = 0;
    mb_blit_page[3] = 0;

    w->hviewang = ang;
    half = 0.5 * ang;
    c = cos(half);
    w->hvam = sin(half) / c;
    w->rhvam = 1.0 / w->hvam;
    w->hcos = c;

    w->vviewang = hang;
    half = 0.5 * hang;
    c = cos(half);
    w->vvam = sin(half) / c;
    w->rvvam = 1.0 / w->vvam;
    w->vcos = c;

    w->hcenter = 0.5 * w->width + w->sleft;
    w->vcenter = 0.5 * w->height + w->sbot;
    w->wwidth = (0.5 * w->width) * w->rhvam;
    w->wheight = (0.5 * w->height) * w->rvvam;

    half = mulf(ang, 0.5f);
    s = sin(half);
    w->xscale = cos(half) / s;
    half = mulf(hang, 0.5f);
    s = sin(half);
    w->yscale = cos(half) / s;
    w->zscale = 1.0f;

    w->vp_xscale = 0.5 * w->width;
    w->vp_yscale = 0.5 * w->height;
    w->vp_zscale = w->invunitscale;
    w->vp_xoffset = 0.5 * w->width;
    w->vp_yoffset = 0.5 * w->height + w->sbot;
    w->vp_zoffset = 0.0f;
}

/* 0x800BBE88 - set the window region {x0,x1,y1,y0} (-1 = full screen edge,
 * negative = from the far edge), clamp to the display, convert to a GX
 * viewport, and refresh the rects/angles/half sizes. e = border inset. */
void MBWindowSetRegion(f32 x0, f32 x1, f32 y1, f32 y0, f32 e) {
    PBGLOBAL* g = gWinGlobals;
    MBWINDOW* w = gMBCurWindow;
    s32 dw;
    s32 dh;
    f32 a;
    f32 b;
    f32 c;
    f32 d;
    f32 vx;
    u8 unused[16];

    if (x0 == -1.0) {
        x0 = 0.0f;
    }
    if (x1 == -1.0) {
        x1 = (f32)g->frame_p->width;
    } else if (x1 < 0.0f) {
        x1 = (f32)g->frame_p->width + x1;
    }
    if (y1 == -1.0) {
        y1 = (f32)g->frame_p->height;
    } else if (y1 < 0.0f) {
        y1 = (f32)g->frame_p->height + y1;
    }
    if (y0 == -1.0) {
        y0 = 0.0f;
    }

    a = x0;
    d = y0;
    b = x1;
    c = y1;
    if (x0 < 0.0f) {
        a = 0.0f;
    }
    if (x1 < 0.0f) {
        b = 0.0f;
    }
    if (y1 < 0.0f) {
        c = 0.0f;
    }
    if (y0 < 0.0f) {
        d = 0.0f;
    }

    dw = g->frame_p->width;
    if (a > (f32)dw) {
        a = (f32)dw;
    }
    if (b > (f32)dw) {
        b = (f32)dw;
    }
    dh = g->frame_p->height;
    if (c > (f32)dh) {
        c = (f32)dh;
    }
    if (d > (f32)dh) {
        d = (f32)dh;
    }

    if (a < b) {
        vx = a;
        b = (f32)dw - b;
    } else {
        vx = (f32)dw - a;
    }
    if (c < d) {
        d = (f32)dh - d;
    } else {
        c = (f32)dh - c;
    }
    MBWindowViewport(vx, b, c, d);

    w->left = x0 - e;
    w->right = x1 + e;
    w->top = y1 + 2.0f * e;
    w->bot = y0 - 2.0f * e;
    w->sleft = x0;
    w->sright = x1;
    w->stop = y1;
    w->sbot = y0;
    w->width = x1 - x0;
    w->height = y1 - y0;
    MBWindowSetAng(w->hviewang, w->vviewang);

    w->vp_xscale = 0.5 * w->width;
    w->vp_yscale = 0.5 * w->height;
    w->vp_zscale = w->invunitscale;
    w->vp_xoffset = 0.5 * (x0 + x1);
    w->vp_yoffset = 0.5 * (y1 + y0);
    w->vp_zoffset = 0.0f;
}

/* 0x800BC23C - init all 4 windows: index/active, default angles, camera. */
void MBInitWindows(void) {
    s32 i;
    u8 unused[24];

    mb_blit_page[2] = 0;
    mb_blit_page[3] = 0;
    for (i = 0; i < 4; i++) {
        gMBCurWindow = &gMBWindows[i];
        gMBCurWindow->widx = i;
        gMBCurWindow->active = 0;
        MBWindowInit(0.78539818525314331f, 0.58904862403869629f);
        MBCameraUpdate(gZeroVector, gIdentityMatrix);
    }
    gMBCurWindow = gMBWindows;
    gMBCurWindow->active = 1;
}
