#ifndef GAME_PB_PB_GLOBAL_H
#define GAME_PB_PB_GLOBAL_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* gWinGlobals (Xbox pbg) and its type PBGLOBAL are declared in game/pbwindow.h.
 * pb_global.c, which defines them, sees the block as its own PBGlobal (status
 * word, module blocks, snapshot) and the pointer as volatile, so it does not
 * include that header; pb_global itself has no other users. */
extern u32 pbg_cfrm;
extern void* pbg_spare1;
extern void* pbg_spare0;
extern struct PBWINDOW* pbg_cwin;
extern void* pbg_utils;
extern void* pbg_tex;
extern void* pbg_geom;
extern void* pbg_blit;
extern void* pbg_text;
extern void* pbg_model;
extern void* pbg_mem;
extern void* pbg_diag;
extern void* pbg_stats;
extern void* pbg_scrn;
extern void* pbg_att;
extern void* pbg_win;
extern void* pbg_render;
extern void* pbg_frm;
extern void* pbg_err;
extern s32 pb_global_ok;

void pbSetupPBGPtrs(void);
void pbCloseGlobal(void);
void pbInitGlobal(void);

#ifdef __cplusplus
}
#endif

#endif
