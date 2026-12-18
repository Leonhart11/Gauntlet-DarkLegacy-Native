/* game/mb/mb_blit.c: .text 0x800B27C4-0x800B53B4.
 * A C++ unit: it owns the global gcontrolpadmanager object (gPadManager), whose static initialiser, destructors and
 * the out-of-line copy of gcontrolpadmanager::Initialize are emitted after the blit code. Class and member names
 * are from the Xbox build's PDB (gcontrolpad, gcontrolpadmanager_c, gcontrolpadmanager). */
#include "common.h"
#include "game/mb/mb_blit.h"
#include "dolphin/pad.h"
#include "game/ps2/ml_error.h"
#include "game/ps2/ml_fmath.h"
#include "game/sys/ml_mem.h"
#include "game/mb/mb_struct.h"
#include "game/mb/mb_stats.h"
#include "game/mb/mb_model.h"
#include "game/mb/mb_tree.h"
#include "game/mbobject.h"
#include "game/pb/pb_mem.h"
#include "game/pb/pb_attribute.h"
#include "game/pb/pb_tree.h"
#include "game/pb/pb_texture.h"
#include "game/pb/pb_objregs.h"
#include "game/g3d/g3dpad.h"
#include "game/pbwindow.h"
#include "game/libc.h"
#include "dolphin/os.h"
#include "dolphin/mtx.h"
/* Not dolphin/gx.h: its GXLighting.h declares GXSetChanMatColor with the
 * colour by value, and DrawBlit's by-value copy then lands 0x20 bytes lower
 * in the frame than the copy the original passes by address (see below). */
#include "dolphin/gx/GXStruct.h"
#include "dolphin/gx/GXVert.h"
#include "dolphin/gx/GXGeometry.h"
#include "dolphin/gx/GXPixel.h"
#include "dolphin/gx/GXTev.h"
#include "dolphin/gx/GXTransform.h"

#undef NULL
#define NULL 0

extern "C" {
void mbInitControlPads(void);
}

#include "game/gcontrolpadmanager.h"

#pragma push

/* .bss */
gcontrolpadmanager gPadManager;

extern "C" {
s32 BlitInstanceList[0x1500];     /* 0x180 blits of 0x38 bytes */
u8 TempBlitList[0x700];   /* 0x20 blits of 0x38 bytes */
u8 TempQuadList[0x2400];  /* 0x100 quads of 0x24 bytes */

/* .rodata */
static const char str_TooManyTempBlits[] = "Too Many Temp Blits";
static const char str_TooManyQuads[] = "Too Many Quads";
static const char str_BlitOrderDiffNodes[] = "Attempt to order blits in different nodes";
static const char str_TooManyBlits[] = "Attempt to add too many blits";
static const char str_DrawBlitNoTex[] = "DRAWBLIT COULD NOT LOAD TEX";
}
#define GetMs() ((u32)(OSGetTime() / (__OSBusClock / 4 / 1000)))

/* needs #pragma dont_inline on: without it mbInitControlPads inlines both gcontrolpadmanager::Initialize calls (no out-of-line Initialize__18gcontrolpadmanagerFv) and the gcontrolpad/gcontrolpadmanager_c destructors are generated differently ; no pragma-free source found */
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

#include "common.h"


void MBBlitSetColor4(MBBlit *blit, u32 color0, u32 color1, u32 color2, u32 color3) {
    blit->flags |= 0x10;
    blit->argb[0] = color0;
    blit->argb[1] = color1;
    blit->argb[2] = color2;
    blit->argb[3] = color3;
}

void MBBlitSetAlpha(MBBlit *blit, u32 alpha) {
    blit->flags &= ~0x10;
    alpha = 0x80 - (alpha >> 1);
    blit->argb[0] &= 0xFFFFFF;
    blit->argb[0] |= alpha << 24;
}

void MBBlitSetColor(MBBlit *blit, u32 color) {
    blit->flags &= ~0x10;
    blit->argb[0] &= 0xFF000000;
    blit->argb[0] |= ((color >> 1) & 0x7F7F7F) + 0x10101;
}

s32 MBBlitGetTex(MBBlit *blit) {
    return blit->tex_idx;
}


/* PS2 GS ALPHA register: Xbox sceGsAlpha (8 bytes; A, B, C, D, pad8, FIX,
 * pad40). Only A, B and D are set; C and FIX are never written here. */
typedef struct BlitGsAlpha {
    /* 0x0 */ u8 A : 2;
    u8 B : 2;
    u8 C : 2;
    u8 D : 2;
    /* 0x1 */ u8 pad8[3];
    /* 0x4 */ u8 FIX;
    /* 0x5 */ u8 pad40[3];
} BlitGsAlpha;

/* MWCC runtime float -> unsigned conversion (src/Runtime); no header declares it */
s32 __cvt_fp2unsigned(f32 x);
s32 pbTexLoaded(u32 model, u16 index, s32 mask); /* see pb_texture.h */

MBBlit *MBCreateBlit(mbnode *node, s32 tex, s32 x, s32 y, s32 w, s32 h);

/* .sdata */
f32 HILITE_FRAMES = 150.0f;
s32 blit_lasttex = -1;
s32 blit_lastflags = -1;
s32 blit_lastzflags = -1;

/* .sbss */
f32 HILITE_FRAC;
f32 HILITE_END;
f32 HILITE_END_INV;
mbnode *MBBlitDefaultNode;
mbnode *MBBlitLastNode;
mbnode *MBBlitFirstNode;
s32 NumBlitInsts;
s32 NumTempBlits;
s32 DidTempBlits;
s32 NumTempQuads;
s32 DidTempQuads;
s32 MBKeepTempBlits;

static inline mbnode *MBNewBlitNode(void) {
    mbnode *p = (mbnode *)MBNewNode(0, (const f32 *)unitmat, 0xD);
    if (p != NULL) {
        p->flags = 0;
        p->data.blit = 0;
        p->index = 0;
    }
    return p;
}
static inline void MBBlitSetPosCopy(MBBlit *blit, s32 x, s32 y, f32 z) {
    PBGLOBAL *g = pbg;

    if (blit->flags & 0x40) {
        x *= 0x10;
    } else {
        x *= g->blit_p->scale_x;
    }
    blit->x = x;
    if (blit->flags & 0x40) {
        y *= 0x10;
    } else {
        y *= g->blit_p->scale_y;
    }
    blit->y = y;
    if (z >= 0.0) {
        s32 w = 32.0 * z;
        blit->z = __cvt_fp2unsigned(w);
    }
}
s32 MBBlitSetTex(MBBlit *blit, s32 texidx, s32 texadd) {
    void MBBlitSetSize(MBBlit *, s32, s32);
    s32 old;
    s32 oldw;
    s32 oldh;
    s32 cur;
    s32 w;
    s32 h;
    s32 fx;
    s32 fy;
    f32 scale;
    MBRomTexture *info;

    fx = 0;
    fy = 0;
    old = blit->tex_idx;
    if (texidx >= 0) {
        cur = texidx;
    } else {
        cur = blit->tex_idx;
    }
    cur += texadd;
    blit->tex_idx = cur;
    if (cur == old) {
        return old;
    }
    if (blit->flags & 0x400) {
        fx = -1;
    }
    if (blit->flags & 0x800) {
        fy = -1;
    }
    if (fx == -1 || fy == -1) {
        MBBlitSetSize(blit, fx, fy);
    }
    if (old >= 0) {
        info = MBRomTexPtr(old);
        oldw = info->width;
        oldh = info->height;
    } else {
        oldw = 1;
        oldh = 1;
    }
    info = MBRomTexPtr(cur);
    w = info->width;
    h = info->height;
    if (oldw != w) {
        scale = (f32)w / (f32)oldw;
        blit->s_left = blit->s_left * scale + 0.5;
        blit->s_right = blit->s_right * scale + 0.5;
    }
    if (oldh != h) {
        scale = (f32)h / (f32)oldh;
        blit->t_top = blit->t_top * scale + 0.5;
        blit->t_bot = blit->t_bot * scale + 0.5;
    }
    return old;
}
void MBBlitSetCrop(MBBlit *blit, f32 left, f32 right, f32 top, f32 bot) {
    MBRomTexture *info;
    s16 t;
    f32 tex_width;
    f32 tex_height;

    info = MBRomTexPtr(blit->tex_idx);
    if (blit->flags & 0x20) {
        t = left;
        left = right;
        right = t;
    }
    if (blit->flags & 0x80) {
        t = top;
        top = bot;
        bot = t;
    }
    tex_width = info->width;
    tex_height = info->height;
    if (left >= 0.0f) {
        blit->s_left = 16.0 * (left * tex_width) + 0.5;
    }
    if (right >= 0.0f) {
        blit->s_right = 16.0 * (right * tex_width) + 0.5;
    }
    if (top >= 0.0f) {
        blit->t_top = 16.0 * (top * tex_height) + 0.5;
    }
    if (bot >= 0.0f) {
        blit->t_bot = 16.0 * (bot * tex_height) + 0.5;
    }
}
void MBBlitGetPos(MBBlit *blit, s32 *xp, s32 *yp, f32 *zp) {
    PBGLOBAL *g = pbg;
    s32 v;
    s32 res;
    f32 r;

    if (xp != NULL) {
        v = blit->x;
        r = v >= 0 ? 0.5 : -0.5;
        if (blit->flags & 0x40) {
            res = v << 4;
        } else {
            res = r + v / g->blit_p->scale_x;
        }
        *xp = res;
    }
    if (yp != NULL) {
        v = blit->y;
        r = v >= 0 ? 0.5 : -0.5;
        if (blit->flags & 0x40) {
            res = v << 4;
        } else {
            res = r + v / g->blit_p->scale_y;
        }
        *yp = res;
    }
    if (zp != NULL) {
        r = (u32)blit->z;
        r *= 0.03125;
        *zp = r;
    }
}

void MBBlitSetPos(MBBlit *blit, s32 x, s32 y, f32 z) {
    PBGLOBAL *g = pbg;
    s32 v;

    if (blit->flags & 0x40) {
        v = x * 0x10;
    } else {
        v = x * g->blit_p->scale_x;
    }
    blit->x = v;
    if (blit->flags & 0x40) {
        v = y * 0x10;
    } else {
        v = y * g->blit_p->scale_y;
    }
    blit->y = v;
    if (z >= 0.0) {
        s32 w = 32.0 * z;
        blit->z = __cvt_fp2unsigned(w);
    }
}

void MBBlitSetZ(MBBlit *blit, f32 z) {
    if (z >= 0.0) {
        s32 v = 32.0 * z;
        blit->z = __cvt_fp2unsigned(v);
    } else {
        s32 v = z;
        blit->z = v + 0x1000000;
    }
}

void MBBlitSetY(MBBlit *blit, s32 y) {
    PBGLOBAL *g = pbg;
    s32 v;

    if (blit->flags & 0x40) {
        v = y * 0x10;
    } else {
        v = y * g->blit_p->scale_y;
    }
    blit->y = v;
}

void MBBlitScaleSize(MBBlit *blit, f32 scalex, f32 scaley) {
    f32 f;
    u16 v;
    f64 w;
    f64 h;

    if (scalex > 0.0) {
        v = blit->width;
        w = 0.5 + v * scalex;
        f = (s32)w;
        if (blit->flags & 0x1000) {
            blit->x -= (s32)(0.5 * (f - v));
        }
        blit->width = f;
    }
    if (scaley > 0.0) {
        v = blit->height;
        h = 0.5 + v * scaley;
        f = (s32)h;
        if (blit->flags & 0x1000) {
            blit->y -= (s32)(0.5 * (f - v));
        }
        blit->height = f;
    }
}

void MBBlitGetSize(MBBlit *blit, s32 *wp, s32 *hp) {
    PBGLOBAL *g = pbg;
    s32 v;

    if (wp != NULL) {
        v = blit->width;
        if (blit->flags & 0x40) {
            v = v >> 4;
        } else {
            v = v / g->blit_p->scale_x;
        }
        *wp = v;
    }
    if (hp != NULL) {
        v = blit->height;
        if (blit->flags & 0x140) {
            v = v >> 4;
        } else {
            v = v / g->blit_p->scale_y;
        }
        *hp = v;
    }
}

void MBBlitSetSize(MBBlit *blit, s32 width, s32 height) {
    PBGLOBAL *pbg_p;
    s32 flags;
    MBRomTexture *info;

    flags = 0;
    pbg_p = pbg;
    if (width < 0 || height < 0) {
        info = MBRomTexPtr(blit->tex_idx);
        if (width < 0) {
            width = info->width;
            if ((info->flags & 1) && !(blit->flags & 0x01000000)) {
                width <<= 1;
            }
            flags |= 0x400;
        }
        if (height < 0) {
            height = info->height;
            if ((info->flags & 1) && !(blit->flags & 0x01000000)) {
                height <<= 1;
            }
            flags |= 0x800;
        }
    }
    if (width != 0) {
        if (blit->flags & 0x40) {
            width <<= 4;
        } else {
            width = width * pbg_p->blit_p->scale_x;
        }
        blit->width = width;
        blit->flags &= ~0x400;
    }
    if (height != 0) {
        if (blit->flags & 0x140) {
            height <<= 4;
        } else {
            height = height * pbg_p->blit_p->scale_y;
        }
        blit->height = height;
        blit->flags &= ~0x800;
    }
    blit->flags |= flags;
}

/* MBBlitGetHide, MBBlitSetHide and MBBlitGetFlags: Xbox MB_BLIT.OBJ's functions
 * of these names, in reverse Xbox order, with the same bodies (flag 1 is the hide bit). */
s32 MBBlitGetHide(MBBlit *blit) {
    if (blit->flags & 1) {
        return 1;
    }
    return 0;
}

void MBBlitSetHide(MBBlit *blit, s32 hide) {
    if (hide != 0) {
        blit->flags |= 1;
        return;
    }
    blit->flags &= 0xFFFFFFFE;
}

s32 MBBlitGetFlags(MBBlit *blit) {
    return blit->flags;
}

static inline void SwapU16(u16 *a, u16 *b) {
    s16 t = *(s16 *)a;
    *a = *b;
    *b = t;
}
s32 MBBlitSetFlags(MBBlit *blit, s32 mask, s32 add) {
    s32 diff;
    s32 old;
    s32 x;
    s32 y;
    s32 w;
    s32 h;
    f32 f = -1.0f;

    old = blit->flags;
    mask = blit->flags & mask;
    mask |= add;
    diff = mask ^ blit->flags;
    if (diff == 0) {
        return old;
    }
    if (diff & 0x140) {
        MBBlitGetPos(blit, &x, &y, NULL);
        MBBlitGetSize(blit, &w, &h);
        blit->flags = mask;
        MBBlitSetPosCopy(blit, x, y, f);
        MBBlitSetSize(blit, w, h);
    } else {
        blit->flags = mask;
    }
    if (diff & 0x20) {
        SwapU16((u16 *)((u8 *)blit + 0x14), (u16 *)((u8 *)blit + 0x16));
    }
    if (diff & 0x80) {
        SwapU16((u16 *)((u8 *)blit + 0x18), (u16 *)((u8 *)blit + 0x1A));
    }
    blit->flags = mask;
    return old;
}
MBBlit *MBNewTempBlit(s32 texidx, s32 x, s32 y, s32 w, s32 h) {
    s32 *p;
    f32 f = 1.0f;

    if (NumTempBlits >= 0x20) {
        FatalErrorC(str_TooManyTempBlits, 0x800000);
    }
    NumTempBlits++;
    p = (s32 *)(TempBlitList + (NumTempBlits - 1) * 0x38);
    p[0] = 0;
    p[11] = 0;
    p[12] = 0;
    p[1] = -1;
    p[7] = 0x80808080;
    p[8] = 0x80808080;
    p[9] = 0x80808080;
    p[10] = 0x80808080;
    MBBlitSetTex((MBBlit *)p, texidx, 0);
    MBBlitSetPosCopy((MBBlit *)p, x, y, f);
    MBBlitSetSize((MBBlit *)p, w, h);
    MBBlitSetCrop((MBBlit *)p, 0.0f, 1.0f, 0.0f, 1.0f);
    return (MBBlit *)p;
}

void *MBNewTempQuad(void) {
    s32 *p;
    if (NumTempQuads >= 0x100) {
        FatalErrorC(str_TooManyQuads, 0x800000);
    }
    NumTempQuads++;
    p = (s32 *)(TempQuadList + (NumTempQuads - 1) * 0x24);
    p[0] = 0;
    p[11] = 0;
    p[12] = 0;
    p[1] = -1;
    p[7] = 0x80808080;
    p[8] = 0x80808080;
    p[9] = 0x80808080;
    p[10] = 0x80808080;
    return TempQuadList + (NumTempQuads - 1) * 0x24;
}


MBBlit *MBOX_NewBlitSized(const char *name, s32 x, s32 y, s32 w, s32 h) {
    return MBCreateBlit(0, MBOX_FindTexture_Err(name, 0, 1), x, y, w, h);
}

/* Xbox MBOX_NewBlit (0x28; MBOX_NewBlitSized 0x2E, same ratio as here), next to MBOX_NewBlitSized in
 * MB_BLIT order. Xbox MBNewBlit (0x9D) has no GC copy; MBNewFont's "MBNewBlit failed" call is inlined. */
MBBlit *MBOX_NewBlit(const char *name, s32 x, s32 y) {
    return MBCreateBlit(0, MBOX_FindTexture_Err(name, 0, 1), x, y, -1, -1);
}

void MBInitBlits(s32 create) {
    memset(BlitInstanceList, 0, 0x5400);
    BlitInstanceList[1] = -1;
    NumBlitInsts = 0;
    if (create != 0) {
        MBBlitFirstNode = MBNewBlitNode();
        MBBlitFirstNode->flags |= 4;
        MBBlitDefaultNode = MBNewBlitNode();
        MBBlitDefaultNode->flags |= 4;
        MBBlitLastNode = MBNewBlitNode();
        MBBlitLastNode->flags |= 4;
    } else {
        MBBlitFirstNode = NULL;
        MBBlitDefaultNode = NULL;
        MBBlitLastNode = NULL;
    }
    NumTempQuads = 0;
    DidTempQuads = 0;
    NumTempBlits = 0;
    DidTempBlits = 0;
    MBKeepTempBlits = 0;
}

static inline s32 *AllocBlit(void) {
    s32 *p;
    s32 n = NumBlitInsts;
    s32 i;

    for (i = 0; i < n; i++) {
        if (((MBBlit *)BlitInstanceList)[i].flags & 2) {
            break;
        }
    }
    if (i >= 0x17F) {
        FatalErrorC(str_TooManyBlits, 0x800000);
        return NULL;
    }
    if (i >= n) {
        NumBlitInsts++;
    }
    p = (s32 *)((u8 *)BlitInstanceList + i * 0x38);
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
void MBBlitOrder(MBBlit *first, MBBlit *second) {
    if (first->node != second->node) {
        Errorf(str_BlitOrderDiffNodes);
        return;
    }
    if (second->prev != NULL) {
        second->prev->next = second->next;
        if (second->next != NULL) {
            second->next->prev = second->prev;
        }
    } else {
        second->node->data.blit = second->next;
        if (second->next != NULL) {
            second->next->prev = NULL;
        }
    }
    second->next = first->next;
    if (second->next != NULL) {
        second->next->prev = second;
    }
    second->prev = first;
    first->next = second;
}

MBBlit *MBCreateBlit(mbnode *node, s32 tex, s32 x, s32 y, s32 w, s32 h) {
    MBBlit *q;
    s32 *p;
    f32 f = 1.0f;

    if (node == NULL) {
        node = (mbnode *)MBBlitDefaultNode;
    }
    p = AllocBlit();
    if (p == NULL) {
        return NULL;
    }
    if (node->data.blit != NULL) {
        q = node->data.blit;
        while (q->next != NULL) {
            q = q->next;
        }
        q->next = (MBBlit *)p;
        ((MBBlit *)p)->prev = q;
    } else {
        node->data.blit = (MBBlit *)p;
        ((MBBlit *)p)->prev = NULL;
    }
    ((MBBlit *)p)->node = node;
    MBBlitSetTex((MBBlit *)p, tex, 0);
    MBBlitSetPosCopy((MBBlit *)p, x, y, f);
    MBBlitSetSize((MBBlit *)p, w, h);
    MBBlitSetCrop((MBBlit *)p, 0.0f, 1.0f, 0.0f, 1.0f);
    return (MBBlit *)p;
}

MBBlit *MBRemoveBlit(MBBlit *blit) {
    if (blit == NULL || blit->node == NULL) {
        return 0;
    }
    blit->flags = 2;
    if (blit->prev != NULL) {
        blit->prev->next = blit->next;
        if (blit->next != NULL) {
            blit->next->prev = blit->prev;
        }
    } else {
        blit->node->data.blit = blit->next;
        if (blit->next != NULL) {
            blit->next->prev = NULL;
        }
    }
    blit->next = NULL;
    return 0;
}

static inline void MBBlitUpdateWindowSub(MBBlit *blit, f32 scalex, f32 scaley) {
    if (!(blit->flags & 2) && !(blit->flags & 0x40)) {
        blit->x = (s16)(s32)(0.5 + blit->x * scalex);
        blit->y = (s16)(s32)(0.5 + blit->y * scaley);
        blit->width = 0.5 + blit->width * scalex;
        if (!(blit->flags & 0x100)) {
            blit->height = 0.5 + blit->height * scaley;
        }
    }
}

void MBBlitUpdateWindow(f32 scalex, f32 scaley) {
    s32 i;

    for (i = 0; i < NumBlitInsts; i++) {
        MBBlitUpdateWindowSub((MBBlit *)((u8 *)BlitInstanceList + i * 0x38), scalex, scaley);
    }
    for (i = 0; i < NumTempBlits; i++) {
        MBBlitUpdateWindowSub((MBBlit *)(TempBlitList + i * 0x38), scalex, scaley);
    }
}
void MBResetBlits(void) {
    if (MBKeepTempBlits == 0) {
        NumTempBlits = NumTempQuads = 0;
    }
    DidTempBlits = DidTempQuads = 0;
}

/* C library call game/libc.h lacks */
void DrawBlit(struct MBBlit *blit);
void DrawBlitFlatQuad(void *);
s32 MBDrawBlits(mbnode *node) {
    PBGLOBAL *g = pbg;
    MBBlit *blit;
    f32 t;
    f32 q;
    s32 i;

    if (node->data.blit == NULL && node != (mbnode *)MBBlitLastNode) {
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
    for (blit = node->data.blit; blit != NULL; blit = blit->next) {
        if (!(blit->flags & 1)) {
            MboxCounts[10]++;
            DrawBlit((struct MBBlit *)blit);
        }
    }
    if (node == (mbnode *)MBBlitLastNode) {
        for (i = 0; i < NumTempQuads; i++) {
            DrawBlitFlatQuad(TempQuadList + i * 0x24);
        }
        DidTempQuads = 1;
    }
    if (node == (mbnode *)MBBlitLastNode) {
        for (i = 0; i < NumTempBlits; i++) {
            DrawBlit((struct MBBlit *)(TempBlitList + i * 0x38));
        }
        DidTempBlits = 1;
    }
    blit_lasttex = -1;
    blit_lastflags = -1;
    blit_lastzflags = -1;
    pbSPFreeAll();
    pbResetDORegs();
    return 0;
}

void MBEndBlits(void) {
    blit_lasttex = -1;
    blit_lastflags = -1;
    blit_lastzflags = -1;
    pbSPFreeAll();
    pbResetDORegs();
}

void MBStartBlits(void) {
    blit_lasttex = -1;
    blit_lastflags = -1;
    blit_lastzflags = -1;
}

/* Dolphin SDK GXSetChanMatColor(GXChannelID, GXColor) takes the colour by
 * value; the callers here pass the address of their own copy (see the
 * include block above). */
void GXSetChanMatColor(GXChannelID chan, GXColor *mat_color);

void DrawBlitFlatQuad(void *quad) {
    MBBlit *o = (MBBlit *)quad;
    PBGLOBAL *g = pbg;
    f32 TopRight[4];
    f32 BotRight[4];
    f32 BotLeft[4];
    u8 unused0[44];
    f32 mtx[3][4];
    GXColor c;
    GXColor matColor;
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
    z = (f32)(o->z * 2) / (f32)g->frame_p->zmax - 1.0f;
    BotLeft[0] = x0;
    BotLeft[1] = y1;
    BotLeft[2] = z;
    TopRight[0] = x1;
    TopRight[1] = y0;
    TopRight[2] = z;
    BotRight[0] = x1;
    BotRight[1] = y1;
    BotRight[2] = z;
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
    GXSetChanMatColor(GX_COLOR0A0, &matColor);
    GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, 4);
    GXWGFifo.f32 = x0;
    GXWGFifo.f32 = y0;
    GXWGFifo.f32 = z;
    GXWGFifo.f32 = BotLeft[0];
    GXWGFifo.f32 = BotLeft[1];
    GXWGFifo.f32 = BotLeft[2];
    GXWGFifo.f32 = TopRight[0];
    GXWGFifo.f32 = TopRight[1];
    GXWGFifo.f32 = TopRight[2];
    GXWGFifo.f32 = BotRight[0];
    GXWGFifo.f32 = BotRight[1];
    GXWGFifo.f32 = BotRight[2];
}


void DrawBlit(MBBlit* blit) {
    void pbBlitSetTexture(u32);
    s32 corner_hilite(s32, s32);
    PBGLOBAL* pbg_p;
    f32 TopRight[4];
    f32 BotRight[4];
    f32 BotLeft[4];
    u8 unused[36];
    s32 TexWidth;
    s32 TexHeight;
    f32 matrix[3][4];
    s32 left;
    s32 top;
    s32 flags;
    s32 right;
    s32 bot;
    s32 lightX;
    s32 lightY;
    s32 light;
    f32 x0;
    f32 x1;
    f32 TopV;
    f32 BottomV;
    f32 LeftU;
    f32 RightU;
    f32 y1;
    f32 z;
    f32 y0;
    GXColor channelColor;
    GXColor materialColor;
    u8 unused2[24];
    u8* modelTable;
    u8* modelRecord;
    s32 modelIndex;
    s32 texture;
    s32 drawMode;

    pbg_p = pbg;
    texture = blit->tex_idx;
    modelIndex = texture >> 16;
    /* Reads window->model_p->info[modelIndex].unready; that typed form
     * changes DrawBlit's code (with or without these two locals). */
    modelTable = (u8*)pbg_p->model_p;
    if (*(s32*)((modelRecord = modelTable + modelIndex * 16) + 16) != 0) {
        return;
    }

    flags = blit->flags;
    drawMode = pbg_p->texture_p->mip_k;
    pbBlitSetTexture(texture);
    pbBlitSetDrawRegs(flags, 0, drawMode);

    left = blit->x + pbg_p->blit_p->screen_left;
    right = left + blit->width;
    top = blit->y + pbg_p->blit_p->screen_top;
    bot = top + blit->height;

    SetMultiPassTextureParams(0);
    SetCullMode(0);
    SetPerspectiveMode(0);
    SetViewportHeight(1.0f);
    PSMTXIdentity(matrix);
    GXLoadPosMtxImm(matrix, 0);

    pbGetCurrentTextureDim(&TexWidth, &TexHeight);
    LeftU = ((f32)((s32)blit->s_left + 8) / (f32)TexWidth) / 16.0f;
    RightU = ((f32)((s32)blit->s_right - 8) / (f32)TexWidth) / 16.0f;
    TopV = ((f32)((s32)blit->t_top + 8) / (f32)TexHeight) / 16.0f;
    BottomV = ((f32)((s32)blit->t_bot - 8) / (f32)TexHeight) / 16.0f;

    x0 = (f32)(blit->x * 2) / (f32)pbg_p->blit_p->screen_width - 1.0f;
    x1 = (f32)((blit->x + blit->width) * 2) /
             (f32)pbg_p->blit_p->screen_width - 1.0f;
    y0 = 1.0f - (f32)(blit->y * 2) /
             (f32)pbg_p->blit_p->screen_height;
    y1 = 1.0f - (f32)((blit->y + blit->height) * 2) /
             (f32)pbg_p->blit_p->screen_height;
    z = (f32)(blit->z * 2) /
            (f32)pbg_p->frame_p->zmax - 1.0f;
    TopRight[0] = x1;
    TopRight[1] = y0;
    TopRight[2] = z;
    BotRight[0] = x1;
    BotRight[1] = y1;
    BotRight[2] = z;
    BotLeft[0] = x0;
    BotLeft[1] = y1;
    BotLeft[2] = z;

    if ((flags & 0x10) != 0) {
        light = 0;
        SetVertexFormat(0);
        GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, 4);

        flags &= 0x4000;
        if (flags != 0) {
            light = corner_hilite(
                lightX = left - pbg_p->blit_p->screen_left,
                lightY = pbg_p->blit_p->screen_height -
                         (top - pbg_p->blit_p->screen_top));
        }
        {
            s32 color;
            s32 red;
            s32 a;
            s32 g;
            s32 blue;
            color = blit->argb[0];
            a = (color >> 23) & 0x1FE;
            red = ((color >> 16) & 0xFF) + light;
            g = ((color >> 8) & 0xFF) + light;
            blue = (color & 0xFF) + light;
            if (a > 255) {
                a = 255;
            }
            GXWGFifo.f32 = x0;
            GXWGFifo.f32 = y0;
            GXWGFifo.f32 = z;
            GXWGFifo.u8 = red;
            GXWGFifo.u8 = g;
            GXWGFifo.u8 = blue;
            GXWGFifo.u8 = a;
            GXWGFifo.f32 = LeftU;
            GXWGFifo.f32 = TopV;
        }

        if (flags != 0) {
            light = corner_hilite(right - pbg_p->blit_p->screen_left, lightY);
        }
        {
            s32 color;
            s32 red;
            s32 g;
            s32 blue;
            s32 a;
            color = blit->argb[1];
            a = (color >> 23) & 0x1FE;
            red = ((color >> 16) & 0xFF) + light;
            g = ((color >> 8) & 0xFF) + light;
            blue = (color & 0xFF) + light;
            if (a > 255) {
                a = 255;
            }
            GXWGFifo.f32 = TopRight[0];
            GXWGFifo.f32 = TopRight[1];
            GXWGFifo.f32 = TopRight[2];
            GXWGFifo.u8 = red;
            GXWGFifo.u8 = g;
            GXWGFifo.u8 = blue;
            GXWGFifo.u8 = a;
            GXWGFifo.f32 = RightU;
            GXWGFifo.f32 = TopV;
        }

        if (flags != 0) {
            light = corner_hilite(
                lightX = left - pbg_p->blit_p->screen_left,
                lightY = pbg_p->blit_p->screen_height -
                         (bot - pbg_p->blit_p->screen_top));
        }
        {
            s32 color;
            s32 red;
            s32 g;
            s32 blue;
            s32 a;
            color = blit->argb[2];
            a = (color >> 23) & 0x1FE;
            red = ((color >> 16) & 0xFF) + light;
            g = ((color >> 8) & 0xFF) + light;
            blue = (color & 0xFF) + light;
            if (a > 255) {
                a = 255;
            }
            GXWGFifo.f32 = BotLeft[0];
            GXWGFifo.f32 = BotLeft[1];
            GXWGFifo.f32 = BotLeft[2];
            GXWGFifo.u8 = red;
            GXWGFifo.u8 = g;
            GXWGFifo.u8 = blue;
            GXWGFifo.u8 = a;
            GXWGFifo.f32 = LeftU;
            GXWGFifo.f32 = BottomV;
        }

        if (flags != 0) {
            light = corner_hilite(right - pbg_p->blit_p->screen_left, lightY);
        }
        {
            s32 color;
            s32 red;
            s32 g;
            s32 blue;
            s32 a;
            color = blit->argb[3];
            a = (color >> 23) & 0x1FE;
            red = ((color >> 16) & 0xFF) + light;
            g = ((color >> 8) & 0xFF) + light;
            blue = (color & 0xFF) + light;
            if (a > 255) {
                a = 255;
            }
            GXWGFifo.f32 = BotRight[0];
            GXWGFifo.f32 = BotRight[1];
            GXWGFifo.f32 = BotRight[2];
            GXWGFifo.u8 = red;
            GXWGFifo.u8 = g;
            GXWGFifo.u8 = blue;
            GXWGFifo.u8 = a;
            GXWGFifo.f32 = RightU;
            GXWGFifo.f32 = BottomV;
        }
    } else {
        SetVertexFormat(2);
        {
            s32 color;
            s32 red;
            s32 g;
            s32 blue;
            s32 a;
            color = blit->argb[0];
            a = (color >> 23) & 0x1FE;
            red = (color >> 16) & 0xFF;
            g = (color >> 8) & 0xFF;
            blue = color & 0xFF;
            if (a == 256) {
                a--;
            }
            channelColor.r = red;
            channelColor.g = g;
            channelColor.b = blue;
            channelColor.a = a;
            materialColor = channelColor;
            GXSetChanMatColor(GX_COLOR0A0, &materialColor);
        }

        GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, 4);
        GXWGFifo.f32 = x0;
        GXWGFifo.f32 = y0;
        GXWGFifo.f32 = z;
        GXWGFifo.f32 = LeftU;
        GXWGFifo.f32 = TopV;
        GXWGFifo.f32 = BotLeft[0];
        GXWGFifo.f32 = BotLeft[1];
        GXWGFifo.f32 = BotLeft[2];
        GXWGFifo.f32 = LeftU;
        GXWGFifo.f32 = BottomV;
        GXWGFifo.f32 = TopRight[0];
        GXWGFifo.f32 = TopRight[1];
        GXWGFifo.f32 = TopRight[2];
        GXWGFifo.f32 = RightU;
        GXWGFifo.f32 = TopV;
        GXWGFifo.f32 = BotRight[0];
        GXWGFifo.f32 = BotRight[1];
        GXWGFifo.f32 = BotRight[2];
        GXWGFifo.f32 = RightU;
        GXWGFifo.f32 = BottomV;
    }

    pb_draw_count++;
}


s32 corner_hilite(s32 x, s32 y) {
    f32 s;
    f32 h;
    f32 v;

    s = HILITE_END_INV * (f32)(x + y);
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

void pbBlitSetDrawRegs(u32 flags, u32 zflags, u32 k) {
    BlitGsAlpha unused0;
    BlitGsAlpha blend;
    u32 unused1[1];
    u8 update;

    if (flags != blit_lastflags || zflags != blit_lastzflags) {
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
        GXSetZCompLoc(0);
        GXSetAlphaCompare(GX_GREATER, 2, GX_AOP_OR, GX_GREATER, 2);
        GXSetZMode(1, GX_GEQUAL, 1);
        memset(&blend, 0, sizeof(blend));
        blit_lastflags = flags;
        blit_lastzflags = zflags;
        if (flags & 0x10000) {
            blend.A = 0;
            blend.B = 1;
            blend.D = 1;
            GXSetAlphaCompare(GX_EQUAL, 0, GX_AOP_OR, GX_EQUAL, 0);
            GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
        } else if (flags & 0x20000) {
            blend.A = 0;
            blend.B = 1;
            blend.D = 1;
            GXSetAlphaCompare(GX_EQUAL, 0xFF, GX_AOP_OR, GX_EQUAL, 0xFF);
            GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
        } else if (flags & 0x40000) {
            blend.A = 0;
            blend.B = 2;
            blend.D = 2;
            GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_OR, GX_ALWAYS, 0);
            GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ZERO, GX_LO_CLEAR);
        } else {
            GXSetAlphaCompare(GX_GREATER, 2, GX_AOP_OR, GX_GREATER, 2);
            if (zflags & 0x800000) {
                blend.A = 0;
                blend.B = 2;
                blend.D = 1;
                GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_ONE, GX_LO_CLEAR);
            } else if (flags & 0x200000) {
                blend.A = 1;
                blend.B = 2;
                blend.D = 2;
                GXSetBlendMode(GX_BM_BLEND, GX_BL_ZERO, GX_BL_SRCALPHA, GX_LO_CLEAR);
            } else {
                blend.A = 0;
                blend.B = 1;
                blend.D = 1;
                GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
            }
            if (flags & 0x100000) {
                switch (blend.A) {
                case 0:
                    switch (blend.B) {
                    case 1:
                        switch (blend.D) {
                        case 1:
                            GXSetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ZERO, GX_LO_CLEAR);
                            break;
                        case 2:
                            GXSetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_INVSRCCLR, GX_LO_CLEAR);
                            break;
                        }
                        break;
                    case 2:
                        switch (blend.D) {
                        case 1:
                            GXSetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ONE, GX_LO_CLEAR);
                            break;
                        case 2:
                            GXSetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ZERO, GX_LO_CLEAR);
                            break;
                        }
                        break;
                    }
                    break;
                case 1:
                    switch (blend.B) {
                    case 1:
                        switch (blend.D) {
                        case 1:
                            GXSetBlendMode(GX_BM_BLEND, GX_BL_ZERO, GX_BL_ONE, GX_LO_CLEAR);
                            break;
                        case 2:
                            GXSetBlendMode(GX_BM_BLEND, GX_BL_ZERO, GX_BL_ZERO, GX_LO_CLEAR);
                            break;
                        }
                        break;
                    case 2:
                        switch (blend.D) {
                        case 1:
                            GXSetBlendMode(GX_BM_BLEND, GX_BL_DSTCLR, GX_BL_ONE, GX_LO_CLEAR);
                            break;
                        case 2:
                            GXSetBlendMode(GX_BM_BLEND, GX_BL_ZERO, GX_BL_ONE, GX_LO_CLEAR);
                            break;
                        }
                        break;
                    }
                    break;
                }
            }
        }
        if (zflags & 0x80) {
            update = 0;
        } else {
            update = 1;
        }
        if ((zflags & 0x40) || (flags & 0x2000)) {
            GXSetZMode(1, GX_ALWAYS, update);
        } else {
            GXSetZMode(1, GX_GEQUAL, update);
        }
    }
}
void pbBlitSetTexture(u32 texidx) {
    u32 hi;
    u16 lo;

    if (texidx != (u32)blit_lasttex) {
        blit_lasttex = texidx;
        hi = texidx >> 16;
        lo = texidx;
        sBlitTexChanged = 1;
        if (pbTexLoaded(hi, lo, -1) == 0) {
            u32 unused[2];

            if (pbLoadTex(texidx) == 0) {
                pbPageEnd(0);
                if (pbLoadTex(texidx) == 0) {
                    FatalErrorC(str_DrawBlitNoTex, 0x800000);
                }
            }
            pbTexLoaded(hi, lo, -1);
        }
        pbSetTexture(texidx, 0);
    }
}

/* Xbox MB_BLIT.OBJ pbBlitNewPage (0x13): its first function, so last here in
 * reversed order after pbBlitSetTexture; pbPageEnd calls it on a page change. */
void pbBlitNewPage(void) {
    blit_lasttex = -1;
    blit_lastflags = -1;
    blit_lastzflags = -1;
}


} /* extern "C" */


/* .sdata2: named 1.0f constant used by mb_camera.c. Defined after every
 * function, so it is emitted after this file's literal pool. */
/* MWCC C++ would put a const float in .sdata, so the section is named. */
extern "C" {
__declspec(section ".sdata2") extern const f32 mbFloatOne = 1.0f;
}
