#ifndef CODE_MB_PB_DMA_H
#define CODE_MB_PB_DMA_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

void pbNextTexPage(void);
void pbPageEnd(s32 framedone);
s32 pbGsSyncPath(s32 no_block, s32 timeout, const char *from);
void pbPathWait(s32 units, const char *from);
void pbDmaSchedule(s32 mode, void *addr, s32 qwc);

#ifdef __cplusplus
}
#endif

#endif
