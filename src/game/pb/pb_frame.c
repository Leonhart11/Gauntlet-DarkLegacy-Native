/* game/pb/pb_frame.c: 0x800C151C-0x800C33FC. From sabishii-bit's Gauntlet decomp (game/pb/pb_frame.c), names mapped to this project's symbols. */
#include "game/ps2/fakelib.h"
#include "game/pb/pb_frame.h"
#include "game/mb/mb_font.h"
#include "game/mb/mb_blit.h"
#include "game/pb/pb_winglobals.h"
#include "game/pb/pb_global.h"
#include "game/pbwindow.h"
/* pb_frame.c -- Midway "pb" library frame / display-mode TU.
 *
 * Xbox counterpart: PB_FRAME.OBJ (shell3D.pdb: pbCloseFrame / MBInitFrameMode
 * / MBScreenWidth / MBScreenHeight / MBSetFrameMode / pbSetupFrameSize /
 * pbFrameDebugGrab / pbFrameDebugSet / pbFrameMode / pbFrameClear / ... /
 * pbSetupFrame). Confirmed by the assert literal "PB_FRAME.C:__LINE__"
 * (0x8011656C) referenced by ipbSwapBuffer.
 *
 * The GameCube build drops the PC-only debug helpers and reorders the rest;
 * the surviving static/count split does not line up with the Xbox source
 * order; names follow the Xbox PB_FRAME.OBJ functions by behaviour
 * (pbFrameMode is the 0xEF8 mode machine). The tail 0x800C33D0-0x800C33FC
 * is Xbox PB_GEOM.OBJ (pbResetGeom/pbInitGeom).
 *
 * NOTE: pbInitGlobal/pbCloseGlobal/pbSetupPBGPtrs live in the already-wired
 * pb_global.c ABOVE 0x800C33FC -- this TU stops at 0x800C33FC.
 *
 * .text 0x800C151C-0x800C33FC. Compiled -Cpp_exceptions on (cflags_demo).
 * Native code, mode-name pool, debug state, positional bindings and exception
 * records match in the source-selected DOL. The frame-buffer BSS ownership
 * and remaining raw register views are still reconstruction debt.
 */

/* ---- from types.h ---- */
#ifndef TYPES_H
#define TYPES_H

typedef signed char s8;
typedef signed short s16;
typedef signed long s32;
typedef signed long long s64;
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long u32;
typedef unsigned long long u64;

typedef volatile u8 vu8;
typedef volatile u16 vu16;
typedef volatile u32 vu32;
typedef volatile u64 vu64;
typedef volatile s8 vs8;
typedef volatile s16 vs16;
typedef volatile s32 vs32;
typedef volatile s64 vs64;

typedef float f32;
typedef double f64;
typedef volatile f32 vf32;
typedef volatile f64 vf64;

typedef int BOOL;
typedef unsigned int uint;
typedef unsigned long size_t;

#define TRUE 1
#define FALSE 0

#ifndef NULL
#define NULL 0
#endif

#ifdef __MWERKS__
#define DECL_SECT(name) __declspec(section name)
#define WEAKFUNC __declspec(weak)
#else
#define DECL_SECT(name)
#define WEAKFUNC
#endif

#define SECTION_INIT DECL_SECT(".init")

#ifdef __MWERKS__
#define ATTRIBUTE_ALIGN(n) __attribute__((aligned(n)))
#else
#define ATTRIBUTE_ALIGN(n)
#endif

#endif

/* ---- end types.h ---- */


/* projection block (gWinGlobals->proj; shared with pb_winglobals) */

/* .sbss: MWCC lays these out in reverse definition order. */
u32 pb_global_geom;
u8 pb_colclamp_on;
u32 pb_scrn_adjust_y;
u32 pb_scrn_adjust_x;
s32 pb_scrn_border_y;
s32 pb_scrn_border_x;
s32 pb_scrn_smode;
volatile u32 pb_swap_ok;
volatile u32 pb_swapping;

/* PS2 GS register layouts (Xbox PDB tGS_*), in this compiler's big-endian bit order. */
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

/* pbFrameMode support */
typedef struct P8 { u32 a; u32 b; } P8;
typedef union PBGSReg {
    u64 d;
    P8 words;
    u32 w[2];
    u16 h[4];
    u8 b[8];
    f64 f; /* copied as a whole through a float register */
    PbGSFrame frame;
    PbGSZbuf zbuf;
    PbGSPmode pmode;
    PbGSDispfb dispfb;
    PbGSDisplay display;
} PBGSReg;
/* Xbox PDB struct PBFRAMEBUF (shell3D.pdb, Size=0x200): a DMA tag, a GIF
 * tag, then a fixed A+D (address+data) register-write list -- each
 * PBGSReg[2] entry is {data, addr} for one GS privileged register, in the
 * PDB's own declared field order. GC target displacements at every touched
 * offset (ipbSwapBuffer/pbFrameDebugSet/pbFrameDebugGrab's already-matched o__pmode..
 * o2_display tail, and pbFrameMode's packet-build loop) confirm the layout
 * field-for-field. */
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
/* default frame buffers followed by the default screen block (0x450) */
struct {
    PBFRAMEBUF fb[2];
    PBGLOBAL_FRAME screen;
} double_buf;

/* Xbox PDB struct PBFRAMEOUTDB (Size=0x3c): one display output's settings. */
typedef struct PBFRAMEOUTDB {
    /* 0x00 */ u32 on;
    /* 0x04 */ u32 fbp_buf0;
    /* 0x08 */ u32 fbp_buf1;
    /* 0x0C */ u32 fbw;
    /* 0x10 */ u32 psm;
    /* 0x14 */ u32 dbx;
    /* 0x18 */ u32 dby;
    /* 0x1C */ u32 dx;
    /* 0x20 */ u32 dy;
    /* 0x24 */ u32 magh;
    /* 0x28 */ u32 magv;
    /* 0x2C */ u32 dw;
    /* 0x30 */ u32 dh;
    /* 0x34 */ f32 pixel_width_ref;
    /* 0x38 */ f32 line_height_ref;
} PBFRAMEOUTDB;

/* Xbox PDB struct PBFRAMEINFO (Size=0x90); comments give offsets within the
 * enclosing PBFRAMEDEBUG record (fdb). */
typedef struct PBFRAMEINFO {
    /* +0x18 */ s32 current_display_buf;
    /* +0x1C */ u8  alpha;
    u8 __align0[3];
    /* +0x20 */ u32 interlace;
    /* +0x24 */ u32 every_line;
    /* +0x28 */ PBFRAMEBUF* buf;
    /* +0x2C */ u8* buf_u;
    /* +0x30 */ PBFRAMEOUTDB out1;
    /* +0x6C */ PBFRAMEOUTDB out2;
} PBFRAMEINFO;

/* PBFRAMEDEBUG is the existing 176-byte fdb record. Its six switches,
 * nested 144-byte PBFRAMEINFO and trailing GS TEST word agree with the
 * Xbox PDB and the GC debug grab/set accesses. Keep the existing linker
 * identity; the original GC storage-class spelling remains unproven. */
typedef struct PBFRAMEDEBUG {
    s32 enable;
    s32 show_draw_buffer;
    s32 show_z_buffer;
    s32 show_a_eq_1;
    s32 grab_frminfo;
    s32 use_frminfo;
    PBFRAMEINFO frminfo;
    u64 test_for_a_eq_1;
} PBFRAMEDEBUG;


/* Frame-mode diagnostic names, indexed by the existing PBFB enum.
 * Their eight target pointers precede fdb; the diagnostic string below
 * follows this pool rather than starting a separate aligned section. */
char* pb_frame_mode_names[8] = {
    "PBFB_NOCHANGE", "PBFB_CLOSED", "PBFB_FIRST", "PBFB_640_224_C16_Z24",
    "PBFB_640_448_C16_Z24", "PBFB_640_224_C16_Z16",
    "PBFB_640_448_C16_Z16", "PBFB_LAST"
};

/* Initially grab/apply frame information; GS TEST uses DATE=1 and DATM=1. */
// lint-allow-next-line FM007: Packed GS TEST value: DATE at bit 14 and DATM at bit 15 select destination alpha = 1, matching fdb's trailing target word.
PBFRAMEDEBUG fdb = {0, 0, 0, 0, 1, 1, {0}, 0xC000};

/* .sdata */
char* pb_frame_mode_name = "";
PBFRAMEDEBUG* pb_swap_debug = &fdb;
s32 pb_gs_omode = 2;
s32 pb_screen_width = 640;
s32 pb_fb_height = 448;
s32 pb_screen_height = 448;
struct PBWINDOW** gCurWindowMirror = &pbg_cwin;
/* GUESS: unreferenced 8-byte, 8-aligned zero-initialised .sdata object
 * (0x80343F18; the 4 bytes before it are alignment padding). Its real name
 * and type are unknown; an aggregate keeps it in .sdata. */
/* needs force_active on: keeps the unreferenced pb_frame_unused_reg in the link so the .sdata layout is preserved ; no pragma-free source found */
#pragma force_active on
PBGSReg pb_frame_unused_reg = {0};
#pragma force_active reset
u32* gCurFrameMirror = &pbg_cfrm;

/* Per-field display-environment record (40 bytes; dispenv[] holds two back
 * to back). Layout and member names match the PS2 SDK struct sceGsDispEnv
 * in the Xbox PDB (pmode, smode2, dispfb, display, bgcolor). */
typedef struct PbDispEnv {
    PBGSReg pmode;
    PBGSReg smode2;
    PBGSReg dispfb;
    PBGSReg display;
    PBGSReg bgcolor;
} PbDispEnv;
/* per-field templates copied into the packet body -- local stack
 * buffers (tplA1/tplA2/tplB1/tplB2/tplC1/tplC2). Register names follow the
 * PS2 SDK sceGsDrawEnv1/sceGsDrawEnv2/sceGsClear structs (Xbox PDB), but the
 * packing (8-byte value + 4-byte addr, 4-aligned) is the GC build's own.
 * Only the touched fields are named; gaps stay raw padding. */
/* NOTE: these use P8 (4-byte aligned) and NOT PBGSReg: PBGSReg is a union
 * over u64, so it carries 8-byte alignment, which pushes every member that
 * follows a 4-byte pad up to the next multiple of 8 (m0C->0x10, m18->0x20,
 * ... m44->0x58). The named offsets below are the ones the target actually
 * reads, and only a 4-aligned 8-byte member type reproduces them. */
typedef struct PbDrawEnv1Tpl {
    P8 frame1;
    u8 _pad08[4];
    P8 zbuf1;
    u8 _pad14[4];
    P8 xyoffset1;
    u8 _pad20[4];
    P8 scissor1;
    u8 _pad2C[4];
    P8 prmodecont;
    P8 colclamp;
    u8 _pad40[4];
    P8 dthe;
    P8 test1;
} PbDrawEnv1Tpl;
typedef struct PbDrawEnv2Tpl {
    P8 frame2;
    u8 _pad08[4];
    P8 zbuf2;
    u8 _pad14[4];
    P8 xyoffset2;
    u8 _pad20[4];
    P8 scissor2;
    u8 _pad2C[32];
    P8 test2;
} PbDrawEnv2Tpl;
typedef struct PbClearTpl {
    P8 testa;
    P8 prim;
    P8 rgbaq;
    u8 _pad18[4];
    P8 xyz2a;
    u8 _pad24[4];
    P8 xyz2b;
} PbClearTpl;
extern f64 sPbFrameIntBias;

/* Latch a frame buffer + publish its packet pointers
 * (references PB_FRAME.C:__LINE__). */
void ipbSwapBuffer(s32 which)
{
    PBGLOBAL* g = gWinGlobals;
    PBFRAMEBUF* frame;

    pb_swapping = 1;
    if (pb_swap_ok == 0) {
        pb_swapping = 0;
        return;
    }
    pb_swap_debug->frminfo.current_display_buf = which;
    g->cfrm_p = g->frame_p->buf + which * 0x200;
    *gCurFrameMirror = (u32)(g->frame_p->buf + which * 0x200);
    frame = (PBFRAMEBUF*)g->cfrm_p;
    *fake_GS_SMODE2 = frame->o__smode2.words.b;
    *fake_GS_DISPFB1 = frame->o1_dispfb.words.b;
    *fake_GS_DISPLAY1 = frame->o1_display.words.b;
    *fake_GS_DISPFB2 = frame->o2_dispfb.words.b;
    *fake_GS_DISPLAY2 = frame->o2_display.words.b;
    pbPathWait(0x100, "PB_FRAME.C:__LINE__");
    *fake_D_STAT = 4;
    *fake_D2_QWC = 0;
    *fake_D2_TADR = (u32)frame;
    *fake_D2_CHCR = 0x105;
    pbPathWait(0x100, "PB_FRAME.C:__LINE__");
    pb_swapping = 0;
}

/* Frame orchestration entry (referenced from mb_main.c). */
void pbSetupFrame(void)
{
    PBGLOBAL* g = gWinGlobals;
    PBGLOBAL_FRAME* s = g->frame_p;
    s32* q;

    if (s->mode == 0) {
        if (*(q = &s->new_mode) == 0) {
            *q = s->default_mode;
        }
    }
    s = g->frame_p;
    q = &s->new_mode;
    if (*q != 0) {
        pbFrameMode(*q, 1);
        g->frame_p->new_mode = 0;
        if (pb_swap_debug->grab_frminfo != 0) {
            pbFrameDebugGrab();
        }
        DIntr();
        ipbSwapBuffer(1);
        ipbSwapBuffer(0);
        EIntr();
    } else if (s->reset != 0) {
        pbFrameMode(s->mode, 0);
    }
    if (pb_swap_debug->enable != 0) {
        pbFrameDebugSet();
    }
}

/* PS2 pbSetScreenSize (0x001A8C98) and Xbox's corresponding 0x000A28B0
 * take three floats, store width/height/mask, supply virtual-size defaults,
 * then call pbSetupFrameSize. All four GC mode arms contain that body.
 * Its original GC linkage is unproven; this local inline recovers the
 * argument-conversion boundary without adding an outlined function. */
static inline void pbSetScreenSize(f32 width, f32 height, f32 mask)
{
    PBGLOBAL* g = gWinGlobals;
    g->frame_p->width = (s32)width;
    g->frame_p->height = (s32)height;
    g->frame_p->zmin = 1;
    g->frame_p->zmax = (s32)mask;
    if (g->frame_p->virtual_width == 0 || g->frame_p->virtual_height == 0) {
        PBGLOBAL* defaults = gWinGlobals;
        defaults->frame_p->virtual_width = 512;
        defaults->frame_p->virtual_height = 384;
    }
    pbSetupFrameSize();
}

/* Display frame-mode state machine (0xEF8; the PB_FRAME namesake).
 * Modes 3-6 reprogram the GS display (width/height/interlace) and rebuild
 * both 512-byte GIF A+D register packets from the sceGs display-env
 * templates on the stack; mode 1 just latches the pending mode. */
void pbFrameMode(s32 mode, s32 flag)
{
    PBGLOBAL* g;
    s32 sync0;
    PBGLOBAL_FRAME* scr;
    /* Existing template storage: the SDK double-buffer call and PS2/Xbox
     * sceGsDBuffDc corroborate one original object here, but its complete
     * GC member layout has not yet been recovered. Keep these extents;
     * the obsolete standalone spare/constant locals are no longer needed. */
    u8 tplC2[64];                         /* 616..679 */
    u8 tplB2[88];                         /* 528..615 */
    u8 tplA1[88];                         /* 440..527 */
    u8 tplC1[80];                         /* 360..439 */
    u8 tplB1[88];                         /* 272..359 */
    u8 tplA2[88];                         /* 184..271 */
    u8 dispenv[96];                       /* 88..183: two 40B + slack */
    u32 gifTag2;                          /* 684 */
    u32 colorMask;                        /* 688 */
    u32 kBig;                             /* 740 */
    u32 kNop;                             /* 748 */
    PbDrawEnv1Tpl* tplA2p; /* 752 */
    s32 loopW;                            /* r27 */
    s32 loopH;                            /* r31 */
    s32 loopCnt;                          /* r28 */
    s32 loopChan;                         /* r29 */
    s32 fieldA;                           /* r25 */
    s32 fieldB;                           /* r26 */
    s32 blocks;                           /* r21 */
    s32 halfBlocks;                       /* r4-ish */
    s32 dblBlocks;                        /* r20 */
    s32 k;                                /* r23 */
    s32 envOff;                           /* r29 reuse */
    s32 bufOff;                           /* r28 reuse */
    PBFRAMEBUF* buf;
    PbDispEnv* env;
    PbDrawEnv1Tpl* pA1;
    PbDrawEnv2Tpl* pB1;
    PbDrawEnv2Tpl* pB2;
    PbClearTpl* pC1;
    PbClearTpl* pC2;
    PbDrawEnv1Tpl* tA;
    PbDrawEnv2Tpl* tB;
    PbClearTpl* tC;
    s32 smode;

    g = gWinGlobals;
    pb_swap_ok = 0;
    sync0 = pb_gs_omode;
    while (pb_swapping != 0) {
    }
    switch (mode) {
    case 3:
        pbSetScreenSize((f32)pb_screen_width, (f32)(pb_screen_height / 2), (f32)(0x1000000 - 1));
        loopW = pb_screen_width;
        loopH = pb_fb_height / 2;
        g->frame_p->flags = 2;
        loopCnt = 10;
        loopChan = 49;
        fieldA = 0;
        fieldB = 1;
        break;
    case 4:
        pbSetScreenSize((f32)pb_screen_width, (f32)pb_screen_height, (f32)(0x1000000 - 1));
        loopW = pb_screen_width;
        loopH = pb_fb_height;
        g->frame_p->flags = 1;
        loopCnt = 10;
        loopChan = 49;
        fieldA = 1;
        fieldB = 0;
        break;
    case 5:
        pbSetScreenSize((f32)pb_screen_width, (f32)(pb_screen_height / 2), (f32)(0x10000 - 1));
        loopW = pb_screen_width;
        loopH = pb_fb_height / 2;
        g->frame_p->flags = 2;
        loopCnt = 2;
        loopChan = 50;
        fieldA = 0;
        fieldB = 1;
        break;
    case 6:
        pbSetScreenSize((f32)pb_screen_width, (f32)pb_screen_height, (f32)(0x10000 - 1));
        loopW = pb_screen_width;
        loopH = pb_fb_height;
        g->frame_p->flags = 1;
        loopCnt = 2;
        loopChan = 50;
        fieldA = 1;
        fieldB = 0;
        break;
    case 1:
        g->frame_p->mode = mode;
        pb_frame_mode_name = pb_frame_mode_names[mode];
        return;
    case 0:
    case 2:
    default:
        return;
    }

    blocks = ((loopW + 63) >> 6) * loopH + 31 >> 5;
    halfBlocks = blocks;
    pb_frame_mode_name = pb_frame_mode_names[mode];
    if (loopCnt == 2 || loopCnt == 10) {
        blocks = (blocks + 1) >> 1;
    }
    if (loopChan == 50 || loopChan == 58) {
        halfBlocks = (halfBlocks + 1) >> 1;
    }
    dblBlocks = blocks * 2;
    g->frame_p->vram_tex_base = halfBlocks + dblBlocks;
    g->frame_p->odd_frame = !sceGsSyncV(0);
    if (flag != 0) {
        sceGsResetGraph(0, (s16)fieldA, (s16)sync0, (s16)fieldB);
        sceGsResetPath();
    }
    sceMtapPortClose(dispenv, (s16)loopCnt, (s16)loopW, (s16)loopH, 3,
                     (s16)loopChan, 1);

    tplA2p = (PbDrawEnv1Tpl*)tplA2;
    pA1 = (PbDrawEnv1Tpl*)tplA1;
    pB1 = (PbDrawEnv2Tpl*)tplB1;
    pB2 = (PbDrawEnv2Tpl*)tplB2;
    pC1 = (PbClearTpl*)tplC1;
    pC2 = (PbClearTpl*)tplC2;
    gifTag2 = 0x60712435;
    colorMask = 0x1000000 - 1;
    kNop = 0x7000001A;
    kBig = 0x10000000;
    bufOff = envOff = k = 0;
    while (k < 2) {
        buf = (PBFRAMEBUF*)(g->frame_p->buf + bufOff);
        env = (PbDispEnv*)(dispenv + envOff);
        tA = (k != 0) ? tplA2p : pA1;
        tB = (k != 0) ? pB1 : pB2;
        tC = (k != 0) ? pC1 : pC2;
        buf->o__pmode[0].words = env->pmode.words;
        buf->o__pmode[1].words = env->pmode.words;
        buf->o__smode2.words = env->smode2.words;
        buf->o__bgcolor.words = env->bgcolor.words;
        buf->o2_dispfb.words = env->dispfb.words;
        buf->o2_display.words = env->display.words;
        buf->o1_dispfb.words = env->dispfb.words;
        buf->o1_display.words = env->display.words;

        smode = pb_scrn_smode;
        if (smode == 0) {
            s32 xoff = pb_scrn_adjust_y;
            s32 one = 1;
            s32 zero = 0;

            buf->o__pmode[0].pmode.EN1 = one;
            buf->o__pmode[0].pmode.EN2 = one;
            buf->o__pmode[0].pmode.ALP = 128;
            buf->o__pmode[1].f = buf->o__pmode[0].f;
            buf->o1_dispfb.dispfb.DBX = one;
            buf->o1_dispfb.dispfb.DBY = zero;
            buf->o1_display.display.MAGH = env->display.display.MAGH;
            buf->o1_display.display.MAGV = env->display.display.MAGV;
            buf->o1_display.display.DX =
                env->display.display.DX +
                pb_scrn_border_x + pb_scrn_adjust_x;
            buf->o1_display.display.DY =
                env->display.display.DY + pb_scrn_border_y + xoff;
            buf->o1_display.display.DW =
                env->display.display.DW - 4 - pb_scrn_border_x * 2;
            buf->o1_display.display.DH =
                env->display.display.DH - pb_scrn_border_y * 2;
            buf->o2_dispfb.dispfb.DBX = one;
            buf->o2_dispfb.dispfb.DBY = one;
            buf->o2_display.display.MAGH = env->display.display.MAGH;
            buf->o2_display.display.MAGV = env->display.display.MAGV;
            buf->o2_display.display.DX =
                env->display.display.DX +
                (env->display.display.MAGH + 1) +
                pb_scrn_border_x + pb_scrn_adjust_x;
            buf->o2_display.display.DY =
                env->display.display.DY + pb_scrn_border_y + xoff;
            buf->o2_display.display.DW =
                env->display.display.DW - 4 - pb_scrn_border_x * 2;
            buf->o2_display.display.DH =
                env->display.display.DH - 1 - pb_scrn_border_y * 2;
        } else {
            s32 aR;
            s32 aG;
            s32 noBlend;
            s32 selB;
            s32 selC;
            s32 one = 1;

            aR = 128;
            aG = 128;
            noBlend = 1;
            flag = 0;
            selB = 0;
            selC = 0;
            if (smode <= 5) {
                aR = (smode - 1) << 6;
                aG = 256 - aR;
                noBlend = 0;
                if (aR > 255) {
                    aR = 255;
                }
                if (aG > 255) {
                    aG = 255;
                }
            } else if (smode == 6) {
                noBlend = 0;
                flag = 1;
            } else if (smode == 7) {
                noBlend = 0;
                flag = 0;
                selB = 0;
                selC = 1;
            } else if (smode == 10) {
                aR = 64;
                aG = 192;
            } else if (smode == 11) {
                aR = 192;
                aG = 64;
            }
            if (smode == 8) {
                buf->o__pmode[0].pmode.EN1 = one;
                buf->o__pmode[0].pmode.EN2 = one;
                buf->o__pmode[0].pmode.MMOD = one;
                buf->o__pmode[0].pmode.ALP = 128;
                buf->o__pmode[1].f = buf->o__pmode[0].f;
                buf->o2_display.display.DH =
                    env->display.display.DH - 1;
            } else if (smode == 9) {
                buf->o2_dispfb.dispfb.DBX = 0;
                buf->o2_dispfb.dispfb.DBY = 1;
                buf->o2_display.display.DH =
                    env->display.display.DH - 1;
            } else {
            buf->o__pmode[0].pmode.EN1 = one;
            buf->o__pmode[0].pmode.EN2 = one;
            buf->o__pmode[0].pmode.ALP = (u8)aR;
            buf->o__pmode[1].pmode.EN1 = one;
            buf->o__pmode[1].pmode.EN2 = one;
            buf->o__pmode[1].pmode.ALP = (u8)aG;
            buf->o1_dispfb.dispfb.DBX = 0;
            buf->o1_dispfb.dispfb.DBY = 0;
            buf->o1_display.display.MAGH = env->display.display.MAGH;
            buf->o1_display.display.MAGV = env->display.display.MAGV;
            buf->o1_display.display.DX =
                env->display.display.DX +
                noBlend * (env->display.display.MAGH + 1);
            buf->o1_display.display.DY =
                env->display.display.DY +
                selB * (env->display.display.MAGV + 1);
            buf->o1_display.display.DW =
                env->display.display.DW;
            buf->o1_display.display.DH = env->display.display.DH;
            buf->o2_dispfb.dispfb.DBX = 0;
            buf->o2_dispfb.dispfb.DBY = one;
            buf->o2_display.display.MAGH = env->display.display.MAGH;
            buf->o2_display.display.MAGV = env->display.display.MAGV;
            buf->o2_display.display.DX =
                env->display.display.DX +
                flag * (env->display.display.MAGH + 1);
            buf->o2_display.display.DY =
                env->display.display.DY +
                selC * (env->display.display.MAGV + 1);
            buf->o2_display.display.DW =
                env->display.display.DW;
            buf->o2_display.display.DH =
                env->display.display.DH - 1;
            }
        }

        buf->c1_frame[0].d = *(u64*)&tA->frame1;
        buf->c1_zbuf[0].d = *(u64*)&tA->zbuf1;
        buf->c1_xyoffset[0].d = *(u64*)&tA->xyoffset1;
        buf->c1_scissor[0].d = *(u64*)&tA->scissor1;
        buf->c1_test[0].d = *(u64*)&tA->test1;
        buf->c2_frame[0].d = *(u64*)&tB->frame2;
        buf->c2_zbuf[0].d = *(u64*)&tB->zbuf2;
        buf->c2_xyoffset[0].d = *(u64*)&tB->xyoffset2;
        buf->c2_scissor[0].d = *(u64*)&tB->scissor2;
        buf->c2_test[0].d = *(u64*)&tB->test2;
        buf->prmodecont[0].d = *(u64*)&tA->prmodecont;
        buf->colclamp[0].d = *(u64*)&tA->colclamp;
        pb_colclamp_on = (buf->colclamp[0].d & 1) != 0;
        buf->dthe[0].d = *(u64*)&tA->dthe;
        buf->c1_fba[0].w[1] = 0;
        buf->c1_fba[0].w[0] = 0;
        buf->c2_fba[0].w[1] = 0;
        buf->c2_fba[0].w[0] = 0;
        buf->dimx[0].w[0] = 0x71603524;
        buf->dimx[0].w[1] = gifTag2;
        buf->scanmsk[0].w[1] = 0;
        buf->scanmsk[0].w[0] = 0;
        buf->fogcol[0].w[1] = colorMask;
        buf->fogcol[0].w[0] = 0;
        buf->pabe[0].w[1] = 0;
        buf->pabe[0].w[0] = 0;
        buf->texa[0].w[0] = 0;
        buf->texa[0].w[1] = 128;
        buf->clr_test[0].d = *(u64*)&tC->testa;
        buf->clr_prim[0].d = *(u64*)&tC->prim;
        buf->clr_rgbaq[0].d = *(u64*)&tC->rgbaq;
        buf->clr_xyz2a[0].d = *(u64*)&tC->xyz2a;
        buf->clr_xyz2b[0].d = *(u64*)&tC->xyz2b;
        buf->c1_frame[1].w[1] = 76;
        buf->c1_frame[1].w[0] = 0;
        buf->c1_zbuf[1].w[1] = 78;
        buf->c1_zbuf[1].w[0] = 0;
        buf->c1_xyoffset[1].w[1] = 24;
        buf->c1_xyoffset[1].w[0] = 0;
        buf->c1_scissor[1].w[1] = 64;
        buf->c1_scissor[1].w[0] = 0;
        buf->c1_fba[1].w[1] = 74;
        buf->c1_fba[1].w[0] = 0;
        buf->c1_test[1].w[1] = 71;
        buf->c1_test[1].w[0] = 0;
        buf->c2_frame[1].w[1] = 77;
        buf->c2_frame[1].w[0] = 0;
        buf->c2_zbuf[1].w[1] = 79;
        buf->c2_zbuf[1].w[0] = 0;
        buf->c2_xyoffset[1].w[1] = 25;
        buf->c2_xyoffset[1].w[0] = 0;
        buf->c2_scissor[1].w[1] = 65;
        buf->c2_scissor[1].w[0] = 0;
        buf->c2_fba[1].w[1] = 75;
        buf->c2_fba[1].w[0] = 0;
        buf->c2_test[1].w[1] = 72;
        buf->c2_test[1].w[0] = 0;
        buf->prmodecont[1].w[1] = 26;
        buf->prmodecont[1].w[0] = 0;
        buf->colclamp[1].w[1] = 70;
        buf->colclamp[1].w[0] = 0;
        buf->dthe[1].w[1] = 69;
        buf->dthe[1].w[0] = 0;
        buf->dimx[1].w[1] = 68;
        buf->dimx[1].w[0] = 0;
        buf->scanmsk[1].w[1] = 34;
        buf->scanmsk[1].w[0] = 0;
        buf->fogcol[1].w[1] = 61;
        buf->fogcol[1].w[0] = 0;
        buf->pabe[1].w[1] = 73;
        buf->pabe[1].w[0] = 0;
        buf->texa[1].w[1] = 59;
        buf->texa[1].w[0] = 0;
        buf->clr_test[1].w[1] = 71;
        buf->clr_test[1].w[0] = 0;
        buf->clr_prim[1].w[1] = 0;
        buf->clr_prim[1].w[0] = 0;
        buf->clr_rgbaq[1].w[1] = 1;
        buf->clr_rgbaq[1].w[0] = 0;
        buf->clr_xyz2a[1].w[1] = 5;
        buf->clr_xyz2a[1].w[0] = 0;
        buf->clr_xyz2b[1].w[1] = 5;
        buf->clr_xyz2b[1].w[0] = 0;
        buf->pad.w[1] = 0;
        buf->pad.w[0] = 0;
        buf->gif_tag[0].w[0] = 0x8019;
        buf->gif_tag[0].w[1] = kBig;
        buf->gif_tag[1].w[1] = 14;
        buf->gif_tag[1].w[0] = 0;
        buf->dma_tag.w[0] = kNop;
        buf->dma_tag.w[1] = 0;
        k++;
        envOff += 40;
        bufOff += 512;
    }

    scr = g->frame_p;
    {
        PBFRAMEBUF* pkt = (PBFRAMEBUF*)scr->buf;

        pkt->o1_dispfb.dispfb.FBP = blocks;
        pkt->o2_dispfb.dispfb.FBP = blocks;
        pkt->c1_frame[0].frame.FBP = 0;
        pkt->c2_frame[0].frame.FBP = 0;
        pkt->c1_zbuf[0].zbuf.ZBP = dblBlocks;
        pkt->c2_zbuf[0].zbuf.ZBP = dblBlocks;
        pkt = (PBFRAMEBUF*)(g->frame_p->buf + sizeof(PBFRAMEBUF));
        pkt->o1_dispfb.dispfb.FBP = 0;
        pkt->o2_dispfb.dispfb.FBP = 0;
        pkt->c1_frame[0].frame.FBP = blocks;
        pkt->c2_frame[0].frame.FBP = blocks;
        pkt->c1_zbuf[0].zbuf.ZBP = dblBlocks;
        pkt->c2_zbuf[0].zbuf.ZBP = dblBlocks;
    }
    g->frame_p->mode = mode;
    FlushCache(0);
    pb_swap_ok = 1;
    g->frame_p->reset = 0;
}


/* Queue a debug-grab request at (x, y). */
void pbScreenSetAdjust(u32 x, u32 y)
{
    if (pb_global_ok == 0) {
        return;
    }
    pb_scrn_adjust_x = x;
    pb_scrn_adjust_y = y;
    gWinGlobals->frame_p->reset = 1;
}

/* Re-pack the decode block back into the GS DISPLAY/DISPFB register shadows
 * (both field mirrors), refresh the scale ratios, and rebuild PMODE. */
void pbFrameDebugSet(void)
{
    PBFRAMEINFO* s;
    u8 unused[8];

    if (pb_swap_debug->use_frminfo != 0) {
        s = &pb_swap_debug->frminfo;
        if (s->buf != 0) {
            s->out1.pixel_width_ref = (f32)(s32)s->out1.dw / (f32)(s32)s->out1.magh;
            s->out1.line_height_ref = (f32)(s32)s->out1.dh / (f32)(s32)s->out1.magv;
            s->out2.pixel_width_ref = (f32)(s32)s->out2.dw / (f32)(s32)s->out2.magh;
            s->out2.line_height_ref = (f32)(s32)s->out2.dh / (f32)(s32)s->out2.magv;

            ((PBFRAMEBUF*)s->buf_u)[0].o1_dispfb.dispfb.FBP = s->out1.fbp_buf0;
            ((PBFRAMEBUF*)s->buf_u)[0].o1_dispfb.dispfb.FBW = s->out1.fbw;
            ((PBFRAMEBUF*)s->buf_u)[0].o1_dispfb.dispfb.PSM = s->out1.psm;
            ((PBFRAMEBUF*)s->buf_u)[0].o1_dispfb.dispfb.DBX = s->out1.dbx;
            ((PBFRAMEBUF*)s->buf_u)[0].o1_dispfb.dispfb.DBY = s->out1.dby;
            ((PBFRAMEBUF*)s->buf_u)[0].o1_display.display.DX = s->out1.dx;
            ((PBFRAMEBUF*)s->buf_u)[0].o1_display.display.DY = s->out1.dy;
            ((PBFRAMEBUF*)s->buf_u)[0].o1_display.display.MAGH = s->out1.magh;
            ((PBFRAMEBUF*)s->buf_u)[0].o1_display.display.MAGV = s->out1.magv;
            ((PBFRAMEBUF*)s->buf_u)[0].o1_display.display.DW = s->out1.dw;
            ((PBFRAMEBUF*)s->buf_u)[0].o1_display.display.DH = s->out1.dh;
            ((PBFRAMEBUF*)s->buf_u)[0].o2_dispfb.dispfb.FBP = s->out2.fbp_buf0;
            ((PBFRAMEBUF*)s->buf_u)[0].o2_dispfb.dispfb.FBW = s->out2.fbw;
            ((PBFRAMEBUF*)s->buf_u)[0].o2_dispfb.dispfb.PSM = s->out2.psm;
            ((PBFRAMEBUF*)s->buf_u)[0].o2_dispfb.dispfb.DBX = s->out2.dbx;
            ((PBFRAMEBUF*)s->buf_u)[0].o2_dispfb.dispfb.DBY = s->out2.dby;
            ((PBFRAMEBUF*)s->buf_u)[0].o2_display.display.DX = s->out2.dx;
            ((PBFRAMEBUF*)s->buf_u)[0].o2_display.display.DY = s->out2.dy;
            ((PBFRAMEBUF*)s->buf_u)[0].o2_display.display.MAGH = s->out2.magh;
            ((PBFRAMEBUF*)s->buf_u)[0].o2_display.display.MAGV = s->out2.magv;
            ((PBFRAMEBUF*)s->buf_u)[0].o2_display.display.DW = s->out2.dw;
            ((PBFRAMEBUF*)s->buf_u)[0].o2_display.display.DH = s->out2.dh;

            ((PBFRAMEBUF*)s->buf_u)[1].o1_dispfb.dispfb.FBP = s->out1.fbp_buf1;
            ((PBFRAMEBUF*)s->buf_u)[1].o1_dispfb.dispfb.FBW = s->out1.fbw;
            ((PBFRAMEBUF*)s->buf_u)[1].o1_dispfb.dispfb.PSM = s->out1.psm;
            ((PBFRAMEBUF*)s->buf_u)[1].o1_dispfb.dispfb.DBX = s->out1.dbx;
            ((PBFRAMEBUF*)s->buf_u)[1].o1_dispfb.dispfb.DBY = s->out1.dby;
            ((PBFRAMEBUF*)s->buf_u)[1].o1_display.display.DX = s->out1.dx;
            ((PBFRAMEBUF*)s->buf_u)[1].o1_display.display.DY = s->out1.dy;
            ((PBFRAMEBUF*)s->buf_u)[1].o1_display.display.MAGH = s->out1.magh;
            ((PBFRAMEBUF*)s->buf_u)[1].o1_display.display.MAGV = s->out1.magv;
            ((PBFRAMEBUF*)s->buf_u)[1].o1_display.display.DW = s->out1.dw;
            ((PBFRAMEBUF*)s->buf_u)[1].o1_display.display.DH = s->out1.dh;
            ((PBFRAMEBUF*)s->buf_u)[1].o2_dispfb.dispfb.FBP = s->out2.fbp_buf1;
            ((PBFRAMEBUF*)s->buf_u)[1].o2_dispfb.dispfb.FBW = s->out2.fbw;
            ((PBFRAMEBUF*)s->buf_u)[1].o2_dispfb.dispfb.PSM = s->out2.psm;
            ((PBFRAMEBUF*)s->buf_u)[1].o2_dispfb.dispfb.DBX = s->out2.dbx;
            ((PBFRAMEBUF*)s->buf_u)[1].o2_dispfb.dispfb.DBY = s->out2.dby;
            ((PBFRAMEBUF*)s->buf_u)[1].o2_display.display.DX = s->out2.dx;
            ((PBFRAMEBUF*)s->buf_u)[1].o2_display.display.DY = s->out2.dy;
            ((PBFRAMEBUF*)s->buf_u)[1].o2_display.display.MAGH = s->out2.magh;
            ((PBFRAMEBUF*)s->buf_u)[1].o2_display.display.MAGV = s->out2.magv;
            ((PBFRAMEBUF*)s->buf_u)[1].o2_display.display.DW = s->out2.dw;
            ((PBFRAMEBUF*)s->buf_u)[1].o2_display.display.DH = s->out2.dh;

            ((PBFRAMEBUF*)s->buf_u)[0].o__pmode[0].pmode.EN1 = s->out1.on;
            ((PBFRAMEBUF*)s->buf_u)[0].o__pmode[0].pmode.EN2 = s->out2.on;
            ((PBFRAMEBUF*)s->buf_u)[0].o__pmode[0].pmode.ALP = s->alpha;
            ((PBFRAMEBUF*)s->buf_u)[0].o__pmode[1].f =
                ((PBFRAMEBUF*)s->buf_u)[0].o__pmode[0].f;
            ((PBFRAMEBUF*)s->buf_u)[1].o__pmode[0].pmode.EN1 = s->out1.on;
            ((PBFRAMEBUF*)s->buf_u)[1].o__pmode[0].pmode.EN2 = s->out2.on;
            ((PBFRAMEBUF*)s->buf_u)[1].o__pmode[0].pmode.ALP =
                s->alpha;
            ((PBFRAMEBUF*)s->buf_u)[1].o__pmode[1].f =
                ((PBFRAMEBUF*)s->buf_u)[1].o__pmode[0].f;

            s->buf[0].o__smode2.d &= ~3;
            s->buf[0].o__smode2.d |= (s32)s->interlace;
            s->buf[0].o__smode2.d |= (s32)(s->every_line << 1);
            s->buf[1].o__smode2.d &= ~3;
            s->buf[1].o__smode2.d |= (s32)s->interlace;
            s->buf[1].o__smode2.d |= (s32)(s->every_line << 1);
        }
    }
}



/* Unpack the latched GS DISPLAY/DISPFB register shadows into the decode
 * block (widths, positions, magnifications) and derive the scale ratios. */
void pbFrameDebugGrab(void)
{
    PBFRAMEINFO* s = &pb_swap_debug->frminfo;
    u8 unused[8];

    if (s->buf != 0) {
        s->out1.fbp_buf0 = ((PBFRAMEBUF*)s->buf_u)[0].o1_dispfb.dispfb.FBP;
        s->out1.fbp_buf1 = ((PBFRAMEBUF*)s->buf_u)[1].o1_dispfb.dispfb.FBP;
        s->out1.fbw = ((PBFRAMEBUF*)s->buf_u)[0].o1_dispfb.dispfb.FBW;
        s->out1.psm = ((PBFRAMEBUF*)s->buf_u)[0].o1_dispfb.dispfb.PSM;
        s->out1.dbx = ((PBFRAMEBUF*)s->buf_u)[0].o1_dispfb.dispfb.DBX;
        s->out1.dby = ((PBFRAMEBUF*)s->buf_u)[0].o1_dispfb.dispfb.DBY;
        s->out1.dx = ((PBFRAMEBUF*)s->buf_u)[0].o1_display.display.DX;
        s->out1.dy = ((PBFRAMEBUF*)s->buf_u)[0].o1_display.display.DY;
        s->out1.magh = ((PBFRAMEBUF*)s->buf_u)[0].o1_display.display.MAGH;
        s->out1.magv = ((PBFRAMEBUF*)s->buf_u)[0].o1_display.display.MAGV;
        s->out1.dw = ((PBFRAMEBUF*)s->buf_u)[0].o1_display.display.DW;
        s->out1.dh = ((PBFRAMEBUF*)s->buf_u)[0].o1_display.display.DH;
        s->out2.fbp_buf0 = ((PBFRAMEBUF*)s->buf_u)[0].o2_dispfb.dispfb.FBP;
        s->out2.fbp_buf1 = ((PBFRAMEBUF*)s->buf_u)[1].o2_dispfb.dispfb.FBP;
        s->out2.fbw = ((PBFRAMEBUF*)s->buf_u)[0].o2_dispfb.dispfb.FBW;
        s->out2.psm = ((PBFRAMEBUF*)s->buf_u)[0].o2_dispfb.dispfb.PSM;
        s->out2.dbx = ((PBFRAMEBUF*)s->buf_u)[0].o2_dispfb.dispfb.DBX;
        s->out2.dby = ((PBFRAMEBUF*)s->buf_u)[0].o2_dispfb.dispfb.DBY;
        s->out2.dx = ((PBFRAMEBUF*)s->buf_u)[0].o2_display.display.DX;
        s->out2.dy = ((PBFRAMEBUF*)s->buf_u)[0].o2_display.display.DY;
        s->out2.magh = ((PBFRAMEBUF*)s->buf_u)[0].o2_display.display.MAGH;
        s->out2.magv = ((PBFRAMEBUF*)s->buf_u)[0].o2_display.display.MAGV;
        s->out2.dw = ((PBFRAMEBUF*)s->buf_u)[0].o2_display.display.DW;
        s->out2.dh = ((PBFRAMEBUF*)s->buf_u)[0].o2_display.display.DH;
        s->out1.on = ((PBFRAMEBUF*)s->buf_u)[0].o__pmode[0].pmode.EN1;
        s->out2.on = ((PBFRAMEBUF*)s->buf_u)[0].o__pmode[0].pmode.EN2;
        s->alpha = ((PBFRAMEBUF*)s->buf_u)[0].o__pmode[0].pmode.ALP;
        s->interlace = (u32)(s->buf[0].o__smode2.d & 1);
        s->every_line = (u32)(s->buf[0].o__smode2.d & 2);
        s->out1.pixel_width_ref = (f32)(s32)s->out1.dw / (f32)(s32)s->out1.magh;
        s->out1.line_height_ref = (f32)(s32)s->out1.dh / (f32)(s32)s->out1.magv;
        s->out2.pixel_width_ref = (f32)(s32)s->out2.dw / (f32)(s32)s->out2.magh;
        s->out2.line_height_ref = (f32)(s32)s->out2.dh / (f32)(s32)s->out2.magv;
    }
}

/* Set the render size in pixels (referenced from mb_main.c). */
void pbSetVirtualScreenSize(f32 w, f32 h)
{
    PBGLOBAL* g = gWinGlobals;
    g->frame_p->virtual_width = (s32)w;
    g->frame_p->virtual_height = (s32)h;
}

/* Recompute the 16x fixed-point projection block from the screen size;
 * notifies the blitter when the scale changed. */
void pbSetupFrameSize(void)
{
    PBGLOBAL* g = gWinGlobals;
    f32 ox = g->blit_p->scale_x;
    f32 oy = g->blit_p->scale_y;

    g->blit_p->scale_x = (f32)(16.0 * g->frame_p->width / g->frame_p->virtual_width);
    g->blit_p->scale_y = (f32)(16.0 * g->frame_p->height / g->frame_p->virtual_height);
    g->blit_p->screen_left = 16.0 * (g->frame_p->center_x - (f32)(g->frame_p->width / 2));
    g->blit_p->screen_top = 16.0 * (g->frame_p->center_y - (f32)(g->frame_p->height / 2));
    g->blit_p->screen_width = 16.0 * g->frame_p->width;
    g->blit_p->screen_height = 16.0 * g->frame_p->height;
    if (g->blit_p->scale_x != ox || g->blit_p->scale_y != oy) {
        MBBlitUpdateWindow(g->blit_p->scale_x / ox, g->blit_p->scale_y / oy);
        MBFontUpdateWindow(g->blit_p->scale_x / ox, g->blit_p->scale_y / oy);
    }
    g->frame_p->dirty = 1;
}

/* return current screen height */
s32 MBScreenHeight(void)
{
    return gWinGlobals->frame_p->height;
}

/* return current screen width */
s32 MBScreenWidth(void)
{
    return gWinGlobals->frame_p->width;
}

/* Install the default screen block if unset + reset it
 * (referenced from pb_global.c). */
void pbResetFrame(void)
{
    PBFRAMEBUF* fb = double_buf.fb;
    PBGLOBAL* gg = gWinGlobals;
    PBGLOBAL* g;

    if (gg->frame_p == 0) {
        gg->frame_p = (PBGLOBAL_FRAME*)(fb + 2);
    }
    g = gWinGlobals;
    g->frame_p->buf = (u8*)fb;
    g->cfrm_p = g->frame_p->buf;
    *gCurFrameMirror = (u32)g->frame_p->buf;
    g->frame_p->center_x = 2048.0f;
    g->frame_p->center_y = 2048.0 + (pb_screen_height - pb_fb_height) / 2;
    g->frame_p->frame_cnt = 0;
    g->frame_p->odd_frame = !sceGsSyncV(0);
    g->frame_p->mode = 0;
    g->frame_p->new_mode = 4;
    g->frame_p->default_mode = 4;
    pb_swap_debug->frminfo.buf = fb;
    pb_swap_debug->frminfo.buf_u = (u8*)fb;
}

/* Force the default screen block + reset it
 * (referenced from pb_global.c). */
void pbInitFrame(void)
{
    PBFRAMEBUF* fb = double_buf.fb;
    PBGLOBAL* g;
    s32 zero = 0;

    gWinGlobals->frame_p = (PBGLOBAL_FRAME*)(fb + 2);
    g = gWinGlobals;
    g->frame_p->buf = (u8*)fb;
    g->cfrm_p = g->frame_p->buf;
    *gCurFrameMirror = (u32)g->frame_p->buf;
    g->frame_p->center_x = 2048.0f;
    g->frame_p->center_y = 2048.0 + (pb_screen_height - pb_fb_height) / 2;
    g->frame_p->frame_cnt = zero;
    g->frame_p->odd_frame = !sceGsSyncV(0);
    g->frame_p->mode = zero;
    g->frame_p->new_mode = 4;
    g->frame_p->default_mode = 4;
    pb_swap_debug->frminfo.buf = fb;
    pb_swap_debug->frminfo.buf_u = (u8*)fb;
}

/* Install the default m60 hook if unset
 * (referenced from pb_global.c). */
void pbResetGeom(void)
{
    PBGLOBAL* g = gWinGlobals;
    if (g->geom_p) {
        return;
    }
    g->geom_p = &pb_global_geom;
}

/* pb-module init stub (referenced from pb_global.c) */
void pbInitGeom(void)
{
    gWinGlobals->geom_p = &pb_global_geom;
}
