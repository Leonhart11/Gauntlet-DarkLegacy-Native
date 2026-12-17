#ifndef GAME_AUDIO_DCS_H
#define GAME_AUDIO_DCS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern s32 mono_forced;
extern void* ads;
extern u32 gDcsCommand;
extern u8 sWorkerThreadCreated;

void IOPWorkerThread(void);
void IOPHandleAudioRequest(u32 command, s32* Args, s32* Rets);
void IOPInitSound(void);

#ifdef __cplusplus
}
#endif

#endif
