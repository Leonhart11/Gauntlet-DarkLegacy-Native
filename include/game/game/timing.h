#ifndef GAME_GAME_TIMING_H
#define GAME_GAME_TIMING_H

#include "types.h"
#include "game/ps2/ml_timer.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The game's registered profiling timers: descriptors, samples and the
 * display blits, all 74 entries (TimerDesc/TimerSample are ml_timer's). */
extern TimerDesc timer_descs[74];
extern TimerSample timer_samples[74];
extern struct MBBlit *timer_blits[74];

void AudioRegisterMenu(void);

#ifdef __cplusplus
}
#endif

#endif
