#ifndef CODE_GAME_ATTRACT_H
#define CODE_GAME_ATTRACT_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Attract loop: title screen, credits, 2D screens, flyby and movies (ATTRACT.OBJ).
 * The attract sequence and 2D screen tables (attract_tab, screen_list) are only
 * used inside attract.c and are not declared here. */

/* Top-left corner of one of the four 256x256 blits that make up a full-screen picture. */
typedef struct ScreenQuadPos {
    s32 x;
    s32 y;
} ScreenQuadPos;

extern void *screen2dblit[4];
extern void *titleblit[4];
extern s32 musictab[4];
extern char *attract_movies[5][4];
/* attract.c also defines screenblitxy[4] (the 2x2 blit positions); it is
 * declared where used (auxscreen.c), because gamemain.c has a static of the
 * same name, as Xbox ATTRACT.OBJ and GAMEMAIN.OBJ do. */
extern char continue_choice[];
extern char manage_choice[];
extern char create_choice[];
extern char *yes_no_choices[3];
extern char *format_retry_continue_choices[3];
extern char *continue_retry_manage_choices[3];
extern char continue_choice2[];
extern char manage_choice2[];
extern char *continue_retry_manage_choices2[3];
extern char *credit_text[92];
extern char *credit_text2[40];
extern char *credit_text3[10];
extern u8 fly_timing;
extern s32 attract_count;
extern s32 attract_after_game;
extern s32 screen2d_shown;
extern s32 force_audio_reset;
extern s32 did_show_version;   /* PS2 attract.c; set to 1 by do_credits on exit, never read */
extern void *logo_blit;
extern s32 timer3;             /* PS2 attract.c; zeroed in new_attract_mode, never read */
extern s32 init_movie_state;
extern s32 movie_table;
extern s32 game_movie_state;
extern u8 fly_time_inited;
extern f32 FlyFrameRate;
extern s32 screen2dmodel;
extern s32 screen2dtimeleft;
extern s32 screen2dtime;
extern s32 screen2dloaddelay;
extern s32 screen2dloaddone;
extern s32 cur_screen2d_idx;
extern s32 cur_screen2d_table;
extern void *cur_screen2d_scrolltex;
extern s32 screen2d_port;
extern s32 screen2d_vmu_state;
extern s32 screen2d_slot;
extern s32 screen2d_vmu_ok;
extern s32 screen2d_timer;
extern s32 cred_model;
extern s32 credits_scroll;
extern s32 titlescreen_timeout;
extern void *titleglow;
extern s32 did_titlesound;
extern s32 titleglow_texidx;
extern s32 titleglow_frame;
extern s32 titleglow_fade;
extern s64 fly_start_time;
extern s64 fly_total_time;
extern s32 flyby_walk;
extern char *movie_name;
extern s32 attract_mode;
extern s32 next_attract_idx;
extern s32 exit_attract;
extern s32 flyby_seq_done;
extern s32 attract_wave;
extern s32 loading_model;
extern s32 preload_model;
extern s32 loading_wave;
extern s32 preload_wave;
extern s32 attract_movie_idx;
extern char retry_choice[6];
extern char yes_choice[4];
extern char no_choice[3];
extern char format_choice[7];
extern char retry_choice2[6];
extern s32 titlescreen_model;
extern f32 titleblit_z;
extern s32 titlemenu_y[2];

void do_titlescreen(void);
void init_titlescreen(void);
void do_credits(void);
s32 scroll_credits(void);
void init_credits(void);
void do_screen2d(void);
void attract_start_screen2d(void);
s32 init_screen2d(s32 level, s32 table);
void do_flyby(void);
s32 do_movie(void);
s32 init_movie(s32 level, s32 table);
s32 ExitAttract(void);
s32 init_attract_mode(s32 mode);
const char *attract_mode_desc(s32 mode);
void reset_attract_mode(void);
s32 attract_advance(s32 nostart);
void new_attract_mode(s32 new_mode, s32 wave);

#ifdef __cplusplus
}
#endif

#endif
