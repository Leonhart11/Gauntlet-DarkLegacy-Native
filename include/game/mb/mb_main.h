#ifndef GAME_MB_MB_MAIN_H
#define GAME_MB_MB_MAIN_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern s32 mb_frame_timeout;
extern u32 mb_init_cpu_time;
extern s32 mb_cpu_time_idx;
extern vs32 mb_render_busy;
extern s32 firsttime;
extern s8 firsttime_init;
extern s32 mb_slow_frame;
extern u32 LastFrame;
extern s32 mb_blit_page[6];
extern u32 mb_cpu_time_hist[128];
extern f32 mb_invsqrt_table[1001];

void MBEndFrame(void);
void MBInit(void);
void mbInitInvSqrtTable(void);
f32 mbInvSqrtLookup(f64 x);

#ifdef __cplusplus
}
#endif

#endif
