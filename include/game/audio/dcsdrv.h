#ifndef GAME_AUDIO_DCSDRV_H
#define GAME_AUDIO_DCSDRV_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Xbox INTQ.OBJ's key-on/key-off bit record (Xbox misc.h alarm_param_s,
 * 0x10 bytes: kon[2] at 0, koff[2] at 8; one word per SPU core). */
typedef struct alarm_param_s {
    s32 kon[2];
    s32 koff[2];
} alarm_param_s;

extern alarm_param_s ap;
extern s32 sIntEnable;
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
