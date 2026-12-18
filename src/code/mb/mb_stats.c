/* code/mb/mb_stats.c: .text 0x800B9E4C-0x800B9EBC.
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
#include "code/mb/mb_stats.h"

#ifdef __cplusplus
extern "C" {
#endif

/* .bss: PS2/Xbox mb_stats globals MboxStats (0x10), MboxTimers and MboxCounts
 * (0x30 each); MboxCounts is the one the blit/object code increments, so the
 * other 0x30 array is MboxTimers (by elimination; GC only clears it). */
u32 MboxStats[4];
u32 MboxTimers[12];
s32 MboxCounts[12];           /* frame counters (incremented in mb_blit.c, mb_objects.c) */

/* .sbss */
s32 pixelsDrawn;               /* cleared each MBInit (mb_main.cpp) */

/* 0x800B9E4C */
void MBInitStats(void)
{
    MboxCounts[0] = 0;
    MboxCounts[1] = 0;
    MboxCounts[2] = 0;
    MboxCounts[3] = 0;
    MboxCounts[4] = 0;
    MboxCounts[5] = 0;
    MboxCounts[6] = 0;
    MboxCounts[7] = 0;
    MboxCounts[9] = 0;
    MboxCounts[8] = 0;
    MboxCounts[10] = 0;
    MboxCounts[11] = 0;
    MboxTimers[0] = 0;
    MboxTimers[1] = 0;
    MboxTimers[2] = 0;
    MboxTimers[3] = 0;
    MboxTimers[4] = 0;
    MboxTimers[5] = 0;
    MboxTimers[6] = 0;
    MboxTimers[7] = 0;
    MboxTimers[9] = 0;
    MboxTimers[10] = 0;
    MboxTimers[11] = 0;
    MboxTimers[8] = 0;
}

#ifdef __cplusplus
}
#endif
