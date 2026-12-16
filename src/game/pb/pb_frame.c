/* game/pb/pb_frame.c: 0x800C151C-0x800C33FC. From sabishii-bit's Gauntlet decomp (game/pb/pb_frame.c), names mapped to this project's symbols. */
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

#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

typedef struct PBGLOBAL_FRAME {
    s32 flags;           /* 0x00 */
    s32 frame_cnt;           /* 0x04 */
    s32 odd_frame;           /* 0x08 */
    u8* buf;        /* 0x0C : frame-buffer base */
    s32 mode;           /* 0x10 : pending mode */
    s32 new_mode;           /* 0x14 : requested mode */
    s32 default_mode;           /* 0x18 : default mode */
    u8  clear_color[4];
    s32 width;         /* 0x20 */
    s32 height;        /* 0x24 */
    s32 virtual_width;           /* 0x28 */
    s32 virtual_height;           /* 0x2C */
    s32 zmin;           /* 0x30 : set 1 on mode reprogram */
    s32 zmax;           /* 0x34 : GS field-mask (0xFFFFFF or 0xFFFF) */
    f32 center_x;           /* 0x38 */
    f32 center_y;           /* 0x3C */
    s32 dirty;           /* 0x40 */
    s32 vram_tex_base;           /* 0x44 : block-count total (halfBlocks+dblBlocks) */
    s32 reset;           /* 0x48 : force-refresh flag */
} PBGLOBAL_FRAME;

/* projection block (gWinGlobals->proj; shared with pb_winglobals) */
typedef struct PBGLOBAL_BLIT {
    f32 scale_x;           /* 0x00 */
    f32 scale_y;           /* 0x04 */
    s32 screen_left;           /* 0x08 */
    s32 screen_top;           /* 0x0C */
    s32 screen_width;           /* 0x10 */
    s32 screen_height;           /* 0x14 */
} PBGLOBAL_BLIT;

typedef struct PBGLOBAL {
    u8       _pad00[8];
    u8*      cfrm_p;    /* 0x08 : current cfrm_p pointer */
    u8       _pad0c[4];
    PBGLOBAL_FRAME* frame_p;  /* 0x10 */
    u8       _pad14[0x24];
    PBGLOBAL_BLIT*  blit_p;     /* 0x38 */
    void* volatile geom_p; /* 0x3C */
} PBGLOBAL;

extern PBGLOBAL* gWinGlobals;

extern u32* gCurFrameMirror;
extern u32* fake_D2_CHCR;
extern u32* fake_D2_QWC;
extern u32* fake_D2_TADR;
extern u32* fake_D_STAT;
extern u32* fake_GS_SMODE2;
extern u32* fake_GS_DISPFB1;
extern u32* fake_GS_DISPLAY1;
extern u32* fake_GS_DISPFB2;
extern u32* fake_GS_DISPLAY2;
extern s32 pb_fb_height;
extern s32 pb_screen_height;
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
extern s32 pb_global_ok;

extern void pbFrameMode(s32 mode, s32 flag);

/* GS register bitfield overlays (write shapes for pbFrameDebugSet). */
typedef struct GsFldH9 { u16 hi : 9; u16 lo : 7; } GsFldH9;
typedef struct GsFldB6 { u8 top : 1; u8 mid : 6; u8 low : 1; } GsFldB6;
typedef struct GsFldW5 { u32 a : 15; u32 b : 5; u32 c : 12; } GsFldW5;
typedef struct GsFldH11 { u16 hi : 11; u16 lo : 5; } GsFldH11;
typedef struct GsFldW11a { u32 a : 11; u32 b : 11; u32 c : 10; } GsFldW11a;
typedef struct GsFldH12 { u16 hi : 12; u16 lo : 4; } GsFldH12;
typedef struct GsFldW11b { u32 a : 12; u32 b : 11; u32 c : 9; } GsFldW11b;
typedef struct GsFldH4 { u16 a : 7; u16 b : 4; u16 c : 5; } GsFldH4;
typedef struct GsFldB2 { u8 a : 3; u8 b : 2; u8 c : 3; } GsFldB2;
typedef struct GsFldB1a { u8 a : 1; u8 rest : 7; } GsFldB1a;
typedef struct GsFldB1b { u8 a : 1; u8 b : 1; u8 rest : 6; } GsFldB1b;

/* pbFrameMode support */
typedef struct P8 { u32 a; u32 b; } P8;
typedef union PBGSReg {
    u64 d;
    P8 words;
    u32 w[2];
    u16 h[4];
    u8 b[8];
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
extern struct PBWINDOW* pbg_cwin;
struct PBWINDOW** gCurWindowMirror = &pbg_cwin;
extern u32 pbg_cfrm;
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
/* tGS_DISPLAY2 in the Xbox PDB: two 32-bit GS display-register words.
 * GC accesses confirm DX at bits 0..11 and MAGH at bits 23..26 in the
 * compiler's big-endian bitfield layout. MAGH + 1 is the width of one
 * magnified pixel; the second display is displaced by that width. */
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

typedef struct GsFldB5b1 { u8 a : 5; u8 b : 1; u8 c : 2; } GsFldB5b1;
extern f64 sPbFrameIntBias;
extern void pbSetupFrameSize(void);
extern void sceGsResetGraph(s32 a, s16 b, s16 c, s16 d);
extern void sceGsResetPath(void);
extern void sceMtapPortClose(void* env, s16 cnt, s16 w, s16 h, s32 psm,
                             s16 chan, s32 e);
extern void FlushCache(s32 mode);

extern void MBBlitUpdateWindow(f32 sx, f32 sy);
extern void MBFontUpdateWindow(f32 sx, f32 sy);
extern void pbPathWait(s32 code, char* file);
extern void pbFrameDebugSet(void);
extern void pbFrameDebugGrab(void);
extern void DIntr(void);
extern void EIntr(void);
extern u32 sceGsSyncV(s32 mode);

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
    u8* tplA2p;                           /* 752 */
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
    u8* buf;
    u8* env;
    u8* pA1;
    u8* pB1;
    u8* pB2;
    u8* pC1;
    u8* pC2;
    u8* tA;
    u8* tB;
    u8* tC;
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

    tplA2p = tplA2;
    pA1 = tplA1;
    pB1 = tplB1;
    pB2 = tplB2;
    pC1 = tplC1;
    pC2 = tplC2;
    gifTag2 = 0x60712435;
    colorMask = 0x1000000 - 1;
    kNop = 0x7000001A;
    kBig = 0x10000000;
    bufOff = envOff = k = 0;
    while (k < 2) {
        buf = g->frame_p->buf + bufOff;
        env = dispenv + envOff;
        tA = (k != 0) ? tplA2p : pA1;
        tB = (k != 0) ? pB1 : pB2;
        tC = (k != 0) ? pC1 : pC2;
        *(P8*)(buf + (offsetof(PBFRAMEBUF, o__pmode))) = *(P8*)env;
        *(P8*)(buf + (offsetof(PBFRAMEBUF, o__pmode) + 8)) = *(P8*)env;
        *(P8*)(buf + (offsetof(PBFRAMEBUF, o__smode2))) = *(P8*)(env + (offsetof(PbDispEnv, smode2)));
        *(P8*)(buf + (offsetof(PBFRAMEBUF, o__bgcolor))) = *(P8*)(env + (offsetof(PbDispEnv, bgcolor)));
        *(P8*)(buf + (offsetof(PBFRAMEBUF, o2_dispfb))) = *(P8*)(env + (offsetof(PbDispEnv, dispfb)));
        *(P8*)(buf + (offsetof(PBFRAMEBUF, o2_display))) = *(P8*)(env + (offsetof(PbDispEnv, display)));
        *(P8*)(buf + (offsetof(PBFRAMEBUF, o1_dispfb))) = *(P8*)(env + (offsetof(PbDispEnv, dispfb)));
        *(P8*)(buf + (offsetof(PBFRAMEBUF, o1_display))) = *(P8*)(env + (offsetof(PbDispEnv, display)));

        smode = pb_scrn_smode;
        if (smode == 0) {
            s32 xoff = pb_scrn_adjust_y;
            s32 one = 1;
            s32 zero = 0;

            ((GsFldB1a*)(buf + (offsetof(PBFRAMEBUF, o__pmode))))->a = one;
            ((GsFldB1b*)(buf + (offsetof(PBFRAMEBUF, o__pmode))))->b = one;
            *(u8*)(buf + (offsetof(PBFRAMEBUF, o__pmode) + 1)) = 128;
            *(f64*)(buf + (offsetof(PBFRAMEBUF, o__pmode) + 8)) = *(f64*)(buf + (offsetof(PBFRAMEBUF, o__pmode)));
            ((GsFldH11*)(buf + (offsetof(PBFRAMEBUF, o1_dispfb) + 4)))->hi = one;
            ((GsFldW11a*)(buf + (offsetof(PBFRAMEBUF, o1_dispfb) + 4)))->b = zero;
            ((GsFldH4*)(buf + (offsetof(PBFRAMEBUF, o1_display) + 2)))->b = ((GsFldH4*)(env + (offsetof(PbDispEnv, display) + 2)))->b;
            ((GsFldB2*)(buf + (offsetof(PBFRAMEBUF, o1_display) + 3)))->b = ((GsFldB2*)(env + (offsetof(PbDispEnv, display) + 3)))->b;
            ((GsFldH12*)(buf + (offsetof(PBFRAMEBUF, o1_display))))->hi =
                ((u32)*(u16*)(env + (offsetof(PbDispEnv, display))) >> 4 & 0xFFF) +
                pb_scrn_border_x + pb_scrn_adjust_x;
            ((GsFldW11b*)(buf + (offsetof(PBFRAMEBUF, o1_display))))->b =
                (*(u32*)(env + (offsetof(PbDispEnv, display))) >> 9 & 0x7FF) + pb_scrn_border_y + xoff;
            ((GsFldH12*)(buf + (offsetof(PBFRAMEBUF, o1_display) + 4)))->hi =
                ((u32)*(u16*)(env + (offsetof(PbDispEnv, display) + 4)) >> 4 & 0xFFF) - 4 - pb_scrn_border_x * 2;
            ((GsFldW11b*)(buf + (offsetof(PBFRAMEBUF, o1_display) + 4)))->b =
                (*(u32*)(env + (offsetof(PbDispEnv, display) + 4)) >> 9 & 0x7FF) - pb_scrn_border_y * 2;
            ((GsFldH11*)(buf + (offsetof(PBFRAMEBUF, o2_dispfb) + 4)))->hi = one;
            ((GsFldW11a*)(buf + (offsetof(PBFRAMEBUF, o2_dispfb) + 4)))->b = one;
            ((GsFldH4*)(buf + (offsetof(PBFRAMEBUF, o2_display) + 2)))->b = ((GsFldH4*)(env + (offsetof(PbDispEnv, display) + 2)))->b;
            ((GsFldB2*)(buf + (offsetof(PBFRAMEBUF, o2_display) + 3)))->b = ((GsFldB2*)(env + (offsetof(PbDispEnv, display) + 3)))->b;
            ((PbGSDisplay*)(buf + offsetof(PBFRAMEBUF, o2_display)))->DX =
                ((PbGSDisplay*)(env + offsetof(PbDispEnv, display)))->DX +
                (((PbGSDisplay*)(env + offsetof(PbDispEnv, display)))->MAGH + 1) +
                pb_scrn_border_x + pb_scrn_adjust_x;
            ((GsFldW11b*)(buf + (offsetof(PBFRAMEBUF, o2_display))))->b =
                (*(u32*)(env + (offsetof(PbDispEnv, display))) >> 9 & 0x7FF) + pb_scrn_border_y + xoff;
            ((GsFldH12*)(buf + (offsetof(PBFRAMEBUF, o2_display) + 4)))->hi =
                ((u32)*(u16*)(env + (offsetof(PbDispEnv, display) + 4)) >> 4 & 0xFFF) - 4 - pb_scrn_border_x * 2;
            ((GsFldW11b*)(buf + (offsetof(PBFRAMEBUF, o2_display) + 4)))->b =
                (*(u32*)(env + (offsetof(PbDispEnv, display) + 4)) >> 9 & 0x7FF) - 1 - pb_scrn_border_y * 2;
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
                ((GsFldB1a*)(buf + (offsetof(PBFRAMEBUF, o__pmode))))->a = one;
                ((GsFldB1b*)(buf + (offsetof(PBFRAMEBUF, o__pmode))))->b = one;
                ((GsFldB5b1*)(buf + (offsetof(PBFRAMEBUF, o__pmode))))->b = one;
                *(u8*)(buf + (offsetof(PBFRAMEBUF, o__pmode) + 1)) = 128;
                *(f64*)(buf + (offsetof(PBFRAMEBUF, o__pmode) + 8)) = *(f64*)(buf + (offsetof(PBFRAMEBUF, o__pmode)));
                ((GsFldW11b*)(buf + (offsetof(PBFRAMEBUF, o2_display) + 4)))->b =
                    (*(u32*)(env + (offsetof(PbDispEnv, display) + 4)) >> 9 & 0x7FF) - 1;
            } else if (smode == 9) {
                ((GsFldH11*)(buf + (offsetof(PBFRAMEBUF, o2_dispfb) + 4)))->hi = 0;
                ((GsFldW11a*)(buf + (offsetof(PBFRAMEBUF, o2_dispfb) + 4)))->b = 1;
                ((GsFldW11b*)(buf + (offsetof(PBFRAMEBUF, o2_display) + 4)))->b =
                    (*(u32*)(env + (offsetof(PbDispEnv, display) + 4)) >> 9 & 0x7FF) - 1;
            } else {
            ((GsFldB1a*)(buf + (offsetof(PBFRAMEBUF, o__pmode))))->a = one;
            ((GsFldB1b*)(buf + (offsetof(PBFRAMEBUF, o__pmode))))->b = one;
            *(u8*)(buf + (offsetof(PBFRAMEBUF, o__pmode) + 1)) = (u8)aR;
            ((GsFldB1a*)(buf + (offsetof(PBFRAMEBUF, o__pmode) + 8)))->a = one;
            ((GsFldB1b*)(buf + (offsetof(PBFRAMEBUF, o__pmode) + 8)))->b = one;
            *(u8*)(buf + (offsetof(PBFRAMEBUF, o__pmode) + 9)) = (u8)aG;
            ((GsFldH11*)(buf + (offsetof(PBFRAMEBUF, o1_dispfb) + 4)))->hi = 0;
            ((GsFldW11a*)(buf + (offsetof(PBFRAMEBUF, o1_dispfb) + 4)))->b = 0;
            ((GsFldH4*)(buf + (offsetof(PBFRAMEBUF, o1_display) + 2)))->b = ((GsFldH4*)(env + (offsetof(PbDispEnv, display) + 2)))->b;
            ((GsFldB2*)(buf + (offsetof(PBFRAMEBUF, o1_display) + 3)))->b = ((GsFldB2*)(env + (offsetof(PbDispEnv, display) + 3)))->b;
            ((GsFldH12*)(buf + (offsetof(PBFRAMEBUF, o1_display))))->hi =
                ((u32)*(u16*)(env + (offsetof(PbDispEnv, display))) >> 4 & 0xFFF) +
                noBlend * (((u32)*(u16*)(env + (offsetof(PbDispEnv, display) + 2)) >> 5 & 0xF) + 1);
            ((GsFldW11b*)(buf + (offsetof(PBFRAMEBUF, o1_display))))->b =
                (*(u32*)(env + (offsetof(PbDispEnv, display))) >> 9 & 0x7FF) +
                selB * (((u32)*(u8*)(env + (offsetof(PbDispEnv, display) + 3)) >> 3 & 3) + 1);
            ((GsFldH12*)(buf + (offsetof(PBFRAMEBUF, o1_display) + 4)))->hi =
                (u32)*(u16*)(env + (offsetof(PbDispEnv, display) + 4)) >> 4 & 0xFFF;
            ((GsFldW11b*)(buf + (offsetof(PBFRAMEBUF, o1_display) + 4)))->b = *(u32*)(env + (offsetof(PbDispEnv, display) + 4)) >> 9 & 0x7FF;
            ((GsFldH11*)(buf + (offsetof(PBFRAMEBUF, o2_dispfb) + 4)))->hi = 0;
            ((GsFldW11a*)(buf + (offsetof(PBFRAMEBUF, o2_dispfb) + 4)))->b = one;
            ((GsFldH4*)(buf + (offsetof(PBFRAMEBUF, o2_display) + 2)))->b = ((GsFldH4*)(env + (offsetof(PbDispEnv, display) + 2)))->b;
            ((GsFldB2*)(buf + (offsetof(PBFRAMEBUF, o2_display) + 3)))->b = ((GsFldB2*)(env + (offsetof(PbDispEnv, display) + 3)))->b;
            ((GsFldH12*)(buf + (offsetof(PBFRAMEBUF, o2_display))))->hi =
                ((u32)*(u16*)(env + (offsetof(PbDispEnv, display))) >> 4 & 0xFFF) +
                flag * (((u32)*(u16*)(env + (offsetof(PbDispEnv, display) + 2)) >> 5 & 0xF) + 1);
            ((GsFldW11b*)(buf + (offsetof(PBFRAMEBUF, o2_display))))->b =
                (*(u32*)(env + (offsetof(PbDispEnv, display))) >> 9 & 0x7FF) +
                selC * (((u32)*(u8*)(env + (offsetof(PbDispEnv, display) + 3)) >> 3 & 3) + 1);
            ((GsFldH12*)(buf + (offsetof(PBFRAMEBUF, o2_display) + 4)))->hi =
                (u32)*(u16*)(env + (offsetof(PbDispEnv, display) + 4)) >> 4 & 0xFFF;
            ((GsFldW11b*)(buf + (offsetof(PBFRAMEBUF, o2_display) + 4)))->b =
                (*(u32*)(env + (offsetof(PbDispEnv, display) + 4)) >> 9 & 0x7FF) - 1;
            }
        }

        *(u64*)(buf + (offsetof(PBFRAMEBUF, c1_frame))) = *(u64*)tA;
        *(u64*)(buf + (offsetof(PBFRAMEBUF, c1_zbuf))) = *(u64*)(tA + (offsetof(PbDrawEnv1Tpl, zbuf1)));
        *(u64*)(buf + (offsetof(PBFRAMEBUF, c1_xyoffset))) = *(u64*)(tA + (offsetof(PbDrawEnv1Tpl, xyoffset1)));
        *(u64*)(buf + (offsetof(PBFRAMEBUF, c1_scissor))) = *(u64*)(tA + (offsetof(PbDrawEnv1Tpl, scissor1)));
        *(u64*)(buf + (offsetof(PBFRAMEBUF, c1_test))) = *(u64*)(tA + (offsetof(PbDrawEnv1Tpl, test1)));
        *(u64*)(buf + (offsetof(PBFRAMEBUF, c2_frame))) = *(u64*)tB;
        *(u64*)(buf + (offsetof(PBFRAMEBUF, c2_zbuf))) = *(u64*)(tB + (offsetof(PbDrawEnv2Tpl, zbuf2)));
        *(u64*)(buf + (offsetof(PBFRAMEBUF, c2_xyoffset))) = *(u64*)(tB + (offsetof(PbDrawEnv2Tpl, xyoffset2)));
        *(u64*)(buf + (offsetof(PBFRAMEBUF, c2_scissor))) = *(u64*)(tB + (offsetof(PbDrawEnv2Tpl, scissor2)));
        *(u64*)(buf + (offsetof(PBFRAMEBUF, c2_test))) = *(u64*)(tB + (offsetof(PbDrawEnv2Tpl, test2)));
        *(u64*)(buf + (offsetof(PBFRAMEBUF, prmodecont))) = *(u64*)(tA + (offsetof(PbDrawEnv1Tpl, prmodecont)));
        *(u64*)(buf + (offsetof(PBFRAMEBUF, colclamp))) = *(u64*)(tA + (offsetof(PbDrawEnv1Tpl, colclamp)));
        pb_colclamp_on = (*(u64*)(buf + (offsetof(PBFRAMEBUF, colclamp))) & 1) != 0;
        *(u64*)(buf + (offsetof(PBFRAMEBUF, dthe))) = *(u64*)(tA + (offsetof(PbDrawEnv1Tpl, dthe)));
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c1_fba) + 4)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c1_fba))) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c2_fba) + 4)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c2_fba))) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, dimx))) = 0x71603524;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, dimx) + 4)) = gifTag2;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, scanmsk) + 4)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, scanmsk))) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, fogcol) + 4)) = colorMask;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, fogcol))) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, pabe) + 4)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, pabe))) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, texa))) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, texa) + 4)) = 128;
        *(u64*)(buf + (offsetof(PBFRAMEBUF, clr_test))) = *(u64*)tC;
        *(u64*)(buf + (offsetof(PBFRAMEBUF, clr_prim))) = *(u64*)(tC + (offsetof(PbClearTpl, prim)));
        *(u64*)(buf + (offsetof(PBFRAMEBUF, clr_rgbaq))) = *(u64*)(tC + (offsetof(PbClearTpl, rgbaq)));
        *(u64*)(buf + (offsetof(PBFRAMEBUF, clr_xyz2a))) = *(u64*)(tC + (offsetof(PbClearTpl, xyz2a)));
        *(u64*)(buf + (offsetof(PBFRAMEBUF, clr_xyz2b))) = *(u64*)(tC + (offsetof(PbClearTpl, xyz2b)));
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c1_frame) + 12)) = 76;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c1_frame) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c1_zbuf) + 12)) = 78;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c1_zbuf) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c1_xyoffset) + 12)) = 24;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c1_xyoffset) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c1_scissor) + 12)) = 64;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c1_scissor) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c1_fba) + 12)) = 74;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c1_fba) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c1_test) + 12)) = 71;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c1_test) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c2_frame) + 12)) = 77;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c2_frame) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c2_zbuf) + 12)) = 79;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c2_zbuf) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c2_xyoffset) + 12)) = 25;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c2_xyoffset) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c2_scissor) + 12)) = 65;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c2_scissor) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c2_fba) + 12)) = 75;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c2_fba) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c2_test) + 12)) = 72;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, c2_test) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, prmodecont) + 12)) = 26;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, prmodecont) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, colclamp) + 12)) = 70;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, colclamp) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, dthe) + 12)) = 69;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, dthe) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, dimx) + 12)) = 68;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, dimx) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, scanmsk) + 12)) = 34;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, scanmsk) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, fogcol) + 12)) = 61;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, fogcol) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, pabe) + 12)) = 73;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, pabe) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, texa) + 12)) = 59;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, texa) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, clr_test) + 12)) = 71;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, clr_test) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, clr_prim) + 12)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, clr_prim) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, clr_rgbaq) + 12)) = 1;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, clr_rgbaq) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, clr_xyz2a) + 12)) = 5;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, clr_xyz2a) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, clr_xyz2b) + 12)) = 5;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, clr_xyz2b) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, pad) + 4)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, pad))) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, gif_tag))) = 0x8019;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, gif_tag) + 4)) = kBig;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, gif_tag) + 12)) = 14;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, gif_tag) + 8)) = 0;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, dma_tag))) = kNop;
        *(u32*)(buf + (offsetof(PBFRAMEBUF, dma_tag) + 4)) = 0;
        k++;
        envOff += 40;
        bufOff += 512;
    }

    scr = g->frame_p;
    {
        u8* pkt = scr->buf;

        ((GsFldH9*)(pkt + 480))->hi = (u16)blocks;
        ((GsFldH9*)(pkt + 496))->hi = (u16)blocks;
        ((GsFldH9*)(pkt + 32))->hi = 0;
        ((GsFldH9*)(pkt + 112))->hi = 0;
        ((GsFldH9*)(pkt + 48))->hi = (u16)dblBlocks;
        ((GsFldH9*)(pkt + 128))->hi = (u16)dblBlocks;
        pkt = g->frame_p->buf + 512;
        ((GsFldH9*)(pkt + 480))->hi = 0;
        ((GsFldH9*)(pkt + 496))->hi = 0;
        ((GsFldH9*)(pkt + 32))->hi = (u16)blocks;
        ((GsFldH9*)(pkt + 112))->hi = (u16)blocks;
        ((GsFldH9*)(pkt + 48))->hi = (u16)dblBlocks;
        ((GsFldH9*)(pkt + 128))->hi = (u16)dblBlocks;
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

            ((GsFldH9*)(s->buf_u + 0x1E0))->hi = (u16)s->out1.fbp_buf0;
            ((GsFldB6*)(s->buf_u + 0x1E1))->mid = (u8)s->out1.fbw;
            ((GsFldW5*)(s->buf_u + 0x1E0))->b = s->out1.psm;
            ((GsFldH11*)(s->buf_u + 0x1E4))->hi = (u16)s->out1.dbx;
            ((GsFldW11a*)(s->buf_u + 0x1E4))->b = s->out1.dby;
            ((GsFldH12*)(s->buf_u + 0x1E8))->hi = (u16)s->out1.dx;
            ((GsFldW11b*)(s->buf_u + 0x1E8))->b = s->out1.dy;
            ((GsFldH4*)(s->buf_u + 0x1EA))->b = (u16)s->out1.magh;
            ((GsFldB2*)(s->buf_u + 0x1EB))->b = (u8)s->out1.magv;
            ((GsFldH12*)(s->buf_u + 0x1EC))->hi = (u16)s->out1.dw;
            ((GsFldW11b*)(s->buf_u + 0x1EC))->b = s->out1.dh;
            ((GsFldH9*)(s->buf_u + 0x1F0))->hi = (u16)s->out2.fbp_buf0;
            ((GsFldB6*)(s->buf_u + 0x1F1))->mid = (u8)s->out2.fbw;
            ((GsFldW5*)(s->buf_u + 0x1F0))->b = s->out2.psm;
            ((GsFldH11*)(s->buf_u + 0x1F4))->hi = (u16)s->out2.dbx;
            ((GsFldW11a*)(s->buf_u + 0x1F4))->b = s->out2.dby;
            ((GsFldH12*)(s->buf_u + 0x1F8))->hi = (u16)s->out2.dx;
            ((GsFldW11b*)(s->buf_u + 0x1F8))->b = s->out2.dy;
            ((GsFldH4*)(s->buf_u + 0x1FA))->b = (u16)s->out2.magh;
            ((GsFldB2*)(s->buf_u + 0x1FB))->b = (u8)s->out2.magv;
            ((GsFldH12*)(s->buf_u + 0x1FC))->hi = (u16)s->out2.dw;
            ((GsFldW11b*)(s->buf_u + 0x1FC))->b = s->out2.dh;

            ((GsFldH9*)(s->buf_u + 0x3E0))->hi = (u16)s->out1.fbp_buf1;
            ((GsFldB6*)(s->buf_u + 0x3E1))->mid = (u8)s->out1.fbw;
            ((GsFldW5*)(s->buf_u + 0x3E0))->b = s->out1.psm;
            ((GsFldH11*)(s->buf_u + 0x3E4))->hi = (u16)s->out1.dbx;
            ((GsFldW11a*)(s->buf_u + 0x3E4))->b = s->out1.dby;
            ((GsFldH12*)(s->buf_u + 0x3E8))->hi = (u16)s->out1.dx;
            ((GsFldW11b*)(s->buf_u + 0x3E8))->b = s->out1.dy;
            ((GsFldH4*)(s->buf_u + 0x3EA))->b = (u16)s->out1.magh;
            ((GsFldB2*)(s->buf_u + 0x3EB))->b = (u8)s->out1.magv;
            ((GsFldH12*)(s->buf_u + 0x3EC))->hi = (u16)s->out1.dw;
            ((GsFldW11b*)(s->buf_u + 0x3EC))->b = s->out1.dh;
            ((GsFldH9*)(s->buf_u + 0x3F0))->hi = (u16)s->out2.fbp_buf1;
            ((GsFldB6*)(s->buf_u + 0x3F1))->mid = (u8)s->out2.fbw;
            ((GsFldW5*)(s->buf_u + 0x3F0))->b = s->out2.psm;
            ((GsFldH11*)(s->buf_u + 0x3F4))->hi = (u16)s->out2.dbx;
            ((GsFldW11a*)(s->buf_u + 0x3F4))->b = s->out2.dby;
            ((GsFldH12*)(s->buf_u + 0x3F8))->hi = (u16)s->out2.dx;
            ((GsFldW11b*)(s->buf_u + 0x3F8))->b = s->out2.dy;
            ((GsFldH4*)(s->buf_u + 0x3FA))->b = (u16)s->out2.magh;
            ((GsFldB2*)(s->buf_u + 0x3FB))->b = (u8)s->out2.magv;
            ((GsFldH12*)(s->buf_u + 0x3FC))->hi = (u16)s->out2.dw;
            ((GsFldW11b*)(s->buf_u + 0x3FC))->b = s->out2.dh;

            ((GsFldB1a*)(s->buf_u + 0x1C0))->a = (u8)s->out1.on;
            ((GsFldB1b*)(s->buf_u + 0x1C0))->b = (u8)s->out2.on;
            *(u8*)(s->buf_u + offsetof(PBFRAMEBUF, o__pmode) + 1) = s->alpha;
            *(f64*)(s->buf_u + offsetof(PBFRAMEBUF, o__pmode) + 8) =
                *(f64*)(s->buf_u + offsetof(PBFRAMEBUF, o__pmode));
            ((GsFldB1a*)(s->buf_u + 0x3C0))->a = (u8)s->out1.on;
            ((GsFldB1b*)(s->buf_u + 0x3C0))->b = (u8)s->out2.on;
            *(u8*)(s->buf_u + sizeof(PBFRAMEBUF) + offsetof(PBFRAMEBUF, o__pmode) + 1) =
                s->alpha;
            *(f64*)(s->buf_u + sizeof(PBFRAMEBUF) + offsetof(PBFRAMEBUF, o__pmode) + 8) =
                *(f64*)(s->buf_u + sizeof(PBFRAMEBUF) + offsetof(PBFRAMEBUF, o__pmode));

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
        s->out1.fbp_buf0 = (((PBFRAMEBUF*)s->buf_u)[0].o1_dispfb.h[0] >> 7) & 0x1FF;
        s->out1.fbp_buf1 = (((PBFRAMEBUF*)s->buf_u)[1].o1_dispfb.h[0] >> 7) & 0x1FF;
        s->out1.fbw = (((PBFRAMEBUF*)s->buf_u)[0].o1_dispfb.b[1] >> 1) & 0x3F;
        s->out1.psm = (((PBFRAMEBUF*)s->buf_u)[0].o1_dispfb.w[0] >> 12) & 0x1F;
        s->out1.dbx = (((PBFRAMEBUF*)s->buf_u)[0].o1_dispfb.h[2] >> 5) & 0x7FF;
        s->out1.dby = (((PBFRAMEBUF*)s->buf_u)[0].o1_dispfb.w[1] >> 10) & 0x7FF;
        s->out1.dx = (((PBFRAMEBUF*)s->buf_u)[0].o1_display.h[0] >> 4) & 0xFFF;
        s->out1.dy = (((PBFRAMEBUF*)s->buf_u)[0].o1_display.w[0] >> 9) & 0x7FF;
        s->out1.magh = (((PBFRAMEBUF*)s->buf_u)[0].o1_display.h[1] >> 5) & 0xF;
        s->out1.magv = (((PBFRAMEBUF*)s->buf_u)[0].o1_display.b[3] >> 3) & 3;
        s->out1.dw = (((PBFRAMEBUF*)s->buf_u)[0].o1_display.h[2] >> 4) & 0xFFF;
        s->out1.dh = (((PBFRAMEBUF*)s->buf_u)[0].o1_display.w[1] >> 9) & 0x7FF;
        s->out2.fbp_buf0 = (((PBFRAMEBUF*)s->buf_u)[0].o2_dispfb.h[0] >> 7) & 0x1FF;
        s->out2.fbp_buf1 = (((PBFRAMEBUF*)s->buf_u)[1].o2_dispfb.h[0] >> 7) & 0x1FF;
        s->out2.fbw = (((PBFRAMEBUF*)s->buf_u)[0].o2_dispfb.b[1] >> 1) & 0x3F;
        s->out2.psm = (((PBFRAMEBUF*)s->buf_u)[0].o2_dispfb.w[0] >> 12) & 0x1F;
        s->out2.dbx = (((PBFRAMEBUF*)s->buf_u)[0].o2_dispfb.h[2] >> 5) & 0x7FF;
        s->out2.dby = (((PBFRAMEBUF*)s->buf_u)[0].o2_dispfb.w[1] >> 10) & 0x7FF;
        s->out2.dx = (((PBFRAMEBUF*)s->buf_u)[0].o2_display.h[0] >> 4) & 0xFFF;
        s->out2.dy = (((PBFRAMEBUF*)s->buf_u)[0].o2_display.w[0] >> 9) & 0x7FF;
        s->out2.magh = (((PBFRAMEBUF*)s->buf_u)[0].o2_display.h[1] >> 5) & 0xF;
        s->out2.magv = (((PBFRAMEBUF*)s->buf_u)[0].o2_display.b[3] >> 3) & 3;
        s->out2.dw = (((PBFRAMEBUF*)s->buf_u)[0].o2_display.h[2] >> 4) & 0xFFF;
        s->out2.dh = (((PBFRAMEBUF*)s->buf_u)[0].o2_display.w[1] >> 9) & 0x7FF;
        s->out1.on = (((PBFRAMEBUF*)s->buf_u)[0].o__pmode[0].b[0] >> 7) & 1;
        s->out2.on = (((PBFRAMEBUF*)s->buf_u)[0].o__pmode[0].b[0] >> 6) & 1;
        s->alpha = ((PBFRAMEBUF*)s->buf_u)[0].o__pmode[0].b[1];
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
