/* game/mb/mb_main.c: 0x800B6ED8-0x800B7758. From sabishii-bit's Gauntlet decomp (game/mb/mb_main.c), names mapped to this project's symbols. */
/* MB_MAIN.CPP is a C++ translation unit (compiled -lang=c++): its .bss and
 * .sbss objects are laid out in definition order. C linkage throughout. */
#ifdef __cplusplus
extern "C" {
#endif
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
#define ASM asm
#else
#define DECL_SECT(name)
#define WEAKFUNC
#define ASM
#endif

#define SECTION_INIT DECL_SECT(".init")

#ifdef __MWERKS__
#define ATTRIBUTE_ALIGN(n) __attribute__((aligned(n)))
#else
#define ATTRIBUTE_ALIGN(n)
#endif

#endif

/* ---- end types.h ---- */
/* ---- from game/timing.h ---- */
#ifndef GAME_TIMING_H
#define GAME_TIMING_H

/* types.h: already included above */

/* Xbox TIMERDESCFYB/TIMERFYB corroborate the GameCube profiling records.
 * The timer renderer uses 28-byte descriptors and 16-byte timer samples. */
typedef struct TimerDesc {
    char name[16];
    s32 level;
    u32 color;
    u32 precision;
} TimerDesc;

typedef struct TimerSample {
    u32 frame;
    u32 count;
    u32 current;
    u32 last_frame;
} TimerSample;

/* TimersFYB: 24 platform profiling samples at GC 0x802C45CC, distinct
 * from the registered game timers. */
extern TimerSample TimersFYB[24];

struct MBBlit;

/* TimersAddList: existing GC label retained pending a coordinated rename. */
void TimersAddList(TimerSample* timers, TimerDesc* descriptors,
                struct MBBlit** blits, s32 count);

#endif

/* ---- end game/timing.h ---- */

/* Midway "MB" model-buffer library main file (GCN MB_MAIN.CPP TU,
 * .text 0x800B6ED8-0x800B7758). This is the top of the MB graphics
 * library: the per-frame present/flush entry point (MBEndFrame), the
 * one-time library init/teardown driver (MBInit), and a fast 1/sqrt
 * table used by the MB perspective / distance-scale code.
 *
 * TU identity is pinned by the assert-watermark string "MB_MAIN.CPP:__LINE__"
 * (0x80115D90), referenced only by MBEndFrame. The neighbouring TUs in this
 * address run are separate objects (MB_FONT below at ~0x800B53B4, mb_lights
 * ending at 0x800B6ED8, and the objects.ngc/textures.ngc model loader above
 * at 0x800B7758) and are NOT part of this file.
 *
 * cflags_demo (-O4 no-peephole, -Cpp_exceptions on, -str reuse,readonly):
 * dtk attributes two extabindex entries here (MBEndFrame + MBInit), the
 * only two functions in this TU that save LR, confirming exceptions-on.
 *
 * Status: all four target functions are byte-exact after pool-symbol
 * normalization. The TU remains NonMatching because mbPoolOrder is a 12-byte
 * synthetic function needed to reproduce the original .sdata2 literal order.
 */

#include "game/pbwindow.h"

/* ---- MB_MAIN globals (resolved via symbols.txt / auto data objects) ---- */
/* Screen block hung off PBWINGLOBALS::screen (partial view: only the
 * fields MBEndFrame touches). */
typedef struct PBGLOBAL_FRAME {
    /* 0x00 */ u8 unk00[4];
    /* 0x04 */ s32 frame_cnt;
    /* 0x08 */ u8 unk08[8];
    /* 0x10 */ s32 mode;           /* 1 = skip the full present path */
} PBGLOBAL_FRAME;

/* Partial view of the live MB window (mb_window.c MBWINDOW, 0x1A8 bytes). */
typedef struct MBWorldWindow {
    /* 0x00 */ u8 unk00[0x84];
    /* 0x84 */ f32 frontYaw[1];    /* face-yaw state, start of the block */
} MBWorldWindow;

extern PBWINGLOBALS* gWinGlobals; /* 0x80344FC0 : window/model-mgr context ptr */
extern u32 sSeconds;             /* pbutils frame-time counter (owned by pbutils) */

extern MBWorldWindow* gMBCurWindow; /* live MB window */

extern s32 pixelsDrawn;         /* cleared each MBInit */
extern u8 gDmaNullPacket;          /* MBInit registration blob (passed by address) */


/* .sdata */
s32 mb_frame_timeout = 2000;         /* frame-budget threshold (0 = disabled) */

/* .sbss */
u32 mb_init_cpu_time;                /* MBInit CPU-time base */
s32 mb_cpu_time_idx;                /* CPU-time history write cursor (0..0x7F) */
vs32 mb_render_busy;               /* render-thread busy flag (spun on) */
s32 firsttime;                /* pending-(re)init flag */
s8 firsttime_init;                 /* init guard for firsttime */
s32 mb_slow_frame;                /* slow-frame (over-budget) counter */
u32 LastFrame;                /* sSeconds latch for the frame gate */

/* .bss */
u32 mb_blit_page[6];             /* current blit page block */
u32 mb_cpu_time_hist[128];           /* per-frame pbGetCPUTime history ring */
f32 mb_invsqrt_table[1001];          /* MB 1/sqrt lookup table (built by mbInitInvSqrtTable) */

/* ---- externs: functions in sibling TUs (resolved via symbols.txt) ---- */
extern void DEMOSwapBuffers(void);
extern void DEMODoneRender(void);
extern void pbPulseTime(void);
extern void pbSetTime(int t);
extern u32  pbGetCPUTime(void);
extern void pbWinSetup(void);
extern void pbInitGlobal(void);
extern void pbCloseGlobal(void);
extern void MBPsysStartFrame(void);       /* 0x800D1074 */
extern void MBResetBlits(void);           /* 0x800B4028 */
extern void InitFrontFaceYaw(f32* cam);    /* 0x800B9898 */
extern void GXSetZMode(int enable, int func, int update);

extern void pbDiagMenu(void);
extern void pbResetSeqCnt(void);
extern void pbSetupFrame(void);
extern void FlushCache(int mode);
extern void pbGsSyncPath(int a, int b, const char* s);
extern void pbResetTextures(void);
extern void pbTreeTraverse(void);
extern void pbInitDORegs(void);
extern void reset_timer_funcFYB(int layer);
extern void pbDmaSchedule(int a, void* b, int c);
extern void pbSetVirtualScreenSize(f32 w, f32 h);
extern void MBInitStats(void);
extern void MBOX_ResetModels(void);
extern void MBTreeInit(void);
extern void MBInitWindows(void);
extern void MBSetBGColor(int a, int b, int c);
extern void MBInitLights(void);
extern void MBResetFontData(void);
extern void MBClearText(void);

extern f64 sqrt(f64 x);
extern f64 __frsqrte(f64 x);

typedef union MBFloatBits {
    u32 u;
    f32 f;
} MBFloatBits;

extern u8 __float_nan[];
extern u8 __float_huge[];

static inline int mbNonzero(f64 x, f64 zero)
{
    return x != zero;
}

static inline f64 mbSqrt(f64 x)
{
    register f64 guess;

    if (x > 0.0) {
        guess = __frsqrte(x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        return x * guess;
    }
    if (x == 0.0) {
        return 0.0;
    }
    if (mbNonzero(x, 0.0)) {
        return *(f32*)__float_nan;
    }
    return *(f32*)__float_huge;
}

#define MB_SQRT(result, value)                                                   \
    do {                                                                         \
        f64 x = (value);                                                         \
        f64 guess;                                                               \
        if (x > 0.0) {                                                          \
            guess = __frsqrte(x);                                                \
            guess = 0.5 * guess * (3.0 - guess * guess * x);                    \
            guess = 0.5 * guess * (3.0 - guess * guess * x);                    \
            guess = 0.5 * guess * (3.0 - guess * guess * x);                    \
            (result) = 0.5 * guess * (3.0 - guess * guess * x);                 \
            (result) = x * (result);                                             \
        } else if (x == 0.0) {                                                  \
            (result) = 0.0;                                                      \
        } else {                                                                 \
            if (mbNonzero(x, 0.0)) {                                             \
                (result) = *(f32*)__float_nan;                                   \
            } else {                                                             \
                (result) = *(f32*)__float_huge;                                  \
            }                                                                    \
        }                                                                        \
    } while (0)

static inline f32 mbSqrtFAccurate(f32 x)
{
    register f64 guess;
    volatile f32 y;

    if (x > 0.0f) {
        guess = __frsqrte((f64)x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}

/* forward decls for this TU */
void mbInitInvSqrtTable(void);
f32 mbInvSqrtLookup(f64 x);

/* MBEndFrame @0x800B6ED8 : end-of-frame present + window-layer flush. */
void MBEndFrame(void) {
    PBWINGLOBALS* wg = gWinGlobals;
    u8 unused[8];

    DEMOSwapBuffers();
    /* pace to the frame boundary (~0x22 ticks since the last present) */
    while ((u32)(sSeconds - LastFrame) < 0x22) {
        pbPulseTime();
    }
    LastFrame = sSeconds;

    if (((PBGLOBAL_FRAME*)wg->frame_p)->mode == 1) {
        MBClearText();
        return;
    }

    pbDiagMenu();
    mb_cpu_time_idx = mb_cpu_time_idx + 1;
    mb_cpu_time_idx = mb_cpu_time_idx & 0x7F;
    mb_cpu_time_hist[mb_cpu_time_idx] = pbGetCPUTime();

    while (mb_render_busy != 0) {
        /* wait for the render thread */
    }
    pbResetSeqCnt();

    /* The retail comparison interprets the unsigned timer bits as signed
     * (cmpw), including wraparound; preserve that existing behavior. */
    if (mb_frame_timeout != 0 && (s32)TimersFYB[3].frame > mb_frame_timeout) {
        mb_slow_frame++;
    }

    pbSetTime(0);
    reset_timer_funcFYB(5);
    reset_timer_funcFYB(4);
    reset_timer_funcFYB(3);

    ((PBGLOBAL_FRAME*)wg->frame_p)->frame_cnt++;

    pbSetupFrame();
    FlushCache(0);
    pbGsSyncPath(0, 0, "MB_MAIN.CPP:__LINE__");
    pbWinSetup();
    pbGsSyncPath(0, 0, "MB_MAIN.CPP:__LINE__");
    pbGetCPUTime();
    MBPsysStartFrame();

    reset_timer_funcFYB(0);
    reset_timer_funcFYB(1);
    reset_timer_funcFYB(2);
    reset_timer_funcFYB(8);
    reset_timer_funcFYB(0xa);
    reset_timer_funcFYB(0xd);
    reset_timer_funcFYB(0xe);
    reset_timer_funcFYB(0xb);
    reset_timer_funcFYB(0xc);
    reset_timer_funcFYB(0xf);
    reset_timer_funcFYB(0x10);
    reset_timer_funcFYB(0x11);
    reset_timer_funcFYB(0x12);
    reset_timer_funcFYB(6);
    reset_timer_funcFYB(9);
    reset_timer_funcFYB(0x13);
    reset_timer_funcFYB(7);
    reset_timer_funcFYB(0x14);
    reset_timer_funcFYB(0x15);

    pbResetTextures();
    InitFrontFaceYaw(gMBCurWindow->frontYaw);
    pbTreeTraverse();
    MBClearText();
    MBResetBlits();
    pbGetCPUTime();
    DEMODoneRender();
    GXSetZMode(1, 6, 1);
}

/* MBInit @0x800B70EC : bring the MB library up (or tear it down) and reset
 * the per-subsystem frame state.  The firsttime latch selects init vs close. */
void MBInit(void) {
    if (!firsttime_init) {
        firsttime = 1;
        firsttime_init = 1;
    }
    pixelsDrawn = 0;

    if (firsttime) {
        pbInitGlobal();
        pbDmaSchedule(0x145, &gDmaNullPacket, 0);
        MBSetBGColor(0, 0, 0);
        firsttime = 0;
    } else {
        pbCloseGlobal();
    }

    mb_blit_page[0] = 0;
    mb_init_cpu_time = pbGetCPUTime();
    MBInitStats();
    mbInitInvSqrtTable();
    pbSetVirtualScreenSize(512.0f, 384.0f);
    MBOX_ResetModels();
    MBTreeInit();
    MBInitWindows();
    MBInitLights();
    MBResetFontData();
    pbInitDORegs();
}

/* Dead at link; fixes the original TU's first-use order for the shared 1.0
   double literal before the two lookup/table routines below. */
static f64 mbPoolOrder(f64 x)
{
    return x + 1.0;
}

/* mbInvSqrtLookup @0x800B71AC : fast 1/sqrt(x) via the piecewise-scaled
 * lookup table built by mbInitInvSqrtTable.  The magnitude of x selects a
 * 200-entry block; the fractional position within the block indexes it. */
f32 mbInvSqrtLookup(f64 x) {
    f32* t = mb_invsqrt_table;
    int idx;

    if (x >= 2000000.0) {
        idx = 1000;
    } else if (x >= 100000.0) {
        idx = (int)(x * 0.0001) + 800;
    } else if (x >= 4000.0) {
        idx = (int)(x * 0.002) + 600;
    } else if (x >= 200.0) {
        idx = (int)(x * 0.05) + 400;
    } else if (x >= 10.0) {
        idx = (int)x + 200;
    } else {
        idx = (int)(x * 20.0);
    }
    return t[idx];
}

/* mbInitInvSqrtTable @0x800B729C : precompute mb_invsqrt_table as 1/sqrt over
 * five decades of scale (block k = 0.05, 1, 20, 500, 10000), each 200
 * entries, plus a clamp value at index 1000. */
void mbInitInvSqrtTable(void) {
    f32* p = mb_invsqrt_table;
    int i;

    for (i = 1; i <= 200; i++) {
        f64 root;
        MB_SQRT(root, 0.05 * (f32)i);
        *p++ = (f32)(1.0 / root);
    }
    {
        int j;
        for (j = 1; j <= 200; j++) {
            *p++ = (f32)(1.0 / mbSqrtFAccurate((f32)j));
        }
    }
    for (i = 1; i <= 200; i++) {
        f64 root;
        MB_SQRT(root, 20.0 * (f32)i);
        *p++ = (f32)(1.0 / root);
    }
    for (i = 1; i <= 200; i++) {
        f64 root;
        MB_SQRT(root, 500.0 * (f32)i);
        *p++ = (f32)(1.0 / root);
    }
    for (i = 1; i <= 200; i++) {
        f64 root;
        MB_SQRT(root, 10000.0 * (f32)i);
        *p++ = (f32)(1.0 / root);
    }
    *p = 1e-5f;
}

#ifdef __cplusplus
}
#endif
