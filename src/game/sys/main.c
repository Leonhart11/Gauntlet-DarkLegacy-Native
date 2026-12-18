/* game/sys/main.c: .text 0x80067B0C..0x800685EC. */
#include "common.h"
#include "game/sys/main.h"
#include "game/ps2/ml_timer.h"
#include "game/ps2/ml_text.h"
#include "game/ps2/ml_error.h"
#include "game/ps2/ml_fmath.h"
#include "game/sys/ml_mem.h"
#include "game/sys/dbmodes.h"
#include "game/sys/psx2.h"
#include "game/sys/version.h"
#include "game/sys/sysservice.h"
#include "game/mb/mb_camera.h"
#include "game/mb/mb_main.h"
#include "game/mb/mb_window.h"
#include "game/mb/mb_model.h"
#include "game/mb/mb_blit.h"
#include "game/pb/view.h"
#include "game/pb/pb_error.h"
#include "game/pb/pbutils.h"
#include "game/pb/pb_attribute.h"
#include "game/pb/pb_texture.h"
#include "game/g3d/sndvoice.h"
#include "game/anim/atree.h"
#include "game/audio/adstream.h"
#include "game/audio/audio.h"
#include "game/world/lights.h"
#include "game/world/glue.h"
#include "game/world/world.h"
#include "game/world/newcam.h"
#include "game/world/camera.h"
#include "game/game/gamedefs.h"
#include "game/game/clock.h"
#include "game/game/controls.h"
#include "game/boss/boss.h"
#include "game/boss/bosscam.h"
#include "game/movie/movieplayer.h"
#include "game/ui/btext.h"
#include "game/ui/message.h"
#include "game/ui/options.h"
#include "game/ui/attract.h"
#include "game/game/gamemain.h"
#include "game/crt/vsprintf.h"
#include "dolphin/dvd.h"

/* Dolphin SDK functions (DEMO, AR, AX, GX, AI, MTX, OS) that no header under
 * include/dolphin declares. */
void DEMOInit(s32);
void ARInit(s32, s32);
void ARQInit(void);
void AXInit(void);
void GXSetVtxDesc(s32, s32);
void GXClearVtxDesc(void);
void GXSetVtxAttrFmt(s32, s32, s32, s32, s32);
void GXSetTexCoordGen2(s32, s32, s32, s32, s32, s32);
void GXSetNumTexGens(s32);
void GXSetCullMode(s32);
struct GXColor;
void GXSetCopyClear(struct GXColor *, s32);
void GXSetNumChans(s32);
void GXSetChanCtrl(s32, s32, s32, s32, s32, s32, s32);
void GXInvalidateTexAll(void);
void GXSetTevOp(s32, s32);
void GXSetTevColorIn(s32, s32, s32, s32, s32);
void GXSetTevAlphaIn(s32, s32, s32, s32, s32);
void GXSetTevColorOp(s32, s32, s32, s32, s32, s32);
void GXSetTevAlphaOp(s32, s32, s32, s32, s32, s32);
void GXSetTevKColor(s32, struct GXColor *);
void GXSetTevKAlphaSel(s32, s32);
void GXSetTevOrder(s32, s32, s32, s32);
void GXSetNumTevStages(s32);
void GXSetZMode(s32, s32, s32);
void GXSetProjection(void *, s32);
void GXLoadPosMtxImm(void *, s32);
void GXGetViewportv(void *);
void AIInit(s32);
void PSMTXIdentity(void *);
void C_MTXOrtho(void *, f32, f32, f32, f32, f32, f32);
s64 OSGetTime(void);
void InitDolphinHardware(void);
void test_movies(void);

typedef struct GXColor {
    u8 r, g, b, a;
} GXColor;

/* .sdata */
s32 dbg_test_movies = 1;
s32 new_camera_switch = 1;
s32 sMovieIdx2 = -1;
GXColor sBootClearColor = {0, 0, 0, 0};



void serve_busy(s32 mask) {
    if (mask & 1) {
        pbPulseTime();
    }
    if (mask & 2) {
        serve_io();
    }
    if (mask & 4) {
        adsPoll();
    }
}

char* movie_list1[] = {
    "midway", "opening", "title2", "jes_arc", "val_kni", "war_dwa", "wiz_sor",
};
char* movie_list2[] = {
    "lantern", "soulsave", "javelin", "iceaxe", "fscroll", "goodbook", "lamp",
    "bellows", "scimitar", "movieA1", "movieA3", "movieB1", "movieB4", "movieC1",
    "movieC4", "movieD1", "movieD3", "movieG1", "movieG4", "movieH1", "movieI1",
    "movieI3", "movieJ1", "movieJ3", "movieK1", "movieK3", NULL,
};

static const GXColor sBootKColor = {0, 0, 0, 2};

u8 gDvdScratchFileInfo[0x3C];
u8 orthoProjMtx[0x40];
f32 gScreenData[7];
/* GC-only hardware init (DEMOInit, DVD, GX, AR/AX); no PS2 or Xbox counterpart.
 * PS2 main_init is the next stage, main_init below. */
void InitDolphinHardware(void) {
    u8 mtx[0x30];
    GXColor clear;
    GXColor amb;

    DEMOInit(0);
    while (!DVDOpen("check.txt", (DVDFileInfo *)gDvdScratchFileInfo)) {
    }
    clear = sBootClearColor;
    GXSetCopyClear(&clear, 0);
    GXSetZMode(1, 6, 1);
    GXSetVtxAttrFmt(0, 9, 1, 4, 0);
    GXSetVtxAttrFmt(0, 0xB, 1, 5, 0);
    C_MTXOrtho(orthoProjMtx, 1.0f, -1.0f, -1.0f, 1.0f, -1.0f, 1.0f);
    GXSetProjection(orthoProjMtx, 1);
    PSMTXIdentity(mtx);
    GXLoadPosMtxImm(mtx, 0);
    GXSetCullMode(0);
    GXSetNumChans(1);
    GXSetNumTevStages(1);
    GXSetChanCtrl(4, 0, 0, 1, 0, 0, 2);
    GXClearVtxDesc();
    GXSetVtxDesc(9, 1);
    GXSetVtxDesc(0xB, 1);
    GXSetTexCoordGen2(1, 1, 5, 0x3C, 0, 0x7D);
    amb = sBootKColor;
    GXSetTevKColor(0, &amb);
    GXSetTevKAlphaSel(1, 0x1C);
    GXSetTevOrder(2, 0xFF, 0xFF, 4);
    GXSetTevOp(2, 4);
    GXSetTevAlphaIn(2, 7, 5, 0, 7);
    GXSetTevAlphaOp(2, 0, 0, 0, 1, 0);
    GXSetVtxAttrFmt(0, 0xD, 1, 4, 0);
    GXSetVtxAttrFmt(0, 0xE, 1, 4, 0);
    GXSetTexCoordGen2(0, 1, 4, 0x3C, 0, 0x7D);
    GXSetTevOrder(0, 0, 0, 4);
    GXSetNumTexGens(1);
    GXSetTevOp(0, 0);
    GXSetTevColorOp(0, 0, 0, 1, 1, 0);
    GXSetTevColorIn(0, 0xF, 0xA, 8, 0xF);
    GXInvalidateTexAll();
    GXSetVtxDesc(0xD, 1);
    GXGetViewportv(gScreenData);
    ARInit(0, 0);
    ARQInit();
    AIInit(0);
    AXInit();
    sndVoiceInit();
}



void test_movies(void) {
    LockMem(1);
    while (dbg_test_movies != 0) {
        if (sMovieIdx1 >= 0) {
            PlayVQMovie(movie_list1[sMovieIdx1]);
            FreeUnlockedMem(1);
            if (JoyAnyLevel & 0x10000000) {
                sMovieIdx1--;
            } else {
                sMovieIdx1++;
            }
            if ((u32)sMovieIdx1 >= 7) {
                sMovieIdx1 = -1;
                sMovieIdx2 = 0;
            } else if (sMovieIdx1 < 0) {
                sMovieIdx2 = 24;
            }
        } else {
            if (sMovieIdx2 < 0) {
                sMovieIdx2 = 0;
            }
            PlayVQMovie(movie_list2[sMovieIdx2]);
            FreeUnlockedMem(1);
            if (JoyAnyLevel & 0x10000000) {
                sMovieIdx2--;
            } else {
                sMovieIdx2++;
            }
            if ((u32)sMovieIdx2 >= 26) {
                sMovieIdx2 = -1;
                sMovieIdx1 = 0;
            } else if (sMovieIdx2 < 0) {
                sMovieIdx1 = 5;
            }
        }
        if ((JoyAnyLevel & 0x40000) || (AuxLevels & 4)) {
            break;
        }
    }
}


void main(void) {
    void* data;
    char work[16];
    s32* heap;

    InitDolphinHardware();
    mbInitControlPads();
    padInit();
    sysSetResetCallback(main_report_cb);
    sysSetMsgCallback((void (*)(const char *))main_print_cb);
    pbPulseTime();
    bp_error_rgb = 0xFF;
    main_state = 0;
    main_init((s32*)"Gauntlet");
    LoadModel("sony", NULL, 0, -1);
    MBOX_NewBlit("sony_screen00", 0, 0);
    MBOX_NewBlit("sony_screen01", 0x100, 0);
    MBOX_NewBlit("sony_screen02", 0, 0x100);
    MBOX_NewBlit("sony_screen03", 0x100, 0x100);
    MBEndFrame();
    MBEndFrame();
    MBOX_ResetUnlockedModels(0);
    ControlsUpdate();
    bulletproof_printf("game_init_once (VERSION %s)\n", Version);
    game_init_once();
    OptionsSetup();
    FontInit();
    heap = (s32 *)mem_pool;
    bulletproof_printf("INITIALIZATION DONE. MEM=%d START=%08d END=%08d\n", BytesFree(), heap, heap + MEM_BYTES / 4);
    ReadControls();
    if (JoyAnyLevel & 0x02000000) {
        dbg_test_movies = 1;
    } else {
        dbg_test_movies = 0;
    }
    if (dbg_test_movies != 0) {
        test_movies();
    }
    if (view_mode != 0) {
        AtreeAlloc(0x400, 0x400);
        LoadModel("test", &data, 1, -1);
        InitMenu(2);
    } else {
        bulletproof_printf("Initializing the game...\n");
        game_init_data();
        LockModels(1);
        init_attract_mode(-1);
    }
    bulletproof_printf("Inital load done. MEM=%d\n", BytesFree());
    bp_error_rgb = 0xFF0000;
    pbMeasureLoad = 1;

    for (;;) {
        pbPulseTime();
        srand(pbGetCPUTime() >> 3);
        paused = 0;
        main_state = 2;
        ClockOncePerFrame();
        LoadVU1GameLogic();
        main_state = 3;
        PlayerControls();
        if (DemoMode == 0) {
            CheckFingerLoModes();
        }
        main_state = 0xB;
        ScreenSaver();
        main_state = 4;
        if (DoOptions() != 0) {
            paused = 1;
        }
        main_state = 5;
        AudioQueUpdate();
        AudioPoll(1);
        if (view_mode != 0) {
            main_state = 6;
            if (MainMenu() != 0) {
                attract_wave = -1;
                MBOX_ResetUnlockedModels(0);
                AtreeInitLists(0);
                bulletproof_printf("Initializing the game...\n");
                FontInit();
                game_init_data();
                LockModels(1);
                init_attract_mode(0x8004);
                view_mode = 0;
            }
            DebugCamUpdate();
        } else {
            main_state = 7;
            DoLighting(0);
            main_state = 8;
            if (sysTestFlags(0x20) == 0) {
                game_main();
            }
            main_state = 9;
            if (TriggerCamUpdate() == 0) {
                if (game_mode == 0x8009 || game_mode == 0x400B || game_mode == 0x4012) {
                    MBCameraUpdate(zerovector, unitmat);
                } else if (game_mode == 0x4013 || game_mode == 0x400D || game_mode == 0x4017) {
                    if (BossCameraUpdate() == 0) {
                        do_camera();
                    }
                } else if (newcam_mode == 1) {
                    if (newcam == 0) {
                        DebugCamExtract();
                        newcam = 1;
                    }
                    DebugCamUpdate();
                } else if (game_mode & 0x8000) {
                    newcam_mode = 0;
                    newcam = 0;
                    do_camera();
                } else {
                    newcam = 0;
                    if (BossCritInst != NULL) {
                        newcam_mode = 0;
                        if (BossCameraUpdate() == 0) {
                            do_camera();
                        }
                    } else if (new_camera_switch == 0) {
                        newcam_mode = 0;
                        boss_target_added = 0;
                        do_camera();
                    } else {
                        boss_target_added = 0;
                        newcam_mode = 2;
                        StdCamUpdate();
                    }
                }
            }
            UpdateCompass();
        }
        if (doprint != 0) {
            TimerPrint();
        }
        EnableTimers = paused ? 0 : 1;
        DoFingerLoModes();
        MBEndFrame();
        serve_io();
        sMainFrames++;
        if (fly_timing != 0 && sMainFrames > 1) {
            if (sMainFrames == 2) {
                fly_start_time = OSGetTime();
            } else {
                sMainTimerTicks++;
            }
        }
    }
}

void main_report_cb(char **lines, s32 state) {
    switch (state) {
    case 0:
    case 1:
        DrawText(0x140, 0x18, 0, 0xFFFFFF, lines[0]);
        break;
    case 2:
        break;
    }
}

void main_print_cb(char *text) {
    s32 color;
    s32 y;

    if (text == NULL) {
        sDbgPrintPtr = (char *)frame_main;
        sDbgPrintY = 0x18;
        return;
    }
    y = sDbgPrintY;
    if (y == 0x18) {
        color = 0xFFFF00;
    } else {
        color = 0xFFFFFF;
    }
    DrawText(0x10, y, 0, color, text);
    sDbgPrintY += 0xC;
}

void main_init(s32 *bootArg) {
    char buf[32];

    default_options();
    ResetClock();
    bulletproof_printf("Initializing memory...\n");
    InitMemHandler();
    init_psx2(*bootArg);
    AdsAllocBuffer();
    pbLoadPalettes();
    sprintf(buf, "Free memory %d K,  %d MB ", MEM_BYTES / 1024, MEM_BYTES / 1048576);
    bulletproof_printf(buf);
    InitErrors(2, -1);
    text_init();
    MBInit();
    bulletproof_printf("LoadModel");
    LoadModel("static", &sBootModelHandle, 1, -1);
    FontEndFrame();
    FontInitDefault();
    bulletproof_printf("Loading audio...\n");
    LoadAudioData();
    bulletproof_printf("Initializing controls...\n");
    InitControls();
    MBWindowZoom(1.0471976f);
    LockModels(0);
    pbDmaSchedule(0x145, gDmaNullPacket, 0);
    bulletproof_printf("Initialization Done. MEM=%d\n", BytesFree());
}

/* this file's .sbss (0x803449A0..0x803449D0), defined after the code and in
 * reverse address order (MWCC allocates .sbss in reverse order of definition).
 * PS2 main.c names by use in the PS2 main(): DemoMode (tested before
 * CheckFingerLoModes), view_mode (before MainMenu, cleared after it),
 * main_state (the phase stores), newcam (main()'s static, set once
 * DebugCamExtract ran); new_camera_switch (.sdata, = 1) picks StdCamUpdate. */
s32 sMainTimerTicks;
void * sBootModelHandle;
s32 main_state;
s32 sMovieIdx1;
s32 newcam;
s32 sDbgPrintY;
char * sDbgPrintPtr;
s32 view_mode;
u32 sMainFrames;
s32 audio_suspend_seen;
s32 attract_skip;
s32 DemoMode;
