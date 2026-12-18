/* game/pb/pb_stats.c, .text 0x800C69B8-0x800C69E4: the pb stats module's global block and the
 * pbResetStats/pbInitStats setters of pbg->stats_p (Xbox PB_STATS.OBJ, PS2 pb_stats.c). */
#include "types.h"
#include "game/pb/pb_stats.h"
#include "game/pbwindow.h"

s32 pb_global_stats[2]; /* .sbss 0x803450C8 */

void pbResetStats(void) {
    PBGLOBAL *p = pbg;
    if (p->stats_p == NULL) {
        p->stats_p = &pb_global_stats;
    }
}

void pbInitStats(void) {
    pbg->stats_p = &pb_global_stats;
}
