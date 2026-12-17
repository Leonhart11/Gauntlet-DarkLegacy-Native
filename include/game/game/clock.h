#ifndef GAME_GAME_CLOCK_H
#define GAME_GAME_CLOCK_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Frame clock (Xbox CLOCK.OBJ). */
extern f32 Time;              /* game time in seconds; stops while frozen or in options, wraps at 18000 */
extern f32 ATime;             /* Time as of the last advance */
extern f32 last_frame_time;
extern f32 SPF;        /* seconds this frame */
extern f32 FPS;
extern s32 ITime;
extern s32 AFrame;
extern u32 vb_elapsed;            /* 60 Hz ticks this frame (pbLoad delta) */
extern s32 vb_elapsed_ctl;
extern u32 cpu_ticks;
extern u32 ticks_elapsed;
extern s32 paused;              /* set while message.c scrolls text; attract/message timers wait */
extern s32 steptime;
extern s32 aframe_frac;
extern u32 last_ticks;
extern s32 last_vb_counter;

void ResetClock(void);
void InitializeClockIRQ(void);
void ClockOncePerFrame(void);

#ifdef __cplusplus
}
#endif

#endif
