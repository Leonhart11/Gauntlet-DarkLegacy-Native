#ifndef GAME_UI_TUTORIAL_H
#define GAME_UI_TUTORIAL_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* On-screen help messages (Xbox TUTORIAL.OBJ counterpart; see tutorial.c). */
extern void *help_border[4];
extern int help_lang;
extern int num_helps;
extern int help_num;
extern int help_flag;
extern int help_testflag;
extern int help_time;
extern int help_interval;
extern int help_interval_idx;
extern int help_lv;
extern int help_font;
extern int help_color;
extern int help_x;
extern int help_y;
extern int help_player;

void InitHelp(void);
int NewHelp(int msg, int player, void *pos);
void DoHelp(void);
void write_text(void);
int msg_width(int unused, int msg);
int help_displayed(int msg, int player);

#ifdef __cplusplus
}
#endif

#endif
