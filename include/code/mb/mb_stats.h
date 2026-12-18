#ifndef CODE_MB_MB_STATS_H
#define CODE_MB_MB_STATS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern u32 MboxStats[4];
extern u32 MboxTimers[12];
extern s32 MboxCounts[12];
extern s32 pixelsDrawn;

void MBInitStats(void);

#ifdef __cplusplus
}
#endif

#endif
