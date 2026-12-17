#include "types.h"
#include "game/pb/pb_global.h"
#include "game/ps2/ml_error.h"
#include "game/pb/pb_model.h"
#include "game/pb/pb_mem.h"
#include "game/pb/pb_error.h"
#include "game/pb/pb_frame.h"
#include "game/pb/pb_winglobals.h"
#include "game/pb/pb_texture.h"
#include "game/pb/pb_window.h"
#include "game/pb/pb_objregs.h"

/* game/pb/pb_global.c: pb library start-up and reset (Xbox pb_global.obj),
 * .text 0x800C33FC..0x800C3674. Xbox has 4 functions; pbResetGlobal is not in
 * the GC binary. Called from MBInit (mb_main.c).
 *
 * pbInitGlobal runs every pb module's init, copies the 15 module pointers into
 * the second table and publishes them as pbg_err..pbg_utils (pbSetupPBGPtrs).
 * pbCloseGlobal re-runs pbInitGlobal if the block is not running, otherwise
 * runs every module's reset.
 */

/* pb_global (.bss 0x802C5230, symbol size 0x90). 0x00..0x48 is Xbox struct
 * PBGLOBAL (*pbg; game/pbwindow.h), 0x48..0x8C Xbox struct
 * PBGLOBAL_PTRS (cwin_p, cfrm_p, then the same 15 module pointers). */
typedef struct PBGlobal {
    u32 status;     /* 0x00 : PBGLOBAL.initialized (enum PBMODULELIST) */
    u8 _pad04[8];   /* 0x04 : cwin_p, cfrm_p */
    void* src[15];  /* 0x0C : error_p..utils_p, set by the module inits */
    u8 _pad48[8];   /* 0x48 : PBGLOBAL_PTRS cwin_p, cfrm_p */
    void* dst[15];  /* 0x50 : PBGLOBAL_PTRS err..utils, copied from src */
    u8 _pad8C[4];   /* 0x8C -> 0x90 */
} PBGlobal;

PBGlobal pb_global;
/* .sbss 0x80344FC0..0x80345014, defined from the highest address down (MWCC
 * lays .sbss out in reverse definition order). The pbg_* names are the Xbox
 * pb_global.obj statics. pb_global_ok and pbg are the Xbox global names as
 * the sibling project gives them (the local Xbox lists hold only statics);
 * pbSetupPBGPtrs and the pbg_* statics use the same prefix.
 * pb_frame.c's gCurWindowMirror and gCurFrameMirror hold the addresses of
 * pbg_cwin and pbg_cfrm. GUESS: pbg_spare0/1 are two words Xbox does not have
 * (its 17 pbg_* words are contiguous); nothing references them and config.yml
 * force_active keeps them; names and types unknown. The section then pads to
 * 0x80345018, where pb_irqhandle.c's .sbss starts 8-aligned. */
u32 pbg_cfrm;
void* pbg_spare1;
void* pbg_spare0;
struct PBWINDOW* pbg_cwin;
void* pbg_utils;
void* pbg_tex;
void* pbg_geom;
void* pbg_blit;
void* pbg_text;
void* pbg_model;
void* pbg_mem;
void* pbg_diag;
void* pbg_stats;
void* pbg_scrn;
void* pbg_att;
void* pbg_win;
void* pbg_render;
void* pbg_frm;
void* pbg_err;
s32 pb_global_ok;  /* 1 once pbInitGlobal/pbCloseGlobal finished; pb_frame.c tests it */
/* volatile: without it pbInitGlobal keeps the pointer in a register instead of
 * reloading it after the store */
PBGlobal* volatile pbg; /* points at pb_global */


/* Publish the 15 module pointers of the second table as pbg_err..pbg_utils. */
void pbSetupPBGPtrs(void)
{
    pbg_err = pb_global.dst[0];
    pbg_frm = pb_global.dst[1];
    pbg_render = pb_global.dst[2];
    pbg_win = pb_global.dst[3];
    pbg_att = pb_global.dst[4];
    pbg_scrn = pb_global.dst[5];
    pbg_stats = pb_global.dst[6];
    pbg_diag = pb_global.dst[7];
    pbg_mem = pb_global.dst[8];
    pbg_model = pb_global.dst[9];
    pbg_text = pb_global.dst[10];
    pbg_blit = pb_global.dst[11];
    pbg_geom = pb_global.dst[12];
    pbg_tex = pb_global.dst[13];
    pbg_utils = pb_global.dst[14];
}

/* Not running (status != PB_GLOBAL_RUNNING): pbInitGlobal. Otherwise the module
 * resets and pbCloseWindow, twice (the second pass has no pbResetDiag and calls
 * pbResetMem second). */
void pbCloseGlobal(void)
{
    pbg = &pb_global;
    pb_global_ok = 0;
    if (pbg->status != 0x20000000) {
        pbInitGlobal();
    } else {
        pbResetError();
        pbResetFrame();
        pbResetRender();
        MBSetCurrentWindow();
        pbResetAttribute();
        pbResetScreen();
        pbResetStats();
        pbResetDiag();
        pbResetMem();
        pbResetModel();
        pbResetText();
        pbResetBlit();
        pbResetGeom();
        pbResetTexture();
        pbCloseWindow();
        pbResetError();
        pbResetMem();
        pbResetFrame();
        pbResetRender();
        MBSetCurrentWindow();
        pbResetAttribute();
        pbResetScreen();
        pbResetStats();
        pbResetModel();
        pbResetText();
        pbResetBlit();
        pbResetGeom();
        pbResetTexture();
        pbCloseWindow();
        pb_global_ok = 1;
    }
}

/* Run every module's init, set the status to PB_MODULE_MASK (0x3FFFF; the GC
 * modules do not set their bits, so the "did not init all modules" check
 * cannot fire), copy the module pointers, publish them, set PB_GLOBAL_RUNNING. */
void pbInitGlobal(void)
{
    PBGlobal* p;
    PBGlobal* g;

    p = &pb_global;
    pbg = p;
    g = pbg;
    g->status = 0;
    pbInitError();
    pbInitMem();
    pbInitFrame();
    pbInitRender();
    pbInitWindow();
    pbInitAttribute();
    pbInitScreen();
    pbInitStats();
    pbInitModel();
    pbInitText();
    pbInitBlit();
    pbInitGeom();
    pbInitTexture();
    pbSetDefaultWindow();
    g->status = 0x3FFFF;
    if (g->status != 0x3FFFF) {
        ErrorPrintf("ERROR: pbInitGlobal did not init all modules: %08x\n", g->status);
    }
    p->dst[0] = g->src[0];
    p->dst[1] = g->src[1];
    p->dst[2] = g->src[2];
    p->dst[3] = g->src[3];
    p->dst[4] = g->src[4];
    p->dst[5] = g->src[5];
    p->dst[6] = g->src[6];
    p->dst[7] = g->src[7];
    p->dst[8] = g->src[8];
    p->dst[9] = g->src[9];
    p->dst[10] = g->src[10];
    p->dst[11] = g->src[11];
    p->dst[12] = g->src[12];
    p->dst[13] = g->src[13];
    p->dst[14] = g->src[14];
    pbSetupPBGPtrs();
    g->status = 0x20000000;
    pb_global_ok = 1;
}
