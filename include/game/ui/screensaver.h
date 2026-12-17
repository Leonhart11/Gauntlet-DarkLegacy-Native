#ifndef GAME_UI_SCREENSAVER_H
#define GAME_UI_SCREENSAVER_H

#include "types.h"
#include "game/mbnode.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Screen saver, inventory panels, fire scroll and modal message boxes (Xbox MESSAGE.OBJ). */
extern int gModalRenderDepth;
extern s32 gSoftResetPending;
extern s32 lbl_80344A28;          /* unnamed; read by camera.c, items.c, player.c, shop.c, tower.c; no code writes it */
extern u32 gScreenSaverIdleTicks;
extern s32 gSaverOptionsState;
extern mbnode *gScreenSaverNode;
extern f32 ssave_max_z;
extern f32 ssave_min_z;
extern f32 ssave_dpitch;
extern f32 ssave_speed;
extern f32 ssave_rand;
extern f32 ssave_delay;
extern f32 ssave_endtime;
extern s32 gInventoryPanelsShown;
extern s32 gPanelTimerStep;
extern s32 gPanelPieceRadius;
extern s32 gNofMFont;
extern void *gFireScrollImageBlit;
extern void *gFireScrollMaskBlits[2];
extern void *gFireScrollCircleBlits[2];
extern s32 gFireScrollCircleFrame;
extern s32 gFireScrollMaskFrame;
extern s32 gFireScrollTicks;
extern s32 gFireScrollVariant;
extern u8 gMsgBoxShown;
extern u8 gDiskErrorShown;
extern f32 gDoneMsgScale;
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
void init_panel_blits(s32 player);
void init_inventory_panel(s32 player);
s32 draw_inventory_panel(s32 player);
void end_inventory_panel(s32 chan);
void draw_panels(void);
void draw_fullscreen_inventory(void);
void print_n_of_m(s32 idx, s32 val, s32 max, s32 xoff, u32 alpha);

/* fire scroll */
void *StartFireScroll(char *text, s32 index, s32 x, s32 y, s32 w, s32 h, s32 mode, f32 depth);
s32 ServeFireScroll(void);
void EndFireScroll(void);
s32 FireScrollActive(void);
void FireScrollReset(void);
s32 ticks_for_firescroll(void);

/* message boxes */
s32 ControllerMessageBox(s32 mask, s32 msg, s32 page, s32 sound);
void EmergencyMessageBox(char *msg);
void EmergencyDialogBox(char *msg, char **options, s32 count1, s32 count2);

#ifdef __cplusplus
}
#endif

#endif
