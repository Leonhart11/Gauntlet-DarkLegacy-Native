#ifndef CODE_GAME_PSX2_H
#define CODE_GAME_PSX2_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern s32 dbg_test_2mb;

void LoadVU1GameLogic(void);
void init_psx2(s32 bootArg);

#ifdef __cplusplus
}
#endif

#endif
