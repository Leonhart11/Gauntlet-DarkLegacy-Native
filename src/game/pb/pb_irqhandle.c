/* game/pb/pb_irqhandle.c: .text 0x800C3674-0x800C3680.
 * Xbox pb_irqhandle.obj has pbNextGeomSeq, pbResetSeqCnt and pbSetGeomSeq;
 * the GC build has only pbResetSeqCnt. pb_last_geom_seq (.sbss 0x80345018,
 * 2 bytes) is followed by 6 bytes of padding before pb_mem.c's .sbss at
 * 0x80345020, which is why this is its own unit. */
#include "common.h"
#include "game/pb/pb_irqhandle.h"

s16 pb_last_geom_seq; /* geometry sequence counter */

void pbResetSeqCnt(void) {
    pb_last_geom_seq = 0;
}
