#ifndef GAME_AUDIO_INTQ_H
#define GAME_AUDIO_INTQ_H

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

s32 spuIntRemoveMany(s32 bits);
s32 spuIntRemoveOne(s32 voice);
s32 spuIntAdd(u32 address, s32 voice, void* callback, s32 arg);
s32 spuIntEnable(s32 core, s32 enable);
void spuSetKOFF(s32 core, u32 bits);

#ifdef __cplusplus
}
#endif

#endif
