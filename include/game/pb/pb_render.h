#ifndef GAME_PB_PB_RENDER_H
#define GAME_PB_PB_RENDER_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern s32 pb_global_render[2];

void pbResetRender(void);
void pbInitRender(void);

#ifdef __cplusplus
}
#endif

#endif
