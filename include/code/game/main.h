#ifndef CODE_GAME_MAIN_H
#define CODE_GAME_MAIN_H

#include "types.h"
#include "dolphin/dvd.h"
#include "dolphin/mtx.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Not declared here: main() itself, and sBootClearColor (a GXColor only
 * main.c uses). */
extern s32 sMovieIdx1;
extern s32 DemoMode;
extern u32 sMainFrames;
extern s32 view_mode;
extern s32 newcam;
extern s32 main_state;
extern s32 sMainTimerTicks;
extern s32 sDbgPrintY;
extern s32 dbg_test_movies;
extern s32 new_camera_switch;
extern s32 sMovieIdx2;
extern char* movie_list1[];
extern char* movie_list2[];
extern DVDFileInfo gDvdScratchFileInfo;
extern Mtx44 orthoProjMtx;
extern f32 gScreenData[7];
extern void* sBootModelHandle;
extern char* sDbgPrintPtr;
extern s32 audio_suspend_seen;
extern s32 attract_skip;

void InitDolphinHardware(void);
void test_movies(void);
void serve_busy(s32 mask);
void main_report_cb(char **lines, s32 state);
void main_print_cb(char *text);
void main_init(s32 *bootArg);

#ifdef __cplusplus
}
#endif

#endif
