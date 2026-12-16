#ifndef GAME_PBWINDOW_H
#define GAME_PBWINDOW_H

/* pbwindow.h: the PBWINGLOBALS view of the pb module-global block
 * (*gWinGlobals, Xbox struct PBGLOBAL), used by mb_main.c, mb_camera.c and
 * mb_poly.c. The window types (PBWINDOW, PBWINLIST, PBWINSTATIC) and the
 * pb_window.c globals are in game/pb/pb_window.h. Other TUs still read the
 * same block through their own partial views. */

#include "types.h"
#include "game/pb/pb_window.h"

/* Module-global state block (*gWinGlobals @0x80344FC0). Xbox: struct PBGLOBAL
 * (Size=0x48), the table of per-module global pointers; field names from the PDB.
 * ->cwin_p@0x04 confirmed in every accessor (lwz r3,4(rX)). */
typedef struct PBWINGLOBALS {
    /* 0x00 */ void* initialized;   /* enum PBMODULELIST                    */
    /* 0x04 */ PBWINDOW* cwin_p;    /* cwin_p window                       */
    /* 0x08 */ void* cfrm_p;        /* cwin_p PBFRAMEBUF                   */
    /* 0x0C */ void* error_p;
    /* 0x10 */ void* frame_p;       /* PBGLOBAL_FRAME                       */
    /* 0x14 */ void* render_p;
    /* 0x18 */ PBWINLIST* window_p; /* PBGLOBAL_WINDOW                      */
    /* 0x1C */ void* attribute_p;   /* PBGLOBAL_ATTRIBUTE (attribute_p)          */
    /* 0x20 */ void* screen_p;
    /* 0x24 */ void* stats_p;
    /* 0x28 */ void* diag_p;
    /* 0x2C */ void* mem_p;
    /* 0x30 */ void* model_p;       /* PBGLOBAL_MODEL                       */
    /* 0x34 */ void* text_p;
    /* 0x38 */ void* blit_p;        /* PBGLOBAL_BLIT                        */
    /* 0x3C */ void* geom_p;
    /* 0x40 */ void* texture_p;
    /* 0x44 */ void* utils_p;
} PBWINGLOBALS;


/* --- struct-owned globals (already named in config/GUNE5D/symbols.txt) --- */
extern PBWINGLOBALS* gWinGlobals;   /* .sbss  0x80344FC0 (referenced by the
                                       Matching pb_global/pbutils TUs) */

#endif /* GAME_PBWINDOW_H */
