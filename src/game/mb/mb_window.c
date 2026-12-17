/* MB windows: Xbox mb_window.obj. .text 0x800BB804..0x800BC2EC. Four MBWINDOWs
 * (MboxWindow, 0x1A8 each, the Xbox `window` record) and the current one,
 * MboxWinPtr. Of the Xbox object's functions, MBWindowSetHang and
 * MBPointOnScreen have no GC copy. */
#include "types.h"
#include "game/mb/mb_window.h"
#include "game/ps2/ml_fmath.h"
#include "game/mb/mb_camera.h"
#include "game/mb/mb_main.h"
#include "game/pb/pb_frame.h"
#include "game/pb/pb_window.h"
#include "game/pbwindow.h"


extern f32 sin(f32);        /* single precision, src/MSL/sincos.c */
extern f32 cos(f32);
extern double tan(double);
extern double __atan(double);



MBWINDOW* MboxWinPtr;                 /* current window (.sbss) */
MBWINDOW MboxWindow[4];               /* window array (.bss) */
f32 mbWindowAspect = 1.0f;                /* projection aspect (.sdata) */

MBWINDOW* MBWindowInit(f32 hang, f32 vang);
void MBWindowSetAng(f32 hang, f32 vang);

/* 0x800BB804 - screen (s16 x,y) + depth -> world point; node NULL = the
 * window's camera */
void MBWindowTo3D(s16* screen, MBCamNode* mat, f32* point, f32 zdist) {
    f32 tmp[3];
    f32 bvec[3];
    MBWINDOW* w = MboxWinPtr;

    if (mat == 0) {
        mat = &w->worldcammat;
    }
    bvec[0] = (((f32)screen[0] - w->hcenter) * zdist) / w->wwidth;
    bvec[1] = (((f32)screen[1] - w->vcenter) * zdist) / w->wheight;
    bvec[2] = zdist;
    WorldVector(bvec, tmp, mat->mat);
    point[0] = tmp[0] + mat->pos[0];
    point[1] = tmp[1] + mat->pos[1];
    point[2] = tmp[2] + mat->pos[2];
}

/* 0x800BB8E8 - 3D world point -> screen (s16 x,y), optional eye-space out */
void MBWindowProject(f32* point, MBCamNode* mat, f32* body, s16* screen) {
    f32 tmp[3];
    f32 scrn[2];
    f32 bdy[3];
    MBWINDOW* w = MboxWinPtr;
    f32 persp;

    tmp[0] = point[0] - mat->pos[0];
    tmp[1] = point[1] - mat->pos[1];
    tmp[2] = point[2] - mat->pos[2];
    BodyVector(tmp, bdy, mat->mat);

    if (bdy[2] < 3.0) {
        bdy[2] = 3.0f;
    }
    persp = 1.0 / bdy[2];
    scrn[0] = w->wwidth * (bdy[0] * persp) + w->hcenter;
    scrn[1] = w->wheight * (bdy[1] * persp) + w->vcenter;

    screen[0] = (s16)(scrn[0] < -32767.0 ? -32767.0 :
                      scrn[0] > 32767.0 ? 32767.0 : scrn[0]);
    screen[1] = (s16)(scrn[1] < -32767.0 ? -32767.0 :
                      scrn[1] > 32767.0 ? 32767.0 : scrn[1]);

    if (body != 0) {
        body[0] = bdy[0];
        body[1] = bdy[1];
        body[2] = bdy[2];
    }
}

/* Unused; they place 0.5 and 1.0f first in .sdata2. Without them the .sdata2
 * literals come out in another order. */
static double mbWindowHalf(void) {
    return 0.5;
}

static f32 mbWindowOne(void) {
    return 1.0f;
}

/* 0x800BBA34 - set up the current window: size from the frame (pb_screen_width
 * and _height if 0), rects, angles, clip planes, identity cammat. Returns it. */
MBWINDOW* MBWindowInit(f32 hang, f32 vang) {
    MBWINDOW* w = MboxWinPtr;
    s32 width;
    s32 height;
    u8 unused[16];

    width = pbg->frame_p->width;
    height = pbg->frame_p->height;
    if (width == 0 || height == 0) {
        width = pb_screen_width;
        height = pb_screen_height;
    }
    w->width = (f32)width;
    w->height = (f32)height;
    w->vp_xoffset = 0.5 * w->width;
    w->vp_yoffset = 0.5 * w->height;
    w->vp_zoffset = 0.0f;
    w->left = 0.0f;
    w->sleft = 0.0f;
    w->sright = w->right = (f32)width;
    w->stop = w->top = (f32)height;
    w->bot = 0.0f;
    w->sbot = 0.0f;
    MBWindowSetAng(hang, vang);
    w->frontclip = 1.0f;
    w->backclip = 16776960.0f;
    w->zmod = 0;
    w->zmodfactor = 32.0f;
    w->invunitscale = 1.0f;
    w->lightmultiplier = 1.0f;
    w->lodbias = -0.5f;
    CopyMat4(unitmat, w->cammat);
    return w;
}

/* Multiply helpers: MBWindowSetAng's mulf(ang, 0.5f) keeps ang first in the
 * fmuls; `ang * 0.5f` also shrinks its frame by 8. MBWindowZoom's
 * muld(z, 0.5) gives fmul f1,f30,f0; `z * 0.5` gives fmul f1,f0,f30. */
static f32 mulf(f32 a, f32 b) {
    return a * b;
}

static double muld(double a, double b) {
    return a * b;
}

/* needs opt_propagation off: without it MBWindowZoom uses zoom (f31) directly in the then-branch tan argument instead of its copy z (fmr f30,f31 first) ; no pragma-free source found */
#pragma opt_propagation off
/* 0x800BBB70 - set the horizontal view angle zoom (radians) and derive the
 * vertical one; zoom <= 0 uses -zoom and the frame's aspect. */
void MBWindowZoom(f32 zoom) {
    PBGLOBAL* g = pbg;
    MBWINDOW* w = MboxWinPtr;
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

/* 0x800BBCA8 - set view angles (radians): tan, cot and cos of the half
 * angles, pixel scale and centre, viewport scale and offset. */
void MBWindowSetAng(f32 hang, f32 vang) {
    MBWINDOW* w = MboxWinPtr;
    f32 half;
    f32 c;
    f32 s;

    MboxGlobal[2] = 0;
    MboxGlobal[3] = 0;

    w->hviewang = hang;
    half = 0.5 * hang;
    c = cos(half);
    w->hvam = sin(half) / c;
    w->rhvam = 1.0 / w->hvam;
    w->hcos = c;

    w->vviewang = vang;
    half = 0.5 * vang;
    c = cos(half);
    w->vvam = sin(half) / c;
    w->rvvam = 1.0 / w->vvam;
    w->vcos = c;

    w->hcenter = 0.5 * w->width + w->sleft;
    w->vcenter = 0.5 * w->height + w->sbot;
    w->wwidth = (0.5 * w->width) * w->rhvam;
    w->wheight = (0.5 * w->height) * w->rvvam;

    half = mulf(hang, 0.5f);
    s = sin(half);
    w->xscale = cos(half) / s;
    half = mulf(vang, 0.5f);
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

/* 0x800BBE88 - set the window region {x0,x1,y1,y0} (-1 = full screen edge;
 * a negative x1 or y1 counts from the far edge), clamp to the frame, set the
 * viewport, and refresh the rects (clip rect = screen rect widened by e,
 * twice e vertically), angles and viewport values. */
void MBWindowSetRegion(f32 left, f32 right, f32 top, f32 bottom, f32 fudge) {
    PBGLOBAL* g = pbg;
    MBWINDOW* w = MboxWinPtr;
    s32 dw;
    s32 dh;
    f32 vx;
    f32 clip[4]; /* left, right, top, bottom clamped to the frame */

    if (left == -1.0) {
        left = 0.0f;
    }
    if (right == -1.0) {
        right = (f32)g->frame_p->width;
    } else if (right < 0.0f) {
        right = (f32)g->frame_p->width + right;
    }
    if (top == -1.0) {
        top = (f32)g->frame_p->height;
    } else if (top < 0.0f) {
        top = (f32)g->frame_p->height + top;
    }
    if (bottom == -1.0) {
        bottom = 0.0f;
    }

    clip[0] = left;
    clip[3] = bottom;
    clip[1] = right;
    clip[2] = top;
    if (left < 0.0f) {
        clip[0] = 0.0f;
    }
    if (right < 0.0f) {
        clip[1] = 0.0f;
    }
    if (top < 0.0f) {
        clip[2] = 0.0f;
    }
    if (bottom < 0.0f) {
        clip[3] = 0.0f;
    }

    dw = g->frame_p->width;
    if (clip[0] > (f32)dw) {
        clip[0] = (f32)dw;
    }
    if (clip[1] > (f32)dw) {
        clip[1] = (f32)dw;
    }
    dh = g->frame_p->height;
    if (clip[2] > (f32)dh) {
        clip[2] = (f32)dh;
    }
    if (clip[3] > (f32)dh) {
        clip[3] = (f32)dh;
    }

    if (clip[0] < clip[1]) {
        vx = clip[0];
        clip[1] = (f32)dw - clip[1];
    } else {
        vx = (f32)dw - clip[0];
    }
    if (clip[2] < clip[3]) {
        clip[3] = (f32)dh - clip[3];
    } else {
        clip[2] = (f32)dh - clip[2];
    }
    MBWindowViewport(vx, clip[1], clip[2], clip[3]);

    w->left = left - fudge;
    w->right = right + fudge;
    w->top = top + 2.0f * fudge;
    w->bot = bottom - 2.0f * fudge;
    w->sleft = left;
    w->sright = right;
    w->stop = top;
    w->sbot = bottom;
    w->width = right - left;
    w->height = top - bottom;
    MBWindowSetAng(w->hviewang, w->vviewang);

    w->vp_xscale = 0.5 * w->width;
    w->vp_yscale = 0.5 * w->height;
    w->vp_zscale = w->invunitscale;
    w->vp_xoffset = 0.5 * (left + right);
    w->vp_yoffset = 0.5 * (top + bottom);
    w->vp_zoffset = 0.0f;
}

/* 0x800BC23C - init all 4 windows (index, inactive, angles 0.785/0.589,
 * identity camera); window 0 becomes current and active. */
void MBInitWindows(void) {
    s32 i;
    u8 unused[24];

    MboxGlobal[2] = 0;
    MboxGlobal[3] = 0;
    for (i = 0; i < 4; i++) {
        MboxWinPtr = &MboxWindow[i];
        MboxWinPtr->widx = i;
        MboxWinPtr->active = 0;
        MBWindowInit(0.78539818525314331f, 0.58904862403869629f);
        MBCameraUpdate(zerovector, unitmat);
    }
    MboxWinPtr = MboxWindow;
    MboxWinPtr->active = 1;
}
