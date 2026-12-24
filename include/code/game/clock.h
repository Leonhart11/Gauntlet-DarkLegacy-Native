#ifndef CODE_GAME_CLOCK_H
#define CODE_GAME_CLOCK_H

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
#ifdef PLATFORM_PC
extern f32 vb_elapsed_f;          /* PC: 60 Hz ticks this frame with the fraction (vb_elapsed is the whole ticks
                                     due: 0 or 1 on most frames above 60 fps); for smooth movement */
extern s32 pc_aframe_stepped;     /* PC: AFrame moved on this frame (texture animations step only then) */
extern f32 pc_frames30;           /* PC: this frame in the GameCube's 30 Hz frames, at most 1: for what fades by a share a frame */
extern s32 pc_steps30;            /* PC: 1 on the frames at which the GameCube had one too, else 0: for what counts frames */
#define VB_SMOOTH(gc_expr) vb_elapsed_f   /* movement and turning by the frame's real time */
#else
#define VB_SMOOTH(gc_expr) gc_expr
#endif
extern u32 cpu_ticks;
extern u32 ticks_elapsed;
extern s32 paused;              /* set while message.c scrolls text; attract/message timers wait */
extern s32 steptime;
extern s32 aframe_frac;
extern u32 last_ticks;
extern s32 last_vb_counter;

void InitializeClockIRQ(void);
void ResetClock(void);
void ClockOncePerFrame(void);

#ifdef __cplusplus
}
#endif

#endif
