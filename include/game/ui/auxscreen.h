#ifndef GAME_UI_AUXSCREEN_H
#define GAME_UI_AUXSCREEN_H

#include "types.h"
#include "game/atree.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Map screen, game movies, captions and the good wizard (AUXSCREEN.OBJ). */
/* Scene node, as far as auxscreen.c reads it. */
typedef struct AuxObj {
    u8 _pad00[0x30];
    f32 mat_pos[3];
} AuxObj;

/* The good-wizard model state (gGoodWiz): an OBJGRP (Xbox misc.h, 0x68; worldmat kept flat
 * because auxscreen.c indexes it as f32[16]) followed by the wizard's atree. */
typedef struct AuxWiz {
    f32 worldmat[16];
    f32 attn_pos[3];
    u8 _pad4C[4];
    f32 coll_pos[3];
    u8 _pad5C[4];
    AuxObj *node;
    s32 flags;
    atree tree;
} AuxWiz;

extern AuxWiz gGoodWiz;
extern void *map_glow_blit;
extern s32 mapmodel;
extern s32 map_load_timer;
extern s32 map_load_progress;
extern s32 map_load_delay;
extern s32 map_load_state;
extern s32 map_fade_frame;
extern s32 map_fade_alpha;
extern s32 caption_line;
extern s32 caption_page;
extern volatile s32 caption_timer;
extern s32 movieactive;
extern s32 movie_state;
extern s32 kill_gamemovie;
extern s32 all_rune_stones;
extern f32 good_wiz_timer;
extern s32 good_wiz_alpha;
extern s32 good_wiz_speech_idx;
extern s32 good_wiz_speech_frame;
extern s32 good_wiz_speech_pause;
extern f32 good_wiz_yaw;
extern s32 good_wiz_plyr_attn;
extern s32 good_wiz_state;
extern s32 mapglow_fade;
extern s32 mapglow_fade_hold;
extern s32 mapglow_tottime;
extern s32 map2_tottime;
extern s32 EXIT_SKIN_TIME;
extern s32 WizDelayGoldLeft;
extern s32 WizDelayNoGold;

void DoGoodWizard(void);
void StartGoodWizard(void);
s32 hide_rune_stones(void *arg);
void calc_good_wiz_attn(s32 snap, s32 next);
void calc_wizard_pos(f32 *out);
s32 do_gamemovie(void);
s32 init_gamemovie(s32 event);
void delete_map_blits(void);
void CaptionTextReset(void);
s32 CaptionText(s32 list, s32 msg, s32 line, s32 time, s32 y);
s32 CaptionTextSub(char *str, s32 font, s32 height, s32 y, f32 scale);
s32 do_mapscreen(s32 noMap);
s32 init_mapscreen(s32 loadTime, s32 noMap);

#ifdef __cplusplus
}
#endif

#endif
