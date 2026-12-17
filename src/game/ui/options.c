/* game/ui/options.c: .text 0x80070A60-0x800745D0 (Xbox OPTIONS.OBJ). */
#include "common.h"
#include "game/ui/options.h"
#include "game/ps2/ml_error.h"
#include "game/ps2/ml_fmath.h"
#include "game/mb/mb_camera.h"
#include "game/mb/mb_model.h"
#include "game/mb/mb_tree.h"
#include "game/mb/mb_font.h"
#include "game/mb/mb_blit.h"
#include "game/pb/pb_frame.h"
#include "game/anim/atree.h"
#include "game/audio/sndfx.h"
#include "game/sound/sounds.h"
#include "game/world/tower.h"
#include "game/world/gauntworld.h"
#include "game/world/items.h"
#include "game/game/clock.h"
#include "game/game/controls.h"
#include "game/game/player.h"
#include "game/shop/shop.h"
#include "game/ui/btext.h"
#include "game/ui/screensaver.h"
#include "game/ui/select.h"
#include "game/game/gamemain.h"
#include "game/crt/vsprintf.h"
#include "game/pbwindow.h"

/* ------------------------------------------------------------------ */
/* menu structures                                                     */
/* ------------------------------------------------------------------ */

typedef struct OPTITEM {
    char *text;    /* 0x00 item label (NULL terminates the array) */
    s32 code;      /* 0x04 selection code returned by do_optmenu */
    s32 dy;        /* 0x08 extra line spacing */
    char *text2;   /* 0x0C second label part (drawn after " ~ ") */
    u32 rgb;       /* 0x10 per-item color (flags & 0x200) */
    s32 draw_y;    /* 0x14 last drawn y */
    s32 draw_xend; /* 0x18 last drawn end x */
    s32 on;        /* 0x1C radio/checked state */
    s32 value;     /* 0x20 item value; < 0 = disabled (greyed) */
} OPTITEM;         /* 0x24 */

/* scene node (the part of struct mbnode that the menu icon touches) */
typedef struct OPTNODE {
    u8 pad0[0x30];
    f32 pos[3];
    u8 pad3C[4];
    f32 scale[3];
} OPTNODE;

typedef struct OPTMENU {
    s32 state;         /* 0x00 menu state id, copied to options_state */
    f32 title_scale;   /* 0x04 */
    char *title;       /* 0x08 */
    s32 x;             /* 0x0C */
    s32 y;             /* 0x10 */
    s32 w;             /* 0x14 */
    s32 h;             /* 0x18 */
    OPTITEM *items;    /* 0x1C */
    s32 flags;         /* 0x20 1=Back 2=Select 4=Change 8=Center ... */
    s32 prompt_y;      /* 0x24 */
    s32 *rgb_off;      /* 0x28 */
    s32 *rgb_on;       /* 0x2C */
    s32 *rgb_hi;       /* 0x30 */
    f32 scale;         /* 0x34 */
    char *icon;        /* 0x38 */
    f32 icon_scale;    /* 0x3C */
    s32 icon_dx;       /* 0x40 */
    char *blit_name;   /* 0x44 */
    s32 bx;            /* 0x48 */
    s32 by;            /* 0x4C */
    s32 bw;            /* 0x50 */
    s32 bh;            /* 0x54 */
    char *burn_name;   /* 0x58 */
    s32 ux;            /* 0x5C */
    s32 uy;            /* 0x60 */
    s32 uw;            /* 0x64 */
    s32 uh;            /* 0x68 */
    s32 active;        /* 0x6C */
    s32 finish_timer;  /* 0x70 */
    s32 sel;           /* 0x74 */
    s32 player;        /* 0x78 */
    s32 time;          /* 0x7C */
    s32 font;          /* 0x80 */
    s32 num_items;     /* 0x84 */
    OPTNODE *icon_node;/* 0x88 */
    u32 *anim;         /* 0x8C message/anim block: first word is the node */
    u8 anim_rest[0x44];
    s32 icon_y;        /* 0xD4 */
    s32 icon_t;        /* 0xD8 */
    void *title_blit;  /* 0xDC */
    void *burn_blit;   /* 0xE0 */
    s32 burn_frames;   /* 0xE4 */
} OPTMENU;             /* 0xE8 */

typedef struct VolumeBar {
    s32 value;
    void *win[5];
} VolumeBar;

/* View of .bss 0x80274E00..0x80274EA0: tbuf (0x40; the "Player %d" text
 * buffer), options_stack, music_slider, sfx_slider, then optionsAudioAndPrefs30
 * (PREFS). Xbox OPTIONS.OBJ names and order: tbuf 0x40, options_stack 0x10,
 * music_slider 0x18 (Xbox spacing); sfx_slider follows music_slider in both. */
#define OPTG (*(OPTGLOBALS *)tbuf)

typedef struct OPTGLOBALS {
    char tbuf[0x40];
    OPTMENU *options_stack[4];
    VolumeBar music_slider;
    VolumeBar sfx_slider;
    PREFS prefs;       /* 0x80: optionsAudioAndPrefs30 */
} OPTGLOBALS;

typedef struct CTLBLIT {
    char *name;
    s32 x;
    s32 y;
    s32 w;
    s32 h;
    void *win;
} CTLBLIT;

typedef struct CTLLABEL {
    s32 type;
    s32 x;
    s32 y;
} CTLLABEL;

typedef struct TextObj {
    u8 pad0[0x26];
    s16 z;
} TextObj;

/* per-character save slot: saved level masks (rune / legend / boss hints) */
typedef struct CHARSAVE {
    u16 rune[2];
    u16 legend[2];
    u16 boss[2];
    u8 pad_c[0xF0 - 0xC];
} CHARSAVE;

typedef struct PLAYERREC {
    u8 pad0[0xC];
    s32 character;
    u8 pad10[0xE8 - 0x10];
    s32 state;
    u8 padEC[0xDDC - 0xEC];
    CHARSAVE save[39];
    u8 pad326C[0x3338 - 0x326C];
    s32 unk3338;
    u8 pad333C[0x335C - 0x333C];
} PLAYERREC;

/* ------------------------------------------------------------------ */
/* functions                                                           */
/* ------------------------------------------------------------------ */

void OSSetSoundMode(u32);


s32 OptionsStart(s32);
void do_screenmenu(void);
void do_controlsmenu(OPTMENU *, s32);
void do_audiomenu(OPTMENU *);
void position_audioslider(VolumeBar *, s32, s32, s32, s32, s32);
void start_audioslider(VolumeBar *);
s32 do_optmenu(OPTMENU *, s32);
void show_optmenu(OPTMENU *);
void end_optmenu(s32, s32);
s32 finish_optmenu(OPTMENU *, s32);
void remove_optmenu(OPTMENU *);
void end_all_optmenus(void);
void start_optmenu(OPTMENU *, s32);
void start_optmenu_nostack(OPTMENU *, s32);
void next_rune_hint(s32);
void next_legend_hint(s32);
void next_boss_hint(s32);
void next_general_hint(s32);

/* ---- .data: option menus (0x8011DD20) ---- */

OPTITEM optitems_audio[4] = {
    {"Music Volume", 23, 52, 0, 0x0, 0, 0, 0, 0},
    {"Sfx Volume", 24, 52, 0, 0x0, 0, 0, 0, 0},
    {"Mono", 25, 0, "Stereo", 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
s32 titlemenu_rgb_off[3] = {180, 50, 10};
s32 titlemenu_rgb_on[3] = {255, 255, 255};
s32 titlemenu_rgb_hi[3] = {130, 0, 234};
s32 optmenu_rgb_off[3] = {92, 26, 3};
s32 optmenu_rgb_on[3] = {255, 255, 255};
s32 optmenu_rgb_hi[3] = {130, 0, 234};
s32 optmenu_rgb_text[3] = {255, 255, 255};
s32 optmenu_rgb_ctls[3] = {0, 0, 0};
char optstr_icon_arrow[11] = "ICON_ARROW";
char optstr_scroll_a1[9] = "SCROLL_A";
char optstr_logo_burn1[11] = "LOGO_BURN1";
char optstr_scroll_a2[9] = "SCROLL_A";
char optstr_yesno[2][8] = {"No", "Yes"};
OPTITEM optitems_title[3] = {
    {"Start", 11, 0, 0, 0x0, 0, 0, 0, 0},
    {"Options", 12, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU titlemenu_menu = {2, 1.2f, 0, -256, 304, -1, -1, optitems_title, 0, 0, titlemenu_rgb_off, titlemenu_rgb_on, titlemenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, 0, -1, -1, 0, 0, 0, -1, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_options[5] = {
    {"Audio", 17, 0, 0, 0x0, 0, 0, 0, 0},
    {"Game Options", 16, 0, 0, 0x0, 0, 0, 0, 0},
    {"Compass", 20, 0, 0, 0x0, 0, 0, 0, 0},
    {"Controls", 21, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_options = {5, 1.2f, "Options", 128, -1, -1, -1, optitems_options, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, optstr_logo_burn1, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_tower[6] = {
    {"Settings", 12, 0, 0, 0x0, 0, 0, 0, 0},
    {"Manage Character", 13, 0, 0, 0x0, 0, 0, 0, 0},
    {"Shop", 14, 0, 0, 0x0, 0, 0, 0, 0},
    {"Inventory", 15, 0, 0, 0x0, 0, 0, 0, 0},
    {"Quit Game", 37, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_tower = {3, 1.2f, "Tower Menu", 128, -1, -1, -1, optitems_tower, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, optstr_logo_burn1, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_settings[4] = {
    {"Audio", 17, 0, 0, 0x0, 0, 0, 0, 0},
    {"Compass", 20, 0, 0, 0x0, 0, 0, 0, 0},
    {"Controls", 21, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_settings = {6, 1.2f, "Settings", 128, -1, -1, -1, optitems_settings, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, optstr_logo_burn1, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_game[3] = {
    {"Settings", 12, 0, 0, 0x0, 0, 0, 0, 0},
    {"Quit Level", 38, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_game = {4, 1.2f, "Game Menu", 128, -1, -1, -1, optitems_game, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, optstr_logo_burn1, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_settings_nocompass[3] = {
    {"Audio", 17, 0, 0, 0x0, 0, 0, 0, 0},
    {"Controls", 21, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_settings_nocompass = {7, 1.2f, "Settings", 128, -1, -1, -1, optitems_settings_nocompass, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, optstr_logo_burn1, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_gameopts[3] = {
    {"Difficulty", 18, 0, 0, 0x0, 0, 0, 0, 0},
    {"Multiplayer Mode", 19, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_gameopts = {9, 1.2f, "Game Options", 128, -1, -1, -1, optitems_gameopts, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_abort[3] = {
    {"No", -1, 0, 0, 0x0, 0, 0, 0, 0},
    {"Yes", 38, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_abort = {20, 1.2f, "Abort Level?", -256, -1, -1, -1, optitems_abort, 96, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a2, -1, 64, 320, 220, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU optmenu_audio = {8, 1.2f, "Audio", 128, 108, -1, -1, optitems_audio, 245, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.8f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a2, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_quit[3] = {
    {"No", -1, 0, 0, 0x0, 0, 0, 0, 0},
    {"Yes", 37, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_quit = {19, 1.2f, "Quit Game?", -256, -1, -1, -1, optitems_quit, 96, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a2, -1, 64, 320, 220, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_difficulty[4] = {
    {"Easy", 28, 0, 0, 0x0, 0, 0, 0, 0},
    {"Medium", 29, 0, 0, 0x0, 0, 0, 0, 0},
    {"Hard", 30, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_difficulty = {10, 1.2f, "Difficulty", 128, -1, -1, -1, optitems_difficulty, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_multiplayer[4] = {
    {"Normal", 28, 0, 0, 0x0, 0, 0, 0, 0},
    {"Shots Stun Other Players", 29, 0, 0, 0x0, 0, 0, 0, 0},
    {"Shots Hurt Other Players", 30, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_multiplayer = {11, 1.2f, "Multiplayer Mode", 128, -1, -1, -1, optitems_multiplayer, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.667f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_compass[3] = {
    {"Hide", 32, 0, 0, 0x0, 0, 0, 0, 0},
    {"Show", 31, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_compass = {12, 1.2f, "Compass", 128, -1, -1, -1, optitems_compass, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, optstr_logo_burn1, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
char optstr_styles[4][16] = {"Default", "Arcade", "Robotron", "One Handed"};
OPTITEM optitems_controls[5] = {
    {"Style ", 33, 0, 0, 0x0, 0, 0, 0, 0},
    {"Rumble Feature ", 34, 0, 0, 0x0, 0, 0, 0, 0},
    {"Auto Aim ", 35, 0, 0, 0x0, 0, 0, 0, 0},
    {"Auto Attack ", 36, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_controls = {13, 1.2f, "Controls", 128, -1, -1, -1, optitems_controls, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a2, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_ctlstyle[2] = {
    {optstr_styles[0], 33, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_ctlstyle = {14, 1.2f, "Control Style", -256, 265, -1, -1, optitems_ctlstyle, 502, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -48, optstr_scroll_a2, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_rumble[3] = {
    {"Off", 26, 0, 0, 0x0, 0, 0, 0, 0},
    {"On", 28, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_rumble = {15, 1.2f, "Rumble Feature", 128, -1, -1, -1, optitems_rumble, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, optstr_logo_burn1, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_autoaim[3] = {
    {"On", 27, 0, 0, 0x0, 0, 0, 0, 0},
    {"Off", 26, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_autoaim = {16, 1.2f, "Auto Aim", 128, -1, -1, -1, optitems_autoaim, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, optstr_logo_burn1, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_autoattack[3] = {
    {"On", 27, 0, 0, 0x0, 0, 0, 0, 0},
    {"Off", 26, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_autoattack = {17, 1.2f, "Auto Attack", 128, -1, -1, -1, optitems_autoattack, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, optstr_logo_burn1, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_hint[5] = {
    {"General Hints", 39, 0, 0, 0x0, 0, 0, 0, 0},
    {"Guardians", 40, 0, 0, 0x0, 0, 0, 0, 0},
    {"Items of Legend", 41, 0, 0, 0x0, 0, 0, 0, 0},
    {"Runestones", 42, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU hintmenu_menu = {22, 1.2f, "How Can I Help You?", 128, -1, -1, -1, optitems_hint, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_empty[1] = {
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_empty = {23, 0.8f, "", 192, -1, -1, -1, optitems_empty, 113, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.667f, 0, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
s32 rune_idx_table[13] = {8, 9, 4, 1, 2, 3, 10, 7, 5, 6, 11, 12, 13};
f32 icon_pyrscale[3] = {1.0f, 1.0f, 1.0f}; /* Xbox OPTIONS.OBJ: icon_pyrscale sits between optplyr_scale and slider_dxl; GC keeps that .sdata run (options_level .. slider_dxr) in the same order minus this 12-byte array, which stays in .data */
CTLLABEL ctl_label_pos[16] = {{2, -125, 108}, {2, -142, 128}, {2, -155, 145}, {2, -155, 174}, {2, -152, 200}, {2, -136, 223}, {1, -26, 256}, {1, 30, 256}, {2, -72, 245}, {0, 72, 245}, {0, 127, 110}, {0, 140, 128}, {0, 136, 148}, {0, 156, 168}, {0, 136, 191}, {0, 160, 222}};
CTLBLIT ctl_blits[3] = {{"CONTROLER_1", 96, 104, -1, -1, 0}, {"CONTROLER_2", 352, 104, -1, -1, 0}, {"CONTROLER_3", 128, 232, -1, -1, 0}};
/* ---- .sdata ---- */
s32 OPTMENU_FADE = 40;
s32 OPTMENU_FADE_HOLD = 5;
s32 OPTMENU_FONT = 6;
s32 OPTMENU_MARGIN_X = 64;
s32 OPTMENU_MARGIN_Y = 64;
s32 OPTMENU_MARGIN_TITLE = 58;
s32 OPTMENU_MARGIN_PLAYER = 34;
f32 OPTMENU_SCROLLZ = 63900.0f;
s32 OPTMENU_ICON_TIME = 15;
s32 general_hint_index = -1;
s32 boss_hint_index = -1;
s32 legend_hint_index = -1;
s32 rune_hint_index = -1;
s32 options_level = -1;
s32 OPTMENU_FINISH_FRAMES = 30;
s32 optmenu_choice_twice = 1;
f32 optmenu_icon_z = 1.1f;
f32 msg_scale = 0.667f;
f32 optplyr_scale = 0.667f;
s32 slider_dxl = -52;
s32 slider_dxr = -24;
s32 OPTAUDIO_VOL_WIDTH = 264;
s32 OPTAUDIO_VOL_HEIGHT = 64;
s32 OPTCTL_FONT = -1;
f32 OPTCTL_SCALE = 1.0f;
s32 OPTCTL_DY = 2;

/* ---- .sbss (reverse definition order) ---- */
/* opt_force_player (0x80344AF8) is defined in player.c: do_players drives it. */
s32 opt_quit_request;
s32 opt_restart_request;
s32 hints_inited;
s32 title_choice;
s32 optmenu_abortall;
s32 OPTMENU_VOL_DY;
s32 sfx_sound_count;
s32 rune_hint_num;
s32 rune_hint_pass;
s32 legend_hint_num;
s32 legend_hint_pass;
s32 boss_hint_num;
s32 boss_hint_pass;
s32 general_hint_num;
s32 hint_submenu;
s32 OPTMSG_SHADOW;
s32 OPTMENU_SHADOW;
s32 control_style;
s32 screen_dy;
s32 screen_dx;
s32 vb_elapsed_menu;
s32 optmenu_nochoice;
s32 good_wiz_enabled;
s32 options_state;

/* ---- .bss ---- */
char tbuf[0x40];
OPTMENU *options_stack[16]; /* Xbox options_stack is 0x10 (4 menus, the depth start_optmenu allows); 16 keeps the 0x40 symbol that covers music_slider/sfx_slider */
PREFS optionsAudioAndPrefs30;

s32 HintMenu(s32 player) {
    if (player < 0) {
        hints_inited = 0;
        return 0;
    }
    if (options_state != 0) {
        return 0;
    }
    if (hints_inited == 0) {
        hints_inited = 1;
        next_general_hint(0);
    }
    next_boss_hint(0);
    next_legend_hint(0);
    next_rune_hint(0);
    optmenu_nochoice = 0;
    start_optmenu(&hintmenu_menu, player);
    return 1;
}


void TitleMenuEnd(void) {
    if (options_state != 0) {
        end_optmenu(-1, 1);
    }
    optmenu_abortall = 0;
}

s32 TitleMenu(s32 y) {
    s32 ret;

    titlemenu_menu.y = y;
    ret = 0;
    if (optmenu_abortall != 0 && options_state == 0) {
        return 2;
    }
    if (options_state == 2) {
        if (title_choice != 0) {
            title_choice = 0;
            ret = 1;
        }
    } else if (options_state != 0) {
        ret = 1;
    }
    return ret;
}


void TitleMenuInit(s32 player) {
    optmenu_nochoice = 0;
    start_optmenu(&titlemenu_menu, player);
}


void DeleteOptionBlits(void) {

}

BOOL OptionsDone(void) {
    if (FireScrollActive() != 0) {
        return FALSE;
    }
    if (options_state != 0) {
        return FALSE;
    }
    return TRUE;
}


static inline u32 PackColor(s32 *c) {
    return ((c[0] & 0xFF) << 16) | ((c[1] & 0xFF) << 8) | (c[2] & 0xFF);
}

static inline s32 ClampInt(s32 v, s32 lo, s32 hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static inline void LoadSprite(CTLBLIT *s) {
    s->win = MBOX_NewBlit(s->name, s->x, s->y);
    MBBlitSetSize(s->win, s->w, s->h);
}

s32 DoOptions(void) {
    s32 act;
    s32 player;
    s32 freed = 0;
    u8 *data = (u8 *)optitems_audio;
    OPTGLOBALS *g = &OPTG;
    s32 state;
    OPTITEM *entry;
    OPTMENU *menu;
    s32 *mode;
    void **p;
    s32 j;
    void **q;
    s32 i;

    if ((gControllerButtons & 8) != ((u32)(act = 0) | (u32)(act = 0))) {
        if ((pad_edges[0] & 0x02000000) || (pad_levels[0] & 0x01000000)) {
            vb_elapsed_menu = 2;
        } else {
            vb_elapsed_menu = 0;
        }
    } else {
        vb_elapsed_menu = gClockStepTicks;
    }
    state = ServeFireScroll();
    if (options_state == 0 && good_wiz_enabled == 0 && (s32)opt_force_player < 0 &&
        !(gGameMode == 0x4010 && level_intro_state != 0)) {
        for (i = 0; i < 4; i++) {
            if (((PLAYERREC *)gPlayers)[i].state == 1 && (PlayerControl[i].edges & 0x40000) && OptionsStart(i) != 0) {
                break;
            }
        }
    }
    if (pad_lost_mask != 0 && ((gGameMode != 0x4010 && gGameMode != 0x400C) || options_state != 0)) {
        ticks_for_firescroll();
    }
    if (options_state == 0) {
        return state;
    }
    if (options_state == 1) {
        return finish_optmenu(g->options_stack[0], 0);
    }
    if (options_level > 0 && g->options_stack[options_level - 1] != NULL) {
        finish_optmenu(g->options_stack[options_level - 1], 0);
    }
    if (options_level < 3 && g->options_stack[options_level + 1] != NULL) {
        finish_optmenu(g->options_stack[options_level + 1], 0);
    }
    menu = g->options_stack[options_level];
    player = menu->player;
    if (gInventoryPanelsShown != 0) {
        s32 res;

        draw_panels();
        res = do_optmenu(menu, 0);
        if (menu->icon_node != NULL) {
            MBTreeSetFlags((mbnode *)menu->icon_node, 2, 0);
        }
        if (menu->burn_blit != NULL) {
            MBBlitSetHide(menu->burn_blit, 1);
        }
        if (menu->title_blit != NULL) {
            MBBlitSetHide(menu->title_blit, 1);
        }
        if (res == -2 || res == -1 || res == 0xF) {
            draw_fullscreen_inventory();
        }
        return 1;
    }
    if (options_state != 2 || state == 0) {
        show_optmenu(menu);
        act = do_optmenu(menu, 1);
    }
    entry = &menu->items[menu->sel];
    AudioClampMusicVol(0.1f, -1.0f);
    switch (options_state) {
    case 2:
        if (gControllerButtons & 4) {
            act = 0xB;
        }
        switch (act) {
        case 1:
            title_choice = 1;
            break;
        case 0xC:
            AudioCursorSelect();
            start_optmenu((OPTMENU *)(data + 0x338), player);
            break;
        case 0xB:
            optmenu_abortall = 1;
            end_optmenu(-1, 0);
            break;
        case -1:
        case -2:
            start_optmenu(0, player);
            controls_remove_active_player(player);
            return 1;
        }
        break;
    case 3:
        switch (act) {
        case 0xC:
            start_optmenu((OPTMENU *)(data + 0x670), player);
            break;
        case 0xD:
            while (options_level >= 0) {
                end_optmenu(-1, 1);
            }
            init_player_select(1);
            if (player >= 0) {
                ((PLAYERREC *)gPlayers)[player].state = 2;
                ((PLAYERREC *)gPlayers)[player].unk3338 = 1;
            }
            break;
        case 0xE:
            while (options_level >= 0) {
                end_optmenu(-1, 1);
            }
            AudioCursorSelect();
            init_shop(1);
            break;
        case 0xF:
            AudioCursorSelect();
            while (options_level >= 0) {
                end_optmenu(-1, 1);
            }
            init_shop(2);
            break;
        case 0x25:
            start_optmenu((OPTMENU *)(data + 0xDFC), player);
            ((OPTMENU *)(data + 0xDFC))->sel = 0;
            break;
        }
        break;
    case 4:
        switch (act) {
        case 0xC:
            start_optmenu((OPTMENU *)(data + 0x918), player);
            break;
        case 0x26:
            start_optmenu((OPTMENU *)(data + 0xBC0), player);
            ((OPTMENU *)(data + 0xBC0))->sel = 0;
            break;
        }
        break;
    case 5:
    case 6:
    case 7:
        switch (act) {
        case 0x11:
            start_optmenu((OPTMENU *)(data + 0xCA8), player);
            g->music_slider.value = g->prefs.music_volume;
            g->sfx_slider.value = g->prefs.sfx_volume;
            start_audioslider(&g->music_slider);
            start_audioslider(&g->sfx_slider);
            sfx_sound_count = 0;
            break;
        case 0x10:
            start_optmenu((OPTMENU *)(data + 0xA6C), player);
            break;
        case 0x14:
            start_optmenu((OPTMENU *)(data + 0x1240), player);
            ((OPTMENU *)(data + 0x1240))->sel = g->prefs.compass;
            break;
        case 0x15:
            start_optmenu((OPTMENU *)(data + 0x141C), player);
            break;
        }
        break;
    case 9:
        switch (act) {
        case 0x12:
            start_optmenu((OPTMENU *)(data + 0xF74), player);
            ((OPTMENU *)(data + 0xF74))->sel = g->prefs.difficulty;
            break;
        case 0x13:
            start_optmenu((OPTMENU *)(data + 0x10EC), player);
            ((OPTMENU *)(data + 0x10EC))->sel = g->prefs.multiplayer;
            break;
        }
        break;
    case 19:
        switch (act) {
        case 0x25:
            opt_quit_request = 1;
            end_optmenu(-1, -1);
            break;
        }
        break;
    case 20:
        switch (act) {
        case 0x26:
            opt_restart_request = 1;
            end_optmenu(-1, -1);
            break;
        }
        break;
    case 8: {
        s32 dir = 0;

        AudioClampMusicVol(0.0f, 1.0f);
        do_audiomenu(menu);
        switch (act) {
        case 3:
        case 5:
            dir = -2;
        case 4:
        case 6:
            switch (entry->code) {
            case 0x18:
                g->sfx_slider.value += (dir + 1) * vb_elapsed_menu;
                g->sfx_slider.value = ClampInt(g->sfx_slider.value, 0, 0xFF);
                if (g->prefs.sfx_volume != g->sfx_slider.value) {
                    AudioSetVolSfx(g->sfx_slider.value);
                    g->prefs.sfx_volume = g->sfx_slider.value;
                } else if (sfx_sound_count > 0xF) {
                    AudioVolSfx(1);
                    sfx_sound_count = 0;
                }
                break;
            case 0x17:
                g->music_slider.value += (dir + 1) * vb_elapsed_menu;
                g->music_slider.value = ClampInt(g->music_slider.value, 0, 0xFF);
                AudioSetVolMusic(g->music_slider.value);
                AudioSetEvt1(0x80);
                g->prefs.music_volume = g->music_slider.value;
                break;
            case 0x19:
                if (act == 3 || act == 4) {
                    AudioCursorH();
                    mode = &g->prefs.mono_stereo;
                    entry->value ^= 1;
                    *mode = entry->value;
                    OSSetSoundMode(*mode == 1 ? 1 : 0);
                    AudioSetStereo(*mode);
                }
                break;
            }
            break;
        case -2:
        case -1:
            p = &g->music_slider.win[1];
            *p = MBRemoveBlit(*p);
            p = &g->music_slider.win[2];
            *p = MBRemoveBlit(*p);
            p = &g->music_slider.win[0];
            *p = MBRemoveBlit(*p);
            p = &g->music_slider.win[4];
            *p = MBRemoveBlit(*p);
            p = &g->music_slider.win[3];
            *p = MBRemoveBlit(*p);
            p = &g->sfx_slider.win[1];
            *p = MBRemoveBlit(*p);
            p = &g->sfx_slider.win[2];
            *p = MBRemoveBlit(*p);
            p = &g->sfx_slider.win[0];
            *p = MBRemoveBlit(*p);
            p = &g->sfx_slider.win[4];
            *p = MBRemoveBlit(*p);
            p = &g->sfx_slider.win[3];
            *p = MBRemoveBlit(*p);
            AudioPlayerStart(player);
            freed = 1;
            break;
        case 23:
        case 24:
        case 25:
            break;
        default:
            switch (entry->code) {
            case 0x18:
                if (sfx_sound_count > 0x3C) {
                    AudioVolSfx(0);
                    sfx_sound_count = 0;
                }
                break;
            }
            break;
        }
        break;
    }
    case 10: {
        s32 n = 0;

        for (; n < menu->num_items; n++) {
            if (n == g->prefs.difficulty) {
                menu->items[n].on = 1;
            } else {
                menu->items[n].on = 0;
            }
        }
        switch (act) {
        case 1:
            break;
        case 0x1C:
        case 0x1D:
        case 0x1E:
            g->prefs.difficulty = menu->sel;
            AudioPlayerStart(player);
            break;
        }
        break;
    }
    case 11: {
        s32 n = 0;

        for (; n < menu->num_items; n++) {
            if (n == g->prefs.multiplayer) {
                menu->items[n].on = 1;
            } else {
                menu->items[n].on = 0;
            }
        }
        switch (act) {
        case 1:
            break;
        case 0x1C:
        case 0x1D:
        case 0x1E:
            g->prefs.multiplayer = menu->sel;
            AudioPlayerStart(player);
            break;
        }
        break;
    }
    case 12: {
        s32 n = 0;

        for (; n < menu->num_items; n++) {
            if (n == g->prefs.compass) {
                menu->items[n].on = 1;
            } else {
                menu->items[n].on = 0;
            }
        }
        switch (act) {
        case 1:
            break;
        case 0x1F:
            g->prefs.compass = 1;
            AudioPlayerStart(player);
            break;
        case 0x20:
            g->prefs.compass = 0;
            AudioPlayerStart(player);
            break;
        }
        break;
    }
    case 18: {
        s32 dir = 0;

        do_screenmenu();
        switch (act) {
        case 2:
            screen_dx = 0;
            screen_dy = 0;
            pbScreenSetAdjust(screen_dx, screen_dy);
            break;
        case 3:
        case 5:
            dir = -2;
        case 4:
        case 6:
            screen_dx += (dir + 1) * 4;
            screen_dx = ClampInt(screen_dx, -0x80, 0x80);
            pbScreenSetAdjust(screen_dx, screen_dy);
            break;
        case 7:
        case 9:
            dir = -2;
        case 8:
        case 10:
            screen_dy += dir + 1;
            screen_dy = (screen_dy < -0x28) ? -0x28 : ((screen_dy > 0x28) ? 0x28 : screen_dy);
            pbScreenSetAdjust(screen_dx, screen_dy);
            break;
        case -2:
        case -1:
            pbScreenSetAdjust(g->prefs.screen_dx, g->prefs.screen_dy);
            break;
        }
        break;
    }
    case 13:
        switch (act) {
        case 0x21:
            control_style = PlayerControl[player].scheme;
            start_optmenu((OPTMENU *)(data + 0x154C), player);
            for (i = 0; i < 3; i++) {
                LoadSprite(&((CTLBLIT *)(data + 0x1DD8))[i]);
            }
            AudioPlayerStart(player);
            break;
        case 0x22:
            start_optmenu((OPTMENU *)(data + 0x16A0), player);
            break;
        case 0x23:
            start_optmenu((OPTMENU *)(data + 0x17F4), player);
            break;
        case 0x24:
            start_optmenu((OPTMENU *)(data + 0x1948), player);
            break;
        case -1:
            player_save_controls(player);
            break;
        }
        break;
    case 14: {
        s32 pl = player;
        s32 dir = 0;

        if (player >= 0) {
            menu->items->text = ((char (*)[16])(data + 0x1328))[control_style];
            do_controlsmenu(menu, pl);
        }
        switch (act) {
        case 3:
            dir = -2;
        case 4:
            switch (entry->code) {
            case 0x21:
                if (player >= 0) {
                    control_style += dir + 1;
                    if (control_style < 0) {
                        control_style += 3;
                    }
                    control_style %= 3;
                    AudioCursorH();
                }
                break;
            }
            break;
        case -1:
            act = 0;
            break;
        case -2:
        case 0x21:
            PlayerControl[player].scheme = control_style;
            for (j = 0; j < 3; j++) {
                q = &((CTLBLIT *)(data + 0x1DD8))[j].win;
                p = q;
                if (*p != NULL) {
                    *p = MBRemoveBlit(*p);
                }
            }
            AudioPlayerStart(player);
            start_optmenu(0, player);
            break;
        }
        break;
    }
    case 15: {
        s32 n = 0;

        for (; n < menu->num_items; n++) {
            if (n == PlayerControl[player].rumble) {
                menu->items[n].on = 1;
            } else {
                menu->items[n].on = 0;
            }
        }
        switch (act) {
        case 0x1B:
            break;
        case 0x1A:
        case 0x1C:
        case 0x1D:
        case 0x1E:
            PlayerControl[player].rumble = menu->sel;
            AudioPlayerStart(player);
            break;
        }
        break;
    }
    case 16: {
        s32 n = 0;

        for (; n < menu->num_items; n++) {
            if (n == !PlayerControl[player].autoaim) {
                menu->items[n].on = 1;
            } else {
                menu->items[n].on = 0;
            }
        }
        switch (act) {
        case 0x1A:
        case 0x1B:
            PlayerControl[player].autoaim = !menu->sel;
            AudioPlayerStart(player);
            break;
        }
        break;
    }
    case 17: {
        s32 n = 0;

        for (; n < menu->num_items; n++) {
            if (n == !PlayerControl[player].autoattack) {
                menu->items[n].on = 1;
            } else {
                menu->items[n].on = 0;
            }
        }
        switch (act) {
        case 0x1A:
        case 0x1B:
            PlayerControl[player].autoattack = !menu->sel;
            AudioPlayerStart(player);
            break;
        }
        break;
    }
    case 22:
        hint_submenu = act;
        switch (act) {
        case 0x27:
            next_general_hint(1);
            ((OPTMENU *)(data + 0x1BF0))->title = "A Hint for You";
            ScrollTextListMax(1, 3);
            start_optmenu((OPTMENU *)(data + 0x1BF0), player);
            break;
        case 0x28:
            next_boss_hint(1);
            ((OPTMENU *)(data + 0x1BF0))->title = GetScrollText(1, 0xC, boss_hint_index, NULL);
            ScrollTextListMax(1, 0);
            start_optmenu((OPTMENU *)(data + 0x1BF0), player);
            break;
        case 0x29:
            next_legend_hint(1);
            ((OPTMENU *)(data + 0x1BF0))->title = GetScrollText(1, 0x28, legend_hint_index, NULL);
            ScrollTextListMax(1, 2);
            start_optmenu((OPTMENU *)(data + 0x1BF0), player);
            break;
        case 0x2A:
            next_rune_hint(1);
            ((OPTMENU *)(data + 0x1BF0))->title =
                GetScrollText(1, 0x1B, ((s32 *)(data + 0x1CD8))[rune_hint_index] - 1, NULL);
            ScrollTextListMax(1, 1);
            start_optmenu((OPTMENU *)(data + 0x1BF0), player);
            break;
        case -2:
        case -1:
            SumnerHintsActivate(player);
            break;
        }
        break;
    case 23: {
        u32 color = PackColor(menu->rgb_off);
        s32 y;

        SetDrawStringScale(menu->scale);
        switch (hint_submenu) {
        case 0x27:
            DrawScrollListText(1, -0x100, -((OPTMENU *)(data + 0x1BF0))->y, 0, 6, color, 3, general_hint_index, general_hint_num);
            break;
        case 0x28: {
            s32 k;

            y = 0x70;
            for (k = 0; k < boss_hint_pass; k++) {
                DrawScrollListText(1, -0x100, y, 0, 6, color, 0, boss_hint_index, k);
                y = gDrawTextY + 0x10;
            }
            break;
        }
        case 0x29:
            y = 0x70;
            for (j = 0; j < legend_hint_pass; j++) {
                DrawScrollListText(1, -0x100, y, 0, 6, color, 2, legend_hint_index, j);
                y = gDrawTextY + 0x10;
            }
            break;
        case 0x2A: {
            s32 n = ((s32 *)(data + 0x1CD8))[rune_hint_index] - 1;

            y = 0x70;
            for (j = 0; j < rune_hint_pass; j++) {
                DrawScrollListText(1, -0x100, y, 0, 6, color, 1, n, j);
                y = gDrawTextY;
            }
            break;
        }
        }
        RestoreDrawStringScale();
        break;
    }
    }
    if (act == -2 || act == -1) {
        start_optmenu(0, player);
        if (!freed) {
            AudioMenuExit();
        }
    }
    return 1;
}


s32 OptionsStart(s32 player) {
    OPTITEM *e;
    s32 i;

    if (options_state != 0) {
        return options_state;
    }
    optmenu_nochoice = 0;
    switch (gGameMode) {
    case 0x8009:
        start_optmenu(&optmenu_options, player);
        break;
    case 0x4010:
        if (sLastWorldLevel == sWorldDataConst) {
            start_optmenu(&optmenu_tower, player);
        } else {
            start_optmenu(&optmenu_game, player);
            i = 0;
            while (1) {
                e = &optmenu_game.items[i];
                if (e->text == NULL) {
                    break;
                }
                switch (e->code) {
                case 0x26:
                    if (gCurWorldIdx == 0xC) {
                        e->value = -1;
                    } else {
                        e->value = 0;
                    }
                    break;
                }
                i++;
            }
        }
        AudioSelectReset();
        break;
    }
    if (options_state != 0) {
        AudioCursorSelect();
    }
    return options_state;
}


static inline void DrawSprite(s32 tex, s32 x, s32 y, s32 w, s32 h, f32 scale) {
    void *p = MBNewTempBlit(tex, x, y, w, h);
    if (p != NULL) {
        MBBlitSetZ(p, scale);
    }
}

void do_screenmenu(void) {
    char buf[64];
    s32 len = 0x10;
    s32 w = 2;
    f32 scale = 1.0f;
    s32 tex;

    tex = MBOX_FindTexture("AAAWHITE", 0);
    DrawSprite(tex, 1, 1, len, w, scale);
    DrawSprite(tex, 1, 1, w, len, scale);
    DrawSprite(tex, 0x1FF - len, 1, len, w, scale);
    DrawSprite(tex, 0x1FF - w, 1, w, len, scale);
    DrawSprite(tex, 1, 0x17F - w, len, w, scale);
    DrawSprite(tex, 1, 0x17F - len, w, len, scale);
    DrawSprite(tex, 0x1FF - len, 0x17F - w, len, w, scale);
    DrawSprite(tex, 0x1FF - w, 0x17F - len, w, len, scale);
    DrawSprite(tex, 0x100 - len, 0xC0 - w / 2, len * 2, w, scale);
    DrawSprite(tex, 0x100 - w / 2, 0xC0 - len, w, len * 2, scale);
    w = 0x20;
    DrawSprite(button_u_tex, 0x100 - w / 2, 0x90, w, w, scale);
    DrawSprite(button_l_tex, 0x100 - w - w / 2, 0xB0, w, w, scale);
    DrawSprite(button_r_tex, 0x120 - w / 2, 0xB0, w, w, scale);
    DrawSprite(button_d_tex, 0x100 - w / 2, 0xD0, w, w, scale);
}

#define CTL_RGB(d) ((u8)((s32 *)((d) + 0xE4))[2] | ((u8)((s32 *)((d) + 0xE4))[0] << 16 | (u8)((s32 *)((d) + 0xE4))[1] << 8))

void do_controlsmenu(OPTMENU *menu, s32 player) {
    u8 *d = (u8 *)optitems_audio;
    s32 j;
    s32 font;
    s32 str;
    s32 w;
    s32 i;
    s32 h;
    CTLBLIT *s;
    CTLLABEL *t;
    s32 x;
    s32 y;
    u32 color;

    if (player >= 0) {
        font = control_style;
        for (i = 0; i < 3; i++) {
            s = &((CTLBLIT *)(d + 0x1DD8))[i];
            MBBlitSetPos(s->win, s->x, s->y, -1.0f);
            MBBlitSetSize(s->win, s->w, s->h);
        }
        SetDrawStringScale(OPTCTL_SCALE);
        gLineSpacing = OPTCTL_DY;
        for (j = 0; j < 16; j++) {
            str = GetStringListMsg(3, font);
            w = StringTextWidth(str, j, OPTCTL_SCALE);
            h = StringTextHeight(str, j, -1, OPTCTL_SCALE);
            t = &((CTLLABEL *)(d + 0x1D18))[j];
            if (t->type == 1) {
                x = -(t->x + 0x100);
            } else if (t->type == 2) {
                x = -(t->x + 0x100 - w / 2);
            } else {
                y = w / 2;
                y = t->x + y;
                x = -(y + 0x100);
            }
            y = t->y - h / 2;
            color = CTL_RGB(d);
            DrawStringText(x, y, OPTCTL_FONT, color, str, j);
        }
        RestoreDrawStringScale();
        gLineSpacing = 0;
    }
}

static inline void place_volume_slider(VolumeBar *bar, OPTMENU *obj, OPTITEM *e, s32 t, s32 sel) {
    s32 x = t + OPTMENU_VOL_DY;
    position_audioslider(bar, obj->x, e->draw_y + x, OPTAUDIO_VOL_WIDTH, OPTAUDIO_VOL_HEIGHT, sel);
}

void do_audiomenu(OPTMENU *obj) {
    s32 t;
    u8 *base;
    s32 *p;
    s32 i;
    s32 sel;
    OPTITEM *e;
    s32 unused[2];

    base = (u8 *)tbuf;
    i = 0;
    t = FontHeight(OPTMENU_FONT, obj->scale);
    p = (s32 *)(base + 0x88);
    sfx_sound_count += vb_elapsed_menu;
    for (;;) {
        s32 off = i * sizeof(OPTITEM);
        e = (OPTITEM *)((u8 *)obj->items + off);
        if ((u32)e->text == 0) {
            break;
        }
        sel = (i == obj->sel) ? 0 : 1;
        switch (e->code) {
        case 23:
            place_volume_slider((VolumeBar *)(base + 0x50), obj, e, t, sel);
            break;
        case 24:
            place_volume_slider((VolumeBar *)(base + 0x68), obj, e, t, sel);
            break;
        case 25:
            e->on = *p + 1;
            e->value = *p;
            break;
        }
        i++;
    }
}


static const char sFontParch[] = "FONT32_PARCH";

void position_audioslider(VolumeBar *bar, s32 x, s32 y, s32 width, s32 unused, s32 fade) {
    s32 temp;
    s32 fillWidth;
    s32 alpha;
    s32 pos[2];

    temp = (width * bar->value) / 255;
    fillWidth = temp;
    if (temp < 1) {
        fillWidth = 1;
    }
    MBBlitSetHide(bar->win[0], 0);
    MBBlitSetHide(bar->win[4], 0);
    MBBlitSetHide(bar->win[1], 0);
    MBBlitSetHide(bar->win[2], 0);
    MBBlitSetHide(bar->win[3], 0);
    MBBlitSetPos(bar->win[0], x + slider_dxl, y, -1.0f);
    MBBlitSetPos(bar->win[4], x + width + slider_dxr, y, -1.0f);
    MBBlitSetPos(bar->win[1], x, y + 0xB, -1.0f);
    MBBlitSetSize(bar->win[1], width, 0x20);
    MBBlitSetPos(bar->win[2], x, y + 0xF, -1.0f);
    MBBlitSetSize(bar->win[2], fillWidth, 0x20);
    MBBlitSetPos(bar->win[3], x + fillWidth - 0x14, y + 2, -1.0f);
    alpha = fade * 100;
    MBBlitSetAlpha(bar->win[0], alpha);
    MBBlitSetAlpha(bar->win[4], alpha);
    MBBlitSetAlpha(bar->win[1], fade * 150);
    MBBlitSetAlpha(bar->win[2], fade * 160);
    MBBlitSetAlpha(bar->win[3], alpha);
}


void start_audioslider(VolumeBar *bar) {
    bar->win[1] = MBOX_NewBlit("empty_bar", 0, 0);
    bar->win[2] = MBOX_NewBlit("pink_bar", 0, 0);
    bar->win[0] = MBOX_NewBlit("marker_left", 0, 0);
    bar->win[4] = MBOX_NewBlit("marker_right", 0, 0);
    bar->win[3] = MBOX_NewBlit("slider", 0, 0);
    MBBlitSetHide(bar->win[0], 1);
    MBBlitSetHide(bar->win[4], 1);
    MBBlitSetHide(bar->win[1], 1);
    MBBlitSetHide(bar->win[2], 1);
    MBBlitSetHide(bar->win[3], 1);
}


s32 do_optmenu(OPTMENU *obj, s32 navigate) {
    u32 held;
    u32 pressed;
    s32 n;
    s32 start;

    if (gControllerButtons & 8) {
        if ((pad_edges[0] & 0x02000000) || (pad_levels[0] & 0x01000000)) {
            vb_elapsed_menu = 2;
        } else {
            vb_elapsed_menu = 0;
        }
    } else {
        vb_elapsed_menu = gClockStepTicks;
    }
    obj->time += vb_elapsed_menu;
    if (obj->player >= 0) {
        held = PlayerControl[obj->player].edges;
        pressed = PlayerControl[obj->player].levels;
    } else {
        held = all_edges;
        pressed = all_levels;
    }
    if (obj->num_items == 0) {
        for (n = 0; obj->items[n].text != 0; n++) {
        }
        obj->num_items = n;
    }
    while (obj->items[obj->sel].value < 0) {
        obj->sel++;
    }
    if (obj->sel >= obj->num_items) {
        obj->sel = 0;
    }
    if (obj->player >= 0 && !(active_player_mask & (1 << obj->player))) {
        optmenu_nochoice = 1;
    } else if (obj->state == 2) {
        if (held & 0x40000) {
            held |= 0x02000000;
        }
        optmenu_nochoice = 0;
    } else if (obj->title != 0) {
        if (held & 0x40000) {
            optmenu_nochoice = 1;
        }
    } else {
        optmenu_nochoice = 0;
    }
    if (optmenu_nochoice != 0) {
        return -2;
    }
    if (held & 0x02000000) {
        if (obj->items[obj->sel].value >= 0) {
            if (obj->flags & 0x400) {
                AudioCursorSelect();
            }
            return obj->items[obj->sel].code;
        }
        AudioBuzzer();
        return 0;
    }
    if (held & 0x08000000) {
        if (obj->flags & 0x800) {
            AudioMenuExit();
        }
        return -1;
    }
    if (held & 0x01000000) {
        return 2;
    }
    if (held & 0x10000003) {
        return 3;
    }
    if (held & 0x2000000C) {
        return 4;
    }
    if (navigate != 0 && obj->items[0].text != 0) {
        if (held & 0x800000C0) {
            start = obj->sel;
            do {
                obj->sel++;
                if (obj->sel >= obj->num_items) {
                    obj->sel = 0;
                }
            } while (obj->sel != start && obj->items[obj->sel].value < 0);
            AudioCursorV();
            return 1;
        }
        if (held & 0x40000030) {
            start = obj->sel;
            do {
                obj->sel--;
                if (obj->sel < 0) {
                    obj->sel = obj->num_items - 1;
                }
            } while (obj->sel != start && obj->items[obj->sel].value < 0);
            AudioCursorV();
            return 1;
        }
    } else {
        if (held & 0x40000030) {
            return 7;
        }
        if (held & 0x800000C0) {
            return 8;
        }
    }
    if (pressed & 0x10000003) {
        return 5;
    }
    if (pressed & 0x2000000C) {
        return 6;
    }
    if (pressed & 0x40000030) {
        return 9;
    }
    if (pressed & 0x800000C0) {
        return 10;
    }
    return 0;
}

#pragma push
typedef struct OPTCOLORS {
    u8 pad0[0xD8];
    s32 color[3];
} OPTCOLORS;

#define PACK_COLOR(c) ((((c)[0] & 0xFF) << 16) | (((c)[1] & 0xFF) << 8) | ((c)[2] & 0xFF))

static inline s32 PulseLerpR(s32 t, s32 range, s32 r) {
    s32 n = t * range - 1;
    return (r + n) / r;
}

static inline void SetTextZ(TextObj *obj, s32 z) {
    if (z != 0) {
        obj->z = (s16)z;
    }
}

static inline void DrawButtonText(s32 x, s32 y, u32 color, char *str, s32 z) {
    TextObj *obj;

    if (OPTMSG_SHADOW != 0) {
        DrawTextKeepScale(-(x + OPTMSG_SHADOW), y + OPTMSG_SHADOW, OPTMENU_FONT, 0, msg_scale, str);
    }
    obj = (TextObj *)DrawTextKeepScale(-x, y, OPTMENU_FONT, color, msg_scale, str);
    SetTextZ(obj, z);
}

/* needs opt_propagation off: without it show_optmenu's frame grows from 216 to 256 bytes, operands of several adds swap and the packed text colours trade registers (r25/r26) ; no pragma-free source found */
#pragma opt_propagation off
void show_optmenu(OPTMENU *menu) {
    PBGLOBAL *game = (PBGLOBAL *)((u8 *)pbg);
    OPTCOLORS *colors = (OPTCOLORS *)optitems_audio;
    s32 i = 0;
    s32 sel;
    s32 z = 0;
    s32 tex = 0;
    s32 arrow = 0;
    s32 fade = 0;
    s32 y;
    s32 saved;
    s32 lineH;
    s32 baseZ;

    if (menu->icon_node != NULL) {
        MBTreeClearFlags((mbnode *)menu->icon_node, 2, 0);
    }
    if (menu->burn_blit != NULL) {
        MBBlitSetHide(menu->burn_blit, 0);
    }
    if (menu->title_blit != NULL) {
        MBBlitSetHide(menu->title_blit, 0);
    }
    if (menu->flags & 0x40) {
        tex = MBOX_FindTexture((char *)sFontParch, 0);
    }
    if (menu->flags & 0x20) {
        if (menu->finish_timer != 0) {
            fade = menu->finish_timer * 0xFF / OPTMENU_FINISH_FRAMES;
        } else if (menu->time < OPTMENU_FINISH_FRAMES) {
            fade = (OPTMENU_FINISH_FRAMES - menu->time) * 0xFF / OPTMENU_FINISH_FRAMES;
        }
    } else if (menu->finish_timer != 0) {
        return;
    }
    baseZ = menu->font;
    if (baseZ != 0) {
        s32 step;

        if (menu->finish_timer != 0) {
            step = 6 - menu->finish_timer * 6 / OPTMENU_FINISH_FRAMES;
        } else {
            step = (menu->time - 10) / 2;
        }
        if (step < 0) {
            z = baseZ;
        } else if (step < 6) {
            z = baseZ + step;
        }
    }
    if (menu->title != NULL && menu->title_blit != NULL) {
        s32 tx = -(menu->bx + menu->bw / 2);
        s32 ty = menu->by + OPTMENU_MARGIN_TITLE;
        TextObj *obj;
        u32 c;

        if (OPTMENU_SHADOW != 0) {
            DrawTextKeepScale(tx + OPTMENU_SHADOW, ty + OPTMENU_SHADOW, OPTMENU_FONT, 0, menu->title_scale, menu->title);
        }
        c = PACK_COLOR(colors->color);
        obj = (TextObj *)DrawTextKeepScale(tx, ty, OPTMENU_FONT, c, menu->title_scale, menu->title);
        SetTextZ(obj, tex);
    }
    if (menu->flags & 0x200) {
        tex = 0;
    }
    saved = MBSetFontFlags(0);
    y = menu->y;
    lineH = FontHeight(OPTMENU_FONT, menu->scale);
    MBSetFont(OPTMENU_FONT);
    sel = menu->sel;
    while (1) {
        s32 alpha = fade;
        s32 flags = menu->flags;
        OPTITEM *entry = &menu->items[i];
        s32 entryZ;
        s32 entryTex;
        f32 scale;
        s32 selected;
        s32 col[3];
        s32 diff[3];
        s32 j;
        s32 x;
        s32 tm;
        char *str;
        TextObj *obj;

        if (entry->text == NULL) {
            break;
        }
        entryZ = z;
        scale = menu->scale;
        entryTex = tex;
        selected = 0;
        if (entry->value < 0 && fade < 0x80) {
            alpha = 0x80;
        }
        MBSetFontFlags(0);
        if (i == sel && entry->value >= 0) {
            s32 r = OPTMENU_FADE;
            s32 period = r * 2;
            s32 m = (tm = menu->time) % (OPTMENU_FADE_HOLD + period);
            s32 t = m;

            selected = 1;
            if (m > period) {
                t = 0;
            } else if (t > r) {
                t = period - t;
            }
            m == 2;
            if (optmenu_choice_twice != 0) {
                alpha += 0x7F - PulseLerpR(t, 0xFF, r) / 2;
                if (alpha > 0xFF) {
                    alpha = 0xFF;
                }
                if (glow_tex > 0) {
                    entryZ = glow_tex;
                }
                entryTex = 0;
                for (j = 0; j < 3; j++) {
                    col[j] = menu->rgb_hi[j];
                }
                MBSetFontFlags(0x4000);
            } else {
                for (j = 0; j < 3; j++) {
                    s32 from = menu->rgb_on[j];
                    s32 n;

                    diff[j] = menu->rgb_hi[j] - from;
                    n = t * diff[j] - 1;
                    col[j] = from + (r + n) / r;
                    col[j] = col[j] < 0 ? 0 : col[j] > 0xFF ? 0xFF : col[j];
                }
                entryTex = 0;
                scale *= menu->scale * (1.0 + glow_scale * ((f32)t / (f32)r));
            }
            flags &= ~0x200;
        } else if (-1 - i == sel && arrow == entry->value) {
            for (j = 0; j < 3; j++) {
                col[j] = menu->rgb_on[j];
            }
            entryTex = 0;
        } else {
            for (j = 0; j < 3; j++) {
                if (tex != 0 && z == 0) {
                    col[j] = 0xFF;
                } else {
                    col[j] = menu->rgb_off[j];
                }
            }
        }
        if ((entryTex == 0 || entryZ != 0) && (flags & 0x200)) {
            flags = entry->rgb;
        } else {
            flags = PACK_COLOR(col);
        }
        MBSetFontAlpha(alpha);
        MBSetFontColor(flags);
        MBSetFontScaleSpace(scale, scale);
        MBSetFontScale(menu->scale, menu->scale);
        if (arrow != 0 || (selected && entry->value > 0)) {
            x = menu->x + DrawNormalText(entry->text, OPTMENU_FONT, menu->scale);
            x += DrawNormalText(" ~ ", OPTMENU_FONT, menu->scale);
            str = entry->text2;
        } else {
            x = menu->x;
            str = entry->text;
        }
        obj = (void *)MBDrawText(x, y, str);
        if (entryZ != 0) {
            obj->z = (s16)entryZ;
        } else if (entryTex != 0) {
            obj->z = (s16)entryTex;
        }
        x += DrawNormalText(str, OPTMENU_FONT, menu->scale);
        if (entry->on > 0 && entry->on == arrow + 1) {
            obj = (void *)MBDrawText(x, y, " ~");
            x += DrawNormalText(" ~", OPTMENU_FONT, menu->scale);
            if (entryZ != 0) {
                obj->z = (s16)entryZ;
            } else if (entryTex != 0) {
                obj->z = (s16)entryTex;
            }
        }
        entry->draw_y = y;
        entry->draw_xend = x;
        MBSetFontAlpha(0);
        if (i == sel && optmenu_choice_twice != 0) {
            sel = -1 - sel;
        } else if (entry->text2 != NULL && arrow == 0) {
            arrow = 1;
        } else {
            if (obj != NULL) {
                y = lineH + entry->dy + y;
            }
            arrow = 0;
            i++;
        }
    }
    MBSetFontScaleSpace(1.0f, 1.0f);
    MBSetFontFlags(saved);
    if (menu->flags & 0x10) {
        s32 player = menu->player;

        if (player >= 0) {
            s32 px = player * 100 + 0x6A;
            s32 py = menu->by + OPTMENU_MARGIN_PLAYER;
            TextObj *obj;

            sprintf(tbuf, "Player %d", player + 1);
            obj = (TextObj *)DrawTextKeepScale(-px, py, OPTMENU_FONT, PackColor(colors->color), optplyr_scale, tbuf);
            SetTextZ(obj, tex);
        }
    }
    if (menu->icon_node != NULL) {
        f32 angle = (menu->sel & 1) ? 3.141592654 : 0.0;
        s32 mx = menu->x;
        s32 my;
        s32 oy;
        s32 dy;
        f32 gap1[4];
        f32 pos[3];
        f32 gap2[5];

        if (mx < 0) {
            mx = -(mx + menu->w / 2);
        }
        my = lineH / 2 + menu->items[menu->sel].draw_y;
        if (!menu->icon_t) {
            oy = menu->icon_y;
            if (my != oy) {
                menu->icon_t = 1;
                my = oy;
            }
        } else if (menu->icon_t < OPTMENU_ICON_TIME) {
            menu->icon_t += vb_elapsed_menu;
            dy = my - menu->icon_y;
            my = menu->icon_y + dy * menu->icon_t / OPTMENU_ICON_TIME;
            angle += 3.141592654 * menu->icon_t / OPTMENU_ICON_TIME;
        } else {
            menu->icon_y = my;
            menu->icon_t = 0;
        }
        pos[0] = mx + menu->icon_dx;
        pos[1] = my;
        pos[2] = optmenu_icon_z;
        MBScreenToWorld(menu->icon_node->pos, pos);
        menu->icon_node->scale[2] = menu->icon_node->scale[1] = menu->icon_node->scale[0] = menu->icon_scale;
        CopyMat3(game->cwin_p->icamera[0], (f32 *)menu->icon_node);
        {
            f32 a = angle;
            PitchMat3((f32 *)menu->icon_node, a);
        }
        AnimateATree((atree *)&menu->anim, 0, 0);
    }
    if (menu->burn_blit != NULL) {
        MBBlitSetTex(menu->burn_blit, (u32)menu->burn_frames, (menu->time >> 3) % 5);
    }
    if ((menu->flags & 0xF) && menu->finish_timer == 0) {
        s32 step;
        s32 bx;
        s32 k;
        s32 count = 0;
        char *label;
        s32 ix;
        s32 color;
        s32 by;
        s32 bh;
        s32 bw;
        OPTMENU *nv;
        s32 big;
        s32 fl;

        fl = menu->flags;
        for (k = 0; k < 4; k++) {
            if (fl & (1 << k)) {
                count++;
            }
        }
        color = count + 1;
        big = 0x200;
        step = big / color;
        bw = 32.0f * msg_scale;
        bh = 32.0f * msg_scale;
        nv = menu;
        by = nv->prompt_y;
        color = PACK_COLOR(colors->color);
        bx = 0;
        if (fl & 1) {
            bx += step;
            DrawButtonText(bx, by, color, "Back", tex);
            ix = bx - DrawNormalText("Back", OPTMENU_FONT, msg_scale) / 2 - bw - 4;
            MBNewTempBlit(button_tri_tex, ix, by, bw, bh);
        }
        if (menu->flags & 4) {
            bx += step;
            DrawButtonText(bx, by, color, "Change", tex);
            ix = bx - DrawNormalText("Change", OPTMENU_FONT, msg_scale) / 2 - bw - 4;
            MBNewTempBlit(button_l_tex, ix - bw, by, bw, bh);
            MBNewTempBlit(button_r_tex, ix, by, bw, bh);
        }
        if (menu->flags & 2) {
            label = (menu->flags & 0x102) == 0x102 ? "Accept" : "Select";
            bx += step;
            DrawButtonText(bx, by, color, label, tex);
            ix = bx - DrawNormalText(label, OPTMENU_FONT, msg_scale) / 2 - bw - 4;
            MBNewTempBlit(button_x_tex, ix, by, bw, bh);
        }
        if (menu->flags & 8) {
            label = "Center";
            bx += step;
            DrawButtonText(bx, by, color, label, tex);
            ix = bx - DrawNormalText(label, OPTMENU_FONT, msg_scale) / 2 - bw - 4;
            MBNewTempBlit(button_o_tex, ix, by, bw, bh);
        }
    }
}
#pragma pop

/* same as remove_optmenu */
inline void remove_optmenu_copy(OPTMENU *menu) {
    AtreeDelete((atree *)&menu->anim);
    if (menu->icon_node != NULL) {
        menu->icon_node = (void *)MBRemoveNode((mbnode *)menu->icon_node, 1);
    }
    if (menu->title_blit != NULL) {
        menu->title_blit = MBRemoveBlit(menu->title_blit);
    }
    if (menu->burn_blit != NULL) {
        menu->burn_blit = MBRemoveBlit(menu->burn_blit);
    }
    menu->active = 0;
    menu->finish_timer = 0;
}

void end_optmenu(s32 dir, s32 mode) {
    OPTMENU *obj;
    s32 release = 1;
    OPTMENU *top;
    s32 i;
    void *ret;

    if (options_level < 0 || options_stack[options_level] == NULL) {
        FatalError("end_optmenu called with bad options_level", 0x800000);
    }
    if (mode < 0) {
        for (i = 0; i < options_level; i++) {
            if (options_stack[i] != NULL) {
                remove_optmenu_copy(options_stack[i]);
            }
        }
        options_stack[0] = options_stack[options_level];
        options_level = 0;
    }
    obj = options_stack[options_level];
    AtreeDelete((atree *)&obj->anim);
    if (obj->icon_node != NULL) {
        obj->icon_node = (void *)MBRemoveNode((mbnode *)obj->icon_node, 1);
    }
    if (obj->burn_blit != NULL) {
        obj->burn_blit = MBRemoveBlit(obj->burn_blit);
    }
    if (mode <= 0 && (obj->flags & 0x20)) {
        obj->finish_timer = 1;
    } else {
        remove_optmenu_copy(obj);
    }
    if (dir < 0) {
        options_level--;
        top = options_stack[options_level];
        if (options_level >= 0) {
            options_state = top->state;
        } else {
            options_state = 1;
        }
        if (mode <= 0 && obj->title_blit != NULL &&
            (mode < 0 || options_level < 0 || top->blit_name == 0)) {
            ret = StartFireScroll(obj->blit_name, -1, obj->bx, obj->by, obj->bw, obj->bh, 0, 0.0f);
            MBBlitOrder(ret, obj->title_blit);
            release = 0;
        }
    }
    if (release && obj->title_blit != NULL) {
        obj->title_blit = MBRemoveBlit(obj->title_blit);
    }
}


static inline s32 reset_options_stack(void) {
    s32 i;
    if (options_state == 1) {
        options_state = 0;
        for (i = 0; i < 4; i++) {
            options_stack[i] = NULL;
        }
    }
    return 0;
}

s32 finish_optmenu(OPTMENU *obj, s32 force) {
    if (obj->active == 0 || obj->finish_timer == 0) {
        return reset_options_stack();
    }
    obj->finish_timer += vb_elapsed_menu;
    if (obj->finish_timer > OPTMENU_FINISH_FRAMES || force != 0) {
        AtreeDelete((atree *)&obj->anim);
        if (obj->icon_node != NULL) {
            obj->icon_node = (void *)MBRemoveNode((mbnode *)obj->icon_node, 1);
        }
        if (obj->title_blit != NULL) {
            obj->title_blit = MBRemoveBlit(obj->title_blit);
        }
        if (obj->burn_blit != NULL) {
            obj->burn_blit = MBRemoveBlit(obj->burn_blit);
        }
        obj->active = 0;
        obj->finish_timer = 0;
        {
            s32 ret = reset_options_stack();
            return ret;
        }
    }
    show_optmenu(obj);
    return 1;
}

void remove_optmenu(OPTMENU *menu) {
    AtreeDelete((atree *)&menu->anim);
    if (menu->icon_node != NULL) {
        menu->icon_node = (void *)MBRemoveNode((mbnode *)menu->icon_node, 1);
    }
    if (menu->title_blit != NULL) {
        menu->title_blit = MBRemoveBlit(menu->title_blit);
    }
    if (menu->burn_blit != NULL) {
        menu->burn_blit = MBRemoveBlit(menu->burn_blit);
    }
    menu->active = 0;
    menu->finish_timer = 0;
}


void end_all_optmenus(void) {
    while (options_level >= 0) {
        end_optmenu(-1, 1);
    }
}


void start_optmenu(OPTMENU *menu, s32 player) {
    ClearAllPlayerControls(2);
    if (menu != NULL) {
        if (options_level >= 0) {
            end_optmenu(1, 0);
        }
        options_level++;
    } else {
        end_optmenu(-1, 0);
        if (options_level >= 0) {
            menu = options_stack[options_level];
        } else {
            return;
        }
    }
    if (options_level >= 4) {
        FatalError("OPTONS_MAXLEVEL EXCEEDED MAX", 0x800000);
    }
    options_stack[options_level] = menu;
    options_state = menu->state;
    start_optmenu_nostack(menu, player);
    menu->active = options_level + 1;
}


static inline s32 optmenu_line_height(OPTMENU *obj) {
    return FontHeight(OPTMENU_FONT, obj->scale);
}

void start_optmenu_nostack(OPTMENU *obj, s32 id) {
    s32 total = 0;
    s32 i;
    s32 h;
    s32 w;
    s32 max;
    s32 n;

    if (id >= -1) {
        obj->player = id;
    }
    obj->font = (obj->flags & 0x80) ? MBOX_FindTexture("FONT32GAR0", 0) : 0;
    if (obj->num_items == 0) {
        for (n = 0; obj->items[n].text != 0; n++) {
        }
        obj->num_items = n;
    }
    if (obj->icon != 0) {
        obj->icon_node = (void *)MBNewNode(0, 0, 0);
        MBTreeSetFlags((mbnode *)obj->icon_node, 8, 0);
        obj->anim = (unsigned long *)AtreeInit(AtreeMatch((atreelist *)sPowerupsBuf, "ICON_ARROW", 0), (atree *)&obj->anim, 0, 0);
        if (obj->anim != NULL && *obj->anim != 0) {
            MBNodeSetParent((mbnode *)*obj->anim, (mbnode *)obj->icon_node);
        }
    } else {
        obj->icon_node = NULL;
    }
    if (obj->icon_node != NULL) {
        obj->icon_node->scale[0] = 1.0f;
        obj->icon_node->scale[1] = 1.0f;
        obj->icon_node->scale[2] = 1.0f;
    }
    obj->icon_y = 0;
    obj->icon_t = OPTMENU_ICON_TIME;
    obj->active = -1;
    obj->finish_timer = 0;
    obj->time = 0;
    if (obj->h <= 0) {
        h = optmenu_line_height(obj);
        for (i = 0; i < obj->num_items; i++) {
            total += obj->items[i].dy + h;
        }
        obj->h = total;
    }
    if (obj->w <= 0) {
        max = 0;
        MBSetFont(OPTMENU_FONT);
        MBSetFontScale(obj->scale, obj->scale);
        for (i = 0; i < obj->num_items; i++) {
            w = MBFontStringWidth(obj->items[i].text);
            if (w > max) {
                max = w;
            }
        }
        MBSetFontScale(1.0f, 1.0f);
        obj->w = max;
    }
    if (obj->y == -1) {
        obj->y = 0xC0 - obj->h / 2;
    } else if (obj->y < 0) {
        obj->y = -(obj->y + obj->h / 2);
    }
    if (obj->blit_name != 0) {
        if (obj->bw < 0) {
            obj->bw = obj->w + OPTMENU_MARGIN_X * 2;
        }
        if (obj->bh < 0) {
            obj->bh = obj->h + OPTMENU_MARGIN_Y * 2;
        }
        if (obj->bx < 0) {
            obj->bx = 0x100 - obj->bw / 2;
        }
        if (obj->by < 0) {
            obj->by = 0xC0 - obj->bh / 2;
        }
        obj->title_blit = MBOX_NewBlitSized(obj->blit_name, obj->bx, obj->by, obj->bw, obj->bh);
        MBBlitSetZ(obj->title_blit, OPTMENU_SCROLLZ);
    } else {
        obj->title_blit = 0;
    }
    if (obj->burn_name != 0) {
        obj->burn_blit = MBOX_NewBlitSized(obj->burn_name, obj->ux, obj->uy, obj->uw, obj->uh);
        obj->burn_frames = MBBlitGetTex(obj->burn_blit);
        MBBlitSetZ(obj->title_blit, OPTMENU_SCROLLZ - 1.0);
    } else {
        obj->burn_blit = 0;
    }
}

void next_rune_hint(s32 advance)
{
  s32 ret = 0;
  s32 i;
  s32 k;
  s32 id;
  s32 mask;
  PLAYERREC *base;
  PLAYERREC *p;
  if (advance == 0)
  {
    k = -1;
    rune_hint_index = k;
    rune_hint_num = 0;
    return;
  }
  k = rune_hint_index + 1;
  for (;;)
  {
    if (k >= 13)
    {
      k %= 13;
      rune_hint_num = 1;
    }
    for (i = k; i < 13; i++)
    {
      id = rune_idx_table[i] - 1;
      if ((rune_hint_num != 0) || (PlayerHasShard(-1, id) == 0))
      {
        break;
      }
    }

    if (i == 13)
    {
      if (rune_hint_num > 1)
      {
        rune_hint_num = 1;
        rune_hint_index = 0;
        break;
      }
      rune_hint_num++;
      k = 1;
    }
    else
    {
      rune_hint_index = i;
      break;
    }
  }

  id = rune_idx_table[rune_hint_index];
  base = ((PLAYERREC *)gPlayers);
  mask = (unsigned long long) (1 << (--id));
  for (i = 0; i < 4; i++)
  {
    p = &base[i];
    if ((ret == 0) && (p->save[p->character].rune[0] & mask))
    {
      ret = 1;
    }
    if (p->save[p->character].rune[1] & mask)
    {
      ret = 2;
    }
  }

  rune_hint_pass = ret + 1;
}

void next_legend_hint(s32 advance) {
    s32 result = 0;
    s32 i;
    s32 id;
    s32 next;
    s32 j;

    if (advance == 0) {
        legend_hint_index = 0;
        legend_hint_num = 0;
        return;
    }
    next = legend_hint_index + 1;
retry:
    if (next >= 10) {
        next %= 10;
        legend_hint_num = 1;
    }
    if (next == 0) {
        next = 1;
    }
    for (i = next; i < 10; i++) {
        id = crystal_order[i];
        if (WorldOpen(id) != 0 && (legend_hint_num != 0 || towerGetRuneNearStat(-1, id) == 0)) {
            break;
        }
    }
    if (i == 10) {
        if (legend_hint_num > 1) {
            legend_hint_num = 1;
            legend_hint_index = 1;
        } else {
            legend_hint_num++;
            next = 1;
            goto retry;
        }
    } else {
        legend_hint_index = i;
    }
    for (j = 0; j < 4; j++) {
        PLAYERREC *p = &((PLAYERREC *)gPlayers)[j];
        s32 mask = (long long)(1 << (id = crystal_order[legend_hint_index]));
        if (result == 0 && (p->save[p->character].legend[0] & mask)) {
            result = 1;
        }
        if (p->save[p->character].legend[1] & mask) {
            result = 2;
        }
    }
    legend_hint_pass = result + 1;
}

void next_boss_hint(s32 advance) {
    s32 result = 0;
    s32 i;
    s32 id;
    s32 next;
    s32 j;

    if (advance == 0) {
        boss_hint_index = 0;
        boss_hint_num = 0;
        return;
    }
    next = boss_hint_index + 1;
retry:
    if (next >= 11) {
        next %= 11;
        boss_hint_num = 1;
    }
    if (next == 0) {
        next = 1;
    }
    for (i = next; i < 11; i++) {
        id = crystal_order[i];
        if (WorldOpen(id) != 0 && (boss_hint_num != 0 || PlayerHasRune(-1, id) == 0)) {
            break;
        }
    }
    if (i == 11) {
        if (boss_hint_num > 1) {
            boss_hint_num = 1;
            boss_hint_index = 1;
        } else {
            boss_hint_num++;
            next = 1;
            goto retry;
        }
    } else {
        boss_hint_index = i;
    }
    for (j = 0; j < 4; j++) {
        PLAYERREC *p = &((PLAYERREC *)gPlayers)[j];
        s32 mask = (long long)(1 << (id = crystal_order[boss_hint_index]));
        if (result == 0 && (p->save[p->character].boss[0] & mask)) {
            result = 1;
        }
        if (p->save[p->character].boss[1] & mask) {
            result = 2;
        }
    }
    boss_hint_pass = result + 1;
}


void next_general_hint(s32 advance) {
    s32 count;

    if (advance == 0) {
        general_hint_index = -1;
        general_hint_num = -1;
        return;
    }
    for (;;) {
        if (general_hint_index < 0) {
            general_hint_index = 3;
        }
        while (general_hint_index > 0 && !towerAllPlayersMetLevelReq(general_hint_index - 1)) {
            general_hint_num = -1;
            general_hint_index--;
        }
        count = ScrollTextListNum(1, 3, general_hint_index, general_hint_num++);
        if (general_hint_num < count) {
            return;
        }
        general_hint_num = -1;
        general_hint_index--;
    }
}

void OptionsSetup(void) {
    AudioSetVolMusic(OPTG.prefs.music_volume);
    AudioSetVolSfx(OPTG.prefs.sfx_volume);
    AudioSetStereo(OPTG.prefs.mono_stereo);
    pbScreenSetAdjust(OPTG.prefs.screen_dx, OPTG.prefs.screen_dy);
}

void init_prefs(void) {
    OPTG.prefs.mono_stereo = 1;
    OPTG.prefs.sfx_volume = 0x80;
    OPTG.prefs.music_volume = 0x80;
    OPTG.prefs.screen_dx = 0;
    OPTG.prefs.screen_dy = 0;
    OPTG.prefs.difficulty = 1;
    OPTG.prefs.compass = 0;
    OPTG.prefs.multiplayer = 0;
}
