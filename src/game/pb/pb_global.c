#include "types.h"
#include "game/pb/pb_global.h"
#include "game/ps2/ml_error.h"
#include "game/pb/pb_model.h"
#include "game/pb/pb_mem.h"
#include "game/pb/pb_error.h"
#include "game/pb/pb_frame.h"
#include "game/pb/pb_geom.h"
#include "game/pb/pb_attribute.h"
#include "game/pb/pb_blit.h"
#include "game/pb/pb_diag.h"
#include "game/pb/pb_texture.h"
#include "game/pb/pb_window.h"
#include "game/pb/pb_utils.h"
#include "game/pb/pb_objregs.h"
#include "game/pb/pb_render.h"
#include "game/pb/pb_screen.h"
#include "game/pb/pb_stats.h"
#include "game/pb/pb_text.h"

/* game/pb/pb_global.c: pb library start-up and reset (Xbox pb_global.obj),
 * .text 0x800C33FC..0x800C3674. Xbox has 4 functions; pbResetGlobal is not in
 * the GC binary. Called from MBInit (mb_main.cpp).
 *
 * pbInitGlobal runs every pb module's init, copies the 15 module pointers into
 * the second table and publishes them as pbg_err..pbg_utils (pbSetupPBGPtrs).
 * pbCloseGlobal re-runs pbInitGlobal if the block is not running, otherwise
 * runs every module's reset.
 */

/* pb_global (.bss 0x802C5230, symbol size 0x90): Xbox struct PBGLOBAL
 * (0x48; *pbg) followed by Xbox struct PBGLOBAL_PTRS (0x44), field names from
 * both. game/pbwindow.h has the typed PBGLOBAL; this file keeps its own
 * untyped copy because it defines pbg volatile (see below). */
typedef struct PBGLOBAL_PTRS {
    /* 0x00 */ void* cwin_p;
    /* 0x04 */ void* cfrm_p;
    /* 0x08 */ void* err;
    /* 0x0C */ void* frm;
    /* 0x10 */ void* render;
    /* 0x14 */ void* win;
    /* 0x18 */ void* att;
    /* 0x1C */ void* scrn;
    /* 0x20 */ void* stats;
    /* 0x24 */ void* diag;
    /* 0x28 */ void* mem;
    /* 0x2C */ void* model;
    /* 0x30 */ void* text;
    /* 0x34 */ void* blit;
    /* 0x38 */ void* geom;
    /* 0x3C */ void* tex;
    /* 0x40 */ void* utils;
} PBGLOBAL_PTRS;

typedef struct PBGlobal {
    /* 0x00 */ u32 initialized;   /* enum PBMODULELIST */
    /* 0x04 */ void* cwin_p;
    /* 0x08 */ void* cfrm_p;
    /* 0x0C */ void* error_p;     /* error_p..utils_p are set by the module inits */
    /* 0x10 */ void* frame_p;
    /* 0x14 */ void* render_p;
    /* 0x18 */ void* window_p;
    /* 0x1C */ void* attribute_p;
    /* 0x20 */ void* screen_p;
    /* 0x24 */ void* stats_p;
    /* 0x28 */ void* diag_p;
    /* 0x2C */ void* mem_p;
    /* 0x30 */ void* model_p;
    /* 0x34 */ void* text_p;
    /* 0x38 */ void* blit_p;
    /* 0x3C */ void* geom_p;
    /* 0x40 */ void* texture_p;
    /* 0x44 */ void* utils_p;
    /* 0x48 */ PBGLOBAL_PTRS ptrs;  /* err..utils copied from error_p..utils_p */
    /* 0x8C */ u8 _pad8C[4];        /* to the symbol size 0x90; nothing accesses it */
} PBGlobal;

PBGlobal pb_global;
/* .sbss 0x80344FC0..0x80345014, defined from the highest address down (MWCC
 * lays .sbss out in reverse definition order). The pbg_* names are the Xbox
 * pb_global.obj statics; pbg (struct PBGLOBAL *) and pb_global_ok (int) are
 * Xbox PDB globals stored right after them.
 * pb_frame.c's gCurWindowMirror and gCurFrameMirror hold the addresses of
 * pbg_cwin and pbg_cfrm. pbg_spare0/1 are two GC-only words with no PDB
 * counterpart (Xbox stores pbg_cfrm directly after pbg_cwin); nothing
 * references them and config.yml force_active keeps them, so their original
 * names and types are not known (the names are descriptive). The section then
 * pads to 0x80345018, where pb_irqhandle.c's .sbss starts 8-aligned. */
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
    pbg_err = pb_global.ptrs.err;
    pbg_frm = pb_global.ptrs.frm;
    pbg_render = pb_global.ptrs.render;
    pbg_win = pb_global.ptrs.win;
    pbg_att = pb_global.ptrs.att;
    pbg_scrn = pb_global.ptrs.scrn;
    pbg_stats = pb_global.ptrs.stats;
    pbg_diag = pb_global.ptrs.diag;
    pbg_mem = pb_global.ptrs.mem;
    pbg_model = pb_global.ptrs.model;
    pbg_text = pb_global.ptrs.text;
    pbg_blit = pb_global.ptrs.blit;
    pbg_geom = pb_global.ptrs.geom;
    pbg_tex = pb_global.ptrs.tex;
    pbg_utils = pb_global.ptrs.utils;
}

/* Not running (status != PB_GLOBAL_RUNNING): pbInitGlobal. Otherwise the module
 * resets and pbResetUtils, twice (the second pass has no pbResetDiag and calls
 * pbResetMem second). */
void pbCloseGlobal(void)
{
    pbg = &pb_global;
    pb_global_ok = 0;
    if (pbg->initialized != 0x20000000) {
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
        pbResetUtils();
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
        pbResetUtils();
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
    g->initialized = 0;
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
    pbInitUtils();
    g->initialized = 0x3FFFF;
    if (g->initialized != 0x3FFFF) {
        Errorf("ERROR: pbInitGlobal did not init all modules: %08x\n", g->initialized);
    }
    p->ptrs.err = g->error_p;
    p->ptrs.frm = g->frame_p;
    p->ptrs.render = g->render_p;
    p->ptrs.win = g->window_p;
    p->ptrs.att = g->attribute_p;
    p->ptrs.scrn = g->screen_p;
    p->ptrs.stats = g->stats_p;
    p->ptrs.diag = g->diag_p;
    p->ptrs.mem = g->mem_p;
    p->ptrs.model = g->model_p;
    p->ptrs.text = g->text_p;
    p->ptrs.blit = g->blit_p;
    p->ptrs.geom = g->geom_p;
    p->ptrs.tex = g->texture_p;
    p->ptrs.utils = g->utils_p;
    pbSetupPBGPtrs();
    g->initialized = 0x20000000;
    pb_global_ok = 1;
}
