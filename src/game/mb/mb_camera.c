/* game/mb/mb_camera.c: 0x800B53B4-0x800B5AA8. From sabishii-bit's Gauntlet decomp (game/mb/mb_camera.c), names mapped to this project's symbols. */
/*
 * mb_camera.c - MB camera / world<->screen projection (mb_camera.obj).
 *
 * The MB library's camera-space helpers: per-frame camera/projection setup
 * (MBCameraUpdate, called from main + camera/newcam/bosscam), world->screen
 * point projection used all over the HUD and menu code (get_screen_pos et al.
 * call these), and bounding-sphere frustum visibility tests. Built on the pb
 * projection primitives (pbProjCalc/pbCameraCalc/pbInitCamera) and vec4ApplyTrans.
 *
 * Address range 0x800B53B4..0x800B5AA8 (6 functions), sitting between mb_blit
 * (ends 0x800B53B0) and mb_font (starts 0x800B5AA8). Delimited from mb_font by
 * its referenced sdata2 run (0x80348B20..0x80348B44, before mb_font's 0x80348B48+)
 * and by callee signature (projection math, no font/message globals). The
 * recovered double half, signed-conversion bias and float half/zero/backoff
 * occupy 0x80348B28..0x80348B44. The earlier 1.0f (mbFloatOne) is a named
 * constant emitted at the end of mb_blit.c's .sdata2. Names come
 * from an earlier Xbox shell3D PDB (mb_camera.obj) correspondence. Some legacy
 * GC names disagree with the actual direction of projection; see below.
 *
 * Stock GC 1.2.5, cflags_demo (-O4, -Cpp_exceptions on, -str reuse,readonly).
 *
 * All six native bodies are exact under the compiler settings above.
 */
#include "types.h"
#include "game/mb/mb_camera.h"
#include "game/pbwindow.h"
#include "game/ps2/ml_fmath.h"
#include "game/mb/mb_window.h"
#include "game/mb/mb_blit.h"

#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

/* File-local partial view of the frame-global block (*gWinGlobals)->frame_p.
 * Xbox: struct PBGLOBAL_FRAME (Size=0x4c); field names from the PDB.
 * MBWorldToScreen3D forms the per-axis scale as width/virtual_width and
 * height/virtual_height, and MBWorldToScreen offsets by center_x/center_y. */
typedef struct PBGLOBAL_FRAME {
    /* 0x00 */ u32 flags;
    /* 0x04 */ u8 pad[0x1C];
    /* 0x20 */ s32 width;
    /* 0x24 */ s32 height;
    /* 0x28 */ s32 virtual_width;
    /* 0x2C */ s32 virtual_height;
    /* 0x30 */ s32 zmin;
    /* 0x34 */ s32 zmax;
    /* 0x38 */ f32 center_x;
    /* 0x3C */ f32 center_y;
    /* 0x40 */ s32 dirty;
} PBGLOBAL_FRAME;

/* GC-verified partial view of mb_window.c's current MBWINDOW. Its camera
 * node begins at 0x64; this TU writes the node's fourth row/component and
 * builds the inverse view in the following 4x4 region at 0xA4. The matrix
 * at 0xE4 is initialized from gIdentityMatrix by MBWindowInit and seeds
 * pbTreeTraverse's matrix stack; it is not another inverse camera matrix.
 * These names describe verified roles, not recovered original member names.
 * This local overlay retains the existing cross-TU partial-view aliasing
 * limitation until MBWINDOW has one shared, fully recovered declaration. */
typedef struct MBCameraWindowView {
    // lint-allow-next-line FM007: MBWINDOW's existing projection fields occupy bytes 0x00..0x63; this view does not allocate storage or invent local padding.
    u8 window_parameters[0x64];
    f32 worldcammat[4][4];
    f32 invcammat[4][4];
    f32 cammat[4][4];
} MBCameraWindowView;

/* .sbss (emitted in reverse definition order) */
s32 mb_camera_origin_fix;
s32 mb_camera_set;
/* .bss */
f32 mb_saved_camera[20];


extern void pbProjCalc(void);
extern void pbCameraCalc(void);
extern void pbInitCamera(f32* position, f32* look);
extern void vec4ApplyTrans__FR4vec4R4vec4R5mat44(f32* dst, f32* src, f32* m);


int MBWorldSphereClip(f32* sphere, f32 radius);

/* 0x800B53B4 - legacy GC name retained: this is screen-to-world using the
 * supplied view-space depth (PS2/Xbox MBScreenToWorld), not forward projection.
 * The four-component view matches vec4ApplyTrans's input and the Xbox view[4]
 * local; its fourth component is not initialized because that helper reads
 * only X/Y/Z. Initializing the depth-scaled X numerator in one expression
 * retains the explicit f32 rounding before the multiply and recovers the
 * target's 136-byte frame without the old unused eight-byte reservation.
 * Complete the X viewport centering in double precision before narrowing
 * the coordinate for its depth multiply; the addition is not reassociated. */
void MBWorldToScreen3D(f32* dst, f32* world)
{
    PBWINGLOBALS* globals = gWinGlobals;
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
    f32 projected[4];

    if (globals->cwin_p->proj_dirty != 0 ||
        ((PBGLOBAL_FRAME*)globals->frame_p)->dirty != 0) {
        pbProjCalc();
    }
    if (globals->cwin_p->cam_dirty != 0) {
        pbCameraCalc();
    }

    projected[2] = world[2];
    viewport = (PBGLOBAL_FRAME*)globals->frame_p;
    camera = globals->cwin_p;
    xScale = (f32)viewport->width / (f32)viewport->virtual_width;
    yScale = (f32)viewport->height / (f32)viewport->virtual_height;
    centeredX =
        (f64)viewport->center_x +
        ((f64)(world[0] * xScale) -
         0.5 * (f64)viewport->width);
    centeredY =
        (f64)(world[1] * yScale) -
        0.5 * (f64)viewport->height;
    yDenomB = camera->viewport[1][1];
    yDenomA = camera->projection[1][1];
    yDepthScale = camera->viewport[3][1];
    yNumerator =
        (f32)((f64)viewport->center_y + centeredY);
    xNumerator =
        (f32)centeredX * projected[2];
    yNumerator *= projected[2];
    projected[0] = (xNumerator - projected[2] * camera->viewport[3][0]) /
        (camera->projection[0][0] * camera->viewport[0][0]);
    projected[1] = (yNumerator - projected[2] * yDepthScale) /
        (yDenomA * yDenomB);

    vec4ApplyTrans__FR4vec4R4vec4R5mat44(
        dst, projected, (f32*)globals->cwin_p->icamera);
}

/* 0x800B5554 - MBWorldToScreen : project a world point to screen space. */
void MBWorldToScreen(f32* dst, f32* world)
{
    f32 invW;
    f32 portWidth;
    f32 portHeight;
    PBWINGLOBALS* globals = gWinGlobals;

    if (globals->cwin_p->proj_dirty != 0 ||
        ((PBGLOBAL_FRAME*)globals->frame_p)->dirty != 0) {
        pbProjCalc();
    }
    if (globals->cwin_p->cam_dirty != 0) {
        pbCameraCalc();
    }
    vec4ApplyTrans__FR4vec4R4vec4R5mat44(
        dst, world, (f32*)globals->cwin_p->world_screen);

    invW = mbFloatOne / dst[3];
    portWidth = (f32)((PBGLOBAL_FRAME*)globals->frame_p)->width;
    portHeight = (f32)((PBGLOBAL_FRAME*)globals->frame_p)->height;
    dst[0] = (0.5f * portWidth + dst[0] * invW) -
             ((PBGLOBAL_FRAME*)globals->frame_p)->center_x;
    dst[1] = (0.5f * portHeight + dst[1] * invW) -
             ((PBGLOBAL_FRAME*)globals->frame_p)->center_y;
    dst[0] *= (f32)((PBGLOBAL_FRAME*)globals->frame_p)->virtual_width / portWidth;
    dst[1] *= (f32)((PBGLOBAL_FRAME*)globals->frame_p)->virtual_height / portHeight;
    dst[2] = dst[3];
    dst[3] = mbFloatOne;
}

/* 0x800B56B4 - MBWorldSphereVisible : sphere visibility (calls clip).
 * Xbox MBWorldSphereVisible3 records center_w as float[4]. Only X/Y/Z are
 * copied and consumed by the transform path; the fourth component is unused. */
int MBWorldSphereVisible(f32* sphere, f32 radius)
{
    f32 copy[4];

    copy[0] = sphere[0];
    copy[1] = sphere[1];
    copy[2] = sphere[2];
    if (MBWorldSphereClip(copy, radius) != 0) {
        return 0;
    }
    return 1;
}

/* 0x800B5704 - MBWorldSphereVisible3 : sphere visibility variant (calls clip). */
int MBWorldSphereVisible3(f32* sphere, f32 radius)
{
    if (MBWorldSphereClip(sphere, radius) != 0) {
        return 0;
    }
    return 1;
}

/* 0x800B5738 - MBWorldSphereClip : transform a sphere centre and test it
 * against the view frustum. vec4ApplyTrans writes all four components into
 * center_v (also float[4] in the Xbox PDB), though clipping reads only X/Y/Z. */
int MBWorldSphereClip(f32* sphere, f32 radius)
{
    f32 transformed[4];
    f32 bound;
    f32 scaled;
    PBWINGLOBALS* globals = gWinGlobals;
    PBWINDOW* camera;

    vec4ApplyTrans__FR4vec4R4vec4R5mat44(
        transformed, sphere, (f32*)globals->cwin_p->camera);
    camera = globals->cwin_p;
    if (transformed[2] < camera->near_z - radius) {
        return 6;
    }
    if (transformed[2] > camera->far_z + radius) {
        return 5;
    }
    bound = transformed[2] * camera->hva_sin_x + radius;
    scaled = transformed[0] * camera->hva_cos_x;
    if (scaled > bound) {
        return 2;
    }
    if (scaled < -bound) {
        return 1;
    }
    bound = transformed[2] * camera->hva_sin_y + radius;
    scaled = transformed[1] * camera->hva_cos_y;
    if (scaled > bound) {
        return 3;
    }
    if (scaled < -bound) {
        return 4;
    }
    return 0;
}

/* 0x800B582C - MBCameraUpdate : per-frame MB camera / projection setup. */
void MBCameraUpdate(f32* position, f32* matrix)
{
    f32* saved = mb_saved_camera;
    int row;
    MBCameraWindowView* camera = (MBCameraWindowView*)gMBCurWindow;
    f32 (*copied)[4] = camera->worldcammat;
    f32 (*view3)[4] = camera->invcammat;
    f32 (*traversal)[4] = camera->cammat;
    f32 y;
    f32 x;
    f32 z;
    int col;
    f32 (*inputRows)[4];

    z = 0.0f;
    for (row = 0; row < 3; row++) {
        matrix[row * 4 + 3] = z;
    }
    matrix[15] = mbFloatOne;
    pbInitCamera(position, &matrix[8]);

    mb_camera_set = 1;
    saved[16] = position[0];
    saved[17] = -position[1];
    saved[18] = position[2];
    saved[0] = matrix[0];
    saved[1] = matrix[1];
    saved[2] = matrix[2];
    saved[4] = matrix[4];
    saved[5] = matrix[5];
    saved[6] = matrix[6];
    saved[8] = matrix[8];
    saved[9] = matrix[9];
    saved[10] = matrix[10];
    saved[12] = matrix[12];
    saved[13] = matrix[13];
    saved[14] = matrix[14];

    if (mb_camera_origin_fix != 0) {
        if (0.0f == position[0] &&
            0.0f == position[1] &&
            0.0f == position[2]) {
            position[2] = -30.0f;
        } else {
            mb_camera_origin_fix = 0;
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

    CopyMat3(matrix, &copied[0][0]);
    copied[3][0] = position[0];
    copied[3][1] = position[1];
    copied[3][2] = position[2];
    copied[3][3] = mbFloatOne;

    row = 0;
    z = 0.0f;
    inputRows = (f32 (*)[4])matrix;
    do {
        for (col = 0; col < 3; col++) {
            view3[row][col] = inputRows[col][row];
        }
        view3[row][3] = z;
        view3[3][row] = position[row];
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
