#ifndef GAME_PBWINDOW_H
#define GAME_PBWINDOW_H

/* pbwindow.h: the pb module-global block
 * (*gWinGlobals, Xbox struct PBGLOBAL), included by most mb and pb units.
 * The window types (PBWINDOW, PBWINLIST, PBWINSTATIC) and the
 * pb_window.c globals are in game/pb/pb_window.h. */

#include "types.h"
#include "game/pb/pb_window.h"
#include "game/pb/pb_model.h" /* PBGLOBAL_MODEL */

/* The per-module global blocks the pointers below lead to (Xbox names; the
 * offsets are GC's: Xbox's PBGLOBAL_TEXTURE is 0x370 with last_tex at 0x358). */
typedef struct PBGLOBAL_FRAME {
    /* 0x00 */ s32 flags;
    /* 0x04 */ s32 frame_cnt;
    /* 0x08 */ s32 odd_frame;
    /* 0x0C */ u8* buf;
    /* 0x10 */ s32 mode;
    /* 0x14 */ s32 new_mode;
    /* 0x18 */ s32 default_mode;
    /* 0x1C */ u8 clear_color[4];
    /* 0x20 */ s32 width;
    /* 0x24 */ s32 height;
    /* 0x28 */ s32 virtual_width;
    /* 0x2C */ s32 virtual_height;
    /* 0x30 */ s32 zmin;
    /* 0x34 */ s32 zmax;
    /* 0x38 */ f32 center_x;
    /* 0x3C */ f32 center_y;
    /* 0x40 */ s32 dirty;
    /* 0x44 */ s32 vram_tex_base;
    /* 0x48 */ s32 reset;
} PBGLOBAL_FRAME;

typedef struct PBGLOBAL_BLIT {
    /* 0x00 */ f32 scale_x;
    /* 0x04 */ f32 scale_y;
    /* 0x08 */ s32 screen_left;
    /* 0x0C */ s32 screen_top;
    /* 0x10 */ s32 screen_width;
    /* 0x14 */ s32 screen_height;
} PBGLOBAL_BLIT;

typedef struct PBGLOBAL_TEXTURE {
    /* 0x000 */ u8 _pad00[0x2B0];
    /* 0x2B0 */ s32 last_tex;
    /* 0x2B4 */ s32 mip_k;
    /* 0x2B8 */ s32 mip_l;
    /* 0x2BC */ s32 mip_minfilter;
    /* 0x2C0 */ s32 mip_magfilter;
    /* 0x2C4 */ u8 _pad2c4[4];
} PBGLOBAL_TEXTURE;

/* Lighting. mb_lights.c, pb_winglobals.c and pb_objregs.cpp each define the part
 * they use: their light arrays overlap, so the full layout is not settled. */
struct PBGLOBAL_ATTRIBUTE;
struct PBGLOBAL_MEM; /* scratch-buffer pool; defined in pb_mem.c */

/* Module-global state block (*gWinGlobals). Xbox: struct PBGLOBAL (Size=0x48),
 * the table of per-module global pointers; field names and order from it. */
typedef struct PBGLOBAL {
    /* 0x00 */ void* initialized;   /* enum PBMODULELIST                    */
    /* 0x04 */ PBWINDOW* cwin_p;    /* current window                      */
    /* 0x08 */ void* cfrm_p;        /* Xbox: PBFRAMEBUF *                  */
    /* 0x0C */ void* error_p;
    /* 0x10 */ PBGLOBAL_FRAME* frame_p;
    /* 0x14 */ void* render_p;
    /* 0x18 */ PBWINLIST* window_p; /* Xbox: PBGLOBAL_WINDOW *             */
    /* 0x1C */ struct PBGLOBAL_ATTRIBUTE* attribute_p;
    /* 0x20 */ void* screen_p;
    /* 0x24 */ void* stats_p;
    /* 0x28 */ void* diag_p;
    /* 0x2C */ struct PBGLOBAL_MEM* mem_p;
    /* 0x30 */ PBGLOBAL_MODEL* model_p;
    /* 0x34 */ void* text_p;
    /* 0x38 */ PBGLOBAL_BLIT* blit_p;
    /* 0x3C */ void* geom_p;
    /* 0x40 */ PBGLOBAL_TEXTURE* texture_p;
    /* 0x44 */ void* utils_p;       /* Xbox: PBGLOBAL_UTILS * (one int, dummy);
                                     * GC points it at gWinDefault (pbutils.c) */
} PBGLOBAL;


/* Defined in pb_global.c (as PBGlobal *volatile; see pb_global.h). */
extern PBGLOBAL* gWinGlobals;   /* .sbss 0x80344FC0 */

#endif /* GAME_PBWINDOW_H */
