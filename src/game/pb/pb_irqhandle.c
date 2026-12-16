/* game/pb/pb_irqhandle.c: 0x800C3674-0x800C3680.
 * Xbox pb_irqhandle.obj (pbNextGeomSeq/pbResetSeqCnt/pbSetGeomSeq); the GC
 * build keeps only the counter reset (Xbox pbResetSeqCnt is a 16-bit store
 * of zero, like this one). Split out of pb_objects.c: its .sbss halfword
 * 0x80345018 is followed by 6 bytes of TU alignment padding before
 * pb_mem.c's first word at 0x80345020, which only a TU boundary explains. */
#include "common.h"
#include "game/pb/pb_irqhandle.h"

s16 pb_last_geom_seq; /* geometry sequence counter */

void pbResetSeqCnt(void) {
    pb_last_geom_seq = 0;
}
