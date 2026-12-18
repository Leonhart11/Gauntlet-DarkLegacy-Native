/* code/game/clock.c: 0x8002EFE8-0x8002F2D4 (Xbox CLOCK.OBJ): the frame clock
 * (InitializeClockIRQ / ResetClock / ClockOncePerFrame). */

#include "types.h"
#include "code/game/clock.h"
#include "game/gamemode.h"
#include "code/mb/ml_mem.h"
#include "code/game/controls.h"
#include "code/game/message.h"
#include "code/game/options.h"
#include "code/game/gamemain.h"
#include "code/game/gamedefs.h"

/* CLOCK state, .sbss 0x80344558..0x80344598. MWCC emits these tentative
 * definitions in reverse declaration order (swapping two fails). paused is
 * only used outside this TU (message.c sets it, attract.c, tutorial.c and
 * auxscreen.c wait on it). Names: PS2 clock.c globals (paused, Time, SPF, FPS,
 * ITime, ATime, AFrame, vb_elapsed, vb_elapsed_ctl, cpu_ticks, ticks_elapsed)
 * and statics (last_vb_counter, last_ticks, aframe_frac, last_frame_time;
 * steptime is a function static there), matched by the PS2 ClockOncePerFrame
 * and ResetClock, which use each in the same place. Xbox PDB has the same
 * names; Time is `volatile float` there (here three reads use volatile casts). */
f32 Time;
f32 SPF;
f32 FPS;
s32 ITime;
f32 ATime;
s32 AFrame;
u32 vb_elapsed;
s32 vb_elapsed_ctl;
u32 cpu_ticks;
u32 ticks_elapsed;
s32 steptime;
s32 paused;
s32 aframe_frac;
u32 last_ticks;
s32 last_vb_counter;
f32 last_frame_time;


void InitializeClockIRQ(void)
{
    ITime = 0;
    Time = 0.0f;
    ATime = 0.0f;
    AFrame = 0;
    aframe_frac = 0;
    FPS = 0.0f;
    SPF = 0.0f;
    last_frame_time = 0.0f;
}

void ResetClock(void)
{
    ITime = 0;
    Time = 0.0f;
    ATime = 0.0f;
    AFrame = 0;
    aframe_frac = 0;
    FPS = 0.0f;
    SPF = 0.0f;
    last_frame_time = 0.0f;
}

void ClockOncePerFrame(void)
{
    s32 freeze = 0;
    s32 resumed = 0;

    if ((AuxLevels & 8) != 0) {
        freeze = 1;
        if ((AuxEdges & ((u64)8 << 32)) != 0) {
            steptime = 0;
            freeze = 0;
            resumed = 1;
        } else if ((AuxLevels & ((u64)8 << 32)) != 0) {
            if (steptime >= 60) {
                steptime -= 4;
                freeze = 0;
            } else {
                steptime += vb_elapsed_ctl;
            }
        }
    }
    if ((AuxLevels & 4) != 0 &&
        game_mode == MG_PLAY) {
        freeze = 1;
    }

    vb_elapsed = *(volatile u32*)&pbLoad - last_vb_counter;
    vb_elapsed_ctl = vb_elapsed;
    last_vb_counter = *(volatile u32*)&pbLoad;
    cpu_ticks = pbGetCPUTime();
    ticks_elapsed = cpu_ticks - last_ticks;
    last_ticks = cpu_ticks;

    if (optmenu_active != 0 || messagebox_state != 0 || (freeze && !resumed)) {
        vb_elapsed = 0;
        if (optmenu_active != 100) {
            ticks_elapsed = 0;
        }
        SPF = 0.0f;
        FPS = 30.0f;
    } else if (resumed || vb_elapsed > 60 || vb_elapsed == 0) {
        vb_elapsed = 2;
        ticks_elapsed = 10000000;
        SPF = 1.0f / 30.0f;
        FPS = 30.0f;
    } else {
        SPF = (f32)vb_elapsed / 60.0f;
        FPS = 1.0f / SPF;
    }
    if (ticks_elapsed > 300000000) {
        ticks_elapsed = 10000000;
    }
    if (!freeze && optmenu_active == 0) {
        Time += SPF;
        if (Time > 18000.0f) {
            Time =
                /* Time is read through a volatile cast here and in the two reads
                 * below: a plain read changes the code at each of the three */
                *(volatile f32*)&Time - 18000.0f;
        }
        ITime =
            (s32)(1000.0f * *(volatile f32 *)&Time + 0.5f);
        ATime = *(volatile f32*)&Time;
        AFrame++;
    }
    last_frame_time = Time;
}
