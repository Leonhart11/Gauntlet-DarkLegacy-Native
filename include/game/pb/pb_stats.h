#ifndef GAME_PB_PB_STATS_H
#define GAME_PB_PB_STATS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern s32 pb_global_stats[2];

void pbResetStats(void);
void pbInitStats(void);

#ifdef __cplusplus
}
#endif

#endif
