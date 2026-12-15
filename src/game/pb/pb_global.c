/* game/pb/pb_global.c: 0x800C33FC-0x800C3674. From sabishii-bit's Gauntlet decomp (game/pb/pb_global.c), names mapped to this project's symbols. */
#include "types.h"

/* pb_global.c -- Midway "pb" graphics library global init/reset/close layer
 * (pb_global.obj on Xbox, 4 fns; the GCN build keeps 3 -- pbResetGlobal is
 * deadstripped). .text 0x800C33FC-0x800C3674. Function names from shell3D.pdb.
 *
 * pbInitGlobal brings up every pb sub-module in order, snapshots the module
 * block table, then verifies the shared status word and reports through
 * ErrorPrintf ("ERROR: pbInitGlobal did not init all modules: %08x\n").
 * pbCloseGlobal tears the same modules down (or re-inits) depending on the
 * shared status. pbSetupPBGPtrs (called by pbInitGlobal) wires up the 15-entry
 * pushbuffer global pointer table (pbg_err..pbg_utils).
 */

/* --- shared pb-global block (0x802C5230, .bss, 0x90 bytes) --- */
typedef struct PBGlobal {
    u32 status;     /* 0x00 : init-phase / module bitmask */
    u8 _pad04[8];   /* 0x04 */
    void* src[15];  /* 0x0C : per-module blocks (filled during init) */
    u8 _pad48[8];   /* 0x48 */
    void* dst[15];  /* 0x50 : snapshot copied into the pushbuffer ptr table */
    u8 _pad8C[4];   /* 0x8C -> 0x90 */
} PBGlobal;

PBGlobal pb_global;
/* This TU owns the independent globals at 0x80344FC0..0x80345004.
 * Xbox names them pbg and the pbg_* module pointers below; pb_global_ok
 * (the open flag) is a derived name, not in the Xbox PDB;
 * GC pbSetupPBGPtrs publishes each four-byte pointer separately. Retain the
 * shared symbol names and partial pointer types until their headers are
 * recovered. MWCC emits tentative definitions in reverse declaration order.
 * The existing volatile access to gWinGlobals is unchanged. */
/* 0x80345004..0x80345014: pb_frame.c's two pointers gCurWindowMirror and
 * gCurFrameMirror hold the addresses of pbg_cwin and pbg_cfrm (the
 * current window / frame cells). GUESS: the two unreferenced words between
 * them (Xbox pb_global.obj also has pbg_cwin and pbg_cfrm) are kept with
 * config.yml force_active; their names and types are unknown. The section
 * then pads to 0x80345018, where pb_irqhandle.c's .sbss starts 8-aligned. */
u32 pbg_cfrm;
void* pbg_spare1;
void* pbg_spare0;
struct PBWINDOW* pbg_cwin;
void* pbg_utils; /* pbg_utils */
void* pbg_tex; /* pbg_tex */
void* pbg_geom; /* pbg_geom */
void* pbg_blit; /* pbg_blit */
void* pbg_text; /* pbg_text */
void* pbg_model; /* pbg_model */
void* pbg_mem; /* pbg_mem */
void* pbg_diag; /* pbg_diag */
void* pbg_stats; /* pbg_stats */
void* pbg_scrn; /* pbg_scrn */
void* pbg_att; /* pbg_att */
void* pbg_win; /* pbg_win */
void* pbg_render; /* pbg_render */
void* pbg_frm; /* pbg_frm */
void* pbg_err; /* pbg_err */
u32 pb_global_ok;  /* the open flag (derived name; not in the Xbox PDB) */
PBGlobal* volatile gWinGlobals; /* pbg, points at pb_global */

extern void ErrorPrintf(const char* fmt, ...);
extern void pbInitWindow(void);
extern void pbSetDefaultWindow(void);
extern void pbCloseWindow(void);
extern void MBSetCurrentWindow(void);

/* pb sub-module bring-up / teardown entry points (other pb TUs) */
extern void pbResetAttribute(void);
extern void pbInitAttribute(void);
extern void pbResetBlit(void);
extern void pbInitBlit(void);
extern void pbResetDiag(void);
extern void pbInitError(void);
extern void pbResetError(void);
extern void pbResetFrame(void);
extern void pbInitFrame(void);
extern void pbResetGeom(void);
extern void pbInitGeom(void);
extern void pbResetMem(void);
extern void pbInitMem(void);
extern void pbResetModel(void);
extern void pbInitModel(void);
extern void pbResetRender(void);
extern void pbInitRender(void);
extern void pbResetScreen(void);
extern void pbInitScreen(void);
extern void pbResetStats(void);
extern void pbInitStats(void);
extern void pbResetText(void);
extern void pbInitText(void);
extern void pbResetTexture(void);
extern void pbInitTexture(void);

void pbSetupPBGPtrs(void);
void pbCloseGlobal(void);
void pbInitGlobal(void);

/* Wire up the 15-entry pushbuffer global pointer table from the module
 * snapshot held in the shared pb-global block. */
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

/* Tear down every pb sub-module in order (or re-init if not fully open). */
void pbCloseGlobal(void)
{
    gWinGlobals = &pb_global;
    pb_global_ok = 0;
    if (gWinGlobals->status != 0x20000000) {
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

/* Bring up every pb sub-module, snapshot the module table, verify the shared
 * status word, then publish the pushbuffer pointer table. */
void pbInitGlobal(void)
{
    PBGlobal* p;
    PBGlobal* g;

    p = &pb_global;
    gWinGlobals = p;
    g = gWinGlobals;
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
