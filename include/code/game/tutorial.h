#ifndef CODE_GAME_TUTORIAL_H
#define CODE_GAME_TUTORIAL_H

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
int NewHelp(int num, int pnum, void *pos);
void DoHelp(void);
void write_text(void);
int msg_width(int pnum, int num);
int help_displayed(int num, int pidx);

#ifdef __cplusplus
}
#endif

#endif
