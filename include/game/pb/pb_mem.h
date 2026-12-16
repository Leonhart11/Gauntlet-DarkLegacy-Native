#ifndef GAME_PB_PB_MEM_H
#define GAME_PB_PB_MEM_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern void* spaddr_mem[2];
extern u8 pb_global_mem[0x18];
extern s32 pb_spr_use_freelist;
extern s32 pb_spr_buf_toggle;
extern s32 pb_mem_initialized;

void *pbSPBufMalloc(void);
void pbSPFreeAll(void);
void pbResetMem(void);
void pbInitMem(void);

#ifdef __cplusplus
}
#endif

#endif
