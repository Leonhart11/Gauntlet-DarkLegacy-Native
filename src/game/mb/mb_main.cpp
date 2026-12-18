/* A C++ unit (GC __FILE__ "MB_MAIN.CPP", Xbox code\mb\mb_main.cpp); compiled
 * as C, its .bss and .sbss objects are laid out differently. C linkage
 * throughout. */
#ifdef __cplusplus
extern "C" {
#endif
#include "game/ps2/ml_timer.h"
#include "game/mb/mb_main.h"

/* mb_main - top of the MB graphics library (Xbox MB_MAIN.OBJ), .text
 * 0x800B6ED8..0x800B7758: the per-frame present and render (MBEndFrame), the
 * library init/teardown (MBInit) and a 1/sqrt lookup table. The string
 * "MB_MAIN.CPP:__LINE__" (0x80115D90) is used only by MBEndFrame. */

#include "game/pbwindow.h"
#include "game/ps2/fakelib.h"
#include "game/mb/mb_lights.h"
#include "game/mb/mb_stats.h"
#include "game/mb/mb_window.h"
#include "game/mb/mb_objects.h"
#include "game/mb/mb_model.h"
#include "game/mb/mb_tree.h"
#include "game/mb/mb_font.h"
#include "game/mb/mb_particle.h"
#include "game/mb/mb_blit.h"
#include "game/pb/pb_irqhandle.h"
#include "game/pb/pb_utils.h"
#include "game/pb/pb_frame.h"
#include "game/pb/pb_attribute.h"
#include "game/pb/pb_diag.h"
#include "game/pb/pb_dma.h"
#include "game/pb/pb_global.h"
#include "game/pb/pb_tree.h"
#include "game/pb/pb_texture.h"
#include "game/pb/pb_window.h"
#include "game/pb/pb_objregs.h"
#include "game/world/world.h"
#include "game/libc.h"

/* .sdata */
s32 mb_frame_timeout = 2000;         /* frame-budget threshold (0 = disabled) */

/* .sbss */
u32 MB_frame_start_ticks;            /* MBInit pbGetTime base (PS2 MBInitStuff stores pbGetTime() here) */
s32 MB_IndexProfileFrameRate;                /* CPU-time history write cursor (0..0x7F) */
vs32 SwapBuf;               /* PS2 SwapBuf (by position and use); MBEndFrame spins while nonzero (volatile: the loop rereads it); nothing on GC sets it */
s32 firsttime;                /* 1 until the first MBInit; later calls tear down instead */
s8 firsttime_init;                 /* init guard for firsttime */
s32 mb_slow_frame;                /* slow-frame (over-budget) counter */
u32 LastFrame;                /* sSeconds latch for the frame gate */

/* .bss */
s32 MboxGlobal[6];             /* PS2 MboxGlobal (0x18 bytes); [1] is the blit page the object queues record */
u32 MB_ProfileFrameRate[128];           /* per-frame pbGetTime history ring */
f32 mb_invsqrt_table[1001];          /* MB 1/sqrt lookup table (built by mbInitInvSqrtTable) */

/* Dolphin SDK; no header in include/dolphin declares these */
void DEMOSwapBuffers(void);
void DEMODoneRender(void);
void GXSetZMode(int enable, int func, int update);

typedef union MBFloatBits {
    u32 u;
    f32 f;
} MBFloatBits;

/* MSL float constants (src/MSL/atanf.c); the game includes no MSL header */
extern u8 __float_nan[];
extern u8 __float_huge[];

static inline int mbNonzero(f64 x, f64 zero)
{
    return x != zero;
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
    f64 guess;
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

/* forward declarations */
void mbInitInvSqrtTable(void);
f32 mbInvSqrtLookup(f64 x);

/* Present the last frame, wait until 0x22 sSeconds ticks have passed since the
 * previous present, then set up and render the next frame (pbTreeTraverse). */
void MBEndFrame(void) {
    PBGLOBAL* wg = pbg;
    u8 unused[8];

    DEMOSwapBuffers();
    /* frame pacing: at least 0x22 ticks since the last present */
    while ((u32)(sSeconds - LastFrame) < 0x22) {
        pbPulseTime();
    }
    LastFrame = sSeconds;

    if (wg->frame_p->mode == 1) {
        MBClearText();
        return;
    }

    pbDiagMenu();
    MB_IndexProfileFrameRate = MB_IndexProfileFrameRate + 1;
    MB_IndexProfileFrameRate = MB_IndexProfileFrameRate & 0x7F;
    MB_ProfileFrameRate[MB_IndexProfileFrameRate] = pbGetTime();

    while (SwapBuf != 0) {
        /* nothing on GC sets SwapBuf */
    }
    pbResetSeqCnt();

    /* frame is u32, but the original compares signed (cmpw); without the
     * cast this becomes cmplw. */
    if (mb_frame_timeout != 0 && (s32)TimersFYB[3].frame > mb_frame_timeout) {
        mb_slow_frame++;
    }

    pbSetTime(0);
    reset_timer_funcFYB(5);
    reset_timer_funcFYB(4);
    reset_timer_funcFYB(3);

    wg->frame_p->frame_cnt++;

    pbSetupFrame();
    FlushCache(0);
    pbGsSyncPath(0, 0, "MB_MAIN.CPP:__LINE__");
    pbWinSetup();
    pbGsSyncPath(0, 0, "MB_MAIN.CPP:__LINE__");
    pbGetTime();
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
    InitFrontFaceYaw(&MboxWinPtr->worldcammat.mat[8]);
    pbTreeTraverse();
    MBClearText();
    MBResetBlits();
    pbGetTime();
    DEMODoneRender();
    GXSetZMode(1, 6, 1);
}

/* First call: pbInitGlobal and friends; later calls: pbCloseGlobal. Either
 * way it then resets the MB subsystems. */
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

    MboxGlobal[0] = 0;
    MB_frame_start_ticks = pbGetTime();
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

/* The linker strips it, but compiling it gives the original .sdata2 order:
   without it the literals of mbInvSqrtLookup and mbInitInvSqrtTable move. */
static f64 mbPoolOrder(f64 x)
{
    return x + 1.0;
}

/* Approximate 1/sqrt(x) from mb_invsqrt_table: the magnitude of x picks a
 * 200-entry block, x scaled by that block's step picks the entry; x >= 2000000
 * gives entry 1000. */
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

/* Fill mb_invsqrt_table: five blocks of 200 entries 1/sqrt(step * i),
 * i = 1..200, steps 0.05, 1, 20, 500, 10000, then 1e-5 at index 1000. */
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
