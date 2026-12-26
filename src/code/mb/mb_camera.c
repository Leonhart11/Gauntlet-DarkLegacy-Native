/*
 * mb_camera.c - MB camera / world<->screen projection (Xbox mb_camera.obj).
 *
 * Per-frame camera/projection setup (MBCameraUpdate, called from main.c,
 * camera.c, newcam.c, bosscam.c and mb_window.c), world<->screen point
 * conversion (camera.c, newcam.c, player.c, options.c) and bounding-sphere
 * frustum tests. Built on pbProjCalc/pbCameraCalc/pbInitCamera and
 * pbApplyMatrix.
 *
 * .text 0x800B53B4..0x800B5AA8 (6 functions; Xbox mb_camera.obj has 8, also
 * MBWorldToScreen3D and MBScreenToWorld3D), between mb_blit (ends 0x800B53B4)
 * and mb_font. Its .sdata2 is 0x80348B28..0x80348B44; the 1.0f it uses is
 * mbFloatOne (0x80348B20) at the end of mb_blit.c's .sdata2.
 *
 * configure.py builds it with cflags_demo's flags written out, plus -lang=c.
 */
#include "types.h"
#include "code/mb/mb_camera.h"
#include "game/pbwindow.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/mb_window.h"
#include "code/mb/mb_blit.h"
#include "code/mb/pb_window.h"
#include "code/fakeps2/fakelib.h"
#include "code/fakeps2/vucode.h"

#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

/* .sbss (reverse definition order: pb_use_mb_camera 0x80344E08, pb_fix_camera_hack 0x80344E0C) */
s32 pb_fix_camera_hack;
s32 pb_use_mb_camera;
/* .bss */
f32 mb_saved_camera[20];




int MBWorldSphereClip(f32* center_w, f32 radius);

/* 0x800B53B4 - MBScreenToWorld: undoes the viewport and projection for
 * screen X/Y at view depth world[2], then applies icamera; the inverse of
 * MBWorldToScreen (newcam.c runs points through both). Xbox name by position:
 * Xbox mb_camera.obj has MBWorldToScreen, MBScreenToWorld (0xF3 bytes),
 * MBWorldToScreen3D, MBScreenToWorld3D, and GC's order is the reverse, so this
 * function, linked next to MBWorldToScreen, is MBScreenToWorld; the two 3D
 * variants are not linked on GC. view[3] stays unset: pbApplyMatrix
 * reads only X/Y/Z. Codegen (each tested): xNumerator as one expression keeps the frame
 * at 136 (split into two statements: 128); centeredX must be summed in this
 * order and stay double until the (f32) cast. */
void MBScreenToWorld(f32* world, f32* screen)
{
    PBGLOBAL* globals = pbg;
    PBGLOBAL_FRAME* viewport;
    PBWINDOW* camera;
    f32 xScale;
    f32 yScale;
    f32 xNumerator;
    f32 yNumerator;
    f32 yDenomA;
    f32 yDepthScale;
    f32 yDenomB;
    f64 centeredX;
    f64 centeredY;
    f32 view[4];

    if (globals->cwin_p->proj_dirty != 0 ||
        globals->frame_p->dirty != 0) {
        pbProjCalc();
    }
    if (globals->cwin_p->cam_dirty != 0) {
        pbCameraCalc();
    }

    view[2] = screen[2];
    viewport = globals->frame_p;
    camera = globals->cwin_p;
    xScale = (f32)viewport->width / (f32)viewport->virtual_width;
    yScale = (f32)viewport->height / (f32)viewport->virtual_height;
    centeredX =
        (f64)viewport->center_x +
        ((f64)(screen[0] * xScale) -
         0.5 * (f64)viewport->width);
    centeredY =
        (f64)(screen[1] * yScale) -
        0.5 * (f64)viewport->height;
    yDenomB = camera->viewport[1][1];
    yDenomA = camera->projection[1][1];
    yDepthScale = camera->viewport[3][1];
    yNumerator =
        (f32)((f64)viewport->center_y + centeredY);
    xNumerator =
        (f32)centeredX * view[2];
    yNumerator *= view[2];
    view[0] = (xNumerator - view[2] * camera->viewport[3][0]) /
        (camera->projection[0][0] * camera->viewport[0][0]);
    view[1] = (yNumerator - view[2] * yDepthScale) /
        (yDenomA * yDenomB);

    pbApplyMatrix(
        world, view, globals->cwin_p->icamera);
}

/* 0x800B5554 - MBWorldToScreen : project a world point to screen space. */
void MBWorldToScreen(f32* screen, f32* world)
{
    f32 invW;
    f32 width;
    f32 height;
    PBGLOBAL* globals = pbg;

    if (globals->cwin_p->proj_dirty != 0 ||
        globals->frame_p->dirty != 0) {
        pbProjCalc();
    }
    if (globals->cwin_p->cam_dirty != 0) {
        pbCameraCalc();
    }
    pbApplyMatrix(
        screen, world, globals->cwin_p->world_screen);

    invW = mbFloatOne / screen[3];
    width = (f32)globals->frame_p->width;
    height = (f32)globals->frame_p->height;
    screen[0] = (0.5f * width + screen[0] * invW) -
             globals->frame_p->center_x;
    screen[1] = (0.5f * height + screen[1] * invW) -
             globals->frame_p->center_y;
    screen[0] *= (f32)globals->frame_p->virtual_width / width;
    screen[1] *= (f32)globals->frame_p->virtual_height / height;
    screen[2] = screen[3];
    screen[3] = mbFloatOne;
}

/* 0x800B56B4 - MBWorldSphereVisible3 : sphere visibility (calls clip on a
 * copy). Only X/Y/Z are copied; pbApplyMatrix reads only those. Xbox
 * MBWorldSphereVisible3 (0x33 bytes, local float center_w[4]; PS2 0x34) is the
 * copying one; GC emits MB_CAMERA in reverse Xbox order. */
int MBWorldSphereVisible3(f32* center_w3, f32 radius)
{
    f32 center_w[4];

    center_w[0] = center_w3[0];
    center_w[1] = center_w3[1];
    center_w[2] = center_w3[2];
    if (MBWorldSphereClip(center_w, radius) != 0) {
        return 0;
    }
    return 1;
}

/* 0x800B5704 - MBWorldSphereVisible : sphere visibility (calls clip directly;
 * Xbox 0x18 bytes, PS2 0x20). */
int MBWorldSphereVisible(f32* center_w, f32 radius)
{
    if (MBWorldSphereClip(center_w, radius) != 0) {
        return 0;
    }
    return 1;
}

/* 0x800B5738 - MBWorldSphereClip : transform a sphere centre into camera space
 * and test it against the view frustum: 0 inside, else 1-4 for the side planes,
 * 5 beyond far, 6 before near. pbApplyMatrix writes all four components;
 * only X/Y/Z are read. */
int MBWorldSphereClip(f32* center_w, f32 radius)
{
    f32 center_v[4];
    f32 bound;
    f32 scaled;
    PBGLOBAL* globals = pbg;
    PBWINDOW* camera;

    pbApplyMatrix(
        center_v, center_w, globals->cwin_p->camera);
    camera = globals->cwin_p;
    if (center_v[2] < camera->near_z - radius) {
        return 6;
    }
    if (center_v[2] > camera->far_z + radius) {
        return 5;
    }
    bound = center_v[2] * camera->hva_sin_x + radius;
    scaled = center_v[0] * camera->hva_cos_x;
    if (scaled > bound) {
        return 2;
    }
    if (scaled < -bound) {
        return 1;
    }
    bound = center_v[2] * camera->hva_sin_y + radius;
    scaled = center_v[1] * camera->hva_cos_y;
    if (scaled > bound) {
        return 3;
    }
    if (scaled < -bound) {
        return 4;
    }
    return 0;
}

#ifdef PLATFORM_PC
/* What is drawn, and which particle effects keep running, for a node with this world matrix: like MBWorldSphereVisible, with
 * a buffer around the view, so that a fire doesn't go out while part of it can still be seen at the edge. The original's
 * test takes an object's radius without the node's scale. Game rules go on asking MBWorldSphereVisible. */
int pc_near_view(f32* mat, f32 radius)
{
    PBWINDOW* w = pbg->cwin_p;
    f32 v[4], scale = 1.0f, l;
    int i;

    for (i = 0; i < 12; i += 4) {
        l = mat[i] * mat[i] + mat[i + 1] * mat[i + 1] + mat[i + 2] * mat[i + 2];
        if (l > scale) scale = l;
    }
    pbApplyMatrix(v, mat + 12, w->camera);
    radius = radius * __builtin_sqrtf(scale) + 5.0f + 0.15f * (v[2] > 0.0f ? v[2] : 0.0f);
    return MBWorldSphereVisible(mat + 12, radius);
}
#endif

/* 0x800B582C - MBCameraUpdate : per-frame MB camera / projection setup. */
void MBCameraUpdate(f32* pos, f32* uvs)
{
    f32* saved = mb_saved_camera;
    int row;
    f32 (*wcammat)[4] = (f32 (*)[4])&MboxWinPtr->worldcammat;
    f32 (*view3)[4] = (f32 (*)[4])MboxWinPtr->invcammat;
    f32 (*traversal)[4] = (f32 (*)[4])MboxWinPtr->cammat;
    f32 y;
    f32 x;
    f32 z;
    int col;
    f32 (*inputRows)[4];

    z = 0.0f;
    for (row = 0; row < 3; row++) {
        uvs[row * 4 + 3] = z;
    }
    uvs[15] = mbFloatOne;
    pbInitCamera(pos, &uvs[8]);

    pb_use_mb_camera = 1;
    saved[16] = pos[0];
    saved[17] = -pos[1];
    saved[18] = pos[2];
    saved[0] = uvs[0];
    saved[1] = uvs[1];
    saved[2] = uvs[2];
    saved[4] = uvs[4];
    saved[5] = uvs[5];
    saved[6] = uvs[6];
    saved[8] = uvs[8];
    saved[9] = uvs[9];
    saved[10] = uvs[10];
    saved[12] = uvs[12];
    saved[13] = uvs[13];
    saved[14] = uvs[14];

    if (pb_fix_camera_hack != 0) {
        if (0.0f == pos[0] &&
            0.0f == pos[1] &&
            0.0f == pos[2]) {
            pos[2] = -30.0f;
        } else {
            pb_fix_camera_hack = 0;
        }
    }

    traversal[0][0] = mbFloatOne;
    traversal[0][1] = 0.0f;
    traversal[0][2] = 0.0f;
    traversal[1][0] = 0.0f;
    traversal[1][1] = mbFloatOne;
    traversal[1][2] = 0.0f;
    traversal[2][0] = 0.0f;
    traversal[2][1] = 0.0f;
    traversal[2][2] = mbFloatOne;
    traversal[3][0] = 0.0f;
    traversal[3][1] = 0.0f;
    traversal[3][2] = 0.0f;

    CopyMat3(uvs, &wcammat[0][0]);
    wcammat[3][0] = pos[0];
    wcammat[3][1] = pos[1];
    wcammat[3][2] = pos[2];
    wcammat[3][3] = mbFloatOne;

    row = 0;
    z = 0.0f;
    inputRows = (f32 (*)[4])uvs;
    do {
        for (col = 0; col < 3; col++) {
            view3[row][col] = inputRows[col][row];
        }
        view3[row][3] = z;
        view3[3][row] = pos[row];
        row++;
    } while (row < 3);
    view3[3][3] = mbFloatOne;

    x = -view3[3][1];
    y = -view3[3][0];
    z = -view3[3][2];
    view3[3][0] = view3[0][0] * y + view3[1][0] * x + view3[2][0] * z;
    view3[3][1] = view3[0][1] * y + view3[1][1] * x + view3[2][1] * z;
    view3[3][2] = view3[0][2] * y + view3[1][2] * x + view3[2][2] * z;
}

#ifdef PLATFORM_PC
/* the 2D size MBWorldToScreen's results are in (controls.c mouse aiming) */
void pc_screen_virtual(f32* w, f32* h) {
    *w = (f32)pbg->frame_p->virtual_width;
    *h = (f32)pbg->frame_p->virtual_height;
}
#endif
