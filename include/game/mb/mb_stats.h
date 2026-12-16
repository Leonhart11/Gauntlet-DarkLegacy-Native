#ifndef GAME_MB_MB_STATS_H
#define GAME_MB_MB_STATS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern u32 mbStats[4];
extern u32 mbFrameCountersPrev[12];
extern s32 mbFrameCounters[12];
extern s32 pixelsDrawn;

void MBInitStats(void);

#ifdef __cplusplus
}
#endif

#endif
