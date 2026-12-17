/* game/mb/mb_stats.c: .text 0x800B9E4C-0x800B9EBC.
 *
 * Xbox MB_STATS.OBJ (MBInitStats, MBCalcStats, MBPrintStats,
 * gmtDepthComplexity, gmtCalcDepthComplexity; data pixelFrames, pixelsDrawn)
 * links between mb_struct and MB_STATE; on GameCube the unit sits right
 * before mb_struct.c. Compiled as C++ (configure.py -lang=c++): as C, MWCC
 * lays the three .bss arrays out in reverse order and MBInitStats changes.
 * The split of the 0x70 .bss bytes (0x802C29B8..0x802C2A28) into three
 * arrays is inferred from the accesses. MBInitStats clears both counter
 * arrays. */
#include "types.h"
#include "game/mb/mb_stats.h"

#ifdef __cplusplus
extern "C" {
#endif

/* .bss */
u32 mbStats[4];
u32 mbFrameCountersPrev[12];
s32 mbFrameCounters[12];           /* frame counters (incremented in mb_blit.c, mb_objects.c) */

/* .sbss */
s32 pixelsDrawn;               /* cleared each MBInit (mb_main.c) */

/* 0x800B9E4C */
void MBInitStats(void)
{
    mbFrameCounters[0] = 0;
    mbFrameCounters[1] = 0;
    mbFrameCounters[2] = 0;
    mbFrameCounters[3] = 0;
    mbFrameCounters[4] = 0;
    mbFrameCounters[5] = 0;
    mbFrameCounters[6] = 0;
    mbFrameCounters[7] = 0;
    mbFrameCounters[9] = 0;
    mbFrameCounters[8] = 0;
    mbFrameCounters[10] = 0;
    mbFrameCounters[11] = 0;
    mbFrameCountersPrev[0] = 0;
    mbFrameCountersPrev[1] = 0;
    mbFrameCountersPrev[2] = 0;
    mbFrameCountersPrev[3] = 0;
    mbFrameCountersPrev[4] = 0;
    mbFrameCountersPrev[5] = 0;
    mbFrameCountersPrev[6] = 0;
    mbFrameCountersPrev[7] = 0;
    mbFrameCountersPrev[9] = 0;
    mbFrameCountersPrev[10] = 0;
    mbFrameCountersPrev[11] = 0;
    mbFrameCountersPrev[8] = 0;
}

#ifdef __cplusplus
}
#endif
