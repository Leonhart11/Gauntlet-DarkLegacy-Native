#ifndef GAME_UI_OPTIONS_H
#define GAME_UI_OPTIONS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Options, title and hint menus (OPTIONS.OBJ).  The per-menu OPTMENU/OPTITEM tables and the
 * control-label tables are only used inside options.c and are not declared here. */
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

struct OPTMENU;
struct VolumeBar;

extern char optglobals[0x40];
extern PREFS optionsAudioAndPrefs30;   /* the options block saved to the memory card */
extern s32 titlemenu_rgb_off[3];
extern s32 titlemenu_rgb_on[3];
extern s32 titlemenu_rgb_hi[3];
extern s32 optmenu_rgb_off[3];
extern s32 optmenu_rgb_on[3];
extern s32 optmenu_rgb_hi[3];
extern s32 optmenu_rgb_text[3];
extern s32 optmenu_rgb_ctls[3];
extern char optstr_icon_arrow[11];
extern char optstr_scroll_a1[9];
extern char optstr_logo_burn1[11];
extern char optstr_scroll_a2[9];
extern char optstr_yesno[2][8];
extern char optstr_styles[4][16];
extern s32 rune_idx_table[13];
extern f32 icon_pyrscale[3];
extern s32 options_state;
extern s32 good_wiz_enabled;
extern s32 optmenu_nochoice;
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
extern s32 optmenu_abortall;
extern s32 title_choice;
extern s32 hints_inited;
extern s32 opt_restart_request;
extern s32 opt_quit_request;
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

s32 HintMenu(s32 player);
void TitleMenuEnd(void);
s32 TitleMenu(s32 y);
void TitleMenuInit(s32 player);
void DeleteOptionBlits(void);
BOOL OptionsDone(void);
s32 DoOptions(void);
s32 OptionsStart(s32 player);
void do_screenmenu(void);
void do_controlsmenu(struct OPTMENU *menu, s32 player);
void do_audiomenu(struct OPTMENU *obj);
void position_audioslider(struct VolumeBar *bar, s32 x, s32 y, s32 width, s32 unused, s32 fade);
void start_audioslider(struct VolumeBar *bar);
s32 do_optmenu(struct OPTMENU *obj, s32 navigate);
void show_optmenu(struct OPTMENU *menu);
void end_optmenu(s32 dir, s32 mode);
s32 finish_optmenu(struct OPTMENU *obj, s32 force);
void remove_optmenu(struct OPTMENU *menu);
void end_all_optmenus(void);
void start_optmenu(struct OPTMENU *menu, s32 player);
void start_optmenu_nostack(struct OPTMENU *obj, s32 id);
void next_rune_hint(s32 advance);
void next_legend_hint(s32 advance);
void next_boss_hint(s32 advance);
void next_general_hint(s32 advance);
void OptionsSetup(void);
void init_prefs(void);

#ifdef __cplusplus
}
#endif

#endif
