#ifndef GAME_AUDIO_DCSDRV_H
#define GAME_AUDIO_DCSDRV_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern u32 gDcsMemLockTable[4];
extern s32 gDcsMemLockOwner;
extern s32 mono_forced;
extern void* ads;
extern u32 gDcsCommand;
extern u8 sWorkerThreadCreated;

void dcsMain(void);
void dcsHandleRequest(u32 request, s32* input, s32* output);
void dcsInit(void);

#ifdef __cplusplus
}
#endif

#endif
