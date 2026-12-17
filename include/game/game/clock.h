#ifndef GAME_GAME_CLOCK_H
#define GAME_GAME_CLOCK_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Frame clock (Xbox CLOCK.OBJ). */
extern f32 gGameTime;              /* game time in seconds; stops while frozen or in options, wraps at 18000 */
extern f32 gClockTime;             /* gGameTime as of the last advance */
extern f32 gClockPreviousTime;
extern f32 gClockFrameStep;        /* seconds this frame */
extern f32 gClockFrameReciprocal;
extern s32 gClockFrameNumber;
extern s32 InfFrame;
extern u32 gFrameTicks;            /* 60 Hz ticks this frame (pbLoad delta) */
extern s32 gClockStepTicks;
extern u32 gClockCurrentTime;
extern u32 gClockElapsedTime;
extern s32 gGameBusy;              /* set while screensaver.c scrolls text; attract/message timers wait */
extern s32 sClockAccumulator;
extern s32 sLastVBlankCounter;
extern u32 sLastFrameTime;
extern s32 sLastTimerCount;

void ResetClock(void);
void InitializeClockIRQ(void);
void ClockOncePerFrame(void);

#ifdef __cplusplus
}
#endif

#endif
