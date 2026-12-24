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
#ifdef PLATFORM_PC /* the original calls pbGetCPUTime undeclared */
#include "code/mb/pb_utils.h"
#ifdef PLATFORM_PC
#include "../../../port/host/net_game.h"
#endif
#endif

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
#ifdef PLATFORM_PC
f32 vb_elapsed_f;
s32 pc_aframe_stepped = 1;
f32 pc_frames30 = 1.0f;
s32 pc_steps30 = 1;
int gfx_game_fps(void);
double gfx_frame_dt(void);
#endif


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
#ifdef PLATFORM_PC
    /* real frames (FrameRate other than 30): the frame's own time, in 60 Hz ticks with the fraction kept; whole
       ticks go to vb_elapsed (the game's timers) as they build up */
    if (gfx_game_fps() != 30) {
        static f32 pc_tick_acc;
        f32 ticks = (f32)(gfx_frame_dt() * 60.0);
        if (ticks > 60.0f) {
            ticks = 2.0f;   /* a long load: one GameCube frame, as below */
        }
        vb_elapsed_f = ticks;
        pc_tick_acc += ticks;
        vb_elapsed = (u32)(pc_tick_acc + 0.001f);
        pc_tick_acc -= (f32)vb_elapsed;
    } else {
        vb_elapsed_f = (f32)vb_elapsed;
    }
#endif
    vb_elapsed_ctl = vb_elapsed;
    last_vb_counter = *(volatile u32*)&pbLoad;
    cpu_ticks = pbGetCPUTime();
    ticks_elapsed = cpu_ticks - last_ticks;
    last_ticks = cpu_ticks;

#ifdef PLATFORM_PC
    if (((optmenu_active != 0 || messagebox_state != 0) && !net_on()) || (freeze && !resumed)) {
#else
    if (optmenu_active != 0 || messagebox_state != 0 || (freeze && !resumed)) {
#endif
        vb_elapsed = 0;
        if (optmenu_active != 100) {
            ticks_elapsed = 0;
        }
        SPF = 0.0f;
        FPS = 30.0f;
#ifdef PLATFORM_PC
        vb_elapsed_f = 0.0f;
    } else if (gfx_game_fps() != 30 && !resumed) {
        SPF = vb_elapsed_f / 60.0f;
        FPS = 1.0f / SPF;
#endif
    } else if (resumed || vb_elapsed > 60 || vb_elapsed == 0) {
        vb_elapsed = 2;
        ticks_elapsed = 10000000;
        SPF = 1.0f / 30.0f;
        FPS = 30.0f;
#ifdef PLATFORM_PC
        vb_elapsed_f = 2.0f;
#endif
    } else {
        SPF = (f32)vb_elapsed / 60.0f;
        FPS = 1.0f / SPF;
    }
    if (ticks_elapsed > 300000000) {
        ticks_elapsed = 10000000;
    }
#ifdef PLATFORM_PC
    /* real 60 fps: CPU ticks follow the game's own 1/60 s frame (300 MHz count, 5,000,000 a tick), as vb_elapsed does */
    {
        if (gfx_game_fps() != 30 && ticks_elapsed != 0) {
            ticks_elapsed = (u32)(vb_elapsed_f * 5000000.0f);
        }
    }
    pc_frames30 = 1.0f;
    pc_steps30 = 1;
    if (gfx_game_fps() != 30) {
        static f32 step_acc;
        pc_frames30 = vb_elapsed_f < 2.0f ? vb_elapsed_f * 0.5f : 1.0f;
        step_acc += pc_frames30;
        pc_steps30 = step_acc >= 0.999f;
        if (pc_steps30) {
            step_acc = step_acc > 1.0f ? step_acc - 1.0f : 0.0f;
        }
    }
#endif
#ifdef PLATFORM_PC
    if (!freeze && (optmenu_active == 0 || net_on())) {
#else
    if (!freeze && optmenu_active == 0) {
#endif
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
#ifdef PLATFORM_PC
        /* AFrame counts the game's 30 Hz frames (auxanim.c steps texture animations by it): at 60 fps, every
           other frame */
        {
            static s32 pc_aframe_ticks;
            pc_aframe_ticks += vb_elapsed;
            pc_aframe_stepped = 0;
            if (vb_elapsed >= 2 || pc_aframe_ticks >= 2) {
                AFrame++;
                pc_aframe_ticks = 0;
                pc_aframe_stepped = 1;
            }
            if (gfx_game_fps() == 30) {
                pc_aframe_stepped = 1;   /* the GameCube's own timing: every frame, as before */
            }
        }
#else
        AFrame++;
#endif
    }
    last_frame_time = Time;
}
