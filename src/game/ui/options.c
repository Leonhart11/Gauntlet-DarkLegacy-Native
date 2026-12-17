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
#include "game/audio/audio.h"
#include "game/sound/sounds.h"
#include "game/world/tower.h"
#include "game/world/gauntworld.h"
#include "game/world/items.h"
#include "game/game/clock.h"
#include "game/game/controls.h"
#include "game/game/player.h"
#include "game/shop/shop.h"
#include "game/ui/btext.h"
#include "game/ui/message.h"
#include "game/ui/select.h"
#include "game/game/gamemain.h"
#include "game/crt/vsprintf.h"
#include "game/pbwindow.h"

/* ------------------------------------------------------------------ */
/* menu structures                                                     */
/* ------------------------------------------------------------------ */

typedef struct OPTMENU_ENTRY {
    char *desc;  /* 0x00 item label (NULL terminates the array) */
    s32 arg;     /* 0x04 selection code returned by do_optmenu */
    s32 dy;      /* 0x08 extra line spacing */
    char *desc1; /* 0x0C second label part (drawn after " ~ ") */
    u32 color;   /* 0x10 per-item color (flags & 0x200) */
    s32 y;       /* 0x14 last drawn y */
    s32 xend;    /* 0x18 last drawn end x */
    s32 set;     /* 0x1C radio/checked state */
    s32 sel;     /* 0x20 item value; < 0 = disabled (greyed) */
} OPTMENU_ENTRY;         /* 0x24 */

/* scene node (the part of struct mbnode that the menu icon touches) */
typedef struct OPTNODE {
    u8 pad0[0x30];
    f32 pos[3];
    u8 pad3C[4];
    f32 scale[3];
} OPTNODE;

typedef struct OPTMENU {
    s32 mode;               /* 0x00 menu state id, copied to optmenu_active */
    f32 titlescale;         /* 0x04 */
    char *title;            /* 0x08 */
    s32 x;                  /* 0x0C */
    s32 y;                  /* 0x10 */
    s32 width;              /* 0x14 */
    s32 height;             /* 0x18 */
    OPTMENU_ENTRY *entries; /* 0x1C */
    s32 flags;              /* 0x20 1=Back 2=Select 4=Change 8=Center ... */
    s32 msgy;               /* 0x24 */
    s32 *rgb_off;           /* 0x28 */
    s32 *rgb_on;            /* 0x2C */
    s32 *rgb_hi;            /* 0x30 */
    f32 scale;              /* 0x34 */
    char *icondesc;         /* 0x38 */
    f32 iconscale;          /* 0x3C */
    s32 icondx;             /* 0x40 */
    char *blitdesc;         /* 0x44 */
    s32 blitx;              /* 0x48 */
    s32 blity;              /* 0x4C */
    s32 blitw;              /* 0x50 */
    s32 blith;              /* 0x54 */
    char *burndesc;         /* 0x58 */
    s32 burnx;              /* 0x5C */
    s32 burny;              /* 0x60 */
    s32 burnw;              /* 0x64 */
    s32 burnh;              /* 0x68 */
    s32 active;             /* 0x6C */
    s32 finish;             /* 0x70 */
    s32 choice;             /* 0x74 */
    s32 pidx;               /* 0x78 */
    s32 timer;              /* 0x7C */
    s32 texidx;             /* 0x80 */
    s32 nentries;           /* 0x84 */
    OPTNODE *icon;          /* 0x88 */
    u32 *icontree;          /* 0x8C Xbox struct atree icontree (0x48); first word is the node */
    u8 icontree_rest[0x44];
    s32 icony;              /* 0xD4 */
    s32 icont;              /* 0xD8 */
    void *blit;             /* 0xDC */
    void *burn;             /* 0xE0 */
    s32 burntex;            /* 0xE4 */
} OPTMENU;             /* 0xE8 */

/* Xbox struct AUDIO_SLIDER; win[] is left, bar_gray, bar_pink, marker, right */
typedef struct AUDIO_SLIDER {
    s32 vol;
    void *win[5];
} AUDIO_SLIDER;

/* View of .bss 0x80274E00..0x80274EA0: tbuf (0x40; the "Player %d" text
 * buffer), options_stack, music_slider, sfx_slider, then GamePrefs
 * (PREFS). Xbox OPTIONS.OBJ names and order: tbuf 0x40, options_stack 0x10,
 * music_slider 0x18 (Xbox spacing); sfx_slider follows music_slider in both. */
#define OPTG (*(OPTGLOBALS *)tbuf)

typedef struct OPTGLOBALS {
    char tbuf[0x40];
    OPTMENU *options_stack[4];
    AUDIO_SLIDER music_slider;
    AUDIO_SLIDER sfx_slider;
    PREFS prefs;       /* 0x80: GamePrefs */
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
    s32 motion_state;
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
void position_audioslider(AUDIO_SLIDER *, s32, s32, s32, s32, s32);
void start_audioslider(AUDIO_SLIDER *);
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

OPTMENU_ENTRY audio_options_entries[4] = {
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
char optmenu_icon[11] = "ICON_ARROW";
char optmenu_blit[9] = "SCROLL_A";
char optmenu_burn[11] = "LOGO_BURN1";
char optplain_blit[9] = "SCROLL_A";
char yes_no[2][8] = {"No", "Yes"};
OPTMENU_ENTRY title_menu_entries[3] = {
    {"Start", 11, 0, 0, 0x0, 0, 0, 0, 0},
    {"Options", 12, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU title_menu = {2, 1.2f, 0, -256, 304, -1, -1, title_menu_entries, 0, 0, titlemenu_rgb_off, titlemenu_rgb_on, titlemenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, 0, -1, -1, 0, 0, 0, -1, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY title_options_entries[5] = {
    {"Audio", 17, 0, 0, 0x0, 0, 0, 0, 0},
    {"Game Options", 16, 0, 0, 0x0, 0, 0, 0, 0},
    {"Compass", 20, 0, 0, 0x0, 0, 0, 0, 0},
    {"Controls", 21, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU title_options = {5, 1.2f, "Options", 128, -1, -1, -1, title_options_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, optmenu_burn, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY tower_menu_entries[6] = {
    {"Settings", 12, 0, 0, 0x0, 0, 0, 0, 0},
    {"Manage Character", 13, 0, 0, 0x0, 0, 0, 0, 0},
    {"Shop", 14, 0, 0, 0x0, 0, 0, 0, 0},
    {"Inventory", 15, 0, 0, 0x0, 0, 0, 0, 0},
    {"Quit Game", 37, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU tower_menu = {3, 1.2f, "Tower Menu", 128, -1, -1, -1, tower_menu_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, optmenu_burn, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY tower_options_entries[4] = {
    {"Audio", 17, 0, 0, 0x0, 0, 0, 0, 0},
    {"Compass", 20, 0, 0, 0x0, 0, 0, 0, 0},
    {"Controls", 21, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU tower_options = {6, 1.2f, "Settings", 128, -1, -1, -1, tower_options_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, optmenu_burn, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY game_menu_entries[3] = {
    {"Settings", 12, 0, 0, 0x0, 0, 0, 0, 0},
    {"Quit Level", 38, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU game_menu = {4, 1.2f, "Game Menu", 128, -1, -1, -1, game_menu_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, optmenu_burn, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY game_options_entries[3] = {
    {"Audio", 17, 0, 0, 0x0, 0, 0, 0, 0},
    {"Controls", 21, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU game_options = {7, 1.2f, "Settings", 128, -1, -1, -1, game_options_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, optmenu_burn, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY gameoption_entries[3] = {
    {"Difficulty", 18, 0, 0, 0x0, 0, 0, 0, 0},
    {"Multiplayer Mode", 19, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU gameoption_options = {9, 1.2f, "Game Options", 128, -1, -1, -1, gameoption_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY quitlevel_entries[3] = {
    {"No", -1, 0, 0, 0x0, 0, 0, 0, 0},
    {"Yes", 38, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU quitlevel_question = {20, 1.2f, "Abort Level?", -256, -1, -1, -1, quitlevel_entries, 96, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optplain_blit, -1, 64, 320, 220, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU audio_options = {8, 1.2f, "Audio", 128, 108, -1, -1, audio_options_entries, 245, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.8f, optmenu_icon, 0.05f, -16, optplain_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY quitgame_entries[3] = {
    {"No", -1, 0, 0, 0x0, 0, 0, 0, 0},
    {"Yes", 37, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU quitgame_question = {19, 1.2f, "Quit Game?", -256, -1, -1, -1, quitgame_entries, 96, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optplain_blit, -1, 64, 320, 220, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY difficulty_options_entries[4] = {
    {"Easy", 28, 0, 0, 0x0, 0, 0, 0, 0},
    {"Medium", 29, 0, 0, 0x0, 0, 0, 0, 0},
    {"Hard", 30, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU difficulty_options = {10, 1.2f, "Difficulty", 128, -1, -1, -1, difficulty_options_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY multiplayer_options_entries[4] = {
    {"Normal", 28, 0, 0, 0x0, 0, 0, 0, 0},
    {"Shots Stun Other Players", 29, 0, 0, 0x0, 0, 0, 0, 0},
    {"Shots Hurt Other Players", 30, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU multiplayer_options = {11, 1.2f, "Multiplayer Mode", 128, -1, -1, -1, multiplayer_options_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.667f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY compass_options_entries[3] = {
    {"Hide", 32, 0, 0, 0x0, 0, 0, 0, 0},
    {"Show", 31, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU compass_options = {12, 1.2f, "Compass", 128, -1, -1, -1, compass_options_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, optmenu_burn, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
char opt_controls_desc[4][16] = {"Default", "Arcade", "Robotron", "One Handed"};
OPTMENU_ENTRY controls_options_entries[5] = {
    {"Style ", 33, 0, 0, 0x0, 0, 0, 0, 0},
    {"Rumble Feature ", 34, 0, 0, 0x0, 0, 0, 0, 0},
    {"Auto Aim ", 35, 0, 0, 0x0, 0, 0, 0, 0},
    {"Auto Attack ", 36, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU controls_options = {13, 1.2f, "Controls", 128, -1, -1, -1, controls_options_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optplain_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY controlstyle_options_entries[2] = {
    {opt_controls_desc[0], 33, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU controlstyle_options = {14, 1.2f, "Control Style", -256, 265, -1, -1, controlstyle_options_entries, 502, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -48, optplain_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY control_rumble_entries[3] = {
    {"Off", 26, 0, 0, 0x0, 0, 0, 0, 0},
    {"On", 28, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU control_rumble_options = {15, 1.2f, "Rumble Feature", 128, -1, -1, -1, control_rumble_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, optmenu_burn, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY control_autoaim_entries[3] = {
    {"On", 27, 0, 0, 0x0, 0, 0, 0, 0},
    {"Off", 26, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU control_autoaim_options = {16, 1.2f, "Auto Aim", 128, -1, -1, -1, control_autoaim_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, optmenu_burn, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY control_autoattack_entries[3] = {
    {"On", 27, 0, 0, 0x0, 0, 0, 0, 0},
    {"Off", 26, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU control_autoattack_options = {17, 1.2f, "Auto Attack", 128, -1, -1, -1, control_autoattack_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, optmenu_burn, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY hint_menu_entries[5] = {
    {"General Hints", 39, 0, 0, 0x0, 0, 0, 0, 0},
    {"Guardians", 40, 0, 0, 0x0, 0, 0, 0, 0},
    {"Items of Legend", 41, 0, 0, 0x0, 0, 0, 0, 0},
    {"Runestones", 42, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU hint_menu = {22, 1.2f, "How Can I Help You?", 128, -1, -1, -1, hint_menu_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY hint_general_entries[1] = {
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU hint_general_menu = {23, 0.8f, "", 192, -1, -1, -1, hint_general_entries, 113, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.667f, 0, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
s32 rune_idx_table[13] = {8, 9, 4, 1, 2, 3, 10, 7, 5, 6, 11, 12, 13};
f32 icon_pyrscale[3] = {1.0f, 1.0f, 1.0f}; /* Xbox OPTIONS.OBJ: icon_pyrscale sits between optplyr_scale and slider_dxl; GC keeps that .sdata run (options_level .. slider_dxr) in the same order minus this 12-byte array, which stays in .data */
CTLLABEL ctl_label_pos[16] = {{2, -125, 108}, {2, -142, 128}, {2, -155, 145}, {2, -155, 174}, {2, -152, 200}, {2, -136, 223}, {1, -26, 256}, {1, 30, 256}, {2, -72, 245}, {0, 72, 245}, {0, 127, 110}, {0, 140, 128}, {0, 136, 148}, {0, 156, 168}, {0, 136, 191}, {0, 160, 222}};
CTLBLIT opt_ctlblit[3] = {{"CONTROLER_1", 96, 104, -1, -1, 0}, {"CONTROLER_2", 352, 104, -1, -1, 0}, {"CONTROLER_3", 128, 232, -1, -1, 0}};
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
/* WelcomeFlag (0x80344AF8) is defined in player.c: do_players drives it. */
s32 quit_game;
s32 quit_level;
s32 hints_inited;
s32 titlemenu_changed;
s32 titlemenu_startgame;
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
s32 optmenu_abortall;
s32 optmenu_disable;
s32 optmenu_active;

/* ---- .bss ---- */
char tbuf[0x40];
OPTMENU *options_stack[16]; /* Xbox options_stack is 0x10 (4 menus, the depth start_optmenu allows); 16 keeps the 0x40 symbol that covers music_slider/sfx_slider */
PREFS GamePrefs;

s32 HintMenu(s32 pidx) {
    if (pidx < 0) {
        hints_inited = 0;
        return 0;
    }
    if (optmenu_active != 0) {
        return 0;
    }
    if (hints_inited == 0) {
        hints_inited = 1;
        next_general_hint(0);
    }
    next_boss_hint(0);
    next_legend_hint(0);
    next_rune_hint(0);
    optmenu_abortall = 0;
    start_optmenu(&hint_menu, pidx);
    return 1;
}


void TitleMenuEnd(void) {
    if (optmenu_active != 0) {
        end_optmenu(-1, 1);
    }
    titlemenu_startgame = 0;
}

s32 TitleMenu(s32 y) {
    s32 ret;

    title_menu.y = y;
    ret = 0;
    if (titlemenu_startgame != 0 && optmenu_active == 0) {
        return 2;
    }
    if (optmenu_active == 2) {
        if (titlemenu_changed != 0) {
            titlemenu_changed = 0;
            ret = 1;
        }
    } else if (optmenu_active != 0) {
        ret = 1;
    }
    return ret;
}


void TitleMenuInit(s32 pidx) {
    optmenu_abortall = 0;
    start_optmenu(&title_menu, pidx);
}


void DeleteOptionBlits(void) {

}

BOOL OptionsDone(void) {
    if (FireScrollActive() != 0) {
        return FALSE;
    }
    if (optmenu_active != 0) {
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

/* Xbox OPTIONS.OBJ update_options_time(): sets vb_elapsed_menu (under
 * AuxLevels bit 8: 2 while pad 0 holds 0x01000000 or presses 0x02000000,
 * else 0; otherwise vb_elapsed_ctl). */
static inline void update_options_time(void) {
    if (AuxLevels & 8) {
        if ((JoyEdges[0] & 0x02000000) || (JoyLevels[0] & 0x01000000)) {
            vb_elapsed_menu = 2;
        } else {
            vb_elapsed_menu = 0;
        }
    } else {
        vb_elapsed_menu = vb_elapsed_ctl;
    }
}

/* Xbox OPTIONS.OBJ hide_optmenu(menu): hides the menu's icon, burn and
 * scroll blits. */
static inline void hide_optmenu(OPTMENU *menu) {
    if (menu->icon != NULL) {
        MBTreeSetFlags((mbnode *)menu->icon, 2, 0);
    }
    if (menu->burn != NULL) {
        MBBlitSetHide(menu->burn, 1);
    }
    if (menu->blit != NULL) {
        MBBlitSetHide(menu->blit, 1);
    }
}

/* Xbox OPTIONS.OBJ end_audioslider(slider): removes the blits
 * start_audioslider created, in creation order. */
static inline void end_audioslider(AUDIO_SLIDER *slider) {
    void **p;

    p = &slider->win[1];
    *p = MBRemoveBlit(*p);
    p = &slider->win[2];
    *p = MBRemoveBlit(*p);
    p = &slider->win[0];
    *p = MBRemoveBlit(*p);
    p = &slider->win[4];
    *p = MBRemoveBlit(*p);
    p = &slider->win[3];
    *p = MBRemoveBlit(*p);
}

s32 DoOptions(void) {
    s32 act;
    s32 pidx;
    s32 freed = 0;
    u8 *data = (u8 *)audio_options_entries;
    OPTGLOBALS *g = &OPTG;
    s32 state;
    OPTMENU_ENTRY *entry;
    OPTMENU *menu;
    s32 *mode;
    void **p;
    s32 j;
    void **q;
    s32 i;

    /* update_options_time() written out: with the call (act = 0 before or
     * after it) the code changes. */
    if ((AuxLevels & 8) != ((u32)(act = 0) | (u32)(act = 0))) {
        if ((JoyEdges[0] & 0x02000000) || (JoyLevels[0] & 0x01000000)) {
            vb_elapsed_menu = 2;
        } else {
            vb_elapsed_menu = 0;
        }
    } else {
        vb_elapsed_menu = vb_elapsed_ctl;
    }
    state = ServeFireScroll();
    if (optmenu_active == 0 && optmenu_disable == 0 && (s32)WelcomeFlag < 0 &&
        !(game_mode == 0x4010 && start_of_stage != 0)) {
        for (i = 0; i < 4; i++) {
            if (((PLAYERREC *)gPlayers)[i].state == 1 && (PlayerControl[i].edges & 0x40000) && OptionsStart(i) != 0) {
                break;
            }
        }
    }
    if (controller_lost != 0 && ((game_mode != 0x4010 && game_mode != 0x400C) || optmenu_active != 0)) {
        ticks_for_firescroll();
    }
    if (optmenu_active == 0) {
        return state;
    }
    if (optmenu_active == 1) {
        return finish_optmenu(g->options_stack[0], 0);
    }
    if (options_level > 0 && g->options_stack[options_level - 1] != NULL) {
        finish_optmenu(g->options_stack[options_level - 1], 0);
    }
    if (options_level < 3 && g->options_stack[options_level + 1] != NULL) {
        finish_optmenu(g->options_stack[options_level + 1], 0);
    }
    menu = g->options_stack[options_level];
    pidx = menu->pidx;
    if (full_screen_inventory_up != 0) {
        s32 res;

        draw_fullscreen_inventory();
        res = do_optmenu(menu, 0);
        hide_optmenu(menu);
        if (res == -2 || res == -1 || res == 0xF) {
            end_fullscreen_inventory();
        }
        return 1;
    }
    if (optmenu_active != 2 || state == 0) {
        show_optmenu(menu);
        act = do_optmenu(menu, 1);
    }
    entry = &menu->entries[menu->choice];
    LowerBGMusic(0.1f, -1.0f);
    switch (optmenu_active) {
    case 2:
        if (AuxLevels & 4) {
            act = 0xB;
        }
        switch (act) {
        case 1:
            titlemenu_changed = 1;
            break;
        case 0xC:
            AudioCursorSelect();
            start_optmenu((OPTMENU *)(data + 0x338), pidx);
            break;
        case 0xB:
            titlemenu_startgame = 1;
            end_optmenu(-1, 0);
            break;
        case -1:
        case -2:
            start_optmenu(0, pidx);
            controls_remove_active_player(pidx);
            return 1;
        }
        break;
    case 3:
        switch (act) {
        case 0xC:
            start_optmenu((OPTMENU *)(data + 0x670), pidx);
            break;
        case 0xD:
            while (options_level >= 0) {
                end_optmenu(-1, 1);
            }
            init_player_select(1);
            if (pidx >= 0) {
                ((PLAYERREC *)gPlayers)[pidx].state = 2;
                ((PLAYERREC *)gPlayers)[pidx].motion_state = 1;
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
            start_optmenu((OPTMENU *)(data + 0xDFC), pidx);
            ((OPTMENU *)(data + 0xDFC))->choice = 0;
            break;
        }
        break;
    case 4:
        switch (act) {
        case 0xC:
            start_optmenu((OPTMENU *)(data + 0x918), pidx);
            break;
        case 0x26:
            start_optmenu((OPTMENU *)(data + 0xBC0), pidx);
            ((OPTMENU *)(data + 0xBC0))->choice = 0;
            break;
        }
        break;
    case 5:
    case 6:
    case 7:
        switch (act) {
        case 0x11:
            start_optmenu((OPTMENU *)(data + 0xCA8), pidx);
            g->music_slider.vol = g->prefs.music_volume;
            g->sfx_slider.vol = g->prefs.sfx_volume;
            start_audioslider(&g->music_slider);
            start_audioslider(&g->sfx_slider);
            sfx_sound_count = 0;
            break;
        case 0x10:
            start_optmenu((OPTMENU *)(data + 0xA6C), pidx);
            break;
        case 0x14:
            start_optmenu((OPTMENU *)(data + 0x1240), pidx);
            ((OPTMENU *)(data + 0x1240))->choice = g->prefs.compass;
            break;
        case 0x15:
            start_optmenu((OPTMENU *)(data + 0x141C), pidx);
            break;
        }
        break;
    case 9:
        switch (act) {
        case 0x12:
            start_optmenu((OPTMENU *)(data + 0xF74), pidx);
            ((OPTMENU *)(data + 0xF74))->choice = g->prefs.difficulty;
            break;
        case 0x13:
            start_optmenu((OPTMENU *)(data + 0x10EC), pidx);
            ((OPTMENU *)(data + 0x10EC))->choice = g->prefs.multiplayer;
            break;
        }
        break;
    case 19:
        switch (act) {
        case 0x25:
            quit_game = 1;
            end_optmenu(-1, -1);
            break;
        }
        break;
    case 20:
        switch (act) {
        case 0x26:
            quit_level = 1;
            end_optmenu(-1, -1);
            break;
        }
        break;
    case 8: {
        s32 dir = 0;

        LowerBGMusic(0.0f, 1.0f);
        do_audiomenu(menu);
        switch (act) {
        case 3:
        case 5:
            dir = -2;
        case 4:
        case 6:
            switch (entry->arg) {
            case 0x18:
                g->sfx_slider.vol += (dir + 1) * vb_elapsed_menu;
                g->sfx_slider.vol = ClampInt(g->sfx_slider.vol, 0, 0xFF);
                if (g->prefs.sfx_volume != g->sfx_slider.vol) {
                    AudioSetVolSfx(g->sfx_slider.vol);
                    g->prefs.sfx_volume = g->sfx_slider.vol;
                } else if (sfx_sound_count > 0xF) {
                    AudioVolSfx(1);
                    sfx_sound_count = 0;
                }
                break;
            case 0x17:
                g->music_slider.vol += (dir + 1) * vb_elapsed_menu;
                g->music_slider.vol = ClampInt(g->music_slider.vol, 0, 0xFF);
                AudioSetVolMusic(g->music_slider.vol);
                AudioTuneUpdateVol(0x80);
                g->prefs.music_volume = g->music_slider.vol;
                break;
            case 0x19:
                if (act == 3 || act == 4) {
                    AudioCursorH();
                    mode = &g->prefs.mono_stereo;
                    entry->sel ^= 1;
                    *mode = entry->sel;
                    OSSetSoundMode(*mode == 1 ? 1 : 0);
                    AudioSetStereo(*mode);
                }
                break;
            }
            break;
        case -2:
        case -1:
            end_audioslider(&g->music_slider);
            end_audioslider(&g->sfx_slider);
            AudioPlayerStart(pidx);
            freed = 1;
            break;
        case 23:
        case 24:
        case 25:
            break;
        default:
            switch (entry->arg) {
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

        for (; n < menu->nentries; n++) {
            if (n == g->prefs.difficulty) {
                menu->entries[n].set = 1;
            } else {
                menu->entries[n].set = 0;
            }
        }
        switch (act) {
        case 1:
            break;
        case 0x1C:
        case 0x1D:
        case 0x1E:
            g->prefs.difficulty = menu->choice;
            AudioPlayerStart(pidx);
            break;
        }
        break;
    }
    case 11: {
        s32 n = 0;

        for (; n < menu->nentries; n++) {
            if (n == g->prefs.multiplayer) {
                menu->entries[n].set = 1;
            } else {
                menu->entries[n].set = 0;
            }
        }
        switch (act) {
        case 1:
            break;
        case 0x1C:
        case 0x1D:
        case 0x1E:
            g->prefs.multiplayer = menu->choice;
            AudioPlayerStart(pidx);
            break;
        }
        break;
    }
    case 12: {
        s32 n = 0;

        for (; n < menu->nentries; n++) {
            if (n == g->prefs.compass) {
                menu->entries[n].set = 1;
            } else {
                menu->entries[n].set = 0;
            }
        }
        switch (act) {
        case 1:
            break;
        case 0x1F:
            g->prefs.compass = 1;
            AudioPlayerStart(pidx);
            break;
        case 0x20:
            g->prefs.compass = 0;
            AudioPlayerStart(pidx);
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
            control_style = PlayerControl[pidx].scheme;
            start_optmenu((OPTMENU *)(data + 0x154C), pidx);
            for (i = 0; i < 3; i++) {
                LoadSprite(&((CTLBLIT *)(data + 0x1DD8))[i]);
            }
            AudioPlayerStart(pidx);
            break;
        case 0x22:
            start_optmenu((OPTMENU *)(data + 0x16A0), pidx);
            break;
        case 0x23:
            start_optmenu((OPTMENU *)(data + 0x17F4), pidx);
            break;
        case 0x24:
            start_optmenu((OPTMENU *)(data + 0x1948), pidx);
            break;
        case -1:
            player_save_controls(pidx);
            break;
        }
        break;
    case 14: {
        s32 pl = pidx;
        s32 dir = 0;

        if (pidx >= 0) {
            menu->entries->desc = ((char (*)[16])(data + 0x1328))[control_style];
            do_controlsmenu(menu, pl);
        }
        switch (act) {
        case 3:
            dir = -2;
        case 4:
            switch (entry->arg) {
            case 0x21:
                if (pidx >= 0) {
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
            PlayerControl[pidx].scheme = control_style;
            for (j = 0; j < 3; j++) {
                q = &((CTLBLIT *)(data + 0x1DD8))[j].win;
                p = q;
                if (*p != NULL) {
                    *p = MBRemoveBlit(*p);
                }
            }
            AudioPlayerStart(pidx);
            start_optmenu(0, pidx);
            break;
        }
        break;
    }
    case 15: {
        s32 n = 0;

        for (; n < menu->nentries; n++) {
            if (n == PlayerControl[pidx].rumble) {
                menu->entries[n].set = 1;
            } else {
                menu->entries[n].set = 0;
            }
        }
        switch (act) {
        case 0x1B:
            break;
        case 0x1A:
        case 0x1C:
        case 0x1D:
        case 0x1E:
            PlayerControl[pidx].rumble = menu->choice;
            AudioPlayerStart(pidx);
            break;
        }
        break;
    }
    case 16: {
        s32 n = 0;

        for (; n < menu->nentries; n++) {
            if (n == !PlayerControl[pidx].autoaim) {
                menu->entries[n].set = 1;
            } else {
                menu->entries[n].set = 0;
            }
        }
        switch (act) {
        case 0x1A:
        case 0x1B:
            PlayerControl[pidx].autoaim = !menu->choice;
            AudioPlayerStart(pidx);
            break;
        }
        break;
    }
    case 17: {
        s32 n = 0;

        for (; n < menu->nentries; n++) {
            if (n == !PlayerControl[pidx].autoattack) {
                menu->entries[n].set = 1;
            } else {
                menu->entries[n].set = 0;
            }
        }
        switch (act) {
        case 0x1A:
        case 0x1B:
            PlayerControl[pidx].autoattack = !menu->choice;
            AudioPlayerStart(pidx);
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
            start_optmenu((OPTMENU *)(data + 0x1BF0), pidx);
            break;
        case 0x28:
            next_boss_hint(1);
            ((OPTMENU *)(data + 0x1BF0))->title = GetScrollText(1, 0xC, boss_hint_index, NULL);
            ScrollTextListMax(1, 0);
            start_optmenu((OPTMENU *)(data + 0x1BF0), pidx);
            break;
        case 0x29:
            next_legend_hint(1);
            ((OPTMENU *)(data + 0x1BF0))->title = GetScrollText(1, 0x28, legend_hint_index, NULL);
            ScrollTextListMax(1, 2);
            start_optmenu((OPTMENU *)(data + 0x1BF0), pidx);
            break;
        case 0x2A:
            next_rune_hint(1);
            ((OPTMENU *)(data + 0x1BF0))->title =
                GetScrollText(1, 0x1B, ((s32 *)(data + 0x1CD8))[rune_hint_index] - 1, NULL);
            ScrollTextListMax(1, 1);
            start_optmenu((OPTMENU *)(data + 0x1BF0), pidx);
            break;
        case -2:
        case -1:
            SumnerHintsDeActivate(pidx);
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
                y = stringtext_y + 0x10;
            }
            break;
        }
        case 0x29:
            y = 0x70;
            for (j = 0; j < legend_hint_pass; j++) {
                DrawScrollListText(1, -0x100, y, 0, 6, color, 2, legend_hint_index, j);
                y = stringtext_y + 0x10;
            }
            break;
        case 0x2A: {
            s32 n = ((s32 *)(data + 0x1CD8))[rune_hint_index] - 1;

            y = 0x70;
            for (j = 0; j < rune_hint_pass; j++) {
                DrawScrollListText(1, -0x100, y, 0, 6, color, 1, n, j);
                y = stringtext_y;
            }
            break;
        }
        }
        RestoreDrawStringScale();
        break;
    }
    }
    if (act == -2 || act == -1) {
        start_optmenu(0, pidx);
        if (!freed) {
            AudioMenuExit();
        }
    }
    return 1;
}


s32 OptionsStart(s32 pidx) {
    OPTMENU_ENTRY *e;
    s32 i;

    if (optmenu_active != 0) {
        return optmenu_active;
    }
    optmenu_abortall = 0;
    switch (game_mode) {
    case 0x8009:
        start_optmenu(&title_options, pidx);
        break;
    case 0x4010:
        if (game_wave == TowerWave) {
            start_optmenu(&tower_menu, pidx);
        } else {
            start_optmenu(&game_menu, pidx);
            i = 0;
            while (1) {
                e = &game_menu.entries[i];
                if (e->desc == NULL) {
                    break;
                }
                switch (e->arg) {
                case 0x26:
                    if (gCurWorldIdx == 0xC) {
                        e->sel = -1;
                    } else {
                        e->sel = 0;
                    }
                    break;
                }
                i++;
            }
        }
        AudioStopAll();
        break;
    }
    if (optmenu_active != 0) {
        AudioCursorSelect();
    }
    return optmenu_active;
}


static inline void NewTempBlitZ(s32 texidx, s32 x, s32 y, s32 w, s32 h, f32 z) {
    void *p = MBNewTempBlit(texidx, x, y, w, h);
    if (p != NULL) {
        MBBlitSetZ(p, z);
    }
}

void do_screenmenu(void) {
    char buf[64];
    s32 len = 0x10;
    s32 w = 2;
    f32 scale = 1.0f;
    s32 tex;

    tex = MBOX_FindTexture("AAAWHITE", 0);
    NewTempBlitZ(tex, 1, 1, len, w, scale);
    NewTempBlitZ(tex, 1, 1, w, len, scale);
    NewTempBlitZ(tex, 0x1FF - len, 1, len, w, scale);
    NewTempBlitZ(tex, 0x1FF - w, 1, w, len, scale);
    NewTempBlitZ(tex, 1, 0x17F - w, len, w, scale);
    NewTempBlitZ(tex, 1, 0x17F - len, w, len, scale);
    NewTempBlitZ(tex, 0x1FF - len, 0x17F - w, len, w, scale);
    NewTempBlitZ(tex, 0x1FF - w, 0x17F - len, w, len, scale);
    NewTempBlitZ(tex, 0x100 - len, 0xC0 - w / 2, len * 2, w, scale);
    NewTempBlitZ(tex, 0x100 - w / 2, 0xC0 - len, w, len * 2, scale);
    w = 0x20;
    NewTempBlitZ(button_u_tex, 0x100 - w / 2, 0x90, w, w, scale);
    NewTempBlitZ(button_l_tex, 0x100 - w - w / 2, 0xB0, w, w, scale);
    NewTempBlitZ(button_r_tex, 0x120 - w / 2, 0xB0, w, w, scale);
    NewTempBlitZ(button_d_tex, 0x100 - w / 2, 0xD0, w, w, scale);
}

#define CTL_RGB(d) ((u8)((s32 *)((d) + 0xE4))[2] | ((u8)((s32 *)((d) + 0xE4))[0] << 16 | (u8)((s32 *)((d) + 0xE4))[1] << 8))

void do_controlsmenu(OPTMENU *menu, s32 p) {
    u8 *d = (u8 *)audio_options_entries;
    s32 j;
    s32 c;
    s32 str;
    s32 w;
    s32 i;
    s32 h;
    CTLBLIT *s;
    CTLLABEL *t;
    s32 x;
    s32 y;
    u32 color;

    if (p >= 0) {
        c = control_style;
        for (i = 0; i < 3; i++) {
            s = &((CTLBLIT *)(d + 0x1DD8))[i];
            MBBlitSetPos(s->win, s->x, s->y, -1.0f);
            MBBlitSetSize(s->win, s->w, s->h);
        }
        SetDrawStringScale(OPTCTL_SCALE);
        stringtext_dy = OPTCTL_DY;
        for (j = 0; j < 16; j++) {
            str = GetStringListMsg(3, c);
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
        stringtext_dy = 0;
    }
}

static inline void place_volume_slider(AUDIO_SLIDER *bar, OPTMENU *obj, OPTMENU_ENTRY *e, s32 t, s32 sel) {
    s32 x = t + OPTMENU_VOL_DY;
    position_audioslider(bar, obj->x, e->y + x, OPTAUDIO_VOL_WIDTH, OPTAUDIO_VOL_HEIGHT, sel);
}

void do_audiomenu(OPTMENU *menu) {
    s32 dh;
    u8 *base;
    s32 *p;
    s32 i;
    s32 sel;
    OPTMENU_ENTRY *e;
    s32 unused[2];

    base = (u8 *)tbuf;
    i = 0;
    dh = FontHeight(OPTMENU_FONT, menu->scale);
    p = (s32 *)(base + 0x88);
    sfx_sound_count += vb_elapsed_menu;
    for (;;) {
        s32 off = i * sizeof(OPTMENU_ENTRY);
        e = (OPTMENU_ENTRY *)((u8 *)menu->entries + off);
        if ((u32)e->desc == 0) {
            break;
        }
        sel = (i == menu->choice) ? 0 : 1;
        switch (e->arg) {
        case 23:
            place_volume_slider((AUDIO_SLIDER *)(base + 0x50), menu, e, dh, sel);
            break;
        case 24:
            place_volume_slider((AUDIO_SLIDER *)(base + 0x68), menu, e, dh, sel);
            break;
        case 25:
            e->set = *p + 1;
            e->sel = *p;
            break;
        }
        i++;
    }
}


static const char sFontParch[] = "FONT32_PARCH";

void position_audioslider(AUDIO_SLIDER *slider, s32 x, s32 y, s32 w, s32 h, s32 a) {
    s32 temp;
    s32 fillWidth;
    s32 alpha;
    s32 pos[2];

    temp = (w * slider->vol) / 255;
    fillWidth = temp;
    if (temp < 1) {
        fillWidth = 1;
    }
    MBBlitSetHide(slider->win[0], 0);
    MBBlitSetHide(slider->win[4], 0);
    MBBlitSetHide(slider->win[1], 0);
    MBBlitSetHide(slider->win[2], 0);
    MBBlitSetHide(slider->win[3], 0);
    MBBlitSetPos(slider->win[0], x + slider_dxl, y, -1.0f);
    MBBlitSetPos(slider->win[4], x + w + slider_dxr, y, -1.0f);
    MBBlitSetPos(slider->win[1], x, y + 0xB, -1.0f);
    MBBlitSetSize(slider->win[1], w, 0x20);
    MBBlitSetPos(slider->win[2], x, y + 0xF, -1.0f);
    MBBlitSetSize(slider->win[2], fillWidth, 0x20);
    MBBlitSetPos(slider->win[3], x + fillWidth - 0x14, y + 2, -1.0f);
    alpha = a * 100;
    MBBlitSetAlpha(slider->win[0], alpha);
    MBBlitSetAlpha(slider->win[4], alpha);
    MBBlitSetAlpha(slider->win[1], a * 150);
    MBBlitSetAlpha(slider->win[2], a * 160);
    MBBlitSetAlpha(slider->win[3], alpha);
}


void start_audioslider(AUDIO_SLIDER *slider) {
    slider->win[1] = MBOX_NewBlit("empty_bar", 0, 0);
    slider->win[2] = MBOX_NewBlit("pink_bar", 0, 0);
    slider->win[0] = MBOX_NewBlit("marker_left", 0, 0);
    slider->win[4] = MBOX_NewBlit("marker_right", 0, 0);
    slider->win[3] = MBOX_NewBlit("slider", 0, 0);
    MBBlitSetHide(slider->win[0], 1);
    MBBlitSetHide(slider->win[4], 1);
    MBBlitSetHide(slider->win[1], 1);
    MBBlitSetHide(slider->win[2], 1);
    MBBlitSetHide(slider->win[3], 1);
}


s32 do_optmenu(OPTMENU *menu, s32 changeok) {
    u32 held;
    u32 pressed;
    s32 n;
    s32 start;

    update_options_time();
    menu->timer += vb_elapsed_menu;
    if (menu->pidx >= 0) {
        held = PlayerControl[menu->pidx].edges;
        pressed = PlayerControl[menu->pidx].levels;
    } else {
        held = JoyAnyEdge;
        pressed = JoyAnyLevel;
    }
    if (menu->nentries == 0) {
        for (n = 0; menu->entries[n].desc != 0; n++) {
        }
        menu->nentries = n;
    }
    while (menu->entries[menu->choice].sel < 0) {
        menu->choice++;
    }
    if (menu->choice >= menu->nentries) {
        menu->choice = 0;
    }
    if (menu->pidx >= 0 && !(active_players & (1 << menu->pidx))) {
        optmenu_abortall = 1;
    } else if (menu->mode == 2) {
        if (held & 0x40000) {
            held |= 0x02000000;
        }
        optmenu_abortall = 0;
    } else if (menu->title != 0) {
        if (held & 0x40000) {
            optmenu_abortall = 1;
        }
    } else {
        optmenu_abortall = 0;
    }
    if (optmenu_abortall != 0) {
        return -2;
    }
    if (held & 0x02000000) {
        if (menu->entries[menu->choice].sel >= 0) {
            if (menu->flags & 0x400) {
                AudioCursorSelect();
            }
            return menu->entries[menu->choice].arg;
        }
        AudioBuzzer();
        return 0;
    }
    if (held & 0x08000000) {
        if (menu->flags & 0x800) {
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
    if (changeok != 0 && menu->entries[0].desc != 0) {
        if (held & 0x800000C0) {
            start = menu->choice;
            do {
                menu->choice++;
                if (menu->choice >= menu->nentries) {
                    menu->choice = 0;
                }
            } while (menu->choice != start && menu->entries[menu->choice].sel < 0);
            AudioCursorV();
            return 1;
        }
        if (held & 0x40000030) {
            start = menu->choice;
            do {
                menu->choice--;
                if (menu->choice < 0) {
                    menu->choice = menu->nentries - 1;
                }
            } while (menu->choice != start && menu->entries[menu->choice].sel < 0);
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
    PBGLOBAL *pbg_p = (PBGLOBAL *)((u8 *)pbg);
    OPTCOLORS *colors = (OPTCOLORS *)audio_options_entries;
    s32 idx = 0;
    s32 choice;
    s32 texidx = 0;
    s32 alttex = 0;
    s32 sel = 0;
    s32 alpha = 0;
    s32 y;
    s32 oldflags;
    s32 dh;
    s32 baseZ;

    if (menu->icon != NULL) {
        MBTreeClearFlags((mbnode *)menu->icon, 2, 0);
    }
    if (menu->burn != NULL) {
        MBBlitSetHide(menu->burn, 0);
    }
    if (menu->blit != NULL) {
        MBBlitSetHide(menu->blit, 0);
    }
    if (menu->flags & 0x40) {
        alttex = MBOX_FindTexture((char *)sFontParch, 0);
    }
    if (menu->flags & 0x20) {
        if (menu->finish != 0) {
            alpha = menu->finish * 0xFF / OPTMENU_FINISH_FRAMES;
        } else if (menu->timer < OPTMENU_FINISH_FRAMES) {
            alpha = (OPTMENU_FINISH_FRAMES - menu->timer) * 0xFF / OPTMENU_FINISH_FRAMES;
        }
    } else if (menu->finish != 0) {
        return;
    }
    baseZ = menu->texidx;
    if (baseZ != 0) {
        s32 step;

        if (menu->finish != 0) {
            step = 6 - menu->finish * 6 / OPTMENU_FINISH_FRAMES;
        } else {
            step = (menu->timer - 10) / 2;
        }
        if (step < 0) {
            texidx = baseZ;
        } else if (step < 6) {
            texidx = baseZ + step;
        }
    }
    if (menu->title != NULL && menu->blit != NULL) {
        s32 tx = -(menu->blitx + menu->blitw / 2);
        s32 ty = menu->blity + OPTMENU_MARGIN_TITLE;
        TextObj *obj;
        u32 c;

        if (OPTMENU_SHADOW != 0) {
            DrawTextKeepScale(tx + OPTMENU_SHADOW, ty + OPTMENU_SHADOW, OPTMENU_FONT, 0, menu->titlescale, menu->title);
        }
        c = PACK_COLOR(colors->color);
        obj = (TextObj *)DrawTextKeepScale(tx, ty, OPTMENU_FONT, c, menu->titlescale, menu->title);
        SetTextZ(obj, alttex);
    }
    if (menu->flags & 0x200) {
        alttex = 0;
    }
    oldflags = MBSetFontFlags(0);
    y = menu->y;
    dh = FontHeight(OPTMENU_FONT, menu->scale);
    MBSetFont(OPTMENU_FONT);
    choice = menu->choice;
    while (1) {
        s32 ta = alpha;
        s32 tflags = menu->flags;
        OPTMENU_ENTRY *entry = &menu->entries[idx];
        s32 ttexidx;
        s32 talttex;
        f32 scale;
        s32 hilite;
        s32 rgb[3];
        s32 drgb[3];
        s32 j;
        s32 x;
        s32 tm;
        char *str;
        TextObj *obj;

        if (entry->desc == NULL) {
            break;
        }
        ttexidx = texidx;
        scale = menu->scale;
        talttex = alttex;
        hilite = 0;
        if (entry->sel < 0 && alpha < 0x80) {
            ta = 0x80;
        }
        MBSetFontFlags(0);
        if (idx == choice && entry->sel >= 0) {
            s32 r = OPTMENU_FADE;
            s32 period = r * 2;
            s32 m = (tm = menu->timer) % (OPTMENU_FADE_HOLD + period);
            s32 frac = m;

            hilite = 1;
            if (m > period) {
                frac = 0;
            } else if (frac > r) {
                frac = period - frac;
            }
            m == 2;
            if (optmenu_choice_twice != 0) {
                ta += 0x7F - PulseLerpR(frac, 0xFF, r) / 2;
                if (ta > 0xFF) {
                    ta = 0xFF;
                }
                if (hilite_tex > 0) {
                    ttexidx = hilite_tex;
                }
                talttex = 0;
                for (j = 0; j < 3; j++) {
                    rgb[j] = menu->rgb_hi[j];
                }
                MBSetFontFlags(0x4000);
            } else {
                for (j = 0; j < 3; j++) {
                    s32 from = menu->rgb_on[j];
                    s32 n;

                    drgb[j] = menu->rgb_hi[j] - from;
                    n = frac * drgb[j] - 1;
                    rgb[j] = from + (r + n) / r;
                    rgb[j] = rgb[j] < 0 ? 0 : rgb[j] > 0xFF ? 0xFF : rgb[j];
                }
                talttex = 0;
                scale *= menu->scale * (1.0 + hilite_scale * ((f32)frac / (f32)r));
            }
            tflags &= ~0x200;
        } else if (-1 - idx == choice && sel == entry->sel) {
            for (j = 0; j < 3; j++) {
                rgb[j] = menu->rgb_on[j];
            }
            talttex = 0;
        } else {
            for (j = 0; j < 3; j++) {
                if (alttex != 0 && texidx == 0) {
                    rgb[j] = 0xFF;
                } else {
                    rgb[j] = menu->rgb_off[j];
                }
            }
        }
        if ((talttex == 0 || ttexidx != 0) && (tflags & 0x200)) {
            tflags = entry->color;
        } else {
            tflags = PACK_COLOR(rgb);
        }
        MBSetFontAlpha(ta);
        MBSetFontColor(tflags);
        MBSetFontScaleSpace(scale, scale);
        MBSetFontScale(menu->scale, menu->scale);
        if (sel != 0 || (hilite && entry->sel > 0)) {
            x = menu->x + FontStringWidth(entry->desc, OPTMENU_FONT, menu->scale);
            x += FontStringWidth(" ~ ", OPTMENU_FONT, menu->scale);
            str = entry->desc1;
        } else {
            x = menu->x;
            str = entry->desc;
        }
        obj = (void *)MBDrawText(x, y, str);
        if (ttexidx != 0) {
            obj->z = (s16)ttexidx;
        } else if (talttex != 0) {
            obj->z = (s16)talttex;
        }
        x += FontStringWidth(str, OPTMENU_FONT, menu->scale);
        if (entry->set > 0 && entry->set == sel + 1) {
            obj = (void *)MBDrawText(x, y, " ~");
            x += FontStringWidth(" ~", OPTMENU_FONT, menu->scale);
            if (ttexidx != 0) {
                obj->z = (s16)ttexidx;
            } else if (talttex != 0) {
                obj->z = (s16)talttex;
            }
        }
        entry->y = y;
        entry->xend = x;
        MBSetFontAlpha(0);
        if (idx == choice && optmenu_choice_twice != 0) {
            choice = -1 - choice;
        } else if (entry->desc1 != NULL && sel == 0) {
            sel = 1;
        } else {
            if (obj != NULL) {
                y = dh + entry->dy + y;
            }
            sel = 0;
            idx++;
        }
    }
    MBSetFontScaleSpace(1.0f, 1.0f);
    MBSetFontFlags(oldflags);
    if (menu->flags & 0x10) {
        s32 player = menu->pidx;

        if (player >= 0) {
            s32 px = player * 100 + 0x6A;
            s32 py = menu->blity + OPTMENU_MARGIN_PLAYER;
            TextObj *obj;

            sprintf(tbuf, "Player %d", player + 1);
            obj = (TextObj *)DrawTextKeepScale(-px, py, OPTMENU_FONT, PackColor(colors->color), optplyr_scale, tbuf);
            SetTextZ(obj, alttex);
        }
    }
    if (menu->icon != NULL) {
        f32 dpitch = (menu->choice & 1) ? 3.141592654 : 0.0;
        s32 mx = menu->x;
        s32 my;
        s32 oy;
        s32 dy;
        f32 gap1[4];
        f32 pos[3];
        f32 gap2[5];

        if (mx < 0) {
            mx = -(mx + menu->width / 2);
        }
        my = dh / 2 + menu->entries[menu->choice].y;
        if (!menu->icont) {
            oy = menu->icony;
            if (my != oy) {
                menu->icont = 1;
                my = oy;
            }
        } else if (menu->icont < OPTMENU_ICON_TIME) {
            menu->icont += vb_elapsed_menu;
            dy = my - menu->icony;
            my = menu->icony + dy * menu->icont / OPTMENU_ICON_TIME;
            dpitch += 3.141592654 * menu->icont / OPTMENU_ICON_TIME;
        } else {
            menu->icony = my;
            menu->icont = 0;
        }
        pos[0] = mx + menu->icondx;
        pos[1] = my;
        pos[2] = optmenu_icon_z;
        MBScreenToWorld(menu->icon->pos, pos);
        menu->icon->scale[2] = menu->icon->scale[1] = menu->icon->scale[0] = menu->iconscale;
        CopyMat3(pbg_p->cwin_p->icamera[0], (f32 *)menu->icon);
        {
            f32 a = dpitch;
            PitchMat3((f32 *)menu->icon, a);
        }
        AnimateATree((atree *)&menu->icontree, 0, 0);
    }
    if (menu->burn != NULL) {
        MBBlitSetTex(menu->burn, (u32)menu->burntex, (menu->timer >> 3) % 5);
    }
    if ((menu->flags & 0xF) && menu->finish == 0) {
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
        by = nv->msgy;
        color = PACK_COLOR(colors->color);
        bx = 0;
        if (fl & 1) {
            bx += step;
            DrawButtonText(bx, by, color, "Back", alttex);
            ix = bx - FontStringWidth("Back", OPTMENU_FONT, msg_scale) / 2 - bw - 4;
            MBNewTempBlit(button_tri_tex, ix, by, bw, bh);
        }
        if (menu->flags & 4) {
            bx += step;
            DrawButtonText(bx, by, color, "Change", alttex);
            ix = bx - FontStringWidth("Change", OPTMENU_FONT, msg_scale) / 2 - bw - 4;
            MBNewTempBlit(button_l_tex, ix - bw, by, bw, bh);
            MBNewTempBlit(button_r_tex, ix, by, bw, bh);
        }
        if (menu->flags & 2) {
            label = (menu->flags & 0x102) == 0x102 ? "Accept" : "Select";
            bx += step;
            DrawButtonText(bx, by, color, label, alttex);
            ix = bx - FontStringWidth(label, OPTMENU_FONT, msg_scale) / 2 - bw - 4;
            MBNewTempBlit(button_x_tex, ix, by, bw, bh);
        }
        if (menu->flags & 8) {
            label = "Center";
            bx += step;
            DrawButtonText(bx, by, color, label, alttex);
            ix = bx - FontStringWidth(label, OPTMENU_FONT, msg_scale) / 2 - bw - 4;
            MBNewTempBlit(button_o_tex, ix, by, bw, bh);
        }
    }
}
#pragma pop

/* same as remove_optmenu */
inline void remove_optmenuCopy(OPTMENU *menu) {
    AtreeDelete((atree *)&menu->icontree);
    if (menu->icon != NULL) {
        menu->icon = (void *)MBRemoveNode((mbnode *)menu->icon, 1);
    }
    if (menu->blit != NULL) {
        menu->blit = MBRemoveBlit(menu->blit);
    }
    if (menu->burn != NULL) {
        menu->burn = MBRemoveBlit(menu->burn);
    }
    menu->active = 0;
    menu->finish = 0;
}

void end_optmenu(s32 dlevel, s32 now) {
    OPTMENU *obj;
    s32 release = 1;
    OPTMENU *top;
    s32 i;
    void *ret;

    if (options_level < 0 || options_stack[options_level] == NULL) {
        FatalErrorC("end_optmenu called with bad options_level", 0x800000);
    }
    if (now < 0) {
        for (i = 0; i < options_level; i++) {
            if (options_stack[i] != NULL) {
                remove_optmenuCopy(options_stack[i]);
            }
        }
        options_stack[0] = options_stack[options_level];
        options_level = 0;
    }
    obj = options_stack[options_level];
    AtreeDelete((atree *)&obj->icontree);
    if (obj->icon != NULL) {
        obj->icon = (void *)MBRemoveNode((mbnode *)obj->icon, 1);
    }
    if (obj->burn != NULL) {
        obj->burn = MBRemoveBlit(obj->burn);
    }
    if (now <= 0 && (obj->flags & 0x20)) {
        obj->finish = 1;
    } else {
        remove_optmenuCopy(obj);
    }
    if (dlevel < 0) {
        options_level--;
        top = options_stack[options_level];
        if (options_level >= 0) {
            optmenu_active = top->mode;
        } else {
            optmenu_active = 1;
        }
        if (now <= 0 && obj->blit != NULL &&
            (now < 0 || options_level < 0 || top->blitdesc == 0)) {
            ret = StartFireScroll(obj->blitdesc, -1, obj->blitx, obj->blity, obj->blitw, obj->blith, 0, 0.0f);
            MBBlitOrder(ret, obj->blit);
            release = 0;
        }
    }
    if (release && obj->blit != NULL) {
        obj->blit = MBRemoveBlit(obj->blit);
    }
}


static inline s32 reset_options_stack(void) {
    s32 i;
    if (optmenu_active == 1) {
        optmenu_active = 0;
        for (i = 0; i < 4; i++) {
            options_stack[i] = NULL;
        }
    }
    return 0;
}

s32 finish_optmenu(OPTMENU *menu, s32 now) {
    if (menu->active == 0 || menu->finish == 0) {
        return reset_options_stack();
    }
    menu->finish += vb_elapsed_menu;
    if (menu->finish > OPTMENU_FINISH_FRAMES || now != 0) {
        AtreeDelete((atree *)&menu->icontree);
        if (menu->icon != NULL) {
            menu->icon = (void *)MBRemoveNode((mbnode *)menu->icon, 1);
        }
        if (menu->blit != NULL) {
            menu->blit = MBRemoveBlit(menu->blit);
        }
        if (menu->burn != NULL) {
            menu->burn = MBRemoveBlit(menu->burn);
        }
        menu->active = 0;
        menu->finish = 0;
        {
            s32 ret = reset_options_stack();
            return ret;
        }
    }
    show_optmenu(menu);
    return 1;
}

void remove_optmenu(OPTMENU *menu) {
    AtreeDelete((atree *)&menu->icontree);
    if (menu->icon != NULL) {
        menu->icon = (void *)MBRemoveNode((mbnode *)menu->icon, 1);
    }
    if (menu->blit != NULL) {
        menu->blit = MBRemoveBlit(menu->blit);
    }
    if (menu->burn != NULL) {
        menu->burn = MBRemoveBlit(menu->burn);
    }
    menu->active = 0;
    menu->finish = 0;
}


void end_all_optmenus(void) {
    while (options_level >= 0) {
        end_optmenu(-1, 1);
    }
}


void start_optmenu(OPTMENU *menu, s32 pidx) {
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
        FatalErrorC("OPTONS_MAXLEVEL EXCEEDED MAX", 0x800000);
    }
    options_stack[options_level] = menu;
    optmenu_active = menu->mode;
    start_optmenu_nostack(menu, pidx);
    menu->active = options_level + 1;
}


static inline s32 optmenu_line_height(OPTMENU *obj) {
    return FontHeight(OPTMENU_FONT, obj->scale);
}

void start_optmenu_nostack(OPTMENU *menu, s32 pidx) {
    s32 total = 0;
    s32 i;
    s32 h;
    s32 w;
    s32 max;
    s32 n;

    if (pidx >= -1) {
        menu->pidx = pidx;
    }
    menu->texidx = (menu->flags & 0x80) ? MBOX_FindTexture("FONT32GAR0", 0) : 0;
    if (menu->nentries == 0) {
        for (n = 0; menu->entries[n].desc != 0; n++) {
        }
        menu->nentries = n;
    }
    if (menu->icondesc != 0) {
        menu->icon = (void *)MBNewNode(0, 0, 0);
        MBTreeSetFlags((mbnode *)menu->icon, 8, 0);
        menu->icontree = (unsigned long *)AtreeInit(AtreeMatch((atreelist *)powerup_anim, "ICON_ARROW", 0), (atree *)&menu->icontree, 0, 0);
        if (menu->icontree != NULL && *menu->icontree != 0) {
            MBNodeSetParent((mbnode *)*menu->icontree, (mbnode *)menu->icon);
        }
    } else {
        menu->icon = NULL;
    }
    if (menu->icon != NULL) {
        menu->icon->scale[0] = 1.0f;
        menu->icon->scale[1] = 1.0f;
        menu->icon->scale[2] = 1.0f;
    }
    menu->icony = 0;
    menu->icont = OPTMENU_ICON_TIME;
    menu->active = -1;
    menu->finish = 0;
    menu->timer = 0;
    if (menu->height <= 0) {
        h = optmenu_line_height(menu);
        for (i = 0; i < menu->nentries; i++) {
            total += menu->entries[i].dy + h;
        }
        menu->height = total;
    }
    if (menu->width <= 0) {
        max = 0;
        MBSetFont(OPTMENU_FONT);
        MBSetFontScale(menu->scale, menu->scale);
        for (i = 0; i < menu->nentries; i++) {
            w = MBFontStringWidth(menu->entries[i].desc);
            if (w > max) {
                max = w;
            }
        }
        MBSetFontScale(1.0f, 1.0f);
        menu->width = max;
    }
    if (menu->y == -1) {
        menu->y = 0xC0 - menu->height / 2;
    } else if (menu->y < 0) {
        menu->y = -(menu->y + menu->height / 2);
    }
    if (menu->blitdesc != 0) {
        if (menu->blitw < 0) {
            menu->blitw = menu->width + OPTMENU_MARGIN_X * 2;
        }
        if (menu->blith < 0) {
            menu->blith = menu->height + OPTMENU_MARGIN_Y * 2;
        }
        if (menu->blitx < 0) {
            menu->blitx = 0x100 - menu->blitw / 2;
        }
        if (menu->blity < 0) {
            menu->blity = 0xC0 - menu->blith / 2;
        }
        menu->blit = MBOX_NewBlitSized(menu->blitdesc, menu->blitx, menu->blity, menu->blitw, menu->blith);
        MBBlitSetZ(menu->blit, OPTMENU_SCROLLZ);
    } else {
        menu->blit = 0;
    }
    if (menu->burndesc != 0) {
        menu->burn = MBOX_NewBlitSized(menu->burndesc, menu->burnx, menu->burny, menu->burnw, menu->burnh);
        menu->burntex = MBBlitGetTex(menu->burn);
        MBBlitSetZ(menu->blit, OPTMENU_SCROLLZ - 1.0);
    } else {
        menu->burn = 0;
    }
}

void next_rune_hint(s32 arg)
{
  s32 ret = 0;
  s32 i;
  s32 k;
  s32 id;
  s32 mask;
  PLAYERREC *base;
  PLAYERREC *p;
  if (arg == 0)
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

void next_legend_hint(s32 arg) {
    s32 result = 0;
    s32 i;
    s32 id;
    s32 next;
    s32 j;

    if (arg == 0) {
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
        id = WorldOrder[i];
        if (WorldOpen(id) != 0 && (legend_hint_num != 0 || PlayerHasLegendItem(-1, id) == 0)) {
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
        s32 mask = (long long)(1 << (id = WorldOrder[legend_hint_index]));
        if (result == 0 && (p->save[p->character].legend[0] & mask)) {
            result = 1;
        }
        if (p->save[p->character].legend[1] & mask) {
            result = 2;
        }
    }
    legend_hint_pass = result + 1;
}

void next_boss_hint(s32 arg) {
    s32 result = 0;
    s32 i;
    s32 id;
    s32 next;
    s32 j;

    if (arg == 0) {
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
        id = WorldOrder[i];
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
        s32 mask = (long long)(1 << (id = WorldOrder[boss_hint_index]));
        if (result == 0 && (p->save[p->character].boss[0] & mask)) {
            result = 1;
        }
        if (p->save[p->character].boss[1] & mask) {
            result = 2;
        }
    }
    boss_hint_pass = result + 1;
}


void next_general_hint(s32 arg) {
    s32 count;

    if (arg == 0) {
        general_hint_index = -1;
        general_hint_num = -1;
        return;
    }
    for (;;) {
        if (general_hint_index < 0) {
            general_hint_index = 3;
        }
        while (general_hint_index > 0 && !AnyPlayerHasAllGargItems(general_hint_index - 1)) {
            general_hint_num = -1;
            general_hint_index--;
        }
        general_hint_num++;
        count = ScrollTextListNum(1, 3, general_hint_index);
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
