/* pb_window.c -- window/camera/projection layer (Xbox pb_window.obj: 26
 * functions; GC has 13). PBWINDOW: see code/mb/pb_window.h.
 */

#include "types.h"
#include "code/mb/pb_window.h"
#include "game/pbwindow.h"
#include "code/game/mathfunc.h"
#include "code/mb/ml_error.h"
#include "code/game/main.h"
#include "code/mb/pb_mem.h"
#include "code/mb/pb_utils.h"
#include "code/mb/pb_objects.h"
#include "code/mb/pb_frame.h"
#include "code/mb/pb_objregs.h"
#include "code/game/world.h"
#include "code/fakeps2/fakelib.h"
#include "game/libc.h"

/* C library call game/libc.h lacks (float, as sin/cos/atan2 there) */
#ifndef PLATFORM_PC /* the PC build has the C library's math.h */
float atan(float x);
#endif


/* Same layout as Xbox VU1NEWMTXPACKET (misc.h, 0xA0; hdr = pad0..2, unpack). setupMatrices
 * fills two of them (PBWINSTATIC quad0/quad1); nothing on GC reads them back. */
typedef struct MTXPACKET {
    u32 hdr[4];            /* 0x00 */
    f32 mtx[4][4];         /* 0x10 */
    f32 clip2npc[4];       /* 0x50 */
    f32 npc2screen[2][4];  /* 0x60 */
    f32 clip2screen[2][4]; /* 0x80 */
} MTXPACKET;

/* the same packet with a 0x20-byte header: pbWinSetup's packet (setupMatrices p0) */
typedef struct MTXPACKET2 {
    u32 hdr[8];            /* 0x00 */
    f32 mtx[4][4];         /* 0x20 */
    f32 clip2npc[4];       /* 0x60 */
    f32 npc2screen[2][4];  /* 0x70 */
    f32 clip2screen[2][4]; /* 0x90 */
} MTXPACKET2;


/* .data */
PBWINDEBUG wdb = {
    0, 1, 1, 0.5f, 0.8f, 0x00FFFFFF, 0x00FF0000, 1,
    1.0f, 1.0f, 0.0f, 0.0f,
};
f32 blacklight[8] = { 0 };   /* default dir-light node (vec at +0x10) */
f32 unit_vec4[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

/* .sdata */
PBWINDEBUG* pb_window_debug = &wdb;

/* .sbss (reverse definition order) */
f32 gVpScaleY;
int cnt;
int pb_print_cam_ang;


void pbUpdateMatricies(void);
static void debugScissor(u32* vinit);
void pbProjCalc(void);
void pbWinSetup(void);
static void setupMatrices(MTXPACKET2* vinit, MTXPACKET* g_clip, MTXPACKET* s_clip);
void pbCameraCalc(void);
void pbInitCamera(f32* pos, f32* look);
void MBWindowClip(f32 clip_width, f32 clip_height, f32 near_z, f32 far_z);
void MBWindowProjection(f32 view_angle_horiz, f32 aspect);
void MBWindowViewport(f32 left, f32 right, f32 top, f32 bottom);
void MBSetCurrentWindow(void);
void pbInitWindow(void);

/* Nothing calls pbWindowDefaults (mwld strips it), but MWCC compiles it, and
   being first it creates the leading .sdata2 literals (0.0f, 1.0f, 90.0f,
   2047.0f, 0.0, 4095.0f, 65536.0f) in that order; the pool follows literal
   creation order. Without it the pool starts with debugScissor's literals,
   needs alignment pads and grows from 0x70 to 0x78 bytes (tested). Keep it
   here. Its body repeats the reset MBSetCurrentWindow/pbInitWindow write out. */
static void pbWindowDefaults(void)
{
    PBGLOBAL* g = pbg;
    f32 w;

    g->cwin_p->left = 0.0f;
    g->cwin_p->aspect = 1.0f;
    g->cwin_p->view_angle_horiz = 90.0f;
    w = 2047.0f;
    if (w == 0.0) {
        w = 4095.0f;
    }
    g->cwin_p->near_z = 1.0f;
    g->cwin_p->far_z = 65536.0f;
    g->cwin_p->clip_width = w;
}

/* 0x800C82C0 */
void pbUpdateMatricies(void)
{
    PBGLOBAL* g;
    PBWINDOW* w;

    pbProjCalc();
    g = pbg;
    /* pbCameraCalc's body, written out: calling pbCameraCalc() here gives a `bl` (tested) */
    sceSamp0Normalize(g->cwin_p->cam_look, g->cwin_p->cam_look);
    w = g->cwin_p;
    sceVu0CameraMatrix(w->camera, w->cam_pos, w->cam_look, w->cam_up);
    w = g->cwin_p;
    sceSamp0RotCameraMatrix(gCameraMtx, w->cam_pos, w->cam_look, w->cam_up);
    sceVu0InversMatrix(g->cwin_p->icamera, g->cwin_p->camera);
    g->cwin_p->cam_dirty = 0;
    g = pbg;
    w = g->cwin_p;
    sceVu0MulMatrix(w->world_npc, w->projection, w->camera);
    w = g->cwin_p;
    sceVu0MulMatrix(w->world_screen, w->viewport, w->world_npc);
    w = g->cwin_p;
    sceVu0MulMatrix(w->world_clip, w->clipport, w->world_npc);
}

/* debugShrink's window scaling without its clip part (name not recovered) */
static inline void shrinkRect(f32* l, f32* r, f32* t, f32* b)
{
    PBGLOBAL* g = pbg;
    PBWINDEBUG* d = pb_window_debug;
    f32 s2, s1;
    if (d->enable != 0) {
        s1 = (f32) (0.5 * (1.0 - (double) d->win_scrn_scale));
        if (0.0 != (double) d->win_scrn_scale) {
            s2 = 1.0f - s1;
            *l = (f32) g->frame_p->width * s1;
            *r = (f32) g->frame_p->width * s2;
            *t = (f32) g->frame_p->height * s1;
            *b = (f32) g->frame_p->height * s2;
        }
    }
}

/* 0x800C838C: debug window scissor override */
static void debugScissor(u32* vinit)
{
    PBGLOBAL* g = pbg;
    s32 mode;
    int scax0, scax1, scay0, scay1;
    f32 fx0, fx1, fy0, fy1;

    mode = pb_window_debug->enable;
    if (mode != 0) {
        if (pb_window_debug->scissor_fullscreen != 0) {
            scax0 = 0;
            scay0 = 0;
            scax1 = g->frame_p->width;
            scay1 = g->frame_p->height;
        } else {
            if (pb_window_debug->win_scrn_scale) {
                shrinkRect(&fx0, &fx1, &fy0, &fy1);
                scax0 = (s32) fx0;
                scax1 = (s32) fx1;
                scay0 = (s32) fy0;
                scay1 = (s32) fy1;
            }
        }
        vinit[0x70] = scax0 | (scax1 << 16);
        vinit[0x71] = scay0 | (scay1 << 16);
        vinit[0x74] = scax0 | (scax1 << 16);
        vinit[0x75] = scay0 | (scay1 << 16);
    }
}

/* Nothing calls pbAspectRatio either (pbProjCalc computes the same ratio
   itself), but compiling it here creates the 2.0f .sdata2 literal before
   pbProjCalc's 0.5f; without it the two swap at .sdata2+0x38 (tested). */
static f32 pbAspectRatio(f32 w, f32 h)
{
    PBGLOBAL* g = pbg;
    f32 ratio;

    ratio = (g->cwin_p->aspect * w) / h;
    if ((g->frame_p->flags & 2) != 0) {
        ratio = ratio * 2.0f;
    }
    return ratio;
}

/* debugShrink and calcZoom are Xbox pb_window.obj static function names
   (debugClip is not). pbProjCalc inlines both. calcZoom's void* parameter is
   needed (a PROJCALCINFO* parameter changes the code). debugShrink's six
   pointers are the Xbox PDB's (float *l, *r, *t, *b, *cw, *ch); a single
   PROJCALCINFO* parameter also builds. Tested against: debugScissor calling
   this debugShrink grows its frame 56 -> 80 (so it has its own copy,
   shrinkRect); pbProjCalc calling shrinkRect + debugClip swaps r5/r6. */
static inline void debugClip(PBGLOBAL* g, PBWINDEBUG* d, f32* w, f32* h)
{
    f32* zoom;
    f32 clipzoom;
    if (0.0 != (double) (clipzoom = *(zoom = &d->clip_scrn_scale))) {
        *w = (f32) g->frame_p->width * clipzoom;
        *h = (f32) g->frame_p->height * *zoom;
    }
}

static inline void debugShrink(f32* l, f32* r, f32* t,
                                   f32* b, f32* cw, f32* ch)
{
    PBGLOBAL* g = pbg;
    PBWINDEBUG* d = pb_window_debug;
    if (d->enable != 0) {
        f32 sc = (f32) (0.5 * (1.0 - (double) d->win_scrn_scale));
        if (0.0 != (double) d->win_scrn_scale) {
            *l = (f32) g->frame_p->width * sc;
            *r = (f32) g->frame_p->width * (1.0f - sc);
            *t = (f32) g->frame_p->height * sc;
            *b = (f32) g->frame_p->height * (1.0f - sc);
        }
        debugClip(g, d, cw, ch);
    }
}

/* Xbox struct PROJCALCINFO (misc.h: 50 floats, 0xC8), same field order. The
   pbProjCalc local starts at SP+0x1C (right_x, +0x90, is read at 0xAC(r1)).
   cp_tx/cp_ty/cp_tz are Xbox fields that nothing here uses. */
typedef struct PROJCALCINFO {
    f32 view_angle_horiz;
    f32 hva_ang_x;
    f32 hva_sin_x;
    f32 hva_cos_x;
    f32 hva_tan_x;
    f32 hva_cot_x;
    f32 hva_ang_y;
    f32 hva_sin_y;
    f32 hva_cos_y;
    f32 hva_tan_y;
    f32 hva_cot_y;
    f32 pr_sx;
    f32 pr_sy;
    f32 pr_a;
    f32 pr_b;
    f32 vp_sx;
    f32 vp_sy;
    f32 vp_sz;
    f32 vp_tx;
    f32 vp_ty;
    f32 vp_tz;
    f32 cs_sx;
    f32 cs_sy;
    f32 cs_sz;
    f32 cs_tx;
    f32 cs_ty;
    f32 cs_tz;
    f32 cp_sx;
    f32 cp_sy;
    f32 cp_sz;
    f32 cp_tx;
    f32 cp_ty;
    f32 cp_tz;
    f32 frm_width;
    f32 frm_height;
    f32 left_x;
    f32 right_x;
    f32 top_y;
    f32 bottom_y;
    f32 win_width;
    f32 win_height;
    f32 clip_width;
    f32 clip_height;
    f32 center_x;
    f32 center_y;
    f32 aspect;
    f32 zmin;
    f32 zmax;
    f32 FarPlane;
    f32 NearPlane;
} PROJCALCINFO;


static inline void calcZoom(void* pv)
{
    PROJCALCINFO* p = (PROJCALCINFO*) pv;
    if (pb_window_debug->enable == 2) {
        f32 t1 = p->vp_sx;
        f32 t2 = p->vp_sy;
        p->vp_sx = t1 * pb_window_debug->x_scale;
        p->vp_sy = p->vp_sy * pb_window_debug->y_scale;
        {
            PBWINDEBUG* d = pb_window_debug;
            f32 ex = d->x_scale - 1.0f;
            f32 ey = d->y_scale - 1.0f;
            ex -= 2.0f * d->x_offset;
            ey -= 2.0f * d->y_offset;
            p->vp_tx = p->vp_tx + t1 * ex;
            p->vp_ty = p->vp_ty + t2 * ey;
        }
    }
}

/* 0x800C84CC: rebuilds scissor, hva sin/cos, projection, viewport, clipport,
   clip_screen, view_screen, the npc2clip/clip2npc/npc2screen/clip2screen
   scale-offset rows, gVpScaleY and gPerspProjMtx from the window parameters. */
void pbProjCalc(void)
{
  PBGLOBAL *g = pbg;
  PBWINSTATIC *ws = (PBWINSTATIC *) window_list;
  PROJCALCINFO p;
  u8 argpad[4];
  p.frm_width = (f32) g->frame_p->width;
  p.frm_height = (f32) g->frame_p->height;
  p.left_x = g->cwin_p->left + ((g->cwin_p->left < 0.0f) ? p.frm_width : 0.0f);
  p.right_x = ((g->cwin_p->right < 0.0f) ? 0.0f : p.frm_width) - g->cwin_p->right;
  p.top_y = g->cwin_p->top + ((g->cwin_p->top < 0.0f) ? p.frm_height : 0.0f);
  p.bottom_y = ((g->cwin_p->bottom < 0.0f) ? 0.0f : p.frm_height) - g->cwin_p->bottom;
  p.view_angle_horiz = g->cwin_p->view_angle_horiz;
  p.clip_width = g->cwin_p->clip_width;
  p.clip_height = g->cwin_p->clip_height;
  p.zmin = (f32) g->frame_p->zmin;
  p.zmax = (f32) g->frame_p->zmax;
  p.FarPlane = g->cwin_p->far_z;
  p.NearPlane = g->cwin_p->near_z;
  g->cwin_p->scissor[0].i = (s32) p.left_x;
  g->cwin_p->scissor[1].i = (s32) p.right_x;
  g->cwin_p->scissor[2].i = (s32) p.top_y;
  g->cwin_p->scissor[3].i = (s32) p.bottom_y;
  if (pb_window_debug->enable != 0)
  {
    debugShrink(&p.left_x, &p.right_x, &p.top_y, &p.bottom_y, &p.clip_width, &p.clip_height);
  }
  p.win_width = p.right_x - p.left_x;
  p.win_height = p.bottom_y - p.top_y;
  p.center_x = 0.5f * ((p.left_x + p.right_x) - p.frm_width);
  p.center_y = 0.5f * ((p.top_y + p.bottom_y) - p.frm_height);
  p.center_x = p.center_x + g->frame_p->center_x;
  p.center_y = p.center_y + g->frame_p->center_y;
  p.aspect = (g->cwin_p->aspect * p.win_width) / p.win_height;
  if ((g->frame_p->flags & 2) != 0)
  {
    p.aspect *= 2.0f;
  }
  p.hva_ang_x = (f32) (0.008726646261111111 * ((double) p.view_angle_horiz));
  p.hva_sin_x = sin(p.hva_ang_x);
  p.hva_cos_x = cos(p.hva_ang_x);
  p.hva_tan_x = p.hva_sin_x / p.hva_cos_x;
  p.hva_tan_y = p.hva_tan_x / p.aspect;
  p.hva_ang_y = atan(p.hva_tan_y);
  p.hva_sin_y = sin(p.hva_ang_y);
  p.hva_cos_y = cos(p.hva_ang_y);
  p.hva_cot_x = 1.0f / p.hva_tan_x;
  p.hva_cot_y = 1.0f / p.hva_tan_y;
  p.pr_sx = p.hva_cot_x;
  p.pr_sy = p.hva_cot_y;
  p.pr_a = (((-2.0f) * p.NearPlane) * p.FarPlane) / (p.FarPlane - p.NearPlane);
  p.pr_b = (p.NearPlane + p.FarPlane) / (p.FarPlane - p.NearPlane);
  g->cwin_p->hva_sin_x = p.hva_sin_x;
  g->cwin_p->hva_cos_x = p.hva_cos_x;
  g->cwin_p->hva_sin_y = p.hva_sin_y;
  g->cwin_p->hva_cos_y = p.hva_cos_y;
#ifdef PLATFORM_PC
  /* widescreen: the PC draws a full-width 3D view wider than 4:3 (gfx_gl.c); objects there must not be culled */
  {
    float gfx_wide_factor(void);
    f32 k = gfx_wide_factor();
    if (k > 1.001f && p.left_x <= 0.0f && p.right_x >= p.frm_width) {
      f32 a = atan(p.hva_tan_x * k);
      g->cwin_p->hva_sin_x = sin(a);
      g->cwin_p->hva_cos_x = cos(a);
    }
  }
  /* a full-width view shortened above the status panels: the PC draws it down to the bottom of the screen
     (gfx_gl.c tall_view), so nothing below its own edge may be culled either; the cone widens to cover it */
  if (p.left_x <= 0.0f && p.right_x >= p.frm_width && p.win_height < p.frm_height - 1.0f &&
      p.win_height > 0.3f * p.frm_height) {
    f32 a = atan(p.hva_tan_y * (2.0f * p.frm_height - p.win_height) / p.win_height);
    g->cwin_p->hva_sin_y = sin(a);
    g->cwin_p->hva_cos_y = cos(a);
  }
#endif
  sceVu0UnitMatrix(g->cwin_p->projection);
  g->cwin_p->projection[0][0] = p.pr_sx;
  g->cwin_p->projection[1][1] = -p.pr_sy;
  g->cwin_p->projection[2][2] = p.pr_b;
  g->cwin_p->projection[2][3] = 1.0f;
  g->cwin_p->projection[3][2] = p.pr_a;
  g->cwin_p->projection[3][3] = 0.0f;
  p.vp_sx = 0.5f * p.win_width;
  p.vp_sy = 0.5f * p.win_height;
  p.vp_sz = 0.5f * (p.zmin - p.zmax);
  p.vp_tx = p.center_x;
  p.vp_ty = p.center_y;
  p.vp_tz = 0.5f * (p.zmin + p.zmax);
  if (pb_window_debug->enable != 0)
  {
    calcZoom(&p);
  }
  sceVu0UnitMatrix(g->cwin_p->viewport);
  g->cwin_p->viewport[0][0] = p.vp_sx;
  g->cwin_p->viewport[1][1] = p.vp_sy;
  g->cwin_p->viewport[2][2] = p.vp_sz;
  g->cwin_p->viewport[3][0] = p.vp_tx;
  g->cwin_p->viewport[3][1] = p.vp_ty;
  g->cwin_p->viewport[3][2] = p.vp_tz;
  g->cwin_p->npc2screen[0][0] = p.vp_sx;
  g->cwin_p->npc2screen[0][1] = p.vp_sy;
  g->cwin_p->npc2screen[0][2] = p.vp_sz;
  g->cwin_p->npc2screen[0][3] = 1.0f;
  g->cwin_p->npc2screen[1][0] = p.vp_tx;
  g->cwin_p->npc2screen[1][1] = p.vp_ty;
  g->cwin_p->npc2screen[1][2] = p.vp_tz;
  g->cwin_p->npc2screen[1][3] = 0.0f;
  p.cp_sx = p.win_width / p.clip_width;
  p.cp_sy = p.win_height / p.clip_height;
  p.cp_sz = 1.0f;
  sceVu0UnitMatrix(g->cwin_p->clipport);
  g->cwin_p->clipport[0][0] = p.cp_sx;
  g->cwin_p->clipport[1][1] = p.cp_sy;
  g->cwin_p->clipport[2][2] = p.cp_sz;
  g->cwin_p->npc2clip[0] = p.cp_sx;
  g->cwin_p->npc2clip[1] = p.cp_sy;
  g->cwin_p->npc2clip[2] = p.cp_sz;
  g->cwin_p->npc2clip[3] = 1.0f;
  g->cwin_p->clip2npc[0] = 1.0f / p.cp_sx;
  g->cwin_p->clip2npc[1] = 1.0f / p.cp_sy;
  g->cwin_p->clip2npc[2] = 1.0f / p.cp_sz;
  g->cwin_p->clip2npc[3] = 1.0f;
  p.cs_sx = p.vp_sx / p.cp_sx;
  p.cs_sy = p.vp_sy / p.cp_sy;
  p.cs_sz = p.vp_sz / p.cp_sz;
  p.cs_tx = p.vp_tx;
  p.cs_ty = p.vp_ty;
  p.cs_tz = p.vp_tz;
  sceVu0UnitMatrix(g->cwin_p->clip_screen);
  g->cwin_p->clip_screen[0][0] = p.cs_sx;
  g->cwin_p->clip_screen[1][1] = p.cs_sy;
  g->cwin_p->clip_screen[2][2] = p.cs_sz;
  g->cwin_p->clip_screen[3][0] = p.cs_tx;
  g->cwin_p->clip_screen[3][1] = p.cs_ty;
  g->cwin_p->clip_screen[3][2] = p.cs_tz;
  g->cwin_p->clip2screen[0][0] = p.cs_sx;
  g->cwin_p->clip2screen[0][1] = p.cs_sy;
  g->cwin_p->clip2screen[0][2] = p.cs_sz;
  g->cwin_p->clip2screen[0][3] = 1.0f;
  g->cwin_p->clip2screen[1][0] = p.cs_tx;
  g->cwin_p->clip2screen[1][1] = p.cs_ty;
  g->cwin_p->clip2screen[1][2] = p.cs_tz;
  g->cwin_p->clip2screen[1][3] = 0.0f;
  sceVu0MulMatrix(g->cwin_p->view_screen, g->cwin_p->viewport, g->cwin_p->projection);
  gVpScaleY = p.vp_sy / (((448.0f * gScreenData[3]) / gScreenData[3]) / 2.0f);
  ws->projD3D[3][3] = 0.0f;
  ws->projD3D[3][1] = 0.0f;
  ws->projD3D[3][0] = 0.0f;
  ws->projD3D[2][1] = 0.0f;
  ws->projD3D[2][0] = 0.0f;
  ws->projD3D[1][3] = 0.0f;
  ws->projD3D[1][2] = 0.0f;
  ws->projD3D[1][0] = 0.0f;
  ws->projD3D[0][3] = 0.0f;
  ws->projD3D[0][2] = 0.0f;
  ws->projD3D[0][1] = 0.0f;
  ws->projD3D[0][0] = g->cwin_p->projection[0][0];
  ws->projD3D[1][1] = -g->cwin_p->projection[1][1];
  ws->projD3D[2][2] = g->cwin_p->far_z / (g->cwin_p->far_z - g->cwin_p->near_z);
  ws->projD3D[3][2] = -1.0f;
  ws->projD3D[2][3] = (g->cwin_p->near_z * g->cwin_p->far_z) / (g->cwin_p->far_z - g->cwin_p->near_z);
  g->cwin_p->proj_dirty = 0;
  g->frame_p->dirty = 0;
}


/* 0x800C8E4C (pbWinSetup, below getLights): builds the frame's packet (PS2
   DMA/VIF codes), its scissor words, the directional light matrices
   (copied to gLightDirMtx/gLightColorMtx), the camera (gCameraMtx), the two
   DMA ref tags to quad0/quad1, then fills the three matrix packets with
   setupMatrices. */
static inline void getLights(PBGLOBAL* g, f32** lights)
{
    s32 i;

    for (i = 0; i < g->attribute_p->ndlights; i++) {
        lights[i] = g->attribute_p->dlights[i].color;
    }
    for (; i < 3; i++) {
        lights[i] = blacklight;
    }
}

/* the block's members that come after a pointer */
#ifdef PC_PTR8
#define ATTR_PLIGHTS_VU offsetof(PBGLOBAL_ATTRIBUTE, plights_vu)
#define ATTR_PLIGHTS_RADIUS offsetof(PBGLOBAL_ATTRIBUTE, plights_radius)
#define WIN_CAMERA offsetof(PBWINSTATIC, camera)
#else
#define ATTR_PLIGHTS_VU 0xDC
#define ATTR_PLIGHTS_RADIUS 0x25C
#define WIN_CAMERA 0x790
#endif

void pbWinSetup(void)
{
    /* The packets and matrices after window_list are reached as base + offset
     * (PBWINSTATIC layout): naming pb_scrn_clip_mtx_ref etc. directly costs a
     * lis/addi pair per object; the original uses the one window_list base. */
    u8* base = (u8*) window_list;
    PBGLOBAL* g = pbg;
    u32* pkt;
    PBFRAMEBUF* o = (PBFRAMEBUF*) g->cfrm_p;
    u32* tag;
    f32* lights[3];

    pbResetDORegs();
    if (pb_use_dma_scheduler_obj_safe != 0) {
        pkt = pbSPBufMalloc();
    } else {
        pkt = (u32*) (base + 0x520);
    }
    pkt[0x00 / 4] = 0x7000001D;
    pkt[0x04 / 4] = 0;
    pkt[0x08 / 4] = 0x11000000;
    pkt[0x0C / 4] = 0x03000000;
    pkt[0x10 / 4] = 0x02000000;
    pkt[0x14 / 4] = 0x01000404;
    pkt[0x18 / 4] = 0;
    pkt[0x1C / 4] = 0x6C110000;
    pkt[0x130 / 4] = 0x64010000;
    pkt[0x134 / 4] = o->c1_frame[0].w[0];
    pkt[0x138 / 4] = (&gWinPacketEnd - &gWinPacketBase) >> 3;
    pkt[0x13C / 4] = 0x17000000;
    pkt[0x140 / 4] = 0;
    pkt[0x144 / 4] = 0;
    pkt[0x148 / 4] = 0;
    pkt[0x14C / 4] = 0x50000009;
    pkt[0x150 / 4] = 0x8008;
    pkt[0x154 / 4] = 0x10000000;
    *(u64*) &pkt[0x158 / 4] = 0xE;
    *(u64*) &pkt[0x160 / 4] = 0;
    *(u64*) &pkt[0x170 / 4] = 0xFFFFFF;
    pkt[0x180 / 4] = 0x71603524;
    pkt[0x184 / 4] = 0x60712435;
    *(u64*) &pkt[0x190 / 4] = 0;
    *(u64*) &pkt[0x1A0 / 4] = 0;
    *(u64*) &pkt[0x1B0 / 4] = 0;
    *(u64*) &pkt[0x168 / 4] = 0x22;
    *(u64*) &pkt[0x178 / 4] = 0x3D;
    *(u64*) &pkt[0x188 / 4] = 0x44;
    *(u64*) &pkt[0x198 / 4] = 0x49;
    *(u64*) &pkt[0x1A8 / 4] = 0x4A;
    *(u64*) &pkt[0x1B8 / 4] = 0x4B;
    *(u64*) &pkt[0x1C8 / 4] = 0x40;
    *(u64*) &pkt[0x1D8 / 4] = 0x41;

    {
        PBGLOBAL_FRAME* v = g->frame_p;
        s32 x0 = (s32) g->cwin_p->left;
        s32 x1 = (s32) (v->width - g->cwin_p->right);
        s32 y0 = (s32) g->cwin_p->top;
        s32 y1 = (s32) (v->height - g->cwin_p->bottom);

        if ((s32) g->cwin_p->left < 0) {
            x0 = 0;
        }
        if (x0 > v->width) {
            x0 = v->width;
        }
        if (x1 < x0) {
            x1 = x0;
        }
        if (x1 > v->width) {
            x1 = v->width;
        }
        if (y0 < 0) {
            y0 = 0;
        }
        if (y0 > v->height) {
            y0 = v->height;
        }
        if (y1 < y0) {
            y1 = y0;
        }
        if (y1 > v->height) {
            y1 = v->height;
        }
        pkt[0x1C0 / 4] = x0 | (x1 << 16);
        pkt[0x1C4 / 4] = y0 | (y1 << 16);
        pkt[0x1D0 / 4] = x0 | (x1 << 16);
        pkt[0x1D4 / 4] = y0 | (y1 << 16);
    }
    if (pb_window_debug->enable != 0) {
        debugScissor(pkt);
    }
    pbProjCalc();

    g = pbg;
    getLights(g, lights);
    sceVu0NormalLightMatrix((f32 (*)[4]) (pkt + 0xB0 / 4), lights[0] + 4, lights[1] + 4, lights[2] + 4);
    sceVu0LightColorMatrix((f32 (*)[4]) (pkt + 0xF0 / 4), lights[0], lights[1], lights[2], g->attribute_p->amb.color);
    sceSamp0CopyMatrix34((f32 (*)[4]) (base + 0x740), (f32 (*)[4]) (pkt + 0xB0 / 4));
    sceVu0CopyMatrix((f32 (*)[4]) (base + 0x700), (f32 (*)[4]) (pkt + 0xF0 / 4));
    pbCameraUpdate(pkt);

    {
        PBGLOBAL* p = pbg;

        sceSamp0Normalize(p->cwin_p->cam_look, p->cwin_p->cam_look);
        sceVu0CameraMatrix(p->cwin_p->camera, p->cwin_p->cam_pos, p->cwin_p->cam_look, p->cwin_p->cam_up);
        sceSamp0RotCameraMatrix((f32 (*)[4]) (base + WIN_CAMERA), p->cwin_p->cam_pos, p->cwin_p->cam_look, p->cwin_p->cam_up);
        sceVu0InversMatrix(p->cwin_p->icamera, p->cwin_p->camera);
        p->cwin_p->cam_dirty = 0;
    }

    tag = (u32*) (base + 0x3C0);
    tag[0] = 0x3000000A;
    tag[1] = (u32) (base + 0x3E0);
    tag[2] = 0x01000404;
    tag[3] = 0x10000000;
    tag[8] = 0;
    tag[9] = 0;
    tag[10] = 0;
    tag[11] = 0x6C090000;
    tag[4] = 0x3000000A;
    tag[5] = (u32) (base + 0x480);
    tag[6] = 0x01000404;
    tag[7] = 0x10000000;
    tag = (u32*) (base + 0x480);
    tag[0] = 0;
    tag[1] = 0;
    tag[2] = 0;
    tag[3] = 0x6C090000;
    setupMatrices((MTXPACKET2*) pkt, (MTXPACKET*) (base + 0x3E0), (MTXPACKET*) (base + 0x480));
    pb_win_setup_pending = 0;
}


/* 0x800C92B8 */
static void setupMatrices(MTXPACKET2* vinit, MTXPACKET* g_clip, MTXPACKET* s_clip)
{
    PBGLOBAL* g = pbg;
    PBWINDOW* w;

    w = g->cwin_p;
    sceVu0MulMatrix(w->world_npc, w->projection, w->camera);
    w = g->cwin_p;
    sceVu0MulMatrix(w->world_screen, w->viewport, w->world_npc);
    w = g->cwin_p;
    sceVu0MulMatrix(w->world_clip, w->clipport, w->world_npc);
    sceVu0CopyVector(vinit->clip2npc, g->cwin_p->clip2npc);
    sceVu0CopyVector(g_clip->clip2npc, g->cwin_p->clip2npc);
    sceVu0CopyVector(s_clip->clip2npc, unit_vec4);
    sceVu0CopyVector(vinit->npc2screen[0], g->cwin_p->npc2screen[0]);
    sceVu0CopyVector(g_clip->npc2screen[0], g->cwin_p->npc2screen[0]);
    sceVu0CopyVector(s_clip->npc2screen[0], g->cwin_p->npc2screen[0]);
    sceVu0CopyVector(vinit->npc2screen[1], g->cwin_p->npc2screen[1]);
    sceVu0CopyVector(g_clip->npc2screen[1], g->cwin_p->npc2screen[1]);
    sceVu0CopyVector(s_clip->npc2screen[1], g->cwin_p->npc2screen[1]);
    sceVu0CopyVector(vinit->clip2screen[0], g->cwin_p->clip2screen[0]);
    sceVu0CopyVector(g_clip->clip2screen[0], g->cwin_p->clip2screen[0]);
    sceVu0CopyVector(s_clip->clip2screen[0], g->cwin_p->npc2screen[0]);
    sceVu0CopyVector(vinit->clip2screen[1], g->cwin_p->clip2screen[1]);
    sceVu0CopyVector(g_clip->clip2screen[1], g->cwin_p->clip2screen[1]);
    sceVu0CopyVector(s_clip->clip2screen[1], g->cwin_p->npc2screen[1]);
    sceVu0CopyMatrix(vinit->mtx, g->cwin_p->world_clip);
    sceVu0CopyMatrix(g_clip->mtx, g->cwin_p->world_clip);
    sceVu0CopyMatrix(s_clip->mtx, g->cwin_p->world_npc);
}


static inline f32 pbAtan2Ordered(f32 x, f32 z)
{
    return atan2(x, z);
}

static inline f32 pbAtanf(f32 x)
{
    return atan(x);
}

/* sqrtf: MSL math.h's inline wrapper (Newton steps from frsqrte), as in
 * pb_objregs.cpp. */
static inline f32 sqrtf(f32 x) {
    static const f64 _half = 0.5;
    static const f64 _three = 3.0;
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = _half * guess * (_three - guess * guess * x);
        guess = _half * guess * (_three - guess * guess * x);
        guess = _half * guess * (_three - guess * guess * x);
        guess = _half * guess * (_three - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}

/* 0x800C9448: positional light packets + camera pitch/yaw */
void pbCameraUpdate(u32 *pkt)
{
    PBGLOBAL* g = pbg;
    int ri;
    int pi;
    PBPOSLIGHT* l;
    PBPOSLIGHTVU* pk;
    int count;
    f32 one;
    f32 fz, fx;
    f32 len;

    count = 0;
    ri = 0;
    pi = 0;
    one = 1.0f;
    for (l = g->attribute_p->plight_list; l != 0; l = l->next) {
        pk = (PBPOSLIGHTVU*) ((u8*) g->attribute_p + pi + ATTR_PLIGHTS_VU); /* plights_vu; the field form orders the adds differently */
        sceVu0CopyVectorXYZ(pk->pos, l->pos);
        sceVu0ScaleVectorXYZ(pk->color, l->color, 128.0f);
        pk->k = one / (l->radius * l->radius);
        pk->intensity = l->atten * g->attribute_p->scale_plights;
        *(f32*) ((u8*) g->attribute_p + ri + ATTR_PLIGHTS_RADIUS) = l->radius; /* plights_radius; as above */
        count++;
        ri += 4;
        pi += 0x20;
    }
    g->attribute_p->nplights = count;

    fx = g->cwin_p->cam_look[0];
    fz = g->cwin_p->cam_look[2];
    fx = fx * fx;
    fz = fz * fz;
    len = sqrtf(fx + fz);
    g->cwin_p->cam_pitch = pbAtanf(g->cwin_p->cam_look[1] / len);
    g->cwin_p->cam_yaw = pbAtan2Ordered(g->cwin_p->cam_look[0], g->cwin_p->cam_look[2]);
    g->cwin_p->cam_pitch *= 0.31830988614222805;
    g->cwin_p->cam_yaw *= 0.15915494307111402;
    if (pb_print_cam_ang != 0) {
        cnt = cnt + 1;
        if (cnt > 0x14) {
            cnt = 0;
            LogfilePrintf("=== cam_pitch/yaw = %4.2Lf  %4.2Lf\n",
                               (double) g->cwin_p->cam_pitch,
                               (double) g->cwin_p->cam_yaw);
        }
    }
}
/* needs dont_inline on: stops MBSetCurrentWindow and pbInitWindow from inlining MBWindowClip ; no pragma-free source found */
#pragma dont_inline on

/* 0x800C9638 */
void pbCameraCalc(void)
{
    PBGLOBAL* g = pbg;
    PBWINDOW* w;

    sceSamp0Normalize(g->cwin_p->cam_look, g->cwin_p->cam_look);
    w = g->cwin_p;
    sceVu0CameraMatrix(w->camera, w->cam_pos, w->cam_look, w->cam_up);
    w = g->cwin_p;
    sceSamp0RotCameraMatrix(gCameraMtx, w->cam_pos, w->cam_look, w->cam_up);
    sceVu0InversMatrix(g->cwin_p->icamera, g->cwin_p->camera);
    g->cwin_p->cam_dirty = 0;
}

/* 0x800C96C0 */
void pbInitCamera(f32* pos, f32* look)
{
    PBGLOBAL* g = pbg;

    g->cwin_p->cam_pos[0] = pos[0];
    g->cwin_p->cam_pos[1] = pos[1];
    g->cwin_p->cam_pos[2] = pos[2];
    g->cwin_p->cam_look[0] = look[0];
    g->cwin_p->cam_look[1] = look[1];
    g->cwin_p->cam_look[2] = look[2];
    g->cwin_p->cam_dirty = 1;
}

/* 0x800C971C */
void MBWindowClip(f32 clip_width, f32 clip_height, f32 near_z, f32 far_z)
{
    PBGLOBAL* g = pbg;

    if (clip_width == 0.0) {
        clip_width = 4095.0f;
    }
    if (clip_height == 0.0) {
        clip_height = 4095.0f;
    }
    g->cwin_p->near_z = near_z;
    g->cwin_p->far_z = far_z;
    g->cwin_p->clip_width = clip_width;
    g->cwin_p->clip_height = clip_height;
    g->cwin_p->proj_dirty = 1;
}

/* 0x800C9770 */
void MBWindowProjection(f32 view_angle_horiz, f32 aspect)
{
    PBGLOBAL* g = pbg;

    if (aspect <= 0.0f) {
        aspect = 1.0f;
    }
    g->cwin_p->aspect = aspect;
    g->cwin_p->view_angle_horiz = view_angle_horiz;
    g->cwin_p->proj_dirty = 1;
}

/* 0x800C97A8 */
void MBWindowViewport(f32 left, f32 right, f32 top, f32 bottom)
{
    PBGLOBAL* g = pbg;

    g->cwin_p->left = left;
    g->cwin_p->right = right;
    g->cwin_p->top = top;
    g->cwin_p->bottom = bottom;
    g->cwin_p->proj_dirty = 1;
}

/* 0x800C97DC: selects/initializes the current window. The viewport,
   projection and camera resets are written out, not called: under
   dont_inline a call stays a `bl`. MBWindowClip is a real call. */
void MBSetCurrentWindow(void)
{
    PBGLOBAL* g = pbg;

    if (g->window_p == 0) {
        g->window_p = &pb_global_window;
    }
    g->window_p->list = window_list;
    g->window_p->count = 1;
    g->window_p->current_vu0_code = 0;
    g->window_p->current_vu1_code = 0;
    g = pbg;
    if (g->window_p->count <= 0) {
        Errorf("MBSetCurrentWindow: Bad window id.\n");
    } else {
        g->cwin_p = g->window_p->list;
        *gCurWindowMirror = g->window_p->list;
    }
    g = pbg;
    if (g->cwin_p == 0) {
        g->cwin_p = g->window_p->list;
    }
    /* MBWindowViewport(0,0,0,0) */
    g = pbg;
    g->cwin_p->left = 0.0f;
    g->cwin_p->right = 0.0f;
    g->cwin_p->top = 0.0f;
    g->cwin_p->bottom = 0.0f;
    g->cwin_p->proj_dirty = 1;
    /* MBWindowProjection(90, 1) */
    g = pbg;
    g->cwin_p->aspect = 1.0f;
    g->cwin_p->view_angle_horiz = 90.0f;
    g->cwin_p->proj_dirty = 1;
    MBWindowClip(2047.0f, 2047.0f, 1.0f, 65536.0f);
    /* camera defaults: pos 0, look -z, up +y */
    g = pbg;
    g->cwin_p->cam_pos[0] = 0.0f;
    g->cwin_p->cam_pos[1] = 0.0f;
    g->cwin_p->cam_pos[2] = 0.0f;
    g->cwin_p->cam_pos[3] = 0.0f;
    g->cwin_p->cam_look[0] = 0.0f;
    g->cwin_p->cam_look[1] = 0.0f;
    g->cwin_p->cam_look[2] = -1.0f;
    g->cwin_p->cam_look[3] = 0.0f;
    g->cwin_p->cam_up[0] = 0.0f;
    g->cwin_p->cam_up[1] = 1.0f;
    g->cwin_p->cam_up[2] = 0.0f;
    g->cwin_p->cam_up[3] = 1.0f;
}

/* 0x800C9978: unconditional variant of the window init/reset */
void pbInitWindow(void)
{
    PBGLOBAL* g = pbg;

    g->window_p = &pb_global_window;
    g->window_p->list = window_list;
    g->window_p->count = 1;
    g->window_p->current_vu0_code = 0;
    g->window_p->current_vu1_code = 0;
    g = pbg;
    if (g->window_p->count <= 0) {
        Errorf("MBSetCurrentWindow: Bad window id.\n");
    } else {
        g->cwin_p = g->window_p->list;
        *gCurWindowMirror = g->window_p->list;
    }
    g = pbg;
    if (g->cwin_p == 0) {
        g->cwin_p = g->window_p->list;
    }
    /* MBWindowViewport(0,0,0,0) */
    g = pbg;
    g->cwin_p->left = 0.0f;
    g->cwin_p->right = 0.0f;
    g->cwin_p->top = 0.0f;
    g->cwin_p->bottom = 0.0f;
    g->cwin_p->proj_dirty = 1;
    /* MBWindowProjection(90, 1) */
    g = pbg;
    g->cwin_p->aspect = 1.0f;
    g->cwin_p->view_angle_horiz = 90.0f;
    g->cwin_p->proj_dirty = 1;
    MBWindowClip(2047.0f, 2047.0f, 1.0f, 65536.0f);
    /* camera defaults: pos 0, look -z, up +y */
    g = pbg;
    g->cwin_p->cam_pos[0] = 0.0f;
    g->cwin_p->cam_pos[1] = 0.0f;
    g->cwin_p->cam_pos[2] = 0.0f;
    g->cwin_p->cam_pos[3] = 0.0f;
    g->cwin_p->cam_look[0] = 0.0f;
    g->cwin_p->cam_look[1] = 0.0f;
    g->cwin_p->cam_look[2] = -1.0f;
    g->cwin_p->cam_look[3] = 0.0f;
    g->cwin_p->cam_up[0] = 0.0f;
    g->cwin_p->cam_up[1] = 1.0f;
    g->cwin_p->cam_up[2] = 0.0f;
    g->cwin_p->cam_up[3] = 1.0f;
}

/* .bss. These are defined after all uses, so MWCC lays them out in reverse
 * definition order (window_list first). The five packet objects after the window
 * (hdr0/hdr1/quad0/quad1/pkt of the PBWINSTATIC view) take the Xbox
 * pb_window.obj data names whose sizes they match one for one (Xbox address
 * gaps 0x10, 0x10, 0xA0, 0xA0, 0x1E0). scrn before gard follows the Xbox
 * address order and the contents: quad0 gets the window's world_clip, quad1
 * world_npc with the default clip2npc. They are reached only through the
 * window_list-based view, so config.yml force_active keeps mwld from stripping
 * them. */
/* PC: the same order in one block (GC_ORDERED_BSS, types.h), since pbProjCalc and
 * pbCameraCalc reach all of them through the PBWINSTATIC view of window_list */
f32 gPerspProjMtx[4][4] GC_ORDERED_BSS(gdlwin, 11);
f32 gCameraMtx[4][4] GC_ORDERED_BSS(gdlwin, 10);
PBGLOBAL_WINDOW pb_global_window GC_ORDERED_BSS(gdlwin, 09);
f32 gLightDirMtx[4][4] GC_ORDERED_BSS(gdlwin, 08);
f32 gLightColorMtx[4][4] GC_ORDERED_BSS(gdlwin, 07);
u32 vinit_static[0x78] GC_ORDERED_BSS(gdlwin, 06);
u32 pb_gard_clip_mtx_pkt[40] GC_ORDERED_BSS(gdlwin, 05);
u32 pb_scrn_clip_mtx_pkt[40] GC_ORDERED_BSS(gdlwin, 04);
u32 pb_gard_clip_mtx_ref[4] GC_ORDERED_BSS(gdlwin, 03);
u32 pb_scrn_clip_mtx_ref[4] GC_ORDERED_BSS(gdlwin, 02);
PBWINDOW window_list[1] GC_ORDERED_BSS(gdlwin, 01);
#ifdef PLATFORM_PC
typedef char pc_pbwindow_size[sizeof(PBWINDOW) == 0x3C0 && sizeof(PBGLOBAL_WINDOW) == 0xC + sizeof(void*) + (sizeof(void*) - 4) ? 1 : -1];
void OSPanic(const char* file, int line, const char* msg, ...);
__attribute__((constructor)) static void pc_check_win_block(void) {
    if (!GC_AT_OFFSET(window_list, offsetof(PBWINSTATIC, projD3D), gPerspProjMtx) ||
        !GC_AT_OFFSET(window_list, offsetof(PBWINSTATIC, hdr0), pb_scrn_clip_mtx_ref) ||
        !GC_AT_OFFSET(window_list, offsetof(PBWINSTATIC, list), &pb_global_window))
        OSPanic("pb_window.c", 0, "window block layout differs from the GameCube");
}
#endif
