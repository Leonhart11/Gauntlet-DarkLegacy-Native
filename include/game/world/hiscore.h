#ifndef GAME_WORLD_HISCORE_H
#define GAME_WORLD_HISCORE_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

s32 get_initials(s32 pnum);
s32 DoGetName(s32 player);
void InitGetName(s32 player);

#ifdef __cplusplus
}
#endif

#endif
