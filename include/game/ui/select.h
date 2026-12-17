#ifndef GAME_UI_SELECT_H
#define GAME_UI_SELECT_H

#include "types.h"
#include "game/game/player.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Player select screen and its load/save menus (SELECT.OBJ). bossRuneReqTable is only
 * used inside select.c and is not declared here. */
extern s32 entini_timer; /* only zeroed, never read; Xbox name by .bss position */
extern s32 selchar_voice; /* only zeroed, never read; Xbox name by .bss position */
extern s32 entpass_timer; /* only zeroed, never read; Xbox name by .bss position */
extern s32 timer_started; /* only zeroed, never read; Xbox name by .bss position */
extern s32 entpass_flag; /* only zeroed, never read; Xbox name by .bss position */
extern s32 entini_flag; /* only zeroed, never read; Xbox name by .bss position */
extern s32 psel_abort_req;
extern s32 psel_done;
extern s32 psel_load_audio;
extern s32 psel_save_delay;
extern s32 save_file_size;
extern s32 sel_attr_lvl_font;
extern s32 select_load_done;
extern s32 sel_msg_font;
extern s32 lbl_80344BC8; /* only zeroed, never read; Xbox name by .bss position */
extern s32 sel_attr_pos[2];
extern s32 sel_attr_text_font;
extern f32 sel_attr_text_scale;
extern s32 sel_attr_text_dy;
extern s32 sel_attr_lvl_y;
extern f32 sel_attr_lvl_scale;
extern s32 select_model;
extern s32 sel_msg_y;
extern s32 sel_msg_dy;
extern f32 sel_msg_scale;
extern s32 sel_namemsg_y;
extern s32 sel_vmumsg_dy;
extern s8 letter[4];

void reset_sel_menu(void);
s32 GetBossNumRunes(s32 boss);
s32 GetBossBeatFlag(s32 boss);
s32 do_player_select(void);
s32 LimitSeltype(Player *p, s32 sel, s32 step);
void init_player_change(s32 player, s32 character);
void do_sel_menu(s32 player, s32 type);
s32 setup_file_entries(Player *pl, s32 allowEmpty);
s32 verify_vmu_file_ok(Player *pl, s32 file);
void setup_vmu_entries(void);
void setup_sel_menu(s32 id, s32 type);
void sel_set_inactive(s32 player);
s32 sel_activate_loadsave(s32 player, s32 mode);
s32 other_players_next_level(s32 player);
s32 check_active_players(void);
s32 SelectLoadDone(void);
void SelectLoadStart(void);
void update_class_attr(s32 player);
void update_class_spec(s32 player);
void init_player_select(s32 mode);
void hide_select_blits(s32 player, s32 all);
void setup_tex(s32 a, s32 b, s32 flags, s32 hide, const char *fmt, ...);
s32 serve_blits(s32 player);

#ifdef __cplusplus
}
#endif

#endif
