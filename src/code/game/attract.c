/* code/game/attract.c: .text 0x800137BC-0x8001516C (Xbox ATTRACT.OBJ). */
#include "common.h"
#include "code/game/attract.h"
#ifdef PLATFORM_PC
#include "../../../port/host/menu_pc.h"
#include "game_version.h"           /* made by build_pc.py from port/version.txt */
s32 assign_controller(s32 ctrl);     /* controls.c */
int pc_pad_claim_keyboard(void);    /* port/sdk/pad.c */
#endif
#include "code/mb/ml_text.h"
#include "code/mb/ml_error.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/ml_mem.h"
#include "code/game/version.h"
#include "code/game/main.h"
#include "code/mb/mb_window.h"
#include "code/mb/mb_model.h"

#ifdef PLATFORM_PC
/* title "Press Start" names the device's own Start button (prompts.c) */
static const char* pc_press_start(void) {
    const char* prompt_start_name(int player);
    const char* n = prompt_start_name(0);
    if (n == NULL) return "Press Start";
    if (n[0] == 'M') return "Press Menu";
    if (n[0] == 'O') return "Press Options";
    if (n[0] == 'P') return "Press Plus";
    if (n[0] == 'E') return "Press Enter";
    return "Press Start";
}
#define PC_PRESS_START pc_press_start()
#else
#define PC_PRESS_START "Press Start"
#endif

#include "code/mb/mb_font.h"
#include "code/mb/mb_blit.h"
#include "code/mb/pb_texture.h"
#include "code/mb/pb_objregs.h"
#include "code/game/audio.h"
#include "code/game/sounds.h"
#include "code/game/glue.h"
#include "code/game/newcam.h"
#include "code/game/tower.h"
#include "code/game/camera.h"
#include "code/game/gauntworld.h"
#include "code/game/sfx.h"
#include "code/game/gamedefs.h"
#include "code/game/clock.h"
#include "code/game/controls.h"
#include "code/game/player.h"
#include "gc/movieplayer.h"
#include "code/game/btext.h"
#include "code/game/message.h"
#include "code/game/menu.h"
#include "code/game/options.h"
#include "code/game/select.h"
#include "code/game/gamemain.h"
#include "code/mb/vsprintf.h"
#include "dolphin/os.h"

typedef struct Attract {
    s32 mode;
    s32 param;
} Attract;


typedef struct {
    char name[0x20];
    char tex[0x14];
    s32 time;
    s32 text;
    char stream[0x10];
    s32 stereo;
} Screen2DEntry;

s32 init_attract_mode(s32);
s32 attract_advance(s32);
s32 scroll_credits(void);
void init_titlescreen(void);
void init_credits(void);
s32 init_screen2d(s32, s32);
s32 init_movie(s32, s32);
void attract_start_screen2d(void);
void new_attract_mode(s32, s32);


/* ---- .data: attract screen sequence, movie names, blit offsets, level screens ---- */
s32 musictab[4] = { 0, 8, 3, 1 };
Attract attract_tab[13] = {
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
ScreenQuadPos screenblitxy[4] = { { 0, 0 }, { 0x100, 0 }, { 0, 0x100 }, { 0x100, 0x100 } };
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
s32 titlescreen_model = -1;
f32 titleblit_z = -1000.0f;
s32 titlemenu_y[2] = { 0x130, 0 };

Screen2DEntry screen_list[3][4] = {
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
/* Xbox ATTRACT.OBJ yes_no_choices, format_retry_continue_choices, continue_retry_manage_choices: 0xC each, in this order. */
char *yes_no_choices[3] = { yes_choice, no_choice, NULL };
char *format_retry_continue_choices[3] = { format_choice, retry_choice, continue_choice };
char *continue_retry_manage_choices[3] = { continue_choice, retry_choice, manage_choice };
char continue_choice2[] = "Continue Without Saving";
char manage_choice2[] = "Manage Memory Card";
char *continue_retry_manage_choices2[3] = { continue_choice2, retry_choice2, manage_choice2 };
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
s32 flyby_seq_done;
s32 exit_attract;
s32 next_attract_idx;
s32 attract_mode;
char *movie_name;
s32 flyby_walk;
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
s32 movie_table;
s32 init_movie_state;
s32 timer3;
void *logo_blit;
s32 did_show_version;
s32 force_audio_reset;
s32 screen2d_shown;
s32 attract_after_game;
s32 attract_count;
u8 fly_timing;
void *screen2dblit[4];
void *titleblit[4];



#ifdef PLATFORM_PC
/* the version, faint in the picture's bottom right corner; widescreen reaches past the 512 wide 4:3 part */
#define PC_VERSION_FONT 6           /* the menus' letters; pc_text_plain adds the signs they lack */
#define PC_VERSION_SIZE 0.31f
static void pc_draw_version(void) {
    extern int pc_text_plain;
    f32 pc_plain_width(s32 font, s32 c, f32 scale);
    float gfx_wide_factor(void);
    static char text[] = "v" GAME_VERSION;
    MBTextMsg* m;
    f32 w = 0;
    s32 i, right = 256 + (s32)(256 * gfx_wide_factor());

    for (i = 0; text[i] != 0; i++) {
        w += pc_plain_width(PC_VERSION_FONT, text[i], PC_VERSION_SIZE);
    }
    pc_text_plain = 1;
    m = DrawTextScaled(1, 366, PC_VERSION_FONT, 0xF0E2BE, PC_VERSION_SIZE, text);
    pc_text_plain = 0;
    if (m != NULL) {
        m->x = (s16)(right - 10 - w);
        MBFontMsgSetAlpha(m, 140);  /* 0 solid, 255 clear */
    }
}
#endif

void do_titlescreen(void) {
    s32 alldone;
    s32 ret;
    s32 state;
    s32 i;
    s32 fade;
    s32 alpha;
    s32 n;

    (void)screen2dblit; /* first reference: places screen2dblit before titleblit in .bss */
    alldone = 1;
    if (exit_attract != 0) {
        TitleMenuEnd();
        AudioStopAll();
        init_attract_mode(-1);
        aux_sel_active = 0;
        return;
    }
    aux_sel_active = 1;
    titleglow_frame += vb_elapsed_ctl;
    n = 10;
    MBBlitSetTex(titleglow, titleglow_texidx, (titleglow_frame >> 2) % n);
    if (titleglow_frame < 60) {
        MBBlitSetAlpha(titleglow, 255 - titleglow_frame * 255 / 60);
    }
    for (i = 0; i < 4; i++) {
        MBBlitSetZ(titleblit[i], titleblit_z);
    }
    if (SelectLoadDone() == 0) {
        alldone = 0;
    }
    if (LoadGauntWorldDone(1, 0) == 0) {
        alldone = 0;
    }
    ret = controls_first_active_player();
#ifdef PLATFORM_PC
    if (ret < 0 && optmenu_active == 0 && titlemenu_startgame == 0) {
        const PcMouse* pc_m = pc_mouse();
        pc_mouse_clickable();
        if (pc_m->lclick && pc_m->inside && pc_pad_claim_keyboard() >= 0) {
            /* "Press Enter": a left click goes on too. It joins the keyboard-and-mouse player as Start does: the
               menu closes at once for a player who has not joined */
            ret = assign_controller(pc_pad_claim_keyboard());
        }
    }
#endif
    if (ret < 0) {
        new_start(-1);
    }
    if (ret >= 0 && optmenu_active == 0 && titlemenu_startgame == 0) {
        AudioCursorSelect();
        TitleMenuInit(ret);
    }
    if (optmenu_active == 0 && titlemenu_startgame == 0) {
        DrawGlowText(1.0f, -0x100, 0x140, PC_PRESS_START);
        if ((AuxLevels & 0x10) && (JoyAnyLevel & 0x0F000000)) {
            titlescreen_timeout = 0;
        }
    }
    state = TitleMenu(titlemenu_y[0]);
    if (FireScrollActive() != 0 || (optmenu_active != 0 && optmenu_active != 2)) {
        MBBlitSetHide(titleglow, 1);
    } else {
        MBBlitSetHide(titleglow, 0);
#ifdef PLATFORM_PC
        pc_draw_version();
#endif
    }
    if (state == 2) {
        if (did_titlesound == 0) {
            did_titlesound = 1;
            AudioPlayerStart(ret);
        }
        if (titleglow_fade > 0) {
            titleglow_fade -= vb_elapsed_ctl;
            fade = 255 - titleglow_fade * 60 / 30;
            alpha = fade;
            if (fade < 8) {
                MBBlitSetHide(titleglow, 1);
            } else {
                MBBlitSetAlpha(titleglow, alpha);
                alldone = 0;
            }
        }
        if (alldone) {
            DrawGlowText(1.0f, -0x100, 0x140, "Loading...");
            TitleMenuEnd();
            GauntInitWorldData();
            aux_sel_active = 0;
            init_player_select(0);
            HintMenu(-1);
        } else {
            DrawGlowText(1.0f, -0x100, 0x140, "Loading...");
        }
    } else if (state == 1) {
        titlescreen_timeout = 1800;
    } else {
        if (optmenu_active == 0 || optmenu_active == 2) {
            titlescreen_timeout -= vb_elapsed_ctl;
        }
        if (alldone) {
            if (titlescreen_timeout < 30) {
                MBBlitSetAlpha(titleglow, 255 - titlescreen_timeout * 255 / 30);
            } else {
                MBBlitSetAlpha(titleglow, 0);
            }
            if (titlescreen_timeout <= 0) {
                MBBlitSetAlpha(titleglow, 255);
                exit_attract = 1;
                aux_sel_active = 0;
                TitleMenuEnd();
                AudioStopAll();
                EndTower();
            }
        }
    }
}


void init_titlescreen(void) {
    char tbuf[32];
    s32 i;

    wait_vb(2);
    if (titlescreen_model < 0) {
        EndTower();
        new_attract_mode(0x8009, -1);
        MBOX_NewObject("AAANULLOBJ", unitmat, 0, 0);
        LogfilePrintf("Load titlescreen.\n");
        titlescreen_model = LoadModel("title", 0, 1, -1);
    } else {
        new_attract_mode(0x8009, -3);
    }
    LastLevelPlayed = 0;
    LastWorldPlayed = 0xD;
    LastFinishedWorld = -1;
    LastFinishedLevel = -1;
    TowerCounter = 0;
    WelcomeFlag = 0;
    InitCamera(1);
    LogfilePrintf("Audio Stop.\n");
    AudioStopAll();
    LogfilePrintf("Audio Select.\n");
    AudioSelect(1);
    did_titlesound = 0;
    exit_attract = 0;
    titlescreen_timeout = 0x708;
    for (i = 0; i < 4; i++) {
        sprintf(tbuf, "%s%02d", "TITLE", i);
        titleblit[i] = MBOX_NewBlit(tbuf, screenblitxy[i].x, screenblitxy[i].y);
        MBBlitSetZ(titleblit[i], titleblit_z);
    }
    titleglow_texidx = MBOX_FindTexture("GLOWCROP_00", 0);
    titleglow = MBNewBlit(0, titleglow_texidx, 0xC0, 0, 0x80, 0x80);
    LogfilePrintf("Load select.\n");
    SelectLoadStart();
    LogfilePrintf("Alloc mem.\n");
    AllocMBMem();
    MBWindowZoom(1.0471976f);
    titleglow_frame = 0;
    titleglow_fade = 0x1E;
    MBBlitSetAlpha(titleglow, 0xFF);
    LogfilePrintf("Init titlescreen done.\n");
}

static inline s32 creditsTextFlags(void) {
    s32 flags;

    if (low_res != 0) {
        flags = 0x200;
    } else {
        flags = 1;
    }
    return flags;
}

void do_credits(void) {
    s32 scrollState = 0;
    s32 textFlags = creditsTextFlags();

    if (exit_attract != 0) {
        AudioStreamStop();
        did_show_version = 1;
        init_attract_mode(-1);
        return;
    }
    if (any_level(0x400000) != 0 && any_level(0x800000) != 0) {
        DrawText(0x124, 0x154, textFlags, 0xFFFF80, "Version %s ", Version);
    }
    if (paused == 0) {
        scrollState = scroll_credits();
        timer1 += vb_elapsed;
    }
    if (AudioStillLoading(0x186A0) != 0) {
        scrollState = -1;
    }
    if (exit_attract == 0 && paused == 0 && (AuxLevels & 4) == 0 && scrollState >= 0 && (timer1 >= 0x1518 || scrollState != 0)) {
        exit_attract = 1;
    }
    attract_advance(0);
}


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
            p = DrawTextScaled(0x20, 0x17F - y, 0xD, 0xFFFFFF, 0.833f, credit_text2[i]);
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
            p = DrawTextScaled(0x20, 0x17F - y, 0xD, 0xFFFFFF, 0.833f, credit_text3[i]);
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
    if ((u32)vb_elapsed != 0) {
        if (low_res != 0) {
            credits_scroll += 3;
        } else {
            credits_scroll += extra + 1;
        }
    }
    return done;
}

void init_credits(void) {
    char tbuf[32];
    s32 i;

    SetMaxFPS(0x1E);
    loading_model = -1;
    credits_scroll = 0;
    loading_wave = -1;
    preload_wave = -1;
    preload_model = -1;
    new_attract_mode(0x8000, -1);
    MBOX_NewObject("AAANULLOBJ", unitmat, 0, 0);
    LoadGauntWorldStart(-1);
    cred_model = LoadModel("credits", 0, 1, -1);
    FontInitSpecial("credits", 8);
    AudioStopAll();
    exit_attract = 0;
    for (i = 0; i < 4; i++) {
        sprintf(tbuf, "CRED_ALL%02d", i);
        screen2dblit[i] = MBOX_NewBlit(tbuf, screenblitxy[i].x, screenblitxy[i].y);
    }
    AudioStreamStart("castle2b", 1);
    AllocMBMem();
}

void do_screen2d(void) {
    s32 unused[2];
    if (screen2d_timer > 0) {
        screen2d_timer -= vb_elapsed_ctl;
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
    screen2dtime += vb_elapsed;
    if (exit_attract != 0 && screen2dloaddone != 0 && start_game == 0) {
        init_attract_mode(-1);
        fly_timing = 1;
        return;
    }
    screen2dtimeleft -= vb_elapsed;
    if (exit_attract == 0 && paused == 0 && (AuxLevels & 4) == 0 && screen2dloaddone != 0 && screen2dtimeleft <= 0) {
        exit_attract = 1;
    }
    attract_advance(0);
    if (start_game != 0) {
        DrawGlowTextMLines(1.0f, -0x1A0, -0x140, "Loading...");
        return;
    }
    if (exit_attract == 0) {
        DrawGlowTextMLines(1.0f, -0x1B0, -0x140, "Press\nStart");
    }
}

void attract_start_screen2d(void) {
    screen2d_port = 0;
    screen2d_vmu_state = 0;
    screen2d_vmu_ok = 1;
    screen2d_shown = 2;
    init_attract_mode(-1);
}

s32 init_screen2d(s32 level, s32 table) {
    Screen2DEntry *levels;
    char tbuf[0x20];
    s32 i;

    loading_model = -1;
    loading_wave = -1;
    preload_wave = -1;
    preload_model = -1;
    new_attract_mode(0x8004, -2);
    MBOX_NewObject("AAANULLOBJ", unitmat, 0, 0);
    if (table == 0) {
        screen2d_shown = 1;
        cur_screen2d_scrolltex = MBOX_NewBlit("Scroll_A", 0, 0);
        MBBlitSetHide(cur_screen2d_scrolltex, 1);
    } else {
        loading_model = LoadGauntWorldStart(level);
        cur_screen2d_scrolltex = 0;
    }
    cur_screen2d_table = table;
    cur_screen2d_idx = attract_movie_idx;
    levels = screen_list[table];
    screen2dmodel = LoadModel(levels[cur_screen2d_idx].name, 0, 0, -1);
    if (screen_list[table][cur_screen2d_idx].text >= 0) {
        FontInitSpecial("gaunt", 8);
    }
    for (i = 0; i < 4; i++) {
        sprintf(tbuf, "%s%02d", levels[cur_screen2d_idx].tex, i);
        screen2dblit[i] = MBOX_NewBlit(tbuf, screenblitxy[i].x, screenblitxy[i].y);
    }
    if ((attract_audio_flag = 1) && screen_list[table][cur_screen2d_idx].stream[0]) {
        AudioStreamStart(levels[cur_screen2d_idx].stream, screen_list[table][cur_screen2d_idx].stereo);
    }
    exit_attract = 0;
    screen2dtimeleft = screen_list[table][cur_screen2d_idx].time;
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


void do_flyby(void) {
    s32 frozen = 0;
    s32 v;
    f32 secs;

    if (paused != 0) {
        return;
    }
    if (newcam_mode != 0 || (JoyLevels[0] & 0x300000)) {
        frozen = 1;
    }
    if (!frozen) {
        timer1 += vb_elapsed;
    }
    if (exit_attract != 0) {
        fly_total_time += OSGetTime() - fly_start_time;
        secs = fly_total_time / (__OSBusClock / 4);
        fly_timing = 0;
        fly_start_time = 0;
        FlyFrameRate = (f32)(u32)sMainTimerTicks / secs;
        AudioStopAll();
        init_targets();
        if (logo_blit != NULL) {
            MBRemoveBlit(logo_blit);
            logo_blit = NULL;
        }
        init_attract_mode(-1);
        return;
    }
    if (!frozen && exit_attract == 0 &&
        ((flyby_seq_done > 0x1E && (AuxLevels & 4) == 0) || timer1 > 0xE10)) {
        exit_attract = 1;
    }
    if (timer1 > 0x3C) {
        attract_advance(0);
    }
    ProcessEffects();
    v = MBGetTexMipK();
    if (JoyEdges[1] & 0x400000) {
        v += 4;
        LogfilePrintf("tex_mip_k = %d\n", v);
        MBSetTexMipK(v);
    }
    if (JoyEdges[1] & 0x800000) {
        LogfilePrintf("tex_mip_k = %d\n", v - 4);
        MBSetTexMipK(v - 4);
    }
    if (exit_attract == 0) {
        DrawGlowText(1.0f, -0x100, 0x140, PC_PRESS_START);
    }
}


s32 do_movie(void) {
    s32 i;
    s32 state;

    state = 0;
    if (attract_skip != 0) {
        init_attract_mode(-1);
        return 1;
    }
    if (paused == 0 && !(AuxLevels & 8) && exit_attract == 0) {
        state = 2;
        exit_attract = 1;
        timer1 += vb_elapsed;
    }
    if (exit_attract != 0) {
        game_movie_state = 0x15;
        init_targets();
        if (logo_blit != NULL) {
            MBRemoveBlit(logo_blit);
            logo_blit = NULL;
        }
        if (exit_attract == 1) {
            init_attract_mode(-1);
        }
        game_movie_state = 0x1D;
        return 1;
    }
    if (exit_attract == 0 && paused == 0 && state == 2) {
        exit_attract = 1;
    }
    game_movie_state = 0x1F;
    if (timer1 > 0x1E) {
        attract_advance(0);
    }
    game_movie_state = 0x20;
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (new_start(i) || (AuxLevels & 4)) {
            exit_attract = 2;
        }
    }
    game_movie_state = 0x63;
    return 0;
}


s32 init_movie(s32 level, s32 table) {
    char **p;

    if (attract_skip != 0) {
        exit_attract = 1;
        return -1;
    }
    movie_table = table;
    attract_after_game = 0;
    init_movie_state = 1;
    loading_model = -1;
    loading_wave = -1;
    preload_wave = -1;
    preload_model = -1;
    new_attract_mode(attract_mode, -1);
    AllocMBMem();
    init_movie_state = 2;
    p = attract_movies[table];
    movie_name = p[attract_movie_idx];
    if (movie_name == 0) {
        movie_name = p[0];
    }
    exit_attract = 0;
    init_movie_state = 10;
    PlayVQMovie(movie_name);
    exit_attract = 1;
    init_movie_state = 99;
    return 1;
}

s32 ExitAttract(void) {
    exit_attract = 2;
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


s32 init_attract_mode(s32 mode) {
    s32 res = 0;
    s32 curattractidx;
    s32 again;
    s32 i;

    if (exit_attract == 2) {
        return 0;
    }
    sMainFrames = 0;
    controls_remove_active_player(-1);
    AudioReset(force_audio_reset);
    force_audio_reset = 0;
    AudioAttractVolume();
    ClearErrors();
    if (any_level(0x400000) && any_level(0x800000)) {
        mode = 0x8000;
    }
    if (0 <= mode) {
        for (i = 0; i < 13; i++) {
            if (mode == attract_tab[i].mode) {
                if (mode != 0x8002 || attract_after_game == 0 || attract_tab[i].param == 4) {
                    next_attract_idx = i;
                    break;
                }
            }
        }
        attract_movie_idx = -1;
        attract_count = 0;
    }
    SetMaxFPS(0x1E);
    do {
        curattractidx = next_attract_idx;
        again = 0;
        attract_mode = attract_tab[curattractidx].mode;
        next_attract_idx = curattractidx + 1;
        switch (attract_mode) {
        case 0x8000:
            if (mode < 0 && (attract_count & 0xF) != 0xF) {
                again = 1;
            }
            break;
        case 0x8009:
            if (attract_count > 0) {
                again = 1;
            }
            break;
        case 0x8001:
        case 0x8002:
            if (attract_skip) {
                again = 1;
            }
            if (attract_tab[curattractidx].param == 4 && attract_after_game == 0) {
                again = 1;
            }
            break;
        case 0x8004:
            pb_draw_marker = 0;
            if (attract_tab[curattractidx].param == 0 && screen2d_shown != 0) {
                again = 1;
            }
            break;
        case 0x8003:
            break;
        case 0x8005:
            break;
        }
        if (attract_tab[next_attract_idx].mode < 0) {
            attract_count++;
            next_attract_idx = 0;
            if (++attract_movie_idx >= 4) {
                attract_movie_idx = 0;
            }
        }
        if (attract_movie_idx < 0) {
            attract_movie_idx = 0;
        }
    } while (again);
    if (next_attract_idx >= 0) {
        switch (attract_tab[next_attract_idx].mode) {
        case 0x8003:
        case 0x8006:
        case 0x8008:
            if (RestartReq != 0 || attract_wave < 0) {
                attract_wave = Options.startwave;
            } else if (!(AuxLevels & 0x80)) {
                attract_wave = NextAttractWave(attract_wave);
            }
            break;
        }
    }
    if (attract_wave < 0) {
        attract_wave = Options.startwave;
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
        s32 arg = attract_tab[curattractidx].param;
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
        res = init_movie(-1, attract_tab[curattractidx].param);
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
        flyby_walk = 0;
        new_attract_mode(0x8008, attract_wave);
        AllocMBMem();
        GauntWorldInit();
        InitCamera(0);
        logo_blit = MBOX_NewBlit("LOGO_B", 0x170, -0x130);
        if (AuxLevels & 4) {
            AuxEdges |= 4;
        }
        attract_audio_flag = 0;
        exit_attract = 0;
        break;
    case 0x8009:
        init_titlescreen();
        break;
    }
    return res;
}

#include "common.h"

/* PS2 attract_mode_desc (a static there): same position, size and strings. */
const char *attract_mode_desc(s32 mode) {
    switch (mode) {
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
    attract_count = 0;
    loading_model = -1;
    next_attract_idx = 0;
    attract_mode = 0;
    attract_audio_flag = 0;
    loading_wave = -1;
    preload_wave = -1;
    preload_model = -1;
    attract_movie_idx = -1;
}


/* Xbox ATTRACT.OBJ attract_advance(int nostart): the retail Xbox XBE has it
 * right after new_attract_mode, 0x80 bytes, with this body up to the GC-only
 * any(0x100000..0x800000) -> exit_attract branch at the end. */
s32 attract_advance(s32 nostart) {
    s32 result;

    result = 0;
    if (AuxLevels & 4) {
        return 0;
    }
    if (SPF > 0.0 && Time > 0.5) {
        if (any(0x0F000000)) {
            result = 2;
        } else if (nostart == 0) {
            result = start_no_assignment();
        }
    }
    if (result) {
        start_game = 1;
    } else if (any(0x100000) || any(0x200000) || any(0x400000) || any(0x800000)) {
        exit_attract = 1;
    }
    return result;
}

/* Xbox ATTRACT.OBJ lists new_attract_mode as a local function between set_logo and attract_advance. */

void new_attract_mode(s32 new_mode, s32 wave) {
    attract_mode = new_mode;
    game_mode = new_mode;
    paused = 0;
    skip_wave = 0;
    ExitState = 0;
    RuneDispTimer = 0;
    flyby_seq_done = 0;
    timer1 = 0;
    timer2 = 0;
    timer3 = 0;
    text_clear();
    InitErrors(2, -1);
    ResetModels(wave, 0, preload_model);
    loading_model = -1;
    loading_wave = -1;
    preload_wave = -1;
    preload_model = -1;
    LogfilePrintf("Init moving objects.\n");
    init_moving_objects(1);
}
