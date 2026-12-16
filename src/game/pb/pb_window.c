/* pb_window.c -- Midway's window/camera/projection layer (pb_window.obj on
 * Xbox, 26 fns; the GCN build keeps 15). Function names from shell3D.pdb;
 * PBWINDOW layout matches the Xbox PDB struct field-for-field.
 * WIP: pbProjCalc/pbWinSetup still retain matching residuals.
 */

#include "types.h"
#include "game/pbwindow.h"


typedef float f32;

void sceSamp0Normalize(f32* v0, f32* v1);
void sceSamp0RotCameraMatrix(f32* m, f32* p, f32* zd, f32* yd);
void sceSamp0CopyMatrix34(f32* m0, f32* m1);
void mat44LookAt__FR5mat44R4vec4R4vec4R4vec4(void* m, void* p, void* zd, void* yd);
void mat44InvRigid__FR5mat44R5mat44(void* d, void* s);
void mat44Mult__FR5mat44R5mat44R5mat44(void* d, void* a, void* b);
#define mat44LookAt mat44LookAt__FR5mat44R4vec4R4vec4R4vec4
#define mat44InvRigid mat44InvRigid__FR5mat44R5mat44
#define mat44Mult mat44Mult__FR5mat44R5mat44R5mat44
float atan(float x);
float atan2(float y, float x);
float sin(float x);
float cos(float x);
void ErrorPrintf(const char* fmt, ...);
void __as__4vec4FRC4vec4(void* d, const void* s);   /* vec4::operator= */
void __as__4vec3FRC4vec3(void* d, const void* s);   /* vec3::operator= */
void __as__5mat44FRC5mat44(void* d, const void* s); /* mat44::operator= */
void vec3Scale__FR4vec3R4vec3f(void* d, void* v, f32 s);
void identity__5mat44Fv(void* m); /* mat44::identity */
void bulletproof_printf(const char* fmt, ...);


/* PBWINDOW / FIX115 now live in include/game/pbwindow.h */

/* VU1NEWMTXPACKET heritage: matrix packet as consumed by the renderer */
typedef struct MTXPACKET {
    u32 hdr[4];            /* 0x00 */
    f32 mtx[4][4];         /* 0x10 */
    f32 clip2npc[4];       /* 0x50 */
    f32 npc2screen[2][4];  /* 0x60 */
    f32 clip2screen[2][4]; /* 0x80 */
} MTXPACKET;

/* main window packet variant with a larger header */
typedef struct MTXPACKET2 {
    u32 hdr[8];            /* 0x00 */
    f32 mtx[4][4];         /* 0x20 */
    f32 clip2npc[4];       /* 0x60 */
    f32 npc2screen[2][4];  /* 0x70 */
    f32 clip2screen[2][4]; /* 0x90 */
} MTXPACKET2;


/* positional light node */
typedef struct PBLIGHT {
    f32 color[4];          /* 0x00 (scaled by 128 into the packet) */
    f32 pos[4];            /* 0x10 */
    f32 radius;            /* 0x20 */
    f32 intensity;         /* 0x24 */
    struct PBLIGHT* next;  /* 0x28 */
} PBLIGHT;

typedef struct PBLIGHTPKT {
    f32 pos[3];    /* 0x00 */
    f32 invR2;     /* 0x0C */
    f32 color[3];  /* 0x10 */
    f32 intensity; /* 0x1C */
} PBLIGHTPKT; /* 0x20 */

typedef struct PBLIGHTBLOCK {
    u8 unk0[0x98];
    f32 ambient;        /* 0x98 */
    s32 dirCount;       /* 0x9C */
    s32 posCount;       /* 0xA0 */
    f32 ambientRow[4];  /* 0xA4 */
    PBLIGHT* posHead;   /* 0xB4 */
    u8 unkB8[4];        /* 0xB8 */
    u8 dirBase[0x20];   /* 0xBC (dir nodes, stride 0x20, vec at +0x10) */
    PBLIGHTPKT pkt[12]; /* 0xDC */
    f32 radius[12];     /* 0x25C */
} PBLIGHTBLOCK;

typedef struct PBWINDEBUG {
    s32 enable;     /* 0x00 */
    s32 no_view_cull;    /* 0x04 */
    s32 scissor_fullscreen;  /* 0x08 */
    f32 win_scrn_scale;     /* 0x0C */
    f32 clip_scrn_scale; /* 0x10 */
    u8 unk14[0xC];
    f32 x_scale;    /* 0x20 */
    f32 y_scale;    /* 0x24 */
    f32 x_offset;   /* 0x28 */
    f32 y_offset;   /* 0x2C */
} PBWINDEBUG;
extern f32 gScreenData[];     /* gScreenData ([3] = aspect @8025EE70) */
typedef struct PBSCREEN {
    u32 flags;   /* 0x00 */
    u8 pad[0x1C];
    s32 w;       /* 0x20 */
    s32 h;       /* 0x24 */
    u8 pad2[8];
    s32 w2;      /* 0x30 */
    s32 h2;      /* 0x34 */
    f32 xoff;    /* 0x38 */
    f32 yoff;    /* 0x3C */
    s32 dirty;   /* 0x40 */
} PBSCREEN;

/* PBWINLIST / PBWINGLOBALS / PBWINSTATIC and the gWinGlobals / gCurWindowMirror
 * / gDefaultWinList / gWindows / gCameraMtx externs now live in
 * include/game/pbwindow.h */

/* --- module data --- */
/* .data */
PBWINDEBUG wdb = {
    0, 1, 1, 0.5f, 0.8f, { 0x00, 0xFF, 0xFF, 0xFF, 0x00, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01 },
    1.0f, 1.0f, 0.0f, 0.0f,
};
f32 blacklight[8] = { 0 };   /* default dir-light node (vec at +0x10) */
f32 gClip2NpcDefault[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

/* .sdata */
PBWINDEBUG* gWinDebug = &wdb;

/* .sbss (reverse definition order) */
f32 gVpScaleY;
int cnt;
int print_cam_angles;

extern u32 gWinDefault; /* pbutils.c */

void pbCloseWindow(void);
void pbSetDefaultWindow(void);
void pbUpdateMatricies(void);
static void debugScissor(u32* p);
void pbProjCalc(void);
void pbWinSetup(void);
void pbCameraUpdate();
static void setupMatrices(MTXPACKET2* p0, MTXPACKET* p1, MTXPACKET* p2);
void pbResetDORegs(void);
u32* pbSPBufMalloc(void);
extern int pb_spr_use_freelist;     /* use-allocated-packet flag */
extern int pb_win_setup_pending;     /* cleared at end of pbWinSetup */
extern int gWinPacketEnd;     /* packet buffer end (sbss) */
extern int gWinPacketBase;     /* packet buffer base (sbss) */
void mat44InvBasis__FR5mat44R4vec4R4vec4R4vec4(void* m, void* a, void* b, void* c);
void mat44SetRows__FR5mat44R4vec4R4vec4R4vec4R4vec4(void* m, void* a, void* b, void* c, void* d);
void pbCameraCalc(void);
void pbInitCamera(f32* pos, f32* look);
void MBWindowClip(f32 w, f32 h, f32 nearz, f32 farz);
void MBWindowProjection(f32 angle, f32 aspect);
void MBWindowViewport(f32 l, f32 r, f32 t, f32 b);
void MBSetCurrentWindow(void);
void pbInitWindow(void);

/* The window-defaults reset that MBSetCurrentWindow and pbInitWindow both
   paste out inline further down this file (see the "written out inline
   (Midway paste style)" note on MBSetCurrentWindow).  In the original TU
   this body is a real static helper defined HERE, ahead of every other
   function: mwld dead-strips its out-of-line copy because both callers
   inlined it, which is why it contributes no .text to the linked image,
   but MWCC still walks it first and so it is what CREATES the leading
   .sdata2 constant-pool entries (0.0f, 1.0f, 90.0f, 2047.0f, 0.0, 4095.0f,
   65536.0f, in that order).  Its position is load-bearing: MWCC lays the
   pool out strictly in creation order, and without this function the pool
   is emitted in debugScissor-first order, which needs two 4-byte alignment
   pads and comes out 0x78 bytes instead of the target's 0x70.  Do not
   reorder or delete it without re-checking
   `python tools/gdl/datadiff.py game/pb/pb_window --sections`. */
static void pbWindowDefaults(void)
{
    PBWINGLOBALS* g = gWinGlobals;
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

/* 0x800C8294 */
void pbCloseWindow(void)
{
    PBWINGLOBALS* g = gWinGlobals;

    if (g->utils_p != 0) {
        return;
    }
    g->utils_p = &gWinDefault;
}

/* 0x800C82B0 */
void pbSetDefaultWindow(void)
{
    gWinGlobals->utils_p = &gWinDefault;
}

/* 0x800C82C0 */
void pbUpdateMatricies(void)
{
    PBWINGLOBALS* g;
    PBWINDOW* w;

    pbProjCalc();
    g = gWinGlobals;
    /* pbCameraCalc, written out (original pastes the body) */
    sceSamp0Normalize(g->cwin_p->cam_look, g->cwin_p->cam_look);
    w = g->cwin_p;
    mat44LookAt(w->camera, w->cam_pos, w->cam_look, w->cam_up);
    w = g->cwin_p;
    sceSamp0RotCameraMatrix((f32*) gCameraMtx, w->cam_pos, w->cam_look, w->cam_up);
    mat44InvRigid(g->cwin_p->icamera, g->cwin_p->camera);
    g->cwin_p->cam_dirty = 0;
    g = gWinGlobals;
    w = g->cwin_p;
    mat44Mult(w->world_npc, w->projection, w->camera);
    w = g->cwin_p;
    mat44Mult(w->world_screen, w->viewport, w->world_npc);
    w = g->cwin_p;
    mat44Mult(w->world_clip, w->clipport, w->world_npc);
}

/* 0x800C838C: debug window scissor override */
static void debugScissor(u32* p)
{
    PBWINGLOBALS* g = gWinGlobals;
    s32 mode;
    int x0, x1, y0, y1;
    f32 s1, s2;
    f32 fx0, fx1, fy0, fy1;
    u8 unused[8];

    mode = gWinDebug->enable;
    if (mode != 0) {
        if (gWinDebug->scissor_fullscreen != 0) {
            x0 = 0;
            y0 = 0;
            x1 = ((PBSCREEN*) g->frame_p)->w;
            y1 = ((PBSCREEN*) g->frame_p)->h;
        } else {
            if (gWinDebug->win_scrn_scale) {
                if (mode != 0) {
                    s1 = (f32) (0.5 * (1.0 - (double) gWinDebug->win_scrn_scale));
                    if (0.0 != (double) gWinDebug->win_scrn_scale) {
                        s2 = 1.0f - s1;
                        fx0 = (f32) ((PBSCREEN*) g->frame_p)->w * s1;
                        fx1 = (f32) ((PBSCREEN*) g->frame_p)->w * s2;
                        fy0 = (f32) ((PBSCREEN*) g->frame_p)->h * s1;
                        fy1 = (f32) ((PBSCREEN*) g->frame_p)->h * s2;
                    }
                }
                x0 = (s32) fx0;
                x1 = (s32) fx1;
                y0 = (s32) fy0;
                y1 = (s32) fy1;
            }
        }
        p[0x70] = x0 | (x1 << 16);
        p[0x71] = y0 | (y1 << 16);
        p[0x74] = x0 | (x1 << 16);
        p[0x75] = y0 | (y1 << 16);
    }
}

/* The aspect-ratio step that pbProjCalc pastes out inline further down (the
   same "written out inline" style as pbWindowDefaults and pbCameraCalc): the
   window's aspect scaled by the port rectangle, doubled when the screen is in
   the half-width field mode (PBSCREEN flag 2).  Its caller inlined it, so mwld
   dead-strips the out-of-line copy and it contributes no .text to the linked
   image - but MWCC still code-generates it here, and that is what CREATES the
   2.0f .sdata2 pool entry ahead of pbProjCalc's own 0.5f.  Its position
   between debugScissor and pbProjCalc is load-bearing: MWCC lays the pool out
   strictly in literal creation order (see the pbWindowDefaults note above),
   and without it 2.0f and 0.5f come out transposed at .sdata2+0x38.  Re-check
   `python tools/gdl/datadiff.py game/pb/pb_window --sections` before moving,
   editing or deleting it. */
static f32 pbAspectRatio(f32 w, f32 h)
{
    PBWINGLOBALS* g = gWinGlobals;
    f32 ratio;

    ratio = (g->cwin_p->aspect * w) / h;
    if ((((PBSCREEN*) g->frame_p)->flags & 2) != 0) {
        ratio = ratio * 2.0f;
    }
    return ratio;
}

/* debugShrink is retained by name and float-pointer signature in the Xbox
   PDB and PS2. Its six outputs are ordinary projection locals, not volatile
   device state. */
static inline void debugClip(PBWINGLOBALS* g, PBWINDEBUG* d, f32* w, f32* h)
{
    f32* zoom;
    f32 clipzoom;
    if (0.0 != (double) (clipzoom = *(zoom = &d->clip_scrn_scale))) {
        *w = (f32) ((PBSCREEN*) g->frame_p)->w * clipzoom;
        *h = (f32) ((PBSCREEN*) g->frame_p)->h * *zoom;
    }
}

static inline void debugShrink(f32* l, f32* r, f32* t,
                                   f32* b, f32* w, f32* h)
{
    PBWINGLOBALS* g = gWinGlobals;
    PBWINDEBUG* d = gWinDebug;
    if (d->enable != 0) {
        f32 sc = (f32) (0.5 * (1.0 - (double) d->win_scrn_scale));
        if (0.0 != (double) d->win_scrn_scale) {
            *l = (f32) ((PBSCREEN*) g->frame_p)->w * sc;
            *r = (f32) ((PBSCREEN*) g->frame_p)->w * (1.0f - sc);
            *t = (f32) ((PBSCREEN*) g->frame_p)->h * sc;
            *b = (f32) ((PBSCREEN*) g->frame_p)->h * (1.0f - sc);
        }
        debugClip(g, d, w, h);
    }
}

/* camera matrices for the current window */
static inline void calcMatrices(PBWINSTATIC* ws)
{
    PBWINGLOBALS* g = gWinGlobals;

    sceSamp0Normalize(g->cwin_p->cam_look, g->cwin_p->cam_look);
    mat44LookAt(g->cwin_p->camera, g->cwin_p->cam_pos, g->cwin_p->cam_look, g->cwin_p->cam_up);
    sceSamp0RotCameraMatrix((f32*) ws->camera, g->cwin_p->cam_pos, g->cwin_p->cam_look, g->cwin_p->cam_up);
    mat44InvRigid(g->cwin_p->icamera, g->cwin_p->camera);
    g->cwin_p->cam_dirty = 0;
}

/* the two small quad packets + hand-off to setupMatrices */
static inline void setupClipMtxPkt(PBWINSTATIC* ws, u32* p)
{
    ws->hdr0[0] = 0x3000000A;
    ws->hdr0[1] = (u32) ws->quad0;
    ws->hdr0[2] = 0x01000404;
    ws->hdr0[3] = 0x10000000;
    ws->quad0[0] = 0;
    ws->quad0[1] = 0;
    ws->quad0[2] = 0;
    ws->quad0[3] = 0x6C090000;
    ws->hdr1[0] = 0x3000000A;
    ws->hdr1[1] = (u32) ws->quad1;
    ws->hdr1[2] = 0x01000404;
    ws->hdr1[3] = 0x10000000;
    ws->quad1[0] = 0;
    ws->quad1[1] = 0;
    ws->quad1[2] = 0;
    ws->quad1[3] = 0x6C090000;
    setupMatrices((MTXPACKET2*) p, (MTXPACKET*) ws->quad0, (MTXPACKET*) ws->quad1);
}

/* Xbox PDB type 0x37F3: 50 floats, 200 bytes. The GC projection local
   starts at SP+0x1C; every accessed field agrees with the recorded offset.
   cp_tx/cp_ty/cp_tz are genuine, unused fields, not added frame filler. */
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


/* PDB calcZoom parameter pv has CodeView type 0x403 (void*), also
   corroborated by the PS2 helper. The opaque entry point is original API,
   not an invented allocation wrapper; its local view is PROJCALCINFO. */
static inline void calcZoom(void* pv)
{
    PROJCALCINFO* p = (PROJCALCINFO*) pv;
    if (gWinDebug->enable == 2) {
        f32 t1 = p->vp_sx;
        f32 t2 = p->vp_sy;
        p->vp_sx = t1 * gWinDebug->x_scale;
        p->vp_sy = p->vp_sy * gWinDebug->y_scale;
        {
            PBWINDEBUG* d = gWinDebug;
            f32 ex = d->x_scale - 1.0f;
            f32 ey = d->y_scale - 1.0f;
            ex -= 2.0f * d->x_offset;
            ey -= 2.0f * d->y_offset;
            p->vp_tx = p->vp_tx + t1 * ex;
            p->vp_ty = p->vp_ty + t2 * ey;
        }
    }
}

/* 0x800C84CC: rebuilds scissor, projection, viewport, clipport,
   clip_screen and the screen-space quads from the window parameters. */
void pbProjCalc(void)
{
  PBWINGLOBALS *g = gWinGlobals;
  PBWINSTATIC *ws = (PBWINSTATIC *) gWindows;
  PROJCALCINFO p;
  u8 argpad[4];
  p.frm_width = (f32) ((PBSCREEN *) g->frame_p)->w;
  p.frm_height = (f32) ((PBSCREEN *) g->frame_p)->h;
  p.left_x = g->cwin_p->left + ((g->cwin_p->left < 0.0f) ? p.frm_width : 0.0f);
  p.right_x = ((g->cwin_p->right < 0.0f) ? 0.0f : p.frm_width) - g->cwin_p->right;
  p.top_y = g->cwin_p->top + ((g->cwin_p->top < 0.0f) ? p.frm_height : 0.0f);
  p.bottom_y = ((g->cwin_p->bottom < 0.0f) ? 0.0f : p.frm_height) - g->cwin_p->bottom;
  p.view_angle_horiz = g->cwin_p->view_angle_horiz;
  p.clip_width = g->cwin_p->clip_width;
  p.clip_height = g->cwin_p->clip_height;
  p.zmin = (f32) ((PBSCREEN *) g->frame_p)->w2;
  p.zmax = (f32) ((PBSCREEN *) g->frame_p)->h2;
  p.FarPlane = g->cwin_p->far_z;
  p.NearPlane = g->cwin_p->near_z;
  g->cwin_p->scissor[0].i = (s32) p.left_x;
  g->cwin_p->scissor[1].i = (s32) p.right_x;
  g->cwin_p->scissor[2].i = (s32) p.top_y;
  g->cwin_p->scissor[3].i = (s32) p.bottom_y;
  if (gWinDebug->enable != 0)
  {
    debugShrink(&p.left_x, &p.right_x, &p.top_y, &p.bottom_y, &p.clip_width, &p.clip_height);
  }
  p.win_width = p.right_x - p.left_x;
  p.win_height = p.bottom_y - p.top_y;
  p.center_x = 0.5f * ((p.left_x + p.right_x) - p.frm_width);
  p.center_y = 0.5f * ((p.top_y + p.bottom_y) - p.frm_height);
  p.center_x = p.center_x + ((PBSCREEN *) g->frame_p)->xoff;
  p.center_y = p.center_y + ((PBSCREEN *) g->frame_p)->yoff;
  p.aspect = (g->cwin_p->aspect * p.win_width) / p.win_height;
  if ((((PBSCREEN *) g->frame_p)->flags & 2) != 0)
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
  identity__5mat44Fv(g->cwin_p->projection);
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
  if (gWinDebug->enable != 0)
  {
    calcZoom(&p);
  }
  identity__5mat44Fv(g->cwin_p->viewport);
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
  identity__5mat44Fv(g->cwin_p->clipport);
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
  identity__5mat44Fv(g->cwin_p->clip_screen);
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
  mat44Mult__FR5mat44R5mat44R5mat44(g->cwin_p->view_screen, g->cwin_p->viewport, g->cwin_p->projection);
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
  ((PBSCREEN *) g->frame_p)->dirty = 0;
}


/* 0x800C8E4C: builds the frame's matrix packet (GIF-tag heritage),
   scissor words, directional light matrices, camera matrices and the two
   small quad packets, then hands everything to setupMatrices. */
static inline void getLights(PBWINGLOBALS* g, f32** lights)
{
    s32 i;

    for (i = 0; i < ((PBLIGHTBLOCK*) g->attribute_p)->dirCount; i++) {
        lights[i] = (f32*) (((PBLIGHTBLOCK*) g->attribute_p)->dirBase + i * 0x20);
    }
    for (; i < 3; i++) {
        lights[i] = blacklight;
    }
}

void pbWinSetup(void)
{
    u8* base = (u8*) gWindows;
    PBWINGLOBALS* g = gWinGlobals;
    u32* pkt;
    PBSCREEN* o = (PBSCREEN*) g->cfrm_p;
    u32* tag;
    f32* lights[3];

    pbResetDORegs();
    if (pb_spr_use_freelist != 0) {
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
    pkt[0x134 / 4] = o->w;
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
        PBSCREEN* v = (PBSCREEN*) g->frame_p;
        s32 x0 = (s32) g->cwin_p->left;
        s32 x1 = (s32) (v->w - g->cwin_p->right);
        s32 y0 = (s32) g->cwin_p->top;
        s32 y1 = (s32) (v->h - g->cwin_p->bottom);

        if ((s32) g->cwin_p->left < 0) {
            x0 = 0;
        }
        if (x0 > v->w) {
            x0 = v->w;
        }
        if (x1 < x0) {
            x1 = x0;
        }
        if (x1 > v->w) {
            x1 = v->w;
        }
        if (y0 < 0) {
            y0 = 0;
        }
        if (y0 > v->h) {
            y0 = v->h;
        }
        if (y1 < y0) {
            y1 = y0;
        }
        if (y1 > v->h) {
            y1 = v->h;
        }
        pkt[0x1C0 / 4] = x0 | (x1 << 16);
        pkt[0x1C4 / 4] = y0 | (y1 << 16);
        pkt[0x1D0 / 4] = x0 | (x1 << 16);
        pkt[0x1D4 / 4] = y0 | (y1 << 16);
    }
    if (gWinDebug->enable != 0) {
        debugScissor(pkt);
    }
    pbProjCalc();

    g = gWinGlobals;
    getLights(g, lights);
    mat44InvBasis__FR5mat44R4vec4R4vec4R4vec4(pkt + 0xB0 / 4, lights[0] + 4, lights[1] + 4, lights[2] + 4);
    mat44SetRows__FR5mat44R4vec4R4vec4R4vec4R4vec4(pkt + 0xF0 / 4, lights[0], lights[1], lights[2], ((PBLIGHTBLOCK*) g->attribute_p)->ambientRow);
    sceSamp0CopyMatrix34((f32*) (base + 0x740), (f32*) (pkt + 0xB0 / 4));
    __as__5mat44FRC5mat44(base + 0x700, pkt + 0xF0 / 4);
    pbCameraUpdate(pkt);

    {
        PBWINGLOBALS* p = gWinGlobals;

        sceSamp0Normalize(p->cwin_p->cam_look, p->cwin_p->cam_look);
        mat44LookAt__FR5mat44R4vec4R4vec4R4vec4(p->cwin_p->camera, p->cwin_p->cam_pos, p->cwin_p->cam_look, p->cwin_p->cam_up);
        sceSamp0RotCameraMatrix((f32*) (base + 0x790), p->cwin_p->cam_pos, p->cwin_p->cam_look, p->cwin_p->cam_up);
        mat44InvRigid__FR5mat44R5mat44(p->cwin_p->icamera, p->cwin_p->camera);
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
static void setupMatrices(MTXPACKET2* p0, MTXPACKET* p1, MTXPACKET* p2)
{
    PBWINGLOBALS* g = gWinGlobals;
    PBWINDOW* w;

    w = g->cwin_p;
    mat44Mult(w->world_npc, w->projection, w->camera);
    w = g->cwin_p;
    mat44Mult(w->world_screen, w->viewport, w->world_npc);
    w = g->cwin_p;
    mat44Mult(w->world_clip, w->clipport, w->world_npc);
    __as__4vec4FRC4vec4(p0->clip2npc, g->cwin_p->clip2npc);
    __as__4vec4FRC4vec4(p1->clip2npc, g->cwin_p->clip2npc);
    __as__4vec4FRC4vec4(p2->clip2npc, gClip2NpcDefault);
    __as__4vec4FRC4vec4(p0->npc2screen[0], g->cwin_p->npc2screen[0]);
    __as__4vec4FRC4vec4(p1->npc2screen[0], g->cwin_p->npc2screen[0]);
    __as__4vec4FRC4vec4(p2->npc2screen[0], g->cwin_p->npc2screen[0]);
    __as__4vec4FRC4vec4(p0->npc2screen[1], g->cwin_p->npc2screen[1]);
    __as__4vec4FRC4vec4(p1->npc2screen[1], g->cwin_p->npc2screen[1]);
    __as__4vec4FRC4vec4(p2->npc2screen[1], g->cwin_p->npc2screen[1]);
    __as__4vec4FRC4vec4(p0->clip2screen[0], g->cwin_p->clip2screen[0]);
    __as__4vec4FRC4vec4(p1->clip2screen[0], g->cwin_p->clip2screen[0]);
    __as__4vec4FRC4vec4(p2->clip2screen[0], g->cwin_p->npc2screen[0]);
    __as__4vec4FRC4vec4(p0->clip2screen[1], g->cwin_p->clip2screen[1]);
    __as__4vec4FRC4vec4(p1->clip2screen[1], g->cwin_p->clip2screen[1]);
    __as__4vec4FRC4vec4(p2->clip2screen[1], g->cwin_p->npc2screen[1]);
    __as__5mat44FRC5mat44(p0->mtx, g->cwin_p->world_clip);
    __as__5mat44FRC5mat44(p1->mtx, g->cwin_p->world_clip);
    __as__5mat44FRC5mat44(p2->mtx, g->cwin_p->world_npc);
}


/* 0x800C9448: positional light packets + camera pitch/yaw */
static inline f32 pbAtan2Ordered(f32 x, f32 z)
{
    return atan2(x, z);
}

/* needs opt_common_subs off: without it pbCameraUpdate keeps cwin_p+72/+76 in a register (lfsu) for the cam_pitch/cam_yaw scaling, computes fx+fz into f1 plus an fmr, and creates 9 more temporaries, shifting later @N labels ; no pragma-free source found */
#pragma opt_common_subs off
void pbCameraUpdate()
{
    PBWINGLOBALS* g = gWinGlobals;
    int ri;
    int pi;
    PBLIGHT* l;
    PBLIGHTPKT* pk;
    int count;
    f32 one;
    f32 fz, fx;
    double scale;
    volatile float y;
    u8 pad1[8]; /* unused, matches original frame */

    count = 0;
    ri = 0;
    pi = 0;
    one = 1.0f;
    for (l = ((PBLIGHTBLOCK*) g->attribute_p)->posHead; l != 0; l = l->next) {
        pk = (PBLIGHTPKT*) ((u8*) g->attribute_p + pi + 0xDC);
        __as__4vec3FRC4vec3(pk->pos, l->pos);
        vec3Scale__FR4vec3R4vec3f(pk->color, l->color, 128.0f);
        pk->invR2 = one / (l->radius * l->radius);
        pk->intensity = l->intensity * ((PBLIGHTBLOCK*) g->attribute_p)->ambient;
        *(f32*) ((u8*) g->attribute_p + ri + 0x25C) = l->radius;
        count++;
        ri += 4;
        pi += 0x20;
    }
    ((PBLIGHTBLOCK*) g->attribute_p)->posCount = count;

    fx = g->cwin_p->cam_look[0];
    fz = g->cwin_p->cam_look[2];
    fx = fx * fx;
    fz = fz * fz;
    one = fx + fz;
    if (one > 0.0f) {
        double gg = __frsqrte((double) one);
        gg = 0.5 * gg * (3.0 - gg * gg * one);
        gg = 0.5 * gg * (3.0 - gg * gg * one);
        gg = 0.5 * gg * (3.0 - gg * gg * one);
        y = (float) (one * (0.5 * gg * (3.0 - gg * gg * one)));
        one = y;
    }
    g->cwin_p->cam_pitch = atan(g->cwin_p->cam_look[1] / one);
    g->cwin_p->cam_yaw = pbAtan2Ordered(g->cwin_p->cam_look[0], g->cwin_p->cam_look[2]);
    scale = 0.31830988614222805;
    one = g->cwin_p->cam_pitch;
    g->cwin_p->cam_pitch = (f32) ((double) one * scale);
    scale = 0.15915494307111402;
    one = g->cwin_p->cam_yaw;
    g->cwin_p->cam_yaw = (f32) ((double) one * scale);
    if (print_cam_angles != 0) {
        cnt = cnt + 1;
        if (cnt > 0x14) {
            cnt = 0;
            bulletproof_printf("=== cam_pitch/yaw = %4.2Lf  %4.2Lf\n",
                               (double) g->cwin_p->cam_pitch,
                               (double) g->cwin_p->cam_yaw);
        }
    }
}
#pragma opt_common_subs reset
/* needs dont_inline on: stops MBSetCurrentWindow and pbInitWindow from inlining MBWindowClip ; no pragma-free source found */
#pragma dont_inline on

/* 0x800C9638 */
void pbCameraCalc(void)
{
    PBWINGLOBALS* g = gWinGlobals;
    PBWINDOW* w;

    sceSamp0Normalize(g->cwin_p->cam_look, g->cwin_p->cam_look);
    w = g->cwin_p;
    mat44LookAt(w->camera, w->cam_pos, w->cam_look, w->cam_up);
    w = g->cwin_p;
    sceSamp0RotCameraMatrix((f32*) gCameraMtx, w->cam_pos, w->cam_look, w->cam_up);
    mat44InvRigid(g->cwin_p->icamera, g->cwin_p->camera);
    g->cwin_p->cam_dirty = 0;
}

/* 0x800C96C0 */
void pbInitCamera(f32* pos, f32* look)
{
    PBWINGLOBALS* g = gWinGlobals;

    g->cwin_p->cam_pos[0] = pos[0];
    g->cwin_p->cam_pos[1] = pos[1];
    g->cwin_p->cam_pos[2] = pos[2];
    g->cwin_p->cam_look[0] = look[0];
    g->cwin_p->cam_look[1] = look[1];
    g->cwin_p->cam_look[2] = look[2];
    g->cwin_p->cam_dirty = 1;
}

/* 0x800C971C */
void MBWindowClip(f32 w, f32 h, f32 nearz, f32 farz)
{
    PBWINGLOBALS* g = gWinGlobals;

    if (w == 0.0) {
        w = 4095.0f;
    }
    if (h == 0.0) {
        h = 4095.0f;
    }
    g->cwin_p->near_z = nearz;
    g->cwin_p->far_z = farz;
    g->cwin_p->clip_width = w;
    g->cwin_p->clip_height = h;
    g->cwin_p->proj_dirty = 1;
}

/* 0x800C9770 */
void MBWindowProjection(f32 angle, f32 aspect)
{
    PBWINGLOBALS* g = gWinGlobals;

    if (aspect <= 0.0f) {
        aspect = 1.0f;
    }
    g->cwin_p->aspect = aspect;
    g->cwin_p->view_angle_horiz = angle;
    g->cwin_p->proj_dirty = 1;
}

/* 0x800C97A8 */
void MBWindowViewport(f32 l, f32 r, f32 t, f32 b)
{
    PBWINGLOBALS* g = gWinGlobals;

    g->cwin_p->left = l;
    g->cwin_p->right = r;
    g->cwin_p->top = t;
    g->cwin_p->bottom = b;
    g->cwin_p->proj_dirty = 1;
}

/* shared body of MBSetCurrentWindow / pbInitWindow */

/* 0x800C97DC: selects/initializes the current window; the viewport/
   projection/camera resets are written out inline (Midway paste style). */
void MBSetCurrentWindow(void)
{
    PBWINGLOBALS* g = gWinGlobals;

    if (g->window_p == 0) {
        g->window_p = &gDefaultWinList;
    }
    g->window_p->list = gWindows;
    g->window_p->count = 1;
    g->window_p->current_vu0_code = 0;
    g->window_p->current_vu1_code = 0;
    g = gWinGlobals;
    if (g->window_p->count <= 0) {
        ErrorPrintf("MBSetCurrentWindow: Bad window id.\n");
    } else {
        g->cwin_p = g->window_p->list;
        *gCurWindowMirror = g->window_p->list;
    }
    g = gWinGlobals;
    if (g->cwin_p == 0) {
        g->cwin_p = g->window_p->list;
    }
    /* MBWindowViewport(0,0,0,0) */
    g = gWinGlobals;
    g->cwin_p->left = 0.0f;
    g->cwin_p->right = 0.0f;
    g->cwin_p->top = 0.0f;
    g->cwin_p->bottom = 0.0f;
    g->cwin_p->proj_dirty = 1;
    /* MBWindowProjection(90, 1) */
    g = gWinGlobals;
    g->cwin_p->aspect = 1.0f;
    g->cwin_p->view_angle_horiz = 90.0f;
    g->cwin_p->proj_dirty = 1;
    MBWindowClip(2047.0f, 2047.0f, 1.0f, 65536.0f);
    /* camera defaults: pos 0, look -z, up +y */
    g = gWinGlobals;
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
    PBWINGLOBALS* g = gWinGlobals;

    g->window_p = &gDefaultWinList;
    g->window_p->list = gWindows;
    g->window_p->count = 1;
    g->window_p->current_vu0_code = 0;
    g->window_p->current_vu1_code = 0;
    g = gWinGlobals;
    if (g->window_p->count <= 0) {
        ErrorPrintf("MBSetCurrentWindow: Bad window id.\n");
    } else {
        g->cwin_p = g->window_p->list;
        *gCurWindowMirror = g->window_p->list;
    }
    g = gWinGlobals;
    if (g->cwin_p == 0) {
        g->cwin_p = g->window_p->list;
    }
    /* MBWindowViewport(0,0,0,0) */
    g = gWinGlobals;
    g->cwin_p->left = 0.0f;
    g->cwin_p->right = 0.0f;
    g->cwin_p->top = 0.0f;
    g->cwin_p->bottom = 0.0f;
    g->cwin_p->proj_dirty = 1;
    /* MBWindowProjection(90, 1) */
    g = gWinGlobals;
    g->cwin_p->aspect = 1.0f;
    g->cwin_p->view_angle_horiz = 90.0f;
    g->cwin_p->proj_dirty = 1;
    MBWindowClip(2047.0f, 2047.0f, 1.0f, 65536.0f);
    /* camera defaults: pos 0, look -z, up +y */
    g = gWinGlobals;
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
 * definition order (gWindows first). The packet scratch after the window
 * (hdr0/hdr1/quad0/quad1/pkt of the PBWINSTATIC view; Xbox pb_window.obj has
 * pb_scrn/pb_gard_clip_mtx_ref/_pkt and vinit_static there) is reached only
 * through the gWindows-based view, so config.yml force_active keeps mwld
 * from stripping it. GUESS: its real split into objects is unknown. */
f32 gPerspProjMtx[4][4];
f32 gCameraMtx[4][4];
PBWINLIST gDefaultWinList;
f32 gLightDirMtx[4][4];
f32 gLightColorMtx[4][4];
u32 gWinPacketScratch[0xD0];
PBWINDOW gWindows[1];
