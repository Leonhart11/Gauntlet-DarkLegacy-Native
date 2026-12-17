#ifndef GAME_SYS_MAIN_H
#define GAME_SYS_MAIN_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Not declared here: main() itself, and sBootClearColor (a GXColor only
 * main.c uses; main.c has its own GXColor typedef). */
extern s32 sMovieIdx1;
extern s32 gDemoMode;
extern u32 sMainFrames;
extern s32 sDiagPending;
extern s32 sSpecialCamInit;
extern s32 sBootPhase;
extern s32 sMainTimerTicks;
extern s32 sDbgPrintY;
extern s32 dbg_test_movies;
extern s32 newcam;
extern s32 sMovieIdx2;
extern char* movie_list1[];
extern char* movie_list2[];
extern u8 gDvdScratchFileInfo[0x3C];
extern u8 orthoProjMtx[0x40];
extern f32 gScreenData[7];
extern void* sBootModelHandle;
extern char* sDbgPrintPtr;
extern s32 audio_suspend_seen;
extern s32 attract_skip;

void main_init(void);
void test_movies(void);
void SetAmbientSpecial(f32 time, f32 value);
void serve_busy(s32 mask);
void main_report_cb(char **lines, s32 state);
void main_print_cb(char *text);
void game_init_once(s32 *bootArg);

#ifdef __cplusplus
}
#endif

#endif
