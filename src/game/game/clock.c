/* game/game/clock.c: 0x8002EFE8-0x8002F2D4 (Xbox CLOCK.OBJ): the frame clock
 * (ResetClock / InitializeClockIRQ / ClockOncePerFrame). */

#include "types.h"
#include "game/game/clock.h"
#include "game/gamemode.h"
#include "game/sys/ml_mem.h"
#include "game/game/controls.h"
#include "game/ui/screensaver.h"
#include "game/ui/options.h"
#include "game/game/gamemain.h"

/* CLOCK state, .sbss 0x80344558..0x80344598. MWCC emits these tentative
 * definitions in reverse declaration order (swapping two fails). gGameBusy is
 * only used outside this TU (screensaver.c sets it, attract.c, message.c and
 * auxscreen.c wait on it). last_timer_count, last_frame_time, last_vb_counter: Xbox
 * CLOCK.OBJ names, consecutive in both builds and in the same order. */
f32 gGameTime;
f32 gClockFrameStep;
f32 gClockFrameReciprocal;
s32 gClockFrameNumber;
f32 gClockTime;
s32 InfFrame;
u32 gFrameTicks;
s32 gClockStepTicks;
u32 gClockCurrentTime;
u32 gClockElapsedTime;
s32 sClockAccumulator;
s32 gGameBusy;
s32 last_vb_counter;
u32 last_frame_time;
s32 last_timer_count;
f32 gClockPreviousTime;


void ResetClock(void)
{
    gClockFrameNumber = 0;
    gGameTime = 0.0f;
    gClockTime = 0.0f;
    InfFrame = 0;
    last_vb_counter = 0;
    gClockFrameReciprocal = 0.0f;
    gClockFrameStep = 0.0f;
    gClockPreviousTime = 0.0f;
}

void InitializeClockIRQ(void)
{
    gClockFrameNumber = 0;
    gGameTime = 0.0f;
    gClockTime = 0.0f;
    InfFrame = 0;
    last_vb_counter = 0;
    gClockFrameReciprocal = 0.0f;
    gClockFrameStep = 0.0f;
    gClockPreviousTime = 0.0f;
}

void ClockOncePerFrame(void)
{
    s32 freeze = 0;
    s32 resumed = 0;

    if ((gControllerButtons & 8) != 0) {
        freeze = 1;
        if ((sPreviousFlags & ((u64)8 << 32)) != 0) {
            sClockAccumulator = 0;
            freeze = 0;
            resumed = 1;
        } else if ((gControllerButtons & ((u64)8 << 32)) != 0) {
            if (sClockAccumulator >= 60) {
                sClockAccumulator -= 4;
                freeze = 0;
            } else {
                sClockAccumulator += gClockStepTicks;
            }
        }
    }
    if ((gControllerButtons & 4) != 0 &&
        gGameMode == MG_PLAY) {
        freeze = 1;
    }

    gFrameTicks = *(volatile u32*)&pbLoad - last_timer_count;
    gClockStepTicks = gFrameTicks;
    last_timer_count = *(volatile u32*)&pbLoad;
    gClockCurrentTime = pbGetTime();
    gClockElapsedTime = gClockCurrentTime - last_frame_time;
    last_frame_time = gClockCurrentTime;

    if (options_state != 0 || gModalRenderDepth != 0 || (freeze && !resumed)) {
        gFrameTicks = 0;
        if (options_state != 100) {
            gClockElapsedTime = 0;
        }
        gClockFrameStep = 0.0f;
        gClockFrameReciprocal = 30.0f;
    } else if (resumed || gFrameTicks > 60 || gFrameTicks == 0) {
        gFrameTicks = 2;
        gClockElapsedTime = 10000000;
        gClockFrameStep = 1.0f / 30.0f;
        gClockFrameReciprocal = 30.0f;
    } else {
        gClockFrameStep = (f32)gFrameTicks / 60.0f;
        gClockFrameReciprocal = 1.0f / gClockFrameStep;
    }
    if (gClockElapsedTime > 300000000) {
        gClockElapsedTime = 10000000;
    }
    if (!freeze && options_state == 0) {
        gGameTime += gClockFrameStep;
        if (gGameTime > 18000.0f) {
            gGameTime =
                /* gGameTime is read through a volatile cast here and in the two reads
                 * below: a plain read changes the code at each of the three */
                *(volatile f32*)&gGameTime - 18000.0f;
        }
        gClockFrameNumber =
            (s32)(1000.0f * *(volatile f32 *)&gGameTime + 0.5f);
        gClockTime = *(volatile f32*)&gGameTime;
        InfFrame++;
    }
    gClockPreviousTime = gGameTime;
}
