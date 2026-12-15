/* game/ui/attract.c: 0x800137bc-0x8001516c, merged from 16 single-function units. */
#include "common.h"

typedef struct {
    s32 x;
    s32 y;
} ScreenQuadPos;

typedef struct {
    s32 id;
    s32 arg;
} SeqEntry;


typedef struct {
    char name[0x20];
    char tex[0x14];
    s32 time;
    s32 text;
    char stream[0x10];
    s32 stereo;
} Screen2DEntry;

s32 init_attract_mode(s32);
s32 attract_check_input(s32);
s32 scroll_credits(void);
void init_titlescreen(void);
void init_credits(void);
s32 init_screen2d(s32, s32);
s32 init_movie(s32, s32);
void attract_start_screen2d(void);
void DrawGlowText(s32, s32, char *, f32);
void DrawGlowTextMLines(s32, s32, char *, f32);
void *DrawText(s32, s32, s32, s32, const char *, ...);
void *DrawTextKeepScale(s32, s32, s32, s32, const char *, f32);
s32 MBFontMsgSetAlpha(void *, u32);
s32 controls_first_active_player(void);
s32 new_start(s32);
void EndTower(void);
s32 LoadGauntWorldDone(s32, s32);
void LoadWorldData(void);
s32 FireScrollActive(void);
s32 HintMenu(s32);
void TitleMenuEnd(void);
s32 TitleMenu(s32);
void TitleMenuInit(s32);
s32 SelectLoadDone(void);
void init_player_select(s32);
void AudioPlayerStart(s32);
void AudioCursorSelect(void);
void AudioSelectReset(void);
void MBBlitSetAlpha(void *, s32);
s32 mbInitBlitEntry(void *, s32, s32);
void mbBlitCvtCoord(void *, f32);
void mbBlitInit3414(void *, s32);
void new_attract_mode(s32, s32);
void InitCamera(s32);
void AllocMBMem(void);
s32 LoadModel(char *, s32, s32, s32);
void SelectLoadStart(void);
void AudioSelect(s32);
void *MBNewBlit(char *, s32, s32);
void *MBCreateBlit(s32, s32, s32, s32, s32, s32);
s32 MBOX_FindTexture(char *, s32);
void MBOX_NewObject(char *, char *, s32, s32);
void MBWindowZoom(f32);
void bulletproof_printf(char *, ...);
void FreeHiMem(s32);
int sprintf(char *, char *, ...);
void AudioStreamStop(void);
s32 AudioSysUpdate(s32);
s32 any_level(s32);
void FontInitSpecial(char *, s32);
void SetMaxFPS(s32);
s32 LoadGauntWorldStart(s32);
void AudioBuildStreamName(char *, s32);
s64 OSGetTime(void);
void init_targets(void);
void ProcessEffects(void);
s32 MBRemoveBlit(void *);
void MBSetTexMipK(s32);
s32 MBGetTexMipK(void);
void PlayVQMovie(char *);
void AudioReset(s32);
void AudioEmptyCb1(void);
void controls_remove_active_player(s32);
void GauntWorldInit(void);
s32 NextAttractWave(s32);
void ClearErrors(void);
s32 start_no_assignment(void);
s32 any(u32);

extern char gIdentityMatrix[];
extern char Version[];
extern u32 pad_edges[];
extern u32 pad_levels[];
extern s32 gClockStepTicks;
extern s32 gFrameTicks;
extern s32 gGameBusy;
extern u64 gControllerButtons;
extern u64 sPreviousFlags;
extern u32 all_levels;
extern s32 aux_sel_active;
extern s32 options_state;
extern s32 optmenu_abortall;
extern s32 opt_force_player;
extern s32 gLevelBeatenLevel;
extern s32 gLevelBeatenWorld;
extern s32 gLastRealmLevel;
extern s32 gLastRealmWorld;
extern s32 tower_enter_count;
extern s32 game_mode_timer;
extern s32 exit_attract_pending;
extern s32 lbl_803447C0;
extern s32 attract_skip;
extern u32 sMainTimerTicks;
extern s32 sMainFrames;
extern s32 gSoftResetPending;
extern s32 debugcam_mode;
extern s32 pb_draw_marker;
extern f32 gClockFrameStep;
extern f32 gGameTime;
extern struct { char pad0[0x24]; int v24; } gGameOptions;
extern s32 sAudioOverride;

/* ---- .data: attract screen sequence, movie names, blit offsets, level screens ---- */
s32 musictab[4] = { 0, 8, 3, 1 };
SeqEntry screen_list[13] = {
    { 0x8001, 0 }, { 0x8002, 1 }, { 0x8002, 2 }, { 0x8004, 0 }, { 0x8009, 1 }, { 0x8004, 1 }, { 0x8008, 0 },
    { 0x8002, 3 }, { 0x8004, 2 }, { 0x8008, 0 }, { 0x8000, 0 }, { 0x8002, 4 }, { -1, 0 },
};
char *attract_movies[5][4] = {
    { "midway", "midway", "midway", "midway" },
    { "opening", "opening", "opening", "opening" },
    { "title2", "title2", "title2", "title2" },
    { "war_dwa", "val_kni", "wiz_sor", "jes_arc" },
    { "fail", "fail", "fail", "fail" },
};
ScreenQuadPos screen_quad_pos[4] = { { 0, 0 }, { 0x100, 0 }, { 0, 0x100 }, { 0x100, 0x100 } };
/* ---- .sdata ---- */
s32 attract_wave = -1;
s32 loading_model = -1;
s32 preload_model = -1;
s32 loading_wave = -1;
s32 preload_wave = -1;
s32 attract_movie_idx = -1;
char retry_choice[6] = "Retry";
char yes_choice[4] = "Yes";
char no_choice[3] = "No";
char format_choice[7] = "Format";
char retry_choice2[6] = "Retry";
s32 title_model = -1;
f32 titleblit_z = -1000.0f;
s32 titlemenu_y[2] = { 0x130, 0 };

Screen2DEntry screen2d_tables[3][4] = {
    {
        { "sony", "sony_screen", 1, -1, { 0 }, 1 },
        { "sony", "sony_screen", 1, -1, { 0 }, 1 },
        { "sony", "sony_screen", 1, -1, { 0 }, 1 },
        { "sony", "sony_screen", 1, -1, { 0 }, 1 },
    },
    {
        { "group1", "Group_shot_midway", 60, -1, { 0 }, 1 },
        { "group1", "Group_shot_midway", 60, -1, { 0 }, 1 },
        { "group1", "Group_shot_midway", 60, -1, { 0 }, 1 },
        { "group1", "Group_shot_midway", 60, -1, { 0 }, 1 },
    },
    {
        { "group1", "Group_shot_midway", 60, -1, { 0 }, 1 },
        { "group1", "Group_shot_midway", 60, -1, { 0 }, 1 },
        { "group1", "Group_shot_midway", 60, -1, { 0 }, 1 },
        { "group1", "Group_shot_midway", 60, -1, { 0 }, 1 },
    },
};

/* ---- .data: memory card menu strings and credits text ---- */
char continue_choice[] = "Continue Without Saving";
char manage_choice[] = "Manage Memory Card";
char create_choice[] = "Create Save File";
char *yes_no_choices[9] = { yes_choice, no_choice, NULL, format_choice, retry_choice, continue_choice, continue_choice, retry_choice, manage_choice };
char continue_choice2[] = "Continue Without Saving";
char manage_choice2[] = "Manage Memory Card";
char *continue_retry_manage_choices[3] = { continue_choice2, retry_choice2, manage_choice2 };
char *credit_text[92] = {
    "",
    "MIDWAY GAMES WEST",
    " ",
    "Lead Programmer",
    "  Steven Bennetts",
    "Art Director",
    "  Steve \"Scat\" Caterson",
    "Producer",
    "  Mike Hally",
    " ",
    "Lead 3D Artist",
    "  Don Livingston",
    "3D Artists",
    "  Stig Asmussen",
    "  Rhizaldi Bugawan",
    "  Chris Sutton",
    "  Paul Haskins",
    "Character Animation",
    "  Takeshi Hasegawa",
    "  Gustavo Rasche",
    " ",
    "Programmers",
    "  Nathan \"Acorn\" Pooley",
    "  Jonathan Hudgins",
    "  Lennard Feddersen",
    "  Tyler Voltier",
    " ",
    "Game Design",
    "  Mike Hally",
    "  KJ Holm",
    " ",
    "Music and Sound Design",
    "  Joe Lyford",
    "Audio Programmer",
    "  Sean Gugler",
    " ",
    "Executive Producer",
    "  Dan Van Elderen",
    " ",
    "GAME TESTING",
    " ",
    "QA/Test Manager",
    "  Larry Cadelina",
    "QA/Test Supervisor",
    "  Pele Gaoteote",
    "Lead Tester",
    "  Charles \"Darth\" Ybarra",
    "Product Analysts",
    "  Trenton Lewis",
    "  Spencer Ray",
    "  Joffrey Suarez",
    "Testers",
    "  Pablo Buitrago",
    "  Justin Hendry",
    "  Mat Kutaka",
    "  Chip Lyas",
    "  Fredric Mora",
    "  Shawn Parmer",
    "  Jake Rainbow",
    "  CJ Sarraga",
    "  Alex Suarez",
    "  Marvin Hale",
    " ",
    "SPECIAL THANKS",
    " ",
    "Additional High Res Assets Provided by",
    "  Giant Studios",
    "  Viewpoint Digital",
    " ",
    "Additional Music and Sound Provided by",
    " Michael Henry",
    " John Paul",
    " Barry Leitch",
    " Don Diekneite",
    " ",
    "Voice Talent",
    " Douglas Lawrence",
    " ",
    "Other Voice Talent by",
    "Lani Minella",
    "Wally Fields",
    "Tox Gunn",
    "Patrice Crawford",
    " ",
    "Female Choir Performed by",
    "Mari Sanders",
    "Rachel Nador",
    " ",
    "Breath of Giants courtesy of Jim Geist",
    "Journey and Wilderness courtesy of Scott Snyder",
    "Beauty Queen, Ham, Lead Head, Take Care of the Lonely",
    "courtesy of TrueHuman",
};
char *credit_text2[40] = {
    " ",
    "MIDWAY HOME ENTERTAINMENT",
    " ",
    "Producer",
    "  Kevin Potter",
    "Associate Producer",
    "  Sean Wilson",
    "Assistant Producer",
    "  Matthew Vella",
    "  Nico Bihary",
    "Test Manager",
    "  Rob Sablan",
    "Test Supervisor",
    "  Dan Wagner",
    "Technical Standards Analysts",
    "  Adam Bailey",
    "  Rick Blair",
    "Lead Tester",
    "  Matt Jenkins",
    "Assistant Lead Product Analyst",
    "  Chanel Penley",
    "Product Analysts",
    "  John Bozeman",
    "  Myong Hong",
    "  Dave Silva",
    "  Justin Vancho",
    " ",
    "Print Design & Production",
    "  Creative Services - San Diego, CA",
    "V.P. of Marketing",
    "  Helene Sheeler",
    "Director of Entertainment Marketing",
    "  Lawrence Smith",
    "Product Manager",
    "  Dennis Roy",
    "Special Thanks",
    "  Deborah Fulton",
    "  Rob Gustufson",
    "  May Cam",
    "  Patrick Dillon",
};
char *credit_text3[10] = {
    " ",
    "BIG APE PRODUCTIONS INC.",
    " ",
    "Programmers",
    "Bob Arient",
    "Mike Schlachter",
    " ",
    "Additional Support",
    "Michael Ebert",
    "Patrick Shaw",
};

/* ---- .bss / .sbss ---- */
s32 flyby_cam_time;
s32 attract_exit;
s32 attract_seq_idx;
s32 attract_mode;
char *cur_movie_name;
s32 flyby_orbit;
s64 fly_total_time;
s64 fly_start_time;
s32 titleglow_fade;
s32 titleglow_frame;
s32 titleglow_texidx;
s32 did_titlesound;
void *titleglow;
s32 titlescreen_timeout;
s32 credits_scroll;
s32 cred_model;
s32 screen2d_timer;
s32 screen2d_vmu_ok;
s32 screen2d_slot;
s32 screen2d_vmu_state;
s32 screen2d_port;
void *cur_screen2d_scrolltex;
s32 cur_screen2d_table;
s32 cur_screen2d_idx;
s32 screen2dloaddone;
s32 screen2dloaddelay;
s32 screen2dtime;
s32 screen2dtimeleft;
s32 screen2dmodel;
f32 FlyFrameRate;
u8 fly_time_inited;
s32 game_movie_state;
s32 cur_movie_idx;
s32 init_movie_state;
s32 lbl_8034420C;
void *flyby_logo;
s32 lbl_80344204;
s32 force_audio_reset;
s32 screen2d_shown;
s32 attract_after_game;
s32 attract_cycles;
u8 fly_timing;
void *screen2dblit[4];
void *titleblit[4];

/* ===== auto/text_800137BC.c ===== */
#pragma push
#pragma exceptions on



#pragma optimize_for_size on
void do_titlescreen(void) {
    s32 ok;
    s32 ret;
    s32 state;
    s32 i;
    s32 fade;
    s32 alpha;
    s32 n;

    (void)screen2dblit; /* first reference: places screen2dblit before titleblit in .bss */
    ok = 1;
    if (attract_exit != 0) {
        TitleMenuEnd();
        AudioSelectReset();
        init_attract_mode(-1);
        aux_sel_active = 0;
        return;
    }
    aux_sel_active = 1;
    titleglow_frame += gClockStepTicks;
    n = 10;
    mbInitBlitEntry(titleglow, titleglow_texidx, (titleglow_frame >> 2) % n);
    if (titleglow_frame < 60) {
        MBBlitSetAlpha(titleglow, 255 - titleglow_frame * 255 / 60);
    }
    for (i = 0; i < 4; i++) {
        mbBlitCvtCoord(titleblit[i], titleblit_z);
    }
    if (SelectLoadDone() == 0) {
        ok = 0;
    }
    if (LoadGauntWorldDone(1, 0) == 0) {
        ok = 0;
    }
    ret = controls_first_active_player();
    if (ret < 0) {
        new_start(-1);
    }
    if (ret >= 0 && options_state == 0 && optmenu_abortall == 0) {
        AudioCursorSelect();
        TitleMenuInit(ret);
    }
    if (options_state == 0 && optmenu_abortall == 0) {
        DrawGlowText(-0x100, 0x140, "Press Start", 1.0f);
        if ((gControllerButtons & 0x10) && (all_levels & 0x0F000000)) {
            titlescreen_timeout = 0;
        }
    }
    state = TitleMenu(titlemenu_y[0]);
    if (FireScrollActive() != 0 || (options_state != 0 && options_state != 2)) {
        mbBlitInit3414(titleglow, 1);
    } else {
        mbBlitInit3414(titleglow, 0);
    }
    if (state == 2) {
        if (did_titlesound == 0) {
            did_titlesound = 1;
            AudioPlayerStart(ret);
        }
        if (titleglow_fade > 0) {
            titleglow_fade -= gClockStepTicks;
            fade = 255 - titleglow_fade * 60 / 30;
            alpha = fade;
            if (fade < 8) {
                mbBlitInit3414(titleglow, 1);
            } else {
                MBBlitSetAlpha(titleglow, alpha);
                ok = 0;
            }
        }
        if (ok) {
            DrawGlowText(-0x100, 0x140, "Loading...", 1.0f);
            TitleMenuEnd();
            LoadWorldData();
            aux_sel_active = 0;
            init_player_select(0);
            HintMenu(-1);
        } else {
            DrawGlowText(-0x100, 0x140, "Loading...", 1.0f);
        }
    } else if (state == 1) {
        titlescreen_timeout = 1800;
    } else {
        if (options_state == 0 || options_state == 2) {
            titlescreen_timeout -= gClockStepTicks;
        }
        if (ok) {
            if (titlescreen_timeout < 30) {
                MBBlitSetAlpha(titleglow, 255 - titlescreen_timeout * 255 / 30);
            } else {
                MBBlitSetAlpha(titleglow, 0);
            }
            if (titlescreen_timeout <= 0) {
                MBBlitSetAlpha(titleglow, 255);
                attract_exit = 1;
                aux_sel_active = 0;
                TitleMenuEnd();
                AudioSelectReset();
                EndTower();
            }
        }
    }
}
#pragma pop

/* ===== auto/text_80013B30.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on
void init_titlescreen(void) {
    char buf[32];
    s32 i;

    FreeHiMem(2);
    if (title_model < 0) {
        EndTower();
        new_attract_mode(0x8009, -1);
        MBOX_NewObject("AAANULLOBJ", gIdentityMatrix, 0, 0);
        bulletproof_printf("Load titlescreen.\n");
        title_model = LoadModel("title", 0, 1, -1);
    } else {
        new_attract_mode(0x8009, -3);
    }
    gLastRealmLevel = 0;
    gLastRealmWorld = 0xD;
    gLevelBeatenWorld = -1;
    gLevelBeatenLevel = -1;
    tower_enter_count = 0;
    opt_force_player = 0;
    InitCamera(1);
    bulletproof_printf("Audio Stop.\n");
    AudioSelectReset();
    bulletproof_printf("Audio Select.\n");
    AudioSelect(1);
    did_titlesound = 0;
    attract_exit = 0;
    titlescreen_timeout = 0x708;
    for (i = 0; i < 4; i++) {
        sprintf(buf, "%s%02d", "TITLE", i);
        titleblit[i] = MBNewBlit(buf, screen_quad_pos[i].x, screen_quad_pos[i].y);
        mbBlitCvtCoord(titleblit[i], titleblit_z);
    }
    titleglow_texidx = MBOX_FindTexture("GLOWCROP_00", 0);
    titleglow = MBCreateBlit(0, titleglow_texidx, 0xC0, 0, 0x80, 0x80);
    bulletproof_printf("Load select.\n");
    SelectLoadStart();
    bulletproof_printf("Alloc mem.\n");
    AllocMBMem();
    MBWindowZoom(1.0471976f);
    titleglow_frame = 0;
    titleglow_fade = 0x1E;
    MBBlitSetAlpha(titleglow, 0xFF);
    bulletproof_printf("Init titlescreen done.\n");
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80013D20.c ===== */
#pragma push
#pragma optimize_for_size on
void do_credits(void) {
    s32 pad[2];
    s32 var_r31 = 0;
    s32 var_r3;
    s32 var_r30;
    if (lbl_803447C0 != 0) {
        var_r3 = 0x200;
    } else {
        var_r3 = 1;
    }
    var_r30 = var_r3;
    if (attract_exit != 0) {
        AudioStreamStop();
        lbl_80344204 = 1;
        init_attract_mode(-1);
        return;
    }
    if (any_level(0x400000) != 0 && any_level(0x800000) != 0) {
        DrawText(0x124, 0x154, var_r30, 0xFFFF80, "Version %s ", Version);
    }
    if (gGameBusy == 0) {
        var_r31 = scroll_credits();
        game_mode_timer += gFrameTicks;
    }
    if (AudioSysUpdate(0x186A0) != 0) {
        var_r31 = -1;
    }
    if (attract_exit == 0 && gGameBusy == 0 && (gControllerButtons & 4) == 0 && var_r31 >= 0 && (game_mode_timer >= 0x1518 || var_r31 != 0)) {
        attract_exit = 1;
    }
    attract_check_input(0);
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80013E7C.c ===== */
#pragma push

#pragma optimize_for_size on
s32 scroll_credits(void) {
    s32 y;
    s32 extra;
    s32 done;
    u32 i;
    s32 flag;
    void *p;
    s32 d;

    extra = 0;
    done = 1;
    flag = 0;
    y = credits_scroll;
    for (i = 0; i < 0x5C; i++) {
        if (y < 0) break;
        if (y < 0x180) {
            p = DrawText(0x20, 0x17F - y, 0xD, 0xFFFFFF, credit_text[i]);
            if (p != NULL) {
                d = 0x180 - y;
                if (d < 0x10) {
                    MBFontMsgSetAlpha(p, 0xFF - d * 0x10);
                }
                if (y < 0x10) {
                    MBFontMsgSetAlpha(p, (0x10 - y) * 0x10);
                }
                if (i == 0x5B && y > 0xC0) {
                    flag = 1;
                }
                done = 0;
            }
        }
        y -= 0x15;
    }
    if (flag || done) {
        extra = 1;
    }
    for (i = 0; i < 0x28; i++) {
        if (y < 0) break;
        if (y < 0x180) {
            p = DrawTextKeepScale(0x20, 0x17F - y, 0xD, 0xFFFFFF, credit_text2[i], 0.833f);
            if (p != NULL) {
                d = 0x180 - y;
                if (d < 0x10) {
                    MBFontMsgSetAlpha(p, 0xFF - d * 0x10);
                }
                if (y < 0x10) {
                    MBFontMsgSetAlpha(p, (0x10 - y) * 0x10);
                }
                done = 0;
            }
        }
        y -= 0xF;
    }
    for (i = 0; i < 0xA; i++) {
        if (y < 0) break;
        if (y < 0x180) {
            p = DrawTextKeepScale(0x20, 0x17F - y, 0xD, 0xFFFFFF, credit_text3[i], 0.833f);
            if (p != NULL) {
                d = 0x180 - y;
                if (d < 0x10) {
                    MBFontMsgSetAlpha(p, 0xFF - d * 0x10);
                }
                if (y < 0x10) {
                    MBFontMsgSetAlpha(p, (0x10 - y) * 0x10);
                }
                done = 0;
            }
        }
        y -= 0xF;
    }
    if ((u32)gFrameTicks != 0) {
        if (lbl_803447C0 != 0) {
            credits_scroll += 3;
        } else {
            credits_scroll += extra + 1;
        }
    }
    return done;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800140CC.c ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
void init_credits(void) {
    char buf[32];
    s32 i;

    SetMaxFPS(0x1E);
    loading_model = -1;
    credits_scroll = 0;
    loading_wave = -1;
    preload_wave = -1;
    preload_model = -1;
    new_attract_mode(0x8000, -1);
    MBOX_NewObject("AAANULLOBJ", gIdentityMatrix, 0, 0);
    LoadGauntWorldStart(-1);
    cred_model = LoadModel("credits", 0, 1, -1);
    FontInitSpecial("credits", 8);
    AudioSelectReset();
    attract_exit = 0;
    for (i = 0; i < 4; i++) {
        sprintf(buf, "CRED_ALL%02d", i);
        screen2dblit[i] = MBNewBlit(buf, screen_quad_pos[i].x, screen_quad_pos[i].y);
    }
    AudioBuildStreamName("castle2b", 1);
    AllocMBMem();
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800141E4.c ===== */
#pragma push
void do_screen2d(void) {
    s32 unused[2];
    if (screen2d_timer > 0) {
        screen2d_timer -= gClockStepTicks;
    }
    if (screen2d_timer < 0) {
        screen2d_timer = 0;
    }
    if (cur_screen2d_table == 0) {
        attract_start_screen2d();
        return;
    }
    if (screen2dloaddone == 0) {
        if (screen2dloaddelay != 0) {
            screen2dloaddelay--;
        } else if (LoadGauntWorldDone(1, 0) != 0) {
            screen2dloaddone = 1;
            preload_model = loading_model;
            preload_wave = loading_wave;
        }
    }
    MBOX_FindTexture("FONT32GAR0", 0);
    screen2dtime += gFrameTicks;
    if (attract_exit != 0 && screen2dloaddone != 0 && exit_attract_pending == 0) {
        init_attract_mode(-1);
        fly_timing = 1;
        return;
    }
    screen2dtimeleft -= gFrameTicks;
    if (attract_exit == 0 && gGameBusy == 0 && (gControllerButtons & 4) == 0 && screen2dloaddone != 0 && screen2dtimeleft <= 0) {
        attract_exit = 1;
    }
    attract_check_input(0);
    if (exit_attract_pending != 0) {
        DrawGlowTextMLines(-0x1A0, -0x140, "Loading...", 1.0f);
        return;
    }
    if (attract_exit == 0) {
        DrawGlowTextMLines(-0x1B0, -0x140, "Press\nStart", 1.0f);
    }
}
#pragma pop

/* ===== auto/text_800143A8.c ===== */
#pragma push
void attract_start_screen2d(void) {
    screen2d_port = 0;
    screen2d_vmu_state = 0;
    screen2d_vmu_ok = 1;
    screen2d_shown = 2;
    init_attract_mode(-1);
}
#pragma pop

/* ===== auto/text_800143E8.c ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
s32 init_screen2d(s32 arg0, s32 arg1) {
    Screen2DEntry *levels;
    char buf[0x20];
    s32 i;

    loading_model = -1;
    loading_wave = -1;
    preload_wave = -1;
    preload_model = -1;
    new_attract_mode(0x8004, -2);
    MBOX_NewObject("AAANULLOBJ", gIdentityMatrix, 0, 0);
    if (arg1 == 0) {
        screen2d_shown = 1;
        cur_screen2d_scrolltex = MBNewBlit("Scroll_A", 0, 0);
        mbBlitInit3414(cur_screen2d_scrolltex, 1);
    } else {
        loading_model = LoadGauntWorldStart(arg0);
        cur_screen2d_scrolltex = 0;
    }
    cur_screen2d_table = arg1;
    cur_screen2d_idx = attract_movie_idx;
    levels = screen2d_tables[arg1];
    screen2dmodel = LoadModel(levels[cur_screen2d_idx].name, 0, 0, -1);
    if (screen2d_tables[arg1][cur_screen2d_idx].text >= 0) {
        FontInitSpecial("gaunt", 8);
    }
    for (i = 0; i < 4; i++) {
        sprintf(buf, "%s%02d", levels[cur_screen2d_idx].tex, i);
        screen2dblit[i] = MBNewBlit(buf, screen_quad_pos[i].x, screen_quad_pos[i].y);
    }
    if ((sAudioOverride = 1) && screen2d_tables[arg1][cur_screen2d_idx].stream[0]) {
        AudioBuildStreamName(levels[cur_screen2d_idx].stream, screen2d_tables[arg1][cur_screen2d_idx].stereo);
    }
    attract_exit = 0;
    screen2dtimeleft = screen2d_tables[arg1][cur_screen2d_idx].time;
    screen2dloaddelay = 0;
    screen2dloaddone = 0;
    screen2dtime = 0;
    screen2d_port = 0;
    screen2d_vmu_state = 0;
    screen2d_slot = -1;
    screen2d_vmu_ok = 0;
    screen2d_timer = 0;
    AllocMBMem();
    return loading_model;
}
#pragma optimize_for_size reset
#pragma exceptions reset
#pragma pop

/* ===== auto/text_800145F8.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on
extern u32 __OSBusClock : 0x800000F8;
void do_flyby(void) {
    s32 paused = 0;
    s32 v;
    f32 secs;

    if (gGameBusy != 0) {
        return;
    }
    if (debugcam_mode != 0 || (pad_levels[0] & 0x300000)) {
        paused = 1;
    }
    if (!paused) {
        game_mode_timer += gFrameTicks;
    }
    if (attract_exit != 0) {
        fly_total_time += OSGetTime() - fly_start_time;
        secs = fly_total_time / (__OSBusClock / 4);
        fly_timing = 0;
        fly_start_time = 0;
        FlyFrameRate = (f32)sMainTimerTicks / secs;
        AudioSelectReset();
        init_targets();
        if (flyby_logo != NULL) {
            MBRemoveBlit(flyby_logo);
            flyby_logo = NULL;
        }
        init_attract_mode(-1);
        return;
    }
    if (!paused && attract_exit == 0 &&
        ((flyby_cam_time > 0x1E && (gControllerButtons & 4) == 0) || game_mode_timer > 0xE10)) {
        attract_exit = 1;
    }
    if (game_mode_timer > 0x3C) {
        attract_check_input(0);
    }
    ProcessEffects();
    v = MBGetTexMipK();
    if (pad_edges[1] & 0x400000) {
        v += 4;
        bulletproof_printf("tex_mip_k = %d\n", v);
        MBSetTexMipK(v);
    }
    if (pad_edges[1] & 0x800000) {
        bulletproof_printf("tex_mip_k = %d\n", v - 4);
        MBSetTexMipK(v - 4);
    }
    if (attract_exit == 0) {
        DrawGlowText(-0x100, 0x140, "Press Start", 1.0f);
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80014810.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on
s32 do_movie(void) {
    s32 i;
    s32 state;

    state = 0;
    if (attract_skip != 0) {
        init_attract_mode(-1);
        return 1;
    }
    if (gGameBusy == 0 && !(gControllerButtons & 8) && attract_exit == 0) {
        state = 2;
        attract_exit = 1;
        game_mode_timer += gFrameTicks;
    }
    if (attract_exit != 0) {
        game_movie_state = 0x15;
        init_targets();
        if (flyby_logo != NULL) {
            MBRemoveBlit(flyby_logo);
            flyby_logo = NULL;
        }
        if (attract_exit == 1) {
            init_attract_mode(-1);
        }
        game_movie_state = 0x1D;
        return 1;
    }
    if (attract_exit == 0 && gGameBusy == 0 && state == 2) {
        attract_exit = 1;
    }
    game_movie_state = 0x1F;
    if (game_mode_timer > 0x1E) {
        attract_check_input(0);
    }
    game_movie_state = 0x20;
    for (i = 0; i < 4; i++) {
        if (new_start(i) || (gControllerButtons & 4)) {
            attract_exit = 2;
        }
    }
    game_movie_state = 0x63;
    return 0;
}
#pragma pop

/* ===== auto/text_800149A0.c ===== */
#pragma push
#pragma exceptions on

s32 init_movie(s32 arg0, s32 arg1) {
    char **p;

    if (attract_skip != 0) {
        attract_exit = 1;
        return -1;
    }
    cur_movie_idx = arg1;
    attract_after_game = 0;
    init_movie_state = 1;
    loading_model = -1;
    loading_wave = -1;
    preload_wave = -1;
    preload_model = -1;
    new_attract_mode(attract_mode, -1);
    AllocMBMem();
    init_movie_state = 2;
    p = attract_movies[arg1];
    cur_movie_name = p[attract_movie_idx];
    if (cur_movie_name == 0) {
        cur_movie_name = p[0];
    }
    attract_exit = 0;
    init_movie_state = 10;
    PlayVQMovie(cur_movie_name);
    attract_exit = 1;
    init_movie_state = 99;
    return 1;
}
#pragma pop

/* ===== auto/text_80014A84.c ===== */
#pragma push
s32 ExitAttract(void) {
    attract_exit = 2;
    if (LoadGauntWorldDone(0, 1) == 0) {
        return 0;
    }
    AudioStreamStop();
    loading_model = -1;
    loading_wave = -1;
    preload_wave = -1;
    preload_model = -1;
    SetMaxFPS(0x1E);
    return 1;
}
#pragma pop

/* ===== auto/text_80014AE8.c ===== */
#pragma push

#pragma push
#pragma optimize_for_size on
s32 init_attract_mode(s32 arg0) {
    s32 ret = 0;
    s32 cur;
    s32 again;
    s32 i;

    if (attract_exit == 2) {
        return 0;
    }
    sMainFrames = 0;
    controls_remove_active_player(-1);
    AudioReset(force_audio_reset);
    force_audio_reset = 0;
    AudioEmptyCb1();
    ClearErrors();
    if (any_level(0x400000) && any_level(0x800000)) {
        arg0 = 0x8000;
    }
    if (0 <= arg0) {
        for (i = 0; i < 13; i++) {
            if (arg0 == screen_list[i].id) {
                if (arg0 != 0x8002 || attract_after_game == 0 || screen_list[i].arg == 4) {
                    attract_seq_idx = i;
                    break;
                }
            }
        }
        attract_movie_idx = -1;
        attract_cycles = 0;
    }
    SetMaxFPS(0x1E);
    do {
        cur = attract_seq_idx;
        again = 0;
        attract_mode = screen_list[cur].id;
        attract_seq_idx = cur + 1;
        switch (attract_mode) {
        case 0x8000:
            if (arg0 < 0 && (attract_cycles & 0xF) != 0xF) {
                again = 1;
            }
            break;
        case 0x8009:
            if (attract_cycles > 0) {
                again = 1;
            }
            break;
        case 0x8001:
        case 0x8002:
            if (attract_skip) {
                again = 1;
            }
            if (screen_list[cur].arg == 4 && attract_after_game == 0) {
                again = 1;
            }
            break;
        case 0x8004:
            pb_draw_marker = 0;
            if (screen_list[cur].arg == 0 && screen2d_shown != 0) {
                again = 1;
            }
            break;
        case 0x8003:
            break;
        case 0x8005:
            break;
        }
        if (screen_list[attract_seq_idx].id < 0) {
            attract_cycles++;
            attract_seq_idx = 0;
            if (++attract_movie_idx >= 4) {
                attract_movie_idx = 0;
            }
        }
        if (attract_movie_idx < 0) {
            attract_movie_idx = 0;
        }
    } while (again);
    if (attract_seq_idx >= 0) {
        switch (screen_list[attract_seq_idx].id) {
        case 0x8003:
        case 0x8006:
        case 0x8008:
            if (gSoftResetPending != 0 || attract_wave < 0) {
                attract_wave = gGameOptions.v24;
            } else if (!(gControllerButtons & 0x80)) {
                attract_wave = NextAttractWave(attract_wave);
            }
            break;
        }
    }
    if (attract_wave < 0) {
        attract_wave = gGameOptions.v24;
    }
    loading_wave = -1;
    switch (attract_mode) {
    case 0x8000:
    case 0x8005:
    case 0x8007:
    default:
        init_credits();
        break;
    case 0x8004: {
        s32 arg = screen_list[cur].arg;
        if (arg == 0) {
            loading_wave = -1;
        } else {
            loading_wave = attract_wave;
        }
        init_screen2d(loading_wave, arg);
        break;
    }
    case 0x8001:
    case 0x8002:
        ret = init_movie(-1, screen_list[cur].arg);
        break;
    case 0x8003:
    case 0x8006:
    case 0x8008:
        if (attract_wave != preload_wave) {
            preload_wave = -1;
        }
        if (!fly_time_inited) {
            fly_time_inited = 1;
            fly_total_time = 0;
        }
        flyby_orbit = 0;
        new_attract_mode(0x8008, attract_wave);
        AllocMBMem();
        GauntWorldInit();
        InitCamera(0);
        flyby_logo = MBNewBlit("LOGO_B", 0x170, -0x130);
        if (gControllerButtons & 4) {
            sPreviousFlags |= 4;
        }
        sAudioOverride = 0;
        attract_exit = 0;
        break;
    case 0x8009:
        init_titlescreen();
        break;
    }
    return ret;
}
#pragma pop
#pragma pop

/* ===== auto/text_80014F34.c ===== */
#pragma push
/* Functions from 0x80014F34 to 0x80014FC8, found by decomp-toolkit. */
#include "common.h"

const char *attract_screen_name_80014F34(s32 arg0) {
    switch (arg0) {
    default:
    case 0x8007:
        return "Unknown";
    case 0x8000:
        return "Credits";
    case 0x8004:
        return "Screen2D";
    case 0x8001:
    case 0x8002:
        return "Movie";
    case 0x8003:
    case 0x8006:
    case 0x8008:
        return "Flyby";
    case 0x8009:
        return "Titlescreen";
    case 0x8005:
        return "Contest";
    }
}

void reset_attract_mode(void) {
    attract_cycles = 0;
    loading_model = -1;
    attract_seq_idx = 0;
    attract_mode = 0;
    sAudioOverride = 0;
    loading_wave = -1;
    preload_wave = -1;
    preload_model = -1;
    attract_movie_idx = -1;
}
#pragma pop

/* ===== auto/text_80014FC8.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on
s32 attract_check_input(s32 arg0) {
    s32 result;

    result = 0;
    if (gControllerButtons & 4) {
        return 0;
    }
    if (gClockFrameStep > 0.0 && gGameTime > 0.5) {
        if (any(0x0F000000)) {
            result = 2;
        } else if (arg0 == 0) {
            result = start_no_assignment();
        }
    }
    if (result) {
        exit_attract_pending = 1;
    } else if (any(0x100000) || any(0x200000) || any(0x400000) || any(0x800000)) {
        attract_exit = 1;
    }
    return result;
}
#pragma pop

/* ===== auto/text_800150CC.c ===== */
/* Name from the Xbox PDB: ATTRACT.OBJ's static new_attract_mode (between set_logo and attract_advance). */
extern s32 gGameMode;
extern s32 exit_progress;
extern s32 level_exit_code;
extern s32 game_over_timer;
extern s32 welcome_timer;
void init_moving_objects(s32);
void GameDataInit(s32, s32, s32);
void InitErrors(s32, s32);
void text_clear(void);

#pragma push
#pragma exceptions on
void new_attract_mode(s32 mode, s32 wave) {
    attract_mode = mode;
    gGameMode = mode;
    gGameBusy = 0;
    level_exit_code = 0;
    exit_progress = 0;
    welcome_timer = 0;
    flyby_cam_time = 0;
    game_mode_timer = 0;
    game_over_timer = 0;
    lbl_8034420C = 0;
    text_clear();
    InitErrors(2, -1);
    GameDataInit(wave, 0, preload_model);
    loading_model = -1;
    loading_wave = -1;
    preload_wave = -1;
    preload_model = -1;
    bulletproof_printf("Init moving objects.\n");
    init_moving_objects(1);
}
#pragma pop
