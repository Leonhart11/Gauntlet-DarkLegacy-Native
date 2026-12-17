#ifndef GAME_UI_MESSAGE_H
#define GAME_UI_MESSAGE_H

#include "types.h"
#include "game/mbnode.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Screen saver, inventory panels, fire scroll and modal message boxes (Xbox MESSAGE.OBJ). */
extern int messagebox_state;
extern s32 gSoftResetPending;
extern s32 menu_on;          /* PS2 menu.c debug-menu flag; read by camera.c, items.c, player.c, shop.c, tower.c; no GC code writes it */
extern u32 saver_timer;
extern s32 old_optmenu_active;
extern mbnode *saverroot;
extern f32 ssave_max_z;
extern f32 ssave_min_z;
extern f32 ssave_dpitch;
extern f32 ssave_speed;
extern f32 ssave_rand;
extern f32 ssave_delay;
extern f32 ssave_endtime;
extern s32 full_screen_inventory_up;
extern s32 SWIRL_RATE;
extern s32 swirl_mult;
extern s32 IFONT_FONT;
extern void *scroll_zmask;
extern void *fire_zmask[2];
extern void *fire_image[2];
extern s32 fscroll_base;
extern s32 fscrollmask_base;
extern s32 fscroll_vb;
extern s32 last_fscroll_type;
extern u8 gMsgBoxShown;
extern u8 gDiskErrorShown;
extern f32 done_scale;
extern char *donemsg;
extern char *gCtrlMsgScrollImg;
extern char *gScrollMsgScrollImg;
extern s32 gScrollMsgFont;
extern f32 gScrollMsgScale;
extern char *gMemCardMsgScrollImg;
extern s32 gMemCardMsgFont;
extern f32 gMemCardMsgScale;

void ScreenSaver(void);

/* inventory panels */
void init_inventory_panel(s32 i);
void end_inventory_panel(s32 i);
s32 draw_inventory_panel(s32 plr);
void remove_inventory_panel(s32 i);
void draw_fullscreen_inventory(void);
void end_fullscreen_inventory(void);
void print_n_of_m(s32 idx, s32 cnt, s32 max, s32 panel_xp, u32 fade);

/* fire scroll */
void *StartFireScroll(char *scrollblit, s32 firetype, s32 x, s32 y, s32 w, s32 h, s32 mirror, f32 zz);
s32 ServeFireScroll(void);
void EndFireScroll(void);
s32 FireScrollActive(void);
void FireScrollReset(void);
s32 ticks_for_firescroll(void);

/* message boxes */
s32 ScrollMessageBox(s32 pmask, s32 msg, s32 idx, s32 sound);
void EmergencyMessageBox(char *msg);
void EmergencyDialogBox(char *pMsg, char **pChoices, s32 nChoices, s32 iCurChoice);

#ifdef __cplusplus
}
#endif

#endif
