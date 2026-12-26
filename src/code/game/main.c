/* code/game/main.c: .text 0x80067B0C..0x800685EC. */
#include "common.h"
#include "code/game/main.h"
#include "code/mb/ml_timer.h"
#include "code/mb/ml_text.h"
#include "code/mb/ml_error.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/ml_mem.h"
#include "code/game/dbmodes.h"
#include "code/game/psx2.h"
#include "code/game/version.h"
#include "gc/sysservice.h"
#include "code/mb/mb_camera.h"
#include "code/mb/mb_main.h"
#include "code/mb/mb_window.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_blit.h"
#include "code/game/view.h"
#include "code/mb/pb_error.h"
#include "code/mb/pb_utils.h"
#include "code/mb/pb_attribute.h"
#include "code/mb/pb_texture.h"
#include "gc/sndvoice.h"
#include "code/game/atree.h"
#include "code/iop/adstream.h"
#include "code/game/audio.h"
#include "code/game/lights.h"
#include "code/game/glue.h"
#include "code/game/world.h"
#include "code/game/newcam.h"
#include "code/game/camera.h"
#include "code/game/gamedefs.h"
#include "code/game/clock.h"
#include "code/game/controls.h"
#include "code/game/boss.h"
#include "code/game/bosscam.h"
#include "gc/movieplayer.h"
#include "code/game/btext.h"
#include "code/game/message.h"
#include "code/game/options.h"
#include "code/game/attract.h"
#include "code/game/gamemain.h"
#include "code/mb/vsprintf.h"
#include "dolphin/os.h"
#include "dolphin/dvd.h"
#include "dolphin/demo.h"
#include "dolphin/gx.h"
#include "dolphin/ar.h"
#include "dolphin/ai.h"
#include "dolphin/ax.h"
#include "dolphin/mtx.h"
#ifdef PLATFORM_PC
#include "../../../port/host/net_game.h"
#include "../../../port/host/tryout.h"
#endif

void InitDolphinHardware(void);
void test_movies(void);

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

DVDFileInfo gDvdScratchFileInfo;
Mtx44 orthoProjMtx;
f32 gScreenData[7];
/* GC-only hardware init (DEMOInit, DVD, GX, AR/AX); no PS2 or Xbox counterpart.
 * PS2 main_init is the next stage, main_init below. */
void InitDolphinHardware(void) {
    Mtx mtx;

    DEMOInit(0);
    while (!DVDOpen("check.txt", &gDvdScratchFileInfo)) {
    }
    GXSetCopyClear(sBootClearColor, 0);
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
    GXSetTevKColor(0, sBootKColor);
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
    LogfilePrintf("game_init_once (VERSION %s)\n", Version);
    game_init_once();
    OptionsSetup();
    FontInit();
    heap = (s32 *)mem_pool;
    LogfilePrintf("INITIALIZATION DONE. MEM=%d START=%08d END=%08d\n", BytesFree(), heap, heap + MEM_BYTES / 4);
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
        LogfilePrintf("Initializing the game...\n");
        game_init_data();
        LockModels(1);
#ifdef PLATFORM_PC
        pc_tryout_run();   /* port/host/tryout.c: started by the launcher for its small window, it stays there */
#endif
        init_attract_mode(-1);
    }
    LogfilePrintf("Inital load done. MEM=%d\n", BytesFree());
    bp_error_rgb = 0xFF0000;
    pbMeasureLoad = 1;

#ifdef PLATFORM_PC
    net_start();
#endif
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
#ifdef PLATFORM_PC
        net_input();
        if (net_on()) {
            paused = 0;   /* online nobody stops the game for the others */
        }
#endif
        main_state = 5;
        AudioQueUpdate();
        AudioPoll(1);
        if (view_mode != 0) {
            main_state = 6;
            if (MainMenu() != 0) {
                attract_wave = -1;
                MBOX_ResetUnlockedModels(0);
                AtreeInitLists(0);
                LogfilePrintf("Initializing the game...\n");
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
                        BossCamMode = 0;
                        do_camera();
                    } else {
                        BossCamMode = 0;
                        newcam_mode = 2;
                        StdCamUpdate();
                    }
                }
            }
            UpdateCompass();
#ifdef PLATFORM_PC
            pc_place_labels();
            net_frame_end();
#endif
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
    InitializeClockIRQ();
    LogfilePrintf("Initializing memory...\n");
    InitMemHandler();
    init_psx2(*bootArg);
    AdsAllocBuffer();
    pbLoadPalettes();
    sprintf(buf, "Free memory %d K,  %d MB ", MEM_BYTES / 1024, MEM_BYTES / 1048576);
    LogfilePrintf(buf);
    InitErrors(2, -1);
    text_init();
    MBInit();
    LogfilePrintf("LoadModel");
    LoadModel("static", &sBootModelHandle, 1, -1);
    FontEndFrame();
    FontInitDefault();
    LogfilePrintf("Loading audio...\n");
    LoadAudioData();
    LogfilePrintf("Initializing controls...\n");
    InitControls();
    MBWindowZoom(1.0471976f);
    LockModels(0);
    pbDmaSchedule(0x145, gDmaNullPacket, 0);
    LogfilePrintf("Initialization Done. MEM=%d\n", BytesFree());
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
