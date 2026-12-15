/* game/sys/main.c: 0x80067ae0-0x800685ec, merged from 8 single-function units. */
#include "common.h"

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
void sndVoiceInit(void);
void PSMTXIdentity(void *);
void C_MTXOrtho(void *, f32, f32, f32, f32, f32, f32);
void AIInit(s32);
s32 DVDOpen(void *, void *);
void LockMem(s32);
void FreeUnlockedMem(s32);
void PlayVQMovie(char *);
extern s32 sMovieIdx1;
extern u64 gControllerButtons;
extern u32 all_levels;
extern void *sBootModelHandle;
extern char gDmaNullPacket[4];
extern char Version[];
extern f32 gZeroVector[];
extern f32 gIdentityMatrix[];
extern s32 attract_wave;
extern s32 gErrorCode;
extern u8 fly_timing;
extern s64 fly_start_time;
extern void *gBossObj;
extern s32 boss_target_added;
extern s32 gGameBusy;
extern s32 doprint;
extern s32 gGameMode;
extern s32 gDemoMode;
extern u32 sMainFrames;
extern s32 sDiagPending;
extern s32 sSpecialCamInit;
extern s32 sBootPhase;
extern s32 sMainTimerTicks;
extern s32 debugcam_mode;
extern s32 mlmMemLimit;
extern s32 *mlmMemBase;
extern s32 timers_enabled;
extern u8 pbMeasureLoad;
extern char *game_frame_count;
extern char *sDbgPrintPtr;
extern s32 sDbgPrintY;
s64 OSGetTime(void);
void AtreeInitLists(s32);
void AtreeAlloc(s32, s32);
void init_attract_mode(s32);
void sndFxQueUpdate(void);
void AudioSysSync(s32);
s32 TriggerCamUpdate(void);
s32 BossCameraUpdate(void);
void FontInit(void);
void do_camera(void);
void ClockOncePerFrame();
void PlayerControls(void);
void ControlsUpdate(void);
void ReadControls(void);
void DoFingerLoModes(void);
void CheckFingerLoModes(void);
void UpdateCompass(void);
void ResetModels(void);
void game_init_data(void);
void LockModels(s32);
void game_main(void);
s32 LoadModel(const char *, void **, s32, s32);
void DoLighting(s32);
void main_init(void);
void test_movies(void);
void main_report_cb(char **, s32);
void main_print_cb(char *);
void game_init_once(s32 *);
void ScreenSaver(void);
void UpdateCam(void);
void DebugCamExtract(void);
void DebugCamUpdate(void);
s32 DoOptions(void);
void OptionsSetup(void);
void LoadVU1GameLogic(void);
s32 pbDiagDrawMenu(void);
void pbInitDiag(s32);
void mbInitControlPads(void);
s32 MBNewBlit(char *, s32, s32);
void MBCameraUpdate(f32 *, f32 *);
void MBEndFrame(void);
void MBOX_ResetUnlockedModels(s32);
void bulletproof_printf(char *, ...);
void serve_io(void);
void adsPoll(void);
s32 BytesFree(void);
void TimerPrint(void);
void srand(u32);
u32 pbGetTime(void);
void pbPulseTime(void);
void padInit(void);
s32 sysTestFlags(s32);
void sysSetMsgCallback(void (*)(char *));
void sysSetResetCallback(void (*)(char **, s32));
void DrawText(s32 x, s32 y, s32 arg2, s32 color, char *fmt, ...);
void AudioLoadRom(void);
void FontInitDefault(void);
void FontEndFrame(void);
void ResetClock(void);
void InitControls(void);
void default_options(void);
void init_psx2(s32);
void MBInit(void);
void MBWindowZoom(f32);
void InitErrors(s32, s32);
void InitMemHandler(void);
void dbgTextInit(void);
void pbDmaSchedule(s32, char *, s32);
void pbLoadPalettes(void);
void sprintf(char *, char *, ...);
void AdsAllocBuffer(void);

typedef struct GXColor {
    u8 r, g, b, a;
} GXColor;

/* .sdata */
s32 dbg_test_movies = 1;
s32 newcam = 1;
s32 sMovieIdx2 = -1;
GXColor sBootClearColor = {0, 0, 0, 0};


/* ===== auto/text_80067AE0.c ===== */
#pragma push
#pragma exceptions on

void SetAmbientSpecial(f32 farg0, f32 farg1) {
    extern f32 gGameTime;
    extern f32 AmbientSpecialTime;
    extern f32 AmbientSpecialValue;
    f32 temp_f1;

    temp_f1 = (f32) (0.0333333333 + (f64) (gGameTime + farg0));
    if (temp_f1 > AmbientSpecialTime) {
        AmbientSpecialTime = temp_f1;
        AmbientSpecialValue = farg1;
    }
}
#pragma pop

/* ===== auto/text_80067B0C.c ===== */
#pragma push
#pragma exceptions on
void serve_busy(s32 arg0) {
    if (arg0 & 1) {
        pbPulseTime();
    }
    if (arg0 & 2) {
        serve_io();
    }
    if (arg0 & 4) {
        adsPoll();
    }
}
#pragma pop

/* ===== auto/text_80067B58.c ===== */
#pragma push
#pragma exceptions on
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
#pragma exceptions on
#pragma optimize_for_size on
void main_init(void) {
    u8 mtx[0x30];
    GXColor clear;
    GXColor amb;

    DEMOInit(0);
    while (!DVDOpen("check.txt", gDvdScratchFileInfo)) {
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
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80067E00.c ===== */
#pragma push
#pragma exceptions on


#pragma optimize_for_size on
void test_movies(void) {
    LockMem(1);
    while (dbg_test_movies != 0) {
        if (sMovieIdx1 >= 0) {
            PlayVQMovie(movie_list1[sMovieIdx1]);
            FreeUnlockedMem(1);
            if (all_levels & 0x10000000) {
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
            if (all_levels & 0x10000000) {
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
        if ((all_levels & 0x40000) || (gControllerButtons & 4)) {
            break;
        }
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80067F88.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on
void main(void) {
    void* data;
    char work[16];
    s32* heap;

    main_init();
    mbInitControlPads();
    padInit();
    sysSetResetCallback(main_report_cb);
    sysSetMsgCallback(main_print_cb);
    pbPulseTime();
    gErrorCode = 0xFF;
    sBootPhase = 0;
    game_init_once((s32*)"Gauntlet");
    LoadModel("sony", NULL, 0, -1);
    MBNewBlit("sony_screen00", 0, 0);
    MBNewBlit("sony_screen01", 0x100, 0);
    MBNewBlit("sony_screen02", 0, 0x100);
    MBNewBlit("sony_screen03", 0x100, 0x100);
    MBEndFrame();
    MBEndFrame();
    MBOX_ResetUnlockedModels(0);
    ReadControls();
    bulletproof_printf("game_init_once (VERSION %s)\n", Version);
    game_init_data();
    OptionsSetup();
    FontInit();
    heap = mlmMemBase;
    bulletproof_printf("INITIALIZATION DONE. MEM=%d START=%08d END=%08d\n", BytesFree(), heap, heap + mlmMemLimit / 4);
    ControlsUpdate();
    if (all_levels & 0x02000000) {
        dbg_test_movies = 1;
    } else {
        dbg_test_movies = 0;
    }
    if (dbg_test_movies != 0) {
        test_movies();
    }
    if (sDiagPending != 0) {
        AtreeAlloc(0x400, 0x400);
        LoadModel("test", &data, 1, -1);
        pbInitDiag(2);
    } else {
        bulletproof_printf("Initializing the game...\n");
        ResetModels();
        LockModels(1);
        init_attract_mode(-1);
    }
    bulletproof_printf("Inital load done. MEM=%d\n", BytesFree());
    gErrorCode = 0xFF0000;
    pbMeasureLoad = 1;

    for (;;) {
        pbPulseTime();
        srand(pbGetTime() >> 3);
        gGameBusy = 0;
        sBootPhase = 2;
        ClockOncePerFrame();
        LoadVU1GameLogic();
        sBootPhase = 3;
        PlayerControls();
        if (gDemoMode == 0) {
            CheckFingerLoModes();
        }
        sBootPhase = 0xB;
        ScreenSaver();
        sBootPhase = 4;
        if (DoOptions() != 0) {
            gGameBusy = 1;
        }
        sBootPhase = 5;
        sndFxQueUpdate();
        AudioSysSync(1);
        if (sDiagPending != 0) {
            sBootPhase = 6;
            if (pbDiagDrawMenu() != 0) {
                attract_wave = -1;
                MBOX_ResetUnlockedModels(0);
                AtreeInitLists(0);
                bulletproof_printf("Initializing the game...\n");
                FontInit();
                ResetModels();
                LockModels(1);
                init_attract_mode(0x8004);
                sDiagPending = 0;
            }
            DebugCamUpdate();
        } else {
            sBootPhase = 7;
            DoLighting(0);
            sBootPhase = 8;
            if (sysTestFlags(0x20) == 0) {
                game_main();
            }
            sBootPhase = 9;
            if (TriggerCamUpdate() == 0) {
                if (gGameMode == 0x8009 || gGameMode == 0x400B || gGameMode == 0x4012) {
                    MBCameraUpdate(gZeroVector, gIdentityMatrix);
                } else if (gGameMode == 0x4013 || gGameMode == 0x400D || gGameMode == 0x4017) {
                    if (BossCameraUpdate() == 0) {
                        do_camera();
                    }
                } else if (debugcam_mode == 1) {
                    if (sSpecialCamInit == 0) {
                        DebugCamExtract();
                        sSpecialCamInit = 1;
                    }
                    DebugCamUpdate();
                } else if (gGameMode & 0x8000) {
                    debugcam_mode = 0;
                    sSpecialCamInit = 0;
                    do_camera();
                } else {
                    sSpecialCamInit = 0;
                    if (gBossObj != NULL) {
                        debugcam_mode = 0;
                        if (BossCameraUpdate() == 0) {
                            do_camera();
                        }
                    } else if (newcam == 0) {
                        debugcam_mode = 0;
                        boss_target_added = 0;
                        do_camera();
                    } else {
                        boss_target_added = 0;
                        debugcam_mode = 2;
                        UpdateCam();
                    }
                }
            }
            UpdateCompass();
        }
        if (doprint != 0) {
            TimerPrint();
        }
        timers_enabled = gGameBusy ? 0 : 1;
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
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80068408.c ===== */
#pragma push
#pragma exceptions on
void main_report_cb(char **arg0, s32 arg1) {
    switch (arg1) {
    case 0:
    case 1:
        DrawText(0x140, 0x18, 0, 0xFFFFFF, arg0[0]);
        break;
    case 2:
        break;
    }
}
#pragma pop

/* ===== auto/text_8006845C.c ===== */
#pragma push
#pragma exceptions on
void main_print_cb(char *arg0) {
    s32 color;
    s32 y;

    if (arg0 == NULL) {
        sDbgPrintPtr = game_frame_count;
        sDbgPrintY = 0x18;
        return;
    }
    y = sDbgPrintY;
    if (y == 0x18) {
        color = 0xFFFF00;
    } else {
        color = 0xFFFFFF;
    }
    DrawText(0x10, y, 0, color, arg0);
    sDbgPrintY += 0xC;
}
#pragma pop

/* ===== auto/text_800684D4.c ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
void game_init_once(s32 *arg0) {
    char buf[32];

    default_options();
    ResetClock();
    bulletproof_printf("Initializing memory...\n");
    InitMemHandler();
    init_psx2(*arg0);
    AdsAllocBuffer();
    pbLoadPalettes();
    sprintf(buf, "Free memory %d K,  %d MB ", mlmMemLimit / 1024, mlmMemLimit / 1048576);
    bulletproof_printf(buf);
    InitErrors(2, -1);
    dbgTextInit();
    MBInit();
    bulletproof_printf("LoadModel");
    LoadModel("static", &sBootModelHandle, 1, -1);
    FontEndFrame();
    FontInitDefault();
    bulletproof_printf("Loading audio...\n");
    AudioLoadRom();
    bulletproof_printf("Initializing controls...\n");
    InitControls();
    MBWindowZoom(1.0471976f);
    LockModels(0);
    pbDmaSchedule(0x145, gDmaNullPacket, 0);
    bulletproof_printf("Initialization Done. MEM=%d\n", BytesFree());
}
#pragma optimize_for_size reset
#pragma pop

/* this file's .sbss (0x803449A0..0x803449D0), defined after the code and in
 * reverse address order (MWCC allocates .sbss in reverse order of definition) */
s32 sMainTimerTicks;
void * sBootModelHandle;
s32 sBootPhase;
s32 sMovieIdx1;
s32 sSpecialCamInit;
s32 sDbgPrintY;
char * sDbgPrintPtr;
s32 sDiagPending;
u32 sMainFrames;
s32 audio_suspend_seen;
s32 attract_skip;
s32 gDemoMode;
