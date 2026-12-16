/* game/mb/mb_blit.c: 0x800b27c4-0x800b53b4.
 * A C++ unit: it owns the global gcontrolpadmanager object (gPadManager), whose static initialiser, destructors and
 * the out-of-line copy of gcontrolpadmanager::Initialize are emitted after the blit code. Class and member names
 * are from the Xbox build's PDB (gcontrolpad, gcontrolpadmanager_c, gcontrolpadmanager). */
#include "common.h"
#include "dolphin/pad.h"

#undef NULL
#define NULL 0

extern "C" {
extern s64 OSGetTime(void);
extern void G3DUpdatePadStatus(void);
extern void G3DInitPadStatus(s32, s32);
void mbInitControlPads(void);
}

#include "game/gcontrolpadmanager.h"

#pragma push
#pragma exceptions on

/* .bss */
gcontrolpadmanager gPadManager;

extern "C" {
s32 blitPool[0x1500];     /* 0x180 blits of 0x38 bytes */
u8 tempBlitPool[0x700];   /* 0x20 blits of 0x38 bytes */
u8 tempQuadPool[0x2400];  /* 0x100 quads of 0x24 bytes */

/* .rodata */
static const char str_TooManyTempBlits[] = "Too Many Temp Blits";
static const char str_TooManyQuads[] = "Too Many Quads";
static const char str_BlitOrderDiffNodes[] = "Attempt to order blits in different nodes";
static const char str_TooManyBlits[] = "Attempt to add too many blits";
static const char str_DrawBlitNoTex[] = "DRAWBLIT COULD NOT LOAD TEX";
}
u32 __OSBusClock : 0x800000F8;
#define GetMs() ((u32)(OSGetTime() / (__OSBusClock / 4 / 1000)))

/* dont_inline keeps gcontrolpadmanager::Initialize out of line, as in the target (it is called twice here). */
#pragma optimize_for_size on
#pragma dont_inline on
void mbInitControlPads(void) {
    f32 t;
    u32 ms;
    gPadManager.mNumActiveControlPads = 0;
    G3DInitPadStatus(0, 0);
    G3DUpdatePadStatus();
    ms = GetMs();
    t = 500.0f + ms;
    while (GetMs() < t) {}
    gPadManager.Initialize();
    t += 500.0f;
    while (GetMs() < t) {}
    gPadManager.Initialize();
}
#pragma pop

extern "C" {

/* ===== auto/text_800B28EC.c ===== */
#pragma push
/* Functions from 0x800B28EC to 0x800B2988, found by decomp-toolkit. */
#include "common.h"

typedef struct MBNODE MBNODE;
typedef struct MBBLIT MBBLIT;

/* One 2D blit. Xbox: struct blitinst (0x38). */
struct MBBLIT {
    /* 0x00 */ s32 flags;
    /* 0x04 */ s32 tex_idx;
    /* 0x08 */ s16 x;
    /* 0x0A */ s16 y;
    /* 0x0C */ u32 z;
    /* 0x10 */ u16 width;
    /* 0x12 */ u16 height;
    /* 0x14 */ u16 s_left;
    /* 0x16 */ u16 s_right;
    /* 0x18 */ u16 t_top;
    /* 0x1A */ u16 t_bot;
    /* 0x1C */ u32 argb[4];
    /* 0x2C */ struct MBBLIT *prev;
    /* 0x30 */ struct MBBLIT *next;
    /* 0x34 */ MBNODE *node;
};

/* The blit-list scene node (mbnode, MB_BLIT_NODE). */
struct MBNODE {
    /* 0x00 */ u8 pad_0x0[0x60];
    /* 0x60 */ s32 flags;
    /* 0x64 */ u8 pad_0x64[0x8];
    /* 0x6C */ s32 index;
    /* 0x70 */ MBBLIT *blit;     /* mbnode.data.blit */
};


void MBBlitSetColor4(void *arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4) {
    M2C_FIELD(arg0, s32 *, 0) = (s32) (M2C_FIELD(arg0, s32 *, 0) | 0x10);
    M2C_FIELD(arg0, s32 *, 0x1C) = arg1;
    M2C_FIELD(arg0, s32 *, 0x20) = arg2;
    M2C_FIELD(arg0, s32 *, 0x24) = arg3;
    M2C_FIELD(arg0, s32 *, 0x28) = arg4;
}

void MBBlitSetAlpha(MBBLIT *arg0, u32 arg1) {
    arg0->flags &= ~0x10;
    arg1 = 0x80 - (arg1 >> 1);
    arg0->argb[0] &= 0xFFFFFF;
    arg0->argb[0] |= arg1 << 24;
}

void MBBlitSetColor(MBBLIT *arg0, u32 arg1) {
    arg0->flags &= ~0x10;
    arg0->argb[0] &= 0xFF000000;
    arg0->argb[0] |= ((arg1 >> 1) & 0x7F7F7F) + 0x10101;
}

s32 MBBlitGetTex(void *arg0) {
    return M2C_FIELD(arg0, s32 *, 4);
}
#pragma pop

/* ===== auto/text_800B2988.c ===== */
#pragma push

typedef struct MBBlitState {
    f32 scale_x;
    f32 scale_y;
    s32 screen_left;
    s32 screen_top;
    s32 screen_width;
    s32 screen_height;
} MBBlitState;

typedef struct MBFrameState {
    u8 _unrecovered00[0x34];
    s32 zmax;
} MBFrameState;

typedef struct MBGlobalState {
    u8 _pad00[0x10];
    MBFrameState *frame_p;
    u8 _pad14[0x1C];
    void *model_p;
    u8 _pad34[4];
    MBBlitState *blit_p;
} MBGlobalState;

extern MBGlobalState *gWinGlobals;

typedef struct BlitGsAlpha {
    /* 0x0 */ u8 mode : 2;
    u8 src : 2;
    u8 unused : 2;
    u8 dst : 2;
    /* 0x1 */ u8 pad_0x1[7];
} BlitGsAlpha;

typedef struct _GXColor {
    u8 r, g, b, a;
} GXColor;
s32 __cvt_fp2unsigned(f32 arg0);
s32 pbTexLoaded(u32 arg0, u16 arg1, s32 arg2);
s32 pbLoadTex(u32 arg0);
void pbPageEnd(s32 arg0);
void pbSetTexture(u32 arg0, s32 arg1);
extern u8 sBlitTexChanged;

extern s32 blit_lasttex;
extern s32 blit_lastflags;
extern s32 blit_lastzflags;
extern s32 tempBlitCount;
extern s32 tempBlitsDrawn;
extern s32 tempQuadCount;
extern s32 tempQuadsDrawn;
extern s32 tempBlitHold;
void pbSPFreeAll(void);
void pbResetDORegs(void);
s32 MBOX_FindTexture_Err(s32 arg0, s32 arg1, s32 arg2);
MBBLIT *MBCreateBlit(MBNODE *arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4, s32 arg5);
void FatalError(const char *fmt, s32 arg1);
extern u8 tempQuadPool[];

MBNODE *MBNewNode(s32, char *, s32);
extern char gIdentityMatrix[];
extern MBNODE *defaultBlitList;
extern MBNODE *gDiag_DE8;
extern MBNODE *gDiag_DEC;

/* .sdata */
f32 HILITE_FRAMES = 150.0f;
s32 blit_lasttex = -1;
s32 blit_lastflags = -1;
s32 blit_lastzflags = -1;

/* .sbss */
f32 HILITE_FRAC;
f32 HILITE_END;
f32 HILITE_END_INV;
MBNODE *defaultBlitList;
MBNODE *gDiag_DE8;
MBNODE *gDiag_DEC;
s32 blitCount;
s32 tempBlitCount;
s32 tempBlitsDrawn;
s32 tempQuadCount;
s32 tempQuadsDrawn;
s32 tempBlitHold;

static inline MBNODE *NewNode_800B3924(void) {
    MBNODE *p = MBNewNode(0, gIdentityMatrix, 0xD);
    if (p != NULL) {
        p->flags = 0;
        p->blit = 0;
        p->index = 0;
    }
    return p;
}
static inline void SetScaledPos_800B3444(MBBLIT *arg0, s32 x, s32 y, f32 z) {
    MBGlobalState *g = gWinGlobals;

    if (arg0->flags & 0x40) {
        x *= 0x10;
    } else {
        x *= g->blit_p->scale_x;
    }
    arg0->x = x;
    if (arg0->flags & 0x40) {
        y *= 0x10;
    } else {
        y *= g->blit_p->scale_y;
    }
    arg0->y = y;
    if (z >= 0.0) {
        s32 w = 32.0 * z;
        arg0->z = __cvt_fp2unsigned(w);
    }
}
#pragma push
#pragma optimize_for_size on
s32 mbInitBlitEntry(MBBLIT *arg0, s32 arg1, s32 arg2) {
    void mbBlitProject(MBBLIT *, s32, s32);
    void *MBRomTexPtr(s32);
    s32 old;
    s32 w;
    s32 h;
    s32 cur;
    s32 nw;
    s32 nh;
    s32 fx;
    s32 fy;
    f32 scale;
    void *info;

    fx = 0;
    fy = 0;
    old = arg0->tex_idx;
    if (arg1 >= 0) {
        cur = arg1;
    } else {
        cur = arg0->tex_idx;
    }
    cur += arg2;
    arg0->tex_idx = cur;
    if (cur == old) {
        return old;
    }
    if (arg0->flags & 0x400) {
        fx = -1;
    }
    if (arg0->flags & 0x800) {
        fy = -1;
    }
    if (fx == -1 || fy == -1) {
        mbBlitProject(arg0, fx, fy);
    }
    if (old >= 0) {
        info = MBRomTexPtr(old);
        w = M2C_FIELD(info, u16 *, 0xA);
        h = M2C_FIELD(info, u16 *, 0xC);
    } else {
        w = 1;
        h = 1;
    }
    info = MBRomTexPtr(cur);
    nw = M2C_FIELD(info, u16 *, 0xA);
    nh = M2C_FIELD(info, u16 *, 0xC);
    if (w != nw) {
        scale = (f32)nw / (f32)w;
        arg0->s_left = arg0->s_left * scale + 0.5;
        arg0->s_right = arg0->s_right * scale + 0.5;
    }
    if (h != nh) {
        scale = (f32)nh / (f32)h;
        arg0->t_top = arg0->t_top * scale + 0.5;
        arg0->t_bot = arg0->t_bot * scale + 0.5;
    }
    return old;
}
#pragma pop
#pragma push
#pragma optimize_for_size on
void mbBlitSetupVerts(MBBLIT *arg0, f32 u0, f32 u1, f32 v0, f32 v1) {
    void *MBRomTexPtr(s32);
    void *info;
    s16 t;
    f32 w;
    f32 h;

    info = MBRomTexPtr(*(s32 *)((u8 *)arg0 + 4));
    if (arg0->flags & 0x20) {
        t = u0;
        u0 = u1;
        u1 = t;
    }
    if (arg0->flags & 0x80) {
        t = v0;
        v0 = v1;
        v1 = t;
    }
    w = M2C_FIELD(info, u16 *, 0xA);
    h = M2C_FIELD(info, u16 *, 0xC);
    if (u0 >= 0.0f) {
        M2C_FIELD(arg0, s16 *, 0x14) = 16.0 * (u0 * w) + 0.5;
    }
    if (u1 >= 0.0f) {
        M2C_FIELD(arg0, s16 *, 0x16) = 16.0 * (u1 * w) + 0.5;
    }
    if (v0 >= 0.0f) {
        M2C_FIELD(arg0, s16 *, 0x18) = 16.0 * (v0 * h) + 0.5;
    }
    if (v1 >= 0.0f) {
        M2C_FIELD(arg0, s16 *, 0x1A) = 16.0 * (v1 * h) + 0.5;
    }
}
#pragma pop
void mbBlitCalcRect(MBBLIT *arg0, s32 *arg1, s32 *arg2, f32 *arg3) {
    MBGlobalState *g = gWinGlobals;
    s32 v;
    s32 res;
    f32 r;

    if (arg1 != NULL) {
        v = arg0->x;
        r = v >= 0 ? 0.5 : -0.5;
        if (arg0->flags & 0x40) {
            res = v << 4;
        } else {
            res = r + v / g->blit_p->scale_x;
        }
        *arg1 = res;
    }
    if (arg2 != NULL) {
        v = arg0->y;
        r = v >= 0 ? 0.5 : -0.5;
        if (arg0->flags & 0x40) {
            res = v << 4;
        } else {
            res = r + v / g->blit_p->scale_y;
        }
        *arg2 = res;
    }
    if (arg3 != NULL) {
        r = (u32)arg0->z;
        r *= 0.03125;
        *arg3 = r;
    }
}

void mbBlitCalcWidth(MBBLIT *arg0, s32 arg1, s32 arg2, f32 arg3) {
    MBGlobalState *g = gWinGlobals;
    s32 v;

    if (arg0->flags & 0x40) {
        v = arg1 * 0x10;
    } else {
        v = arg1 * g->blit_p->scale_x;
    }
    arg0->x = v;
    if (arg0->flags & 0x40) {
        v = arg2 * 0x10;
    } else {
        v = arg2 * g->blit_p->scale_y;
    }
    arg0->y = v;
    if (arg3 >= 0.0) {
        s32 w = 32.0 * arg3;
        arg0->z = __cvt_fp2unsigned(w);
    }
}

void mbBlitCvtCoord(MBBLIT *arg0, f32 arg1) {
    if (arg1 >= 0.0) {
        s32 v = 32.0 * arg1;
        arg0->z = __cvt_fp2unsigned(v);
    } else {
        s32 v = arg1;
        arg0->z = v + 0x1000000;
    }
}

void mbBlitCalcY(MBBLIT *arg0, s32 arg1) {
    MBGlobalState *g = gWinGlobals;
    s32 v;

    if (arg0->flags & 0x40) {
        v = arg1 * 0x10;
    } else {
        v = arg1 * g->blit_p->scale_y;
    }
    arg0->y = v;
}

void mbBlitCalcClip(MBBLIT *arg0, f32 arg1, f32 arg2) {
    f32 f;
    u16 v;
    f64 w;
    f64 h;

    if (arg1 > 0.0) {
        v = arg0->width;
        w = 0.5 + v * arg1;
        f = (s32)w;
        if (arg0->flags & 0x1000) {
            arg0->x -= (s32)(0.5 * (f - v));
        }
        arg0->width = f;
    }
    if (arg2 > 0.0) {
        v = arg0->height;
        h = 0.5 + v * arg2;
        f = (s32)h;
        if (arg0->flags & 0x1000) {
            arg0->y -= (s32)(0.5 * (f - v));
        }
        arg0->height = f;
    }
}

void mbBlitCalcX(MBBLIT *arg0, s32 *arg1, s32 *arg2) {
    MBGlobalState *g = gWinGlobals;
    s32 v;

    if (arg1 != NULL) {
        v = arg0->width;
        if (arg0->flags & 0x40) {
            v = v >> 4;
        } else {
            v = v / g->blit_p->scale_x;
        }
        *arg1 = v;
    }
    if (arg2 != NULL) {
        v = arg0->height;
        if (arg0->flags & 0x140) {
            v = v >> 4;
        } else {
            v = v / g->blit_p->scale_y;
        }
        *arg2 = v;
    }
}

void *MBRomTexPtr(s32);
void mbBlitProject(MBBLIT *arg0, s32 arg1, s32 arg2) {
    MBGlobalState *g;
    s32 flags;
    void *info;

    flags = 0;
    g = gWinGlobals;
    if (arg1 < 0 || arg2 < 0) {
        info = MBRomTexPtr(*(s32 *)((u8 *)arg0 + 4));
        if (arg1 < 0) {
            arg1 = M2C_FIELD(info, u16 *, 0xA);
            if ((M2C_FIELD(info, u16 *, 2) & 1) && !(arg0->flags & 0x01000000)) {
                arg1 <<= 1;
            }
            flags |= 0x400;
        }
        if (arg2 < 0) {
            arg2 = M2C_FIELD(info, u16 *, 0xC);
            if ((M2C_FIELD(info, u16 *, 2) & 1) && !(arg0->flags & 0x01000000)) {
                arg2 <<= 1;
            }
            flags |= 0x800;
        }
    }
    if (arg1 != 0) {
        if (arg0->flags & 0x40) {
            arg1 <<= 4;
        } else {
            arg1 = arg1 * g->blit_p->scale_x;
        }
        arg0->width = arg1;
        arg0->flags &= ~0x400;
    }
    if (arg2 != 0) {
        if (arg0->flags & 0x140) {
            arg2 <<= 4;
        } else {
            arg2 = arg2 * g->blit_p->scale_y;
        }
        arg0->height = arg2;
        arg0->flags &= ~0x800;
    }
    arg0->flags |= flags;
}

s32 mbBlitReset33F8(s32 *arg0) {
    if (*arg0 & 1) {
        return 1;
    }
    return 0;
}

void mbBlitInit3414(s32 *arg0, s32 arg1) {
    if (arg1 != 0) {
        *arg0 |= 1;
        return;
    }
    *arg0 &= 0xFFFFFFFE;
}

s32 mbBlitStub343C(s32 *arg0) {
    return *arg0;
}

static inline void Swap_800B3444(u16 *a, u16 *b) {
    s16 t = *(s16 *)a;
    *a = *b;
    *b = t;
}
#pragma push
#pragma optimize_for_size on
s32 mbBlitUpdateEntry(MBBLIT *arg0, s32 arg1, s32 arg2) {
    s32 diff;
    s32 old;
    s32 sx;
    s32 sy;
    s32 w;
    s32 h;
    f32 f = -1.0f;

    old = arg0->flags;
    arg1 = arg0->flags & arg1;
    arg1 |= arg2;
    diff = arg1 ^ arg0->flags;
    if (diff == 0) {
        return old;
    }
    if (diff & 0x140) {
        mbBlitCalcRect(arg0, &sx, &sy, NULL);
        mbBlitCalcX(arg0, &w, &h);
        arg0->flags = arg1;
        SetScaledPos_800B3444(arg0, sx, sy, f);
        mbBlitProject(arg0, w, h);
    } else {
        arg0->flags = arg1;
    }
    if (diff & 0x20) {
        Swap_800B3444((u16 *)((u8 *)arg0 + 0x14), (u16 *)((u8 *)arg0 + 0x16));
    }
    if (diff & 0x80) {
        Swap_800B3444((u16 *)((u8 *)arg0 + 0x18), (u16 *)((u8 *)arg0 + 0x1A));
    }
    arg0->flags = arg1;
    return old;
}
MBBLIT *MBNewTempBlit(s32 arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4) {
    extern u8 tempBlitPool[];
    s32 *p;
    f32 f = 1.0f;

    if (tempBlitCount >= 0x20) {
        FatalError(str_TooManyTempBlits, 0x800000);
    }
    tempBlitCount++;
    p = (s32 *)(tempBlitPool + (tempBlitCount - 1) * 0x38);
    p[0] = 0;
    p[11] = 0;
    p[12] = 0;
    p[1] = -1;
    p[7] = 0x80808080;
    p[8] = 0x80808080;
    p[9] = 0x80808080;
    p[10] = 0x80808080;
    mbInitBlitEntry((MBBLIT *)p, arg0, 0);
    SetScaledPos_800B3444((MBBLIT *)p, arg1, arg2, f);
    mbBlitProject((MBBLIT *)p, arg3, arg4);
    mbBlitSetupVerts((MBBLIT *)p, 0.0f, 1.0f, 0.0f, 1.0f);
    return (MBBLIT *)p;
}

#pragma pop
void *MBNewTempQuad(void) {
    s32 *p;
    if (tempQuadCount >= 0x100) {
        FatalError(str_TooManyQuads, 0x800000);
    }
    tempQuadCount++;
    p = (s32 *)(tempQuadPool + (tempQuadCount - 1) * 0x24);
    p[0] = 0;
    p[11] = 0;
    p[12] = 0;
    p[1] = -1;
    p[7] = 0x80808080;
    p[8] = 0x80808080;
    p[9] = 0x80808080;
    p[10] = 0x80808080;
    return tempQuadPool + (tempQuadCount - 1) * 0x24;
}

void ErrorPrintf(const char *fmt, ...);

#pragma push
#pragma optimize_for_size on
void mbNewBlitSized(s32 arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4) {
    MBCreateBlit(0, MBOX_FindTexture_Err(arg0, 0, 1), arg1, arg2, arg3, arg4);
}

void MBNewBlit(s32 arg0, s32 arg1, s32 arg2) {
    MBCreateBlit(0, MBOX_FindTexture_Err(arg0, 0, 1), arg1, arg2, -1, -1);
}

void *memset(void *, int, unsigned long);
extern s32 blitPool[];
extern s32 blitCount;
void MBInitBlits(s32 arg0) {
    memset(blitPool, 0, 0x5400);
    blitPool[1] = -1;
    blitCount = 0;
    if (arg0 != 0) {
        gDiag_DEC = NewNode_800B3924();
        gDiag_DEC->flags |= 4;
        defaultBlitList = NewNode_800B3924();
        defaultBlitList->flags |= 4;
        gDiag_DE8 = NewNode_800B3924();
        gDiag_DE8->flags |= 4;
    } else {
        gDiag_DEC = NULL;
        defaultBlitList = NULL;
        gDiag_DE8 = NULL;
    }
    tempQuadCount = 0;
    tempQuadsDrawn = 0;
    tempBlitCount = 0;
    tempBlitsDrawn = 0;
    tempBlitHold = 0;
}

#pragma pop
static inline s32 *Alloc_800B3AFC(void) {
    s32 *p;
    s32 n = blitCount;
    s32 i;

    for (i = 0; i < n; i++) {
        if (*(s32 *)((u8 *)blitPool + i * 0x38) & 2) {
            break;
        }
    }
    if (i >= 0x17F) {
        FatalError(str_TooManyBlits, 0x800000);
        return NULL;
    }
    if (i >= n) {
        blitCount++;
    }
    p = (s32 *)((u8 *)blitPool + i * 0x38);
    p[0] = 0;
    p[11] = 0;
    p[12] = 0;
    p[1] = -1;
    p[7] = 0x80808080;
    p[8] = 0x80808080;
    p[9] = 0x80808080;
    p[10] = 0x80808080;
    return p;
}
void MBBlitOrder(MBBLIT *arg0, MBBLIT *arg1) {
    if (arg0->node != arg1->node) {
        ErrorPrintf(str_BlitOrderDiffNodes);
        return;
    }
    if (arg1->prev != NULL) {
        arg1->prev->next = arg1->next;
        if (arg1->next != NULL) {
            arg1->next->prev = arg1->prev;
        }
    } else {
        arg1->node->blit = arg1->next;
        if (arg1->next != NULL) {
            arg1->next->prev = NULL;
        }
    }
    arg1->next = arg0->next;
    if (arg1->next != NULL) {
        arg1->next->prev = arg1;
    }
    arg1->prev = arg0;
    arg0->next = arg1;
}

#pragma push
#pragma optimize_for_size on
MBBLIT *MBCreateBlit(MBNODE *arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4, s32 arg5) {
    MBBLIT *q;
    s32 *p;
    f32 f = 1.0f;

    if (arg0 == NULL) {
        arg0 = (MBNODE *)defaultBlitList;
    }
    p = Alloc_800B3AFC();
    if (p == NULL) {
        return NULL;
    }
    if (arg0->blit != NULL) {
        q = arg0->blit;
        while (q->next != NULL) {
            q = q->next;
        }
        q->next = (MBBLIT *)p;
        ((MBBLIT *)p)->prev = q;
    } else {
        arg0->blit = (MBBLIT *)p;
        ((MBBLIT *)p)->prev = NULL;
    }
    ((MBBLIT *)p)->node = arg0;
    mbInitBlitEntry((MBBLIT *)p, arg1, 0);
    SetScaledPos_800B3444((MBBLIT *)p, arg2, arg3, f);
    mbBlitProject((MBBLIT *)p, arg4, arg5);
    mbBlitSetupVerts((MBBLIT *)p, 0.0f, 1.0f, 0.0f, 1.0f);
    return (MBBLIT *)p;
}
#pragma pop

s32 MBRemoveBlit(MBBLIT *node) {
    if (node == NULL || node->node == NULL) {
        return 0;
    }
    node->flags = 2;
    if (node->prev != NULL) {
        node->prev->next = node->next;
        if (node->next != NULL) {
            node->next->prev = node->prev;
        }
    } else {
        node->node->blit = node->next;
        if (node->next != NULL) {
            node->next->prev = NULL;
        }
    }
    node->next = NULL;
    return 0;
}

extern s32 blitPool[];
extern s32 blitCount;
extern u8 tempBlitPool[];

static inline void ScaleObj_800B3DEC(MBBLIT *o, f32 sx, f32 sy) {
    if (!(o->flags & 2) && !(o->flags & 0x40)) {
        o->x = (s16)(s32)(0.5 + o->x * sx);
        o->y = (s16)(s32)(0.5 + o->y * sy);
        o->width = 0.5 + o->width * sx;
        if (!(o->flags & 0x100)) {
            o->height = 0.5 + o->height * sy;
        }
    }
}

#pragma push
#pragma optimize_for_size on
void MBBlitUpdateWindow(f32 sx, f32 sy) {
    s32 i;

    for (i = 0; i < blitCount; i++) {
        ScaleObj_800B3DEC((MBBLIT *)((u8 *)blitPool + i * 0x38), sx, sy);
    }
    for (i = 0; i < tempBlitCount; i++) {
        ScaleObj_800B3DEC((MBBLIT *)(tempBlitPool + i * 0x38), sx, sy);
    }
}
#pragma pop
void MBResetBlits(void) {
    if (tempBlitHold == 0) {
        tempBlitCount = tempQuadCount = 0;
    }
    tempBlitsDrawn = tempQuadsDrawn = 0;
}

float floorf(float x);
void DrawBlit(struct MBBLIT *b);
void DrawBlitFlatQuad(void *);
extern u32 pbLoad;
extern f32 HILITE_FRAMES;
extern f32 HILITE_FRAC;
extern f32 HILITE_END;
extern f32 HILITE_END_INV;
extern s32 mbFrameCounters[];
extern u8 tempBlitPool[];
#pragma push
#pragma optimize_for_size on
s32 MBDrawBlits(MBNODE *arg0) {
    MBGlobalState *g = gWinGlobals;
    MBBLIT *node;
    f32 t;
    f32 q;
    s32 i;

    if (arg0->blit == NULL && arg0 != (MBNODE *)gDiag_DE8) {
        return 0;
    }
    blit_lasttex = -1;
    blit_lastflags = -1;
    blit_lastzflags = -1;
    HILITE_END = g->blit_p->screen_width + g->blit_p->screen_height;
    HILITE_END_INV = 1.0 / HILITE_END;
    q = (t = pbLoad) / HILITE_FRAMES;
    t -= HILITE_FRAMES * floorf(q);
    HILITE_FRAC = t / HILITE_FRAMES;
    for (node = arg0->blit; node != NULL; node = node->next) {
        if (!(node->flags & 1)) {
            mbFrameCounters[10]++;
            DrawBlit((struct MBBLIT *)node);
        }
    }
    if (arg0 == (MBNODE *)gDiag_DE8) {
        for (i = 0; i < tempQuadCount; i++) {
            DrawBlitFlatQuad(tempQuadPool + i * 0x24);
        }
        tempQuadsDrawn = 1;
    }
    if (arg0 == (MBNODE *)gDiag_DE8) {
        for (i = 0; i < tempBlitCount; i++) {
            DrawBlit((struct MBBLIT *)(tempBlitPool + i * 0x38));
        }
        tempBlitsDrawn = 1;
    }
    blit_lasttex = -1;
    blit_lastflags = -1;
    blit_lastzflags = -1;
    pbSPFreeAll();
    pbResetDORegs();
    return 0;
}
#pragma pop

void mbBlitSetPage(void) {
    blit_lasttex = -1;
    blit_lastflags = -1;
    blit_lastzflags = -1;
    pbSPFreeAll();
    pbResetDORegs();
}

void mbBlitGetPage(void) {
    blit_lasttex = -1;
    blit_lastflags = -1;
    blit_lastzflags = -1;
}

static inline void PosVertex_800B4254(f32 x, f32 y, f32 z) {
    *(volatile f32 *)0xCC008000 = x;
    *(volatile f32 *)0xCC008000 = y;
    *(volatile f32 *)0xCC008000 = z;
}

static inline void Vertex_800B448C(f32 x, f32 y, f32 z, u32 col, s32 shade, f32 u, f32 v) {
    s32 a = (col >> 23) & 0x1FE;

    if (a > 0xFF) {
        a = 0xFF;
    }
    *(volatile f32 *)0xCC008000 = x;
    *(volatile f32 *)0xCC008000 = y;
    *(volatile f32 *)0xCC008000 = z;
    *(volatile u8 *)0xCC008000 = ((col >> 16) & 0xFF) + shade;
    *(volatile u8 *)0xCC008000 = ((col >> 8) & 0xFF) + shade;
    *(volatile u8 *)0xCC008000 = (col & 0xFF) + shade;
    *(volatile u8 *)0xCC008000 = a;
    *(volatile f32 *)0xCC008000 = u;
    *(volatile f32 *)0xCC008000 = v;
}

static inline void TexVertex_800B448C(f32 x, f32 y, f32 z, f32 u, f32 v) {
    *(volatile f32 *)0xCC008000 = x;
    *(volatile f32 *)0xCC008000 = y;
    *(volatile f32 *)0xCC008000 = z;
    *(volatile f32 *)0xCC008000 = u;
    *(volatile f32 *)0xCC008000 = v;
}

#pragma push
#pragma optimize_for_size on
void DrawBlitFlatQuad(void *arg0) {
    void SetMultiPassTextureParams(s32);
    void SetCullMode(s32);
    void SetPerspectiveMode(s32);
    void SetViewportHeight(f32);
    void SetVertexFormat(s32);
    void PSMTXIdentity(void *);
    void GXLoadPosMtxImm(void *, s32);
    void GXSetChanMatColor(s32, GXColor *);
    void GXBegin(s32, s32, s32);
    MBBLIT *o = (MBBLIT *)arg0;
    MBGlobalState *g = gWinGlobals;
    u8 unused0[0x5C];
    f32 mtx[3][4];
    GXColor c;
    GXColor matColor;
    u8 unused1[0x24];
    u32 col;
    s32 a;
    u8 r;
    u8 b;
    u8 gr;
    f32 y1, z, x0, y0, x1;

    SetMultiPassTextureParams(3);
    SetCullMode(0);
    SetPerspectiveMode(0);
    SetViewportHeight(1.0f);
    SetVertexFormat(3);
    PSMTXIdentity(mtx);
    GXLoadPosMtxImm(mtx, 0);
    x0 = (f32)(o->x * 2) / (f32)g->blit_p->screen_width - 1.0f;
    x1 = (f32)((o->x + o->width) * 2) / (f32)g->blit_p->screen_width - 1.0f;
    y0 = 1.0f - (f32)(o->y * 2) / (f32)g->blit_p->screen_height;
    y1 = 1.0f - (f32)((o->y + o->height) * 2) / (f32)g->blit_p->screen_height;
    z = (f32)(o->z * 2) / (f32)M2C_FIELD(M2C_FIELD(g, void **, 0x10), s32 *, 0x34) - 1.0f;
    col = o->argb[0];
    r = col >> 16;
    gr = col >> 8;
    b = col;
    a = (col >> 23) & 0x1FE;
    if (a == 0x100) {
        a--;
    }
    c.r = r;
    c.g = gr;
    c.b = b;
    c.a = a;
    matColor = c;
    GXSetChanMatColor(4, &matColor);
    GXBegin(0x98, 0, 4);
    PosVertex_800B4254(x0, y0, z);
    PosVertex_800B4254(x0, y1, z);
    PosVertex_800B4254(x1, y0, z);
    PosVertex_800B4254(x1, y1, z);
}

typedef union {
    u8 u8;
    u16 u16;
    u32 u32;
    u64 u64;
    s8 s8;
    s16 s16;
    s32 s32;
    s64 s64;
    f32 f32;
    f64 f64;
} PPCWGPipe;

volatile PPCWGPipe GXWGFifo : 0xCC008000;

#pragma push
#pragma optimize_for_size on
void DrawBlit(MBBLIT* b) {
    void pbBlitSetTexture(u32);
    void pbBlitSetDrawRegs(s32, s32, s32);
    s32 mbBlitCalcLight(s32, s32);
    void SetMultiPassTextureParams(s32);
    void SetCullMode(s32);
    void SetPerspectiveMode(s32);
    void SetViewportHeight(f32);
    void SetVertexFormat(s32);
    void pbGetCurrentTextureDim(s32 *, s32 *);
    void PSMTXIdentity(void *);
    void GXLoadPosMtxImm(void *, s32);
    void GXSetChanMatColor(s32, void *);
    void GXBegin(s32, s32, u16);
    extern s32 pb_draw_count;
    MBGlobalState* window;
    u8 unused[84];
    s32 textureWidth;
    s32 textureHeight;
    f32 matrix[3][4];
    s32 x0i;
    s32 y0i;
    s32 flags;
    s32 x1i;
    s32 y1i;
    s32 lightX;
    s32 lightY;
    s32 light;
    f32 x0;
    f32 x1;
    f32 v0;
    f32 v1;
    f32 u0;
    f32 u1;
    f32 y1;
    f32 z;
    f32 y0;
    GXColor channelColor;
    GXColor materialColor;
    u8 unused2[60];
    u8* modelTable;
    u8* modelRecord;
    s32 modelIndex;
    s32 texture;
    s32 drawMode;

    window = (MBGlobalState *)gWinGlobals;
    texture = b->tex_idx;
    modelIndex = texture >> 16;
    /* Typed info indexing currently changes exact DrawBlit: direct 74 words,
     * local entry pointer 9 words, both original locals +1 instruction.
     * Keep the measured raw row addressing until its value web is recovered. */
    modelTable = (u8*)window->model_p;
    if (*(s32*)((modelRecord = modelTable + modelIndex * 16) + 16) != 0) {
        return;
    }

    flags = b->flags;
    drawMode = *(s32*)(*(u8**)((u8*)window + 64) + 692);
    pbBlitSetTexture(texture);
    pbBlitSetDrawRegs(flags, 0, drawMode);

    x0i = b->x + window->blit_p->screen_left;
    x1i = x0i + (u16)b->width;
    y0i = b->y + window->blit_p->screen_top;
    y1i = y0i + (u16)b->height;

    SetMultiPassTextureParams(0);
    SetCullMode(0);
    SetPerspectiveMode(0);
    SetViewportHeight(1.0f);
    PSMTXIdentity(matrix);
    GXLoadPosMtxImm(matrix, 0);

    pbGetCurrentTextureDim(&textureWidth, &textureHeight);
    u0 = ((f32)((s32)b->s_left + 8) / (f32)textureWidth) / 16.0f;
    u1 = ((f32)((s32)b->s_right - 8) / (f32)textureWidth) / 16.0f;
    v0 = ((f32)((s32)b->t_top + 8) / (f32)textureHeight) / 16.0f;
    v1 = ((f32)((s32)b->t_bot - 8) / (f32)textureHeight) / 16.0f;

    x0 = (f32)(b->x * 2) / (f32)window->blit_p->screen_width - 1.0f;
    x1 = (f32)((b->x + (u16)b->width) * 2) /
             (f32)window->blit_p->screen_width - 1.0f;
    y0 = 1.0f - (f32)(b->y * 2) /
             (f32)window->blit_p->screen_height;
    y1 = 1.0f - (f32)((b->y + (u16)b->height) * 2) /
             (f32)window->blit_p->screen_height;
    z = (f32)(b->z * 2) /
            (f32)window->frame_p->zmax - 1.0f;

    if ((flags & 0x10) != 0) {
        light = 0;
        SetVertexFormat(0);
        GXBegin(0x98, 0, 4);

        flags &= 0x4000;
        if (flags != 0) {
            light = mbBlitCalcLight(
                lightX = x0i - window->blit_p->screen_left,
                lightY = window->blit_p->screen_height -
                         (y0i - window->blit_p->screen_top));
        }
        {
            s32 color;
            s32 red;
            s32 alpha;
            s32 green;
            s32 blue;
            color = b->argb[0];
            alpha = (color >> 23) & 0x1FE;
            red = ((color >> 16) & 0xFF) + light;
            green = ((color >> 8) & 0xFF) + light;
            blue = (color & 0xFF) + light;
            if (alpha > 255) {
                alpha = 255;
            }
            GXWGFifo.f32 = x0;
            GXWGFifo.f32 = y0;
            GXWGFifo.f32 = z;
            GXWGFifo.u8 = red;
            GXWGFifo.u8 = green;
            GXWGFifo.u8 = blue;
            GXWGFifo.u8 = alpha;
            GXWGFifo.f32 = u0;
            GXWGFifo.f32 = v0;
        }

        if (flags != 0) {
            light = mbBlitCalcLight(x1i - window->blit_p->screen_left, lightY);
        }
        {
            s32 color;
            s32 red;
            s32 green;
            s32 blue;
            s32 alpha;
            color = b->argb[1];
            alpha = (color >> 23) & 0x1FE;
            red = ((color >> 16) & 0xFF) + light;
            green = ((color >> 8) & 0xFF) + light;
            blue = (color & 0xFF) + light;
            if (alpha > 255) {
                alpha = 255;
            }
            GXWGFifo.f32 = x1;
            GXWGFifo.f32 = y0;
            GXWGFifo.f32 = z;
            GXWGFifo.u8 = red;
            GXWGFifo.u8 = green;
            GXWGFifo.u8 = blue;
            GXWGFifo.u8 = alpha;
            GXWGFifo.f32 = u1;
            GXWGFifo.f32 = v0;
        }

        if (flags != 0) {
            light = mbBlitCalcLight(
                lightX = x0i - window->blit_p->screen_left,
                lightY = window->blit_p->screen_height -
                         (y1i - window->blit_p->screen_top));
        }
        {
            s32 color;
            s32 red;
            s32 green;
            s32 blue;
            s32 alpha;
            color = b->argb[2];
            alpha = (color >> 23) & 0x1FE;
            red = ((color >> 16) & 0xFF) + light;
            green = ((color >> 8) & 0xFF) + light;
            blue = (color & 0xFF) + light;
            if (alpha > 255) {
                alpha = 255;
            }
            GXWGFifo.f32 = x0;
            GXWGFifo.f32 = y1;
            GXWGFifo.f32 = z;
            GXWGFifo.u8 = red;
            GXWGFifo.u8 = green;
            GXWGFifo.u8 = blue;
            GXWGFifo.u8 = alpha;
            GXWGFifo.f32 = u0;
            GXWGFifo.f32 = v1;
        }

        if (flags != 0) {
            light = mbBlitCalcLight(x1i - window->blit_p->screen_left, lightY);
        }
        {
            s32 color;
            s32 red;
            s32 green;
            s32 blue;
            s32 alpha;
            color = b->argb[3];
            alpha = (color >> 23) & 0x1FE;
            red = ((color >> 16) & 0xFF) + light;
            green = ((color >> 8) & 0xFF) + light;
            blue = (color & 0xFF) + light;
            if (alpha > 255) {
                alpha = 255;
            }
            GXWGFifo.f32 = x1;
            GXWGFifo.f32 = y1;
            GXWGFifo.f32 = z;
            GXWGFifo.u8 = red;
            GXWGFifo.u8 = green;
            GXWGFifo.u8 = blue;
            GXWGFifo.u8 = alpha;
            GXWGFifo.f32 = u1;
            GXWGFifo.f32 = v1;
        }
    } else {
        SetVertexFormat(2);
        {
            s32 color;
            s32 red;
            s32 green;
            s32 blue;
            s32 alpha;
            color = b->argb[0];
            alpha = (color >> 23) & 0x1FE;
            red = (color >> 16) & 0xFF;
            green = (color >> 8) & 0xFF;
            blue = color & 0xFF;
            if (alpha == 256) {
                alpha--;
            }
            channelColor.r = red;
            channelColor.g = green;
            channelColor.b = blue;
            channelColor.a = alpha;
            materialColor = channelColor;
            GXSetChanMatColor(4, &materialColor);
        }

        GXBegin(0x98, 0, 4);
        GXWGFifo.f32 = x0;
        GXWGFifo.f32 = y0;
        GXWGFifo.f32 = z;
        GXWGFifo.f32 = u0;
        GXWGFifo.f32 = v0;
        GXWGFifo.f32 = x0;
        GXWGFifo.f32 = y1;
        GXWGFifo.f32 = z;
        GXWGFifo.f32 = u0;
        GXWGFifo.f32 = v1;
        GXWGFifo.f32 = x1;
        GXWGFifo.f32 = y0;
        GXWGFifo.f32 = z;
        GXWGFifo.f32 = u1;
        GXWGFifo.f32 = v0;
        GXWGFifo.f32 = x1;
        GXWGFifo.f32 = y1;
        GXWGFifo.f32 = z;
        GXWGFifo.f32 = u1;
        GXWGFifo.f32 = v1;
    }

    pb_draw_count++;
}
#pragma pop


s32 mbBlitCalcLight(s32 arg0, s32 arg1) {
    extern f32 HILITE_FRAC;
    extern f32 HILITE_END_INV;
    f32 s;
    f32 h;
    f32 v;

    s = HILITE_END_INV * (f32)(arg0 + arg1);
    h = 7.0 * HILITE_FRAC;
    if (s < 0.5) {
        if (h < 1.0) {
            v = h - 4.0 * s;
        } else if (h < 2.0) {
            v = 2.0 * (s * (h - 3.0)) + 1.0;
        } else if (h < 3.0) {
            v = 2.0 * ((3.0 - h) * (0.5 - s)) + 2.0 * ((h - 2.0) * s);
        } else if (h < 4.0) {
            v = 2.0 * s + 2.0 * ((3.0 - h) * (0.5 - s));
        } else if (h < 5.0) {
            v = 2.0 * ((3.0 - h) * (0.5 - s)) + 2.0 * ((5.0 - h) * s);
        } else {
            v = 0.0f;
        }
    } else {
        s = 1.0 - s;
        if (h < 2.0) {
            v = 0.0f;
        } else if (h < 3.0) {
            v = 2.0 * ((h - 4.0) * (0.5 - s)) + 2.0 * ((h - 2.0) * s);
        } else if (h < 4.0) {
            v = 2.0 * s + 2.0 * ((h - 4.0) * (0.5 - s));
        } else if (h < 5.0) {
            v = 2.0 * ((h - 4.0) * (0.5 - s)) + 2.0 * ((5.0 - h) * s);
        } else if (h < 6.0) {
            v = 2.0 * (s * (4.0 - h)) + 1.0;
        } else {
            v = (7.0 - h) - 4.0 * s;
        }
    }
    v *= 127.0;
    return (f32)(v < 0.0 ? 0.0 : (v > 127.0 ? 127.0 : v));
}

void GXSetBlendMode(s32 type, s32 src_factor, s32 dst_factor, s32 op);
void GXSetAlphaCompare(u32 comp0, u8 ref0, u32 op, u32 comp1, u8 ref1);
void GXSetZMode(u8 compare_enable, s32 func, u8 update_enable);
void GXSetZCompLoc(u8 before_tex);
void *memset(void *, int, u32);
#pragma optimize_for_size on
void pbBlitSetDrawRegs(u32 arg0, u32 arg1) {
    BlitGsAlpha unused0;
    BlitGsAlpha blend;
    BlitGsAlpha unused1;
    u8 update;

    if (arg0 != blit_lastflags || arg1 != blit_lastzflags) {
        GXSetBlendMode(1, 4, 5, 0);
        GXSetZCompLoc(0);
        GXSetAlphaCompare(4, 2, 1, 4, 2);
        GXSetZMode(1, 6, 1);
        memset(&blend, 0, sizeof(blend));
        blit_lastflags = arg0;
        blit_lastzflags = arg1;
        if (arg0 & 0x10000) {
            blend.mode = 0;
            blend.src = 1;
            blend.dst = 1;
            GXSetAlphaCompare(2, 0, 1, 2, 0);
            GXSetBlendMode(1, 4, 5, 0);
        } else if (arg0 & 0x20000) {
            blend.mode = 0;
            blend.src = 1;
            blend.dst = 1;
            GXSetAlphaCompare(2, 0xFF, 1, 2, 0xFF);
            GXSetBlendMode(1, 4, 5, 0);
        } else if (arg0 & 0x40000) {
            blend.mode = 0;
            blend.src = 2;
            blend.dst = 2;
            GXSetAlphaCompare(7, 0, 1, 7, 0);
            GXSetBlendMode(1, 4, 0, 0);
        } else {
            GXSetAlphaCompare(4, 2, 1, 4, 2);
            if (arg1 & 0x800000) {
                blend.mode = 0;
                blend.src = 2;
                blend.dst = 1;
                GXSetBlendMode(1, 4, 1, 0);
            } else if (arg0 & 0x200000) {
                blend.mode = 1;
                blend.src = 2;
                blend.dst = 2;
                GXSetBlendMode(1, 0, 4, 0);
            } else {
                blend.mode = 0;
                blend.src = 1;
                blend.dst = 1;
                GXSetBlendMode(1, 4, 5, 0);
            }
            if (arg0 & 0x100000) {
                switch (blend.mode) {
                case 0:
                    switch (blend.src) {
                    case 1:
                        switch (blend.dst) {
                        case 1:
                            GXSetBlendMode(1, 1, 0, 0);
                            break;
                        case 2:
                            GXSetBlendMode(1, 1, 3, 0);
                            break;
                        }
                        break;
                    case 2:
                        switch (blend.dst) {
                        case 1:
                            GXSetBlendMode(1, 1, 1, 0);
                            break;
                        case 2:
                            GXSetBlendMode(1, 1, 0, 0);
                            break;
                        }
                        break;
                    }
                    break;
                case 1:
                    switch (blend.src) {
                    case 1:
                        switch (blend.dst) {
                        case 1:
                            GXSetBlendMode(1, 0, 1, 0);
                            break;
                        case 2:
                            GXSetBlendMode(1, 0, 0, 0);
                            break;
                        }
                        break;
                    case 2:
                        switch (blend.dst) {
                        case 1:
                            GXSetBlendMode(1, 2, 1, 0);
                            break;
                        case 2:
                            GXSetBlendMode(1, 0, 1, 0);
                            break;
                        }
                        break;
                    }
                    break;
                }
            }
        }
        if (arg1 & 0x80) {
            update = 0;
        } else {
            update = 1;
        }
        if ((arg1 & 0x40) || (arg0 & 0x2000)) {
            GXSetZMode(1, 7, update);
        } else {
            GXSetZMode(1, 6, update);
        }
    }
}
void pbBlitSetTexture(u32 arg0) {
    u32 hi;
    u16 lo;

    if (arg0 != (u32)blit_lasttex) {
        blit_lasttex = arg0;
        hi = arg0 >> 16;
        lo = arg0;
        sBlitTexChanged = 1;
        if (pbTexLoaded(hi, lo, -1) == 0) {
            u32 unused[2];

            if (pbLoadTex(arg0) == 0) {
                pbPageEnd(0);
                if (pbLoadTex(arg0) == 0) {
                    FatalError(str_DrawBlitNoTex, 0x800000);
                }
            }
            pbTexLoaded(hi, lo, -1);
        }
        pbSetTexture(arg0, 0);
    }
}
#pragma pop

void mbBlitStub51E0(void) {
    blit_lasttex = -1;
    blit_lastflags = -1;
    blit_lastzflags = -1;
}
#pragma pop


} /* extern "C" */



/* .sdata2: named 1.0f constant used by mb_camera.c. Defined after every
 * function, so it is emitted after this file's literal pool. */
/* MWCC C++ would put a const float in .sdata, so the section is named. */
extern "C" {
__declspec(section ".sdata2") extern const f32 mbFloatOne = 1.0f;
}
