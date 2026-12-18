#ifndef CODE_GAME_TIMING_H
#define CODE_GAME_TIMING_H

#include "types.h"
#include "code/mb/ml_timer.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The game's profiling timers (Xbox GAME_TIMERS = 74): descriptors, samples
 * and display blits.  TimerDesc and TimerSample are declared in ml_timer.h. */
extern TimerDesc timer_descs[74];
extern TimerSample timer_samples[74];
extern struct MBBlit *timer_blits[74];

void InitGameTimers(void);

#ifdef __cplusplus
}
#endif

#endif
