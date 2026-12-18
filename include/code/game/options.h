#ifndef CODE_GAME_OPTIONS_H
#define CODE_GAME_OPTIONS_H

#include "types.h"
#include "game/atree.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Options, title and hint menus (OPTIONS.OBJ).  The per-menu OPTMENU/OPTMENU_ENTRY tables and the
 * control-label tables are only used inside options.c and are not declared here; select.c builds
 * its own menus of the same types and runs them through do_optmenu/show_optmenu. */
/* The options block saved to the memory card (SaveRecord.opts): Xbox struct PREFS (misc.h, 0x20,
 * same fields). Field meanings from options.c's menus (difficulty, multiplayer mode, compass). */
typedef struct PREFS {
    s32 sfx_volume;   /* 0x00 */
    s32 music_volume; /* 0x04 */
    s32 mono_stereo;  /* 0x08: 1 = stereo (OSSetSoundMode) */
    s32 screen_dx;    /* 0x0C */
    s32 screen_dy;    /* 0x10 */
    s32 difficulty;   /* 0x14: index into gauntworld.c diff_mul_tab */
    s32 compass;      /* 0x18: 0 hides the compass (UpdateCompass) */
    s32 multiplayer;  /* 0x1C: player-vs-player damage mode (combat.c, pmotion.c, psfx.c) */
} PREFS;

/* One menu line. */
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

/* One menu (title, layout, colours, icon, backdrop blits, run state). */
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
    struct mbnode *icon;    /* 0x88 */
    struct atree icontree;  /* 0x8C */
    s32 icony;              /* 0xD4 */
    s32 icont;              /* 0xD8 */
    void *blit;             /* 0xDC */
    void *burn;             /* 0xE0 */
    s32 burntex;            /* 0xE4 */
} OPTMENU;             /* 0xE8 */

struct AUDIO_SLIDER;

extern PREFS GamePrefs;   /* the options block saved to the memory card */
extern s32 titlemenu_rgb_off[3];
extern s32 titlemenu_rgb_on[3];
extern s32 titlemenu_rgb_hi[3];
extern s32 optmenu_rgb_off[3];
extern s32 optmenu_rgb_on[3];
extern s32 optmenu_rgb_hi[3];
extern s32 optmenu_rgb_text[3];
extern s32 optmenu_rgb_ctls[3];
extern char optmenu_icon[11];
extern char optmenu_blit[9];
extern char optmenu_burn[11];
extern char optplain_blit[9];
extern char yes_no[2][8];
extern char opt_controls_desc[4][16];
extern s32 rune_idx_table[13];
extern f32 icon_pyrscale[3];
extern s32 optmenu_active;
extern s32 optmenu_disable;
extern s32 optmenu_abortall;
extern s32 vb_elapsed_menu;
extern s32 screen_dx;
extern s32 screen_dy;
extern s32 control_style;
extern s32 OPTMENU_SHADOW;
extern s32 OPTMSG_SHADOW;
extern s32 hint_submenu;
extern s32 general_hint_num;
extern s32 boss_hint_pass;
extern s32 boss_hint_num;
extern s32 legend_hint_pass;
extern s32 legend_hint_num;
extern s32 rune_hint_pass;
extern s32 rune_hint_num;
extern s32 sfx_sound_count;
extern s32 OPTMENU_VOL_DY;
extern s32 titlemenu_startgame;
extern s32 titlemenu_changed;
extern s32 hints_inited;
extern s32 quit_level;
extern s32 quit_game;
extern s32 OPTMENU_FADE;
extern s32 OPTMENU_FADE_HOLD;
extern s32 OPTMENU_FONT;
extern s32 OPTMENU_MARGIN_X;
extern s32 OPTMENU_MARGIN_Y;
extern s32 OPTMENU_MARGIN_TITLE;
extern s32 OPTMENU_MARGIN_PLAYER;
extern f32 OPTMENU_SCROLLZ;
extern s32 OPTMENU_ICON_TIME;
extern s32 general_hint_index;
extern s32 boss_hint_index;
extern s32 legend_hint_index;
extern s32 rune_hint_index;
extern s32 options_level;
extern s32 OPTMENU_FINISH_FRAMES;
extern s32 optmenu_choice_twice;
extern f32 optmenu_icon_z;
extern f32 msg_scale;
extern f32 optplyr_scale;
extern s32 slider_dxl;
extern s32 slider_dxr;
extern s32 OPTAUDIO_VOL_WIDTH;
extern s32 OPTAUDIO_VOL_HEIGHT;
extern s32 OPTCTL_FONT;
extern f32 OPTCTL_SCALE;
extern s32 OPTCTL_DY;

s32 HintMenu(s32 pidx);
void TitleMenuEnd(void);
s32 TitleMenu(s32 y);
void TitleMenuInit(s32 pidx);
void DeleteOptionBlits(void);
BOOL OptionsDone(void);
s32 DoOptions(void);
s32 OptionsStart(s32 pidx);
void do_screenmenu(void);
void do_controlsmenu(struct OPTMENU *menu, s32 p);
void do_audiomenu(struct OPTMENU *menu);
void position_audioslider(struct AUDIO_SLIDER *slider, s32 x, s32 y, s32 w, s32 h, s32 a);
void start_audioslider(struct AUDIO_SLIDER *slider);
s32 do_optmenu(struct OPTMENU *menu, s32 changeok);
void show_optmenu(struct OPTMENU *menu);
void end_optmenu(s32 dlevel, s32 now);
s32 finish_optmenu(struct OPTMENU *menu, s32 now);
void remove_optmenu(struct OPTMENU *menu);
void end_all_optmenus(void);
void start_optmenu(struct OPTMENU *menu, s32 pidx);
void start_optmenu_nostack(struct OPTMENU *menu, s32 pidx);
void next_rune_hint(s32 arg);
void next_legend_hint(s32 arg);
void next_boss_hint(s32 arg);
void next_general_hint(s32 arg);
void OptionsSetup(void);
void init_prefs(void);

#ifdef __cplusplus
}
#endif

#endif
