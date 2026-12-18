#ifndef GAME_PB_PB_UTILS_H
#define GAME_PB_PB_UTILS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern u8 pbMeasureLoad;
extern u32 pb_global_utils;
extern u32 sSeconds;

int rand(void);
void srand(u32 seed);
int stricmp(const char* a, const char* b);
u32 pbRand(void);
u32 pbGetCPUTime(void);
void pbSetTime(long Time);
u32 pbGetTime(void);
u32 pbPulseTime(void);
void pbResetUtils(void);
void pbInitUtils(void);

#ifdef __cplusplus
}
#endif

#endif
