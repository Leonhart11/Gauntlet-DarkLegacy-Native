#ifndef GAME_SYS_PSX2_H
#define GAME_SYS_PSX2_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern s32 dbg_test_2mb;

void LoadVU1GameLogic(void);
void init_psx2(); /* defined without parameters; main passes one */

#ifdef __cplusplus
}
#endif

#endif
