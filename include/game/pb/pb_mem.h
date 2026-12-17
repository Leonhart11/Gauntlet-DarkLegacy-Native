#ifndef GAME_PB_PB_MEM_H
#define GAME_PB_PB_MEM_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern void* spaddr_mem[2];
extern u8 pb_global_mem[0x18];
extern s32 pb_use_dma_scheduler_obj_safe;
extern s32 sp_mem_idx;
extern s32 pb_mem_tracking_enabled;

void *pbSPBufMalloc(void);
void pbSPFreeAll(void);
void pbResetMem(void);
void pbInitMem(void);

#ifdef __cplusplus
}
#endif

#endif
