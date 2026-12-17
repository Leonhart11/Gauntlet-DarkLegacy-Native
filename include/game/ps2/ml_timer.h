#ifndef GAME_PS2_ML_TIMER_H
#define GAME_PS2_ML_TIMER_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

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

struct MBBlit;

/* 24 engine profiling samples, indexed like Xbox enum timersFYB; separate from
 * the timers registered through TimersAddList. */
extern TimerSample TimersFYB[24];
extern s32 EnableTimers;
extern TimerSample* extern_timersFYB;
extern TimerDesc* extern_timerFYB_descs;
extern u32 extern_num;
extern struct MBBlit** extern_timerblits;

void TimersAddList(TimerSample* timers, TimerDesc* descriptors, struct MBBlit** blits, s32 count);
void TimerPrint(void);
s32 timer_print(s32 line);
void reset_timer_funcFYB(s32 idx);

#ifdef __cplusplus
}
#endif

#endif
