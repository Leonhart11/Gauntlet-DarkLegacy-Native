/* game/pb/pb_winglobals.c: 0x800C0ADC-0x800C1174. From sabishii-bit's Gauntlet decomp (game/pb/pb_winglobals.c), names mapped to this project's symbols. */
/* pb_winglobals.c -- Midway "pb" TU covering the Xbox modules
 * pb_attribute.obj (positional lights, pbResetLights, pbInit/ResetAttribute),
 * PB_BLIT.OBJ (pbInit/ResetBlit), PB_DIAG.OBJ (pbDiagMenu, diag_p reset)
 * and PB_DMA.OBJ (pbNextTexPage .. pbDmaSchedule), in Xbox module order.
 * The "ctx" below is PBGLOBAL_ATTRIBUTE (pbg+0x1C) and its 12 0x50-byte
 * entries are PBPOSLIGHTs; "proj" is PBGLOBAL_BLIT (pbg+0x38).
 *
 * Manages the 12-slot window/marker pool hanging off gWinGlobals->ctx
 * (default backing store pb_global_attribute, 0x650 bytes = 0x28C header +
 * 12 * 0x50 entries): alloc (MBPosLightNew) / free (MBPosLightDelete) with a
 * free list at ctx+0xB8 and an active list at ctx+0xB4, plus the
 * projection-defaults block (gWinGlobals->proj = pb_global_blit) and the
 * per-frame texture-timestamp flip (pbNextTexPage).
 *
 * .text 0x800C0ADC-0x800C1174. Compiled -Cpp_exceptions on (cflags_demo).
 */

#include "types.h"
#include "game/pb/pb_winglobals.h"
#include "game/ps2/fakelib.h"
#include "game/mb/mb_blit.h"
#include "game/pb/pb_frame.h"
#include "game/pb/pb_texture.h"
#include "game/pb/pb_objregs.h"

/* g3d/g3dMath3D.cpp, by mangled C++ name; that unit has no header. */
void __as__4vec4FRC4vec4(f32* dst, f32* src); /* vec4::operator= */

/* pool entry, 0x50 bytes */
typedef struct PBPOSLIGHT {
    f32 color[4];             /* 0x00 : vec4 */
    f32 pos[4];             /* 0x10 : vec4 */
    f32 radius;               /* 0x20 */
    f32 atten;               /* 0x24 */
    struct PBPOSLIGHT* next;  /* 0x28 */
    u32 id;                /* 0x2C */
    u8  _pad30[0x20];
} PBPOSLIGHT;

/* Attribute (lighting) globals (*gWinGlobals->attribute_p; default =
 * pb_global_attribute). Xbox: struct PBGLOBAL_ATTRIBUTE; the GC env block is
 * 0x28 bytes shorter (0x78 vs 0xA0), every later field sits 0x28 earlier. */
typedef struct PBGLOBAL_ATTRIBUTE {
    u8   _pad00[0x78];
    f32  zmod_multiplier;              /* 0x78 */
    s32  chrome_acos_mode;              /* 0x7C */
    f32  lmod_noshade0, lmod_noshade1, lmod_lmap0, lmod_lmap1, lmod_dlights0, lmod_dlights1, scale_plights; /* 0x80 */
    s32  ndlights;              /* 0x9C */
    s32  nplights;              /* 0xA0 */
    f32  amb0, amb1, amb2, amb3;                /* 0xA4 */
    PBPOSLIGHT* plight_list;       /* 0xB4 */
    PBPOSLIGHT* plight_free;         /* 0xB8 */
    f32  dlights0, dlights1, dlights2, dlights3, dlights4, dlights5, dlights6, dlights7; /* 0xBC */
    u8   _paddc[0x1b0];     /* 0xDC : plights_vu[12] + plights_radius[12] */
    PBPOSLIGHT plights[12];      /* 0x28C */
    u32  _unk64c;          /* 0x64C : GC object is 0x650 bytes */
} PBGLOBAL_ATTRIBUTE;

/* projection defaults block (*gWinGlobals->proj; default = pb_global_blit) */
typedef struct PBGLOBAL_BLIT {
    f32 scale_x;               /* 0x00 */
    f32 scale_y;               /* 0x04 */
    s32 screen_left;               /* 0x08 */
    s32 screen_top;               /* 0x0C */
    u32 screen_width;               /* 0x10 */
    u32 screen_height;               /* 0x14 */
} PBGLOBAL_BLIT;

/* texture bank views (shared shape with pb_objregs/pb_texture) */
typedef struct MODELHEADER {
    u8   _pad00[0x48];
    u32  romtex_cnt;           /* 0x48 : GC uses cmplwi/srwi on it, so unsigned */
    u8   _pad4c[0x2c];
    u8*  texbits;           /* 0x78 : 8 bytes per slot */
} MODELHEADER;

/* The GC accesses read the busy flag at (table + i*0x10 + 0x10) and the bank
 * pointer at (table + i*0x10 + 4), so the 16-byte entries start one word
 * into the table: entry i has its bank pointer at +0x00 and its busy flag
 * at +0x0C, behind a leading count word. */
typedef struct PBMODELINFO {   /* 16 bytes */
    MODELHEADER* header;        /* 0x00 */
    u8  _pad04[8];
    s32 unready;              /* 0x0C */
} PBMODELINFO;

typedef struct PBGLOBAL_MODEL {
    s32 count;             /* 0x00 */
    PBMODELINFO info[1];   /* 0x04 */
} PBGLOBAL_MODEL;

/* *gWinGlobals view used by this TU */
typedef struct PBGLOBAL {
    u8    _pad00[0x1c];
    PBGLOBAL_ATTRIBUTE* attribute_p;          /* 0x1C */
    u8    _pad20[0x08];
    u32* volatile diag_p;  /* 0x28 */
    u8    _pad2c[0x04];
    PBGLOBAL_MODEL* model_p;  /* 0x30 */
    u8    _pad34[0x04];
    PBGLOBAL_BLIT* volatile blit_p; /* 0x38 */
} PBGLOBAL;

/* This file's own view of *gWinGlobals; the shared one is PBWINGLOBALS in game/pbwindow.h. */
extern PBGLOBAL* gWinGlobals;
PBGLOBAL_ATTRIBUTE pb_global_attribute;          /* default window ctx (0x650) */
PBGLOBAL_BLIT pb_global_blit;         /* default projection block */

s32 pos_light_id = 1;          /* window id counter */

u32 pb_global_diag[2];           /* default hook28 block */
/* pb_texture.c's u32[2] tables, declared unsized as the original did (see pb_texture.h). */
extern u32 sTexPageStart[];     /* per-flip source values */
extern u32 sTexPageCur[];     /* per-flip current values */

s32 MBPosLightDelete(u32 sel);
void MBPosLightDeleteAll(void);
void pbResetLights(void);
void pbNextTexPage(void);

/* Allocate a window/marker from the free list (recycling the oldest if
 * empty), assign it a rolling id, and record its two vectors + uv. */
s32 MBPosLightNew(f32* a, f32* b, f32 c, f32 d)
{
    PBGLOBAL* g = gWinGlobals;
    PBPOSLIGHT** head;
    PBPOSLIGHT* w;
    u32 id;

    if (g->attribute_p->plight_free == 0) {
        MBPosLightDelete(0);
    }
    head = &g->attribute_p->plight_free;
    w = *head;
    *head = w->next;
    pos_light_id = pos_light_id - 1;
    if (pos_light_id == 0) {
        pos_light_id = 0xFFF1;
    }
    id = (pos_light_id << 16) + (w - g->attribute_p->plights);
    w->id = id;
    w->next = g->attribute_p->plight_list;
    g->attribute_p->plight_list = w;
    __as__4vec4FRC4vec4(w->color, b);
    __as__4vec4FRC4vec4(w->pos, a);
    w->radius = c;
    w->atten = d;
    return id;
}

/* Release a window by id (or the oldest active one when sel == 0) back
 * onto the free list. */
s32 MBPosLightDelete(u32 sel)
{
    PBGLOBAL* g = gWinGlobals;
    PBPOSLIGHT* t;
    PBPOSLIGHT** head;
    PBPOSLIGHT* cur;
    PBPOSLIGHT* prev;

    if (sel != 0) {
        PBGLOBAL_ATTRIBUTE* ctx;
        if ((sel & 0xFFFF) > 12) {
            return 1;
        }
        ctx = g->attribute_p;
        t = &ctx->plights[sel & 0xFFFF];
        if (t->id != sel) {
            return 1;
        }
        head = (PBPOSLIGHT**)((u8*)ctx + 180); /* cast view kept: typed form changes regalloc */
        if (*head == t) {
            *head = t->next;
        } else {
            cur = *head;
            while (cur != 0 && cur->next != t) {
                cur = cur->next;
            }
            if (cur == 0) {
                return 1;
            }
            cur->next = t->next;
        }
    } else {
        PBPOSLIGHT* w = *(head = &g->attribute_p->plight_list);
        if (w != 0) {
            t = w->next;
            if (t == 0) {
                *head = 0;
                t = w;
            } else {
                while (t->next != 0) {
                    w = t;
                    t = t->next;
                }
                w->next = 0;
            }
        } else {
            return 1;
        }
    }
    t->id = 0;
    t->next = g->attribute_p->plight_free;
    g->attribute_p->plight_free = t;
    return 0;
}

/* Reset all 12 pool entries and rebuild the free list (reversed). */
void MBPosLightDeleteAll(void)
{
    PBGLOBAL* g = gWinGlobals;
    s32 i;
    u32 prev;

/* flat word-indexed view of the ctx page: word 163 = wins[0].v0[0] (0x28C).
 * The constant lives in the SUBSCRIPT so it folds into the INDEX register
 * (addi off+652 / stfsx), and every statement re-derefs g->ctx (pointer
 * stores force the reload) -- the target's exact shape. */
#define CTXF ((f32*)g->attribute_p)
#define CTXW ((u32*)g->attribute_p)
    prev = 0;
    for (i = 0; i < 240; i += 20) {
        CTXF[i + 163] = 1.0f;
        CTXF[i + 164] = 1.0f;
        CTXF[i + 165] = 1.0f;
        CTXF[i + 166] = 0.0f;
        CTXF[i + 167] = 0.0f;
        CTXF[i + 168] = 0.0f;
        CTXF[i + 169] = 0.0f;
        CTXF[i + 170] = 0.0f;
        CTXF[i + 171] = 0.0f;
        CTXF[i + 172] = 1.0f;
        CTXW[i + 173] = prev;
        CTXW[i + 174] = 0;
        prev = (u32)((u8*)g->attribute_p + i * 4 + 652);
    }
    g->attribute_p->plight_free = (PBPOSLIGHT*)prev;
    g->attribute_p->plight_list = 0;
    g->attribute_p->nplights = 0;
#undef CTXF
#undef CTXW
}

/* Set the current window's first UV pair. */
void MBNoShadeMod(f32 a, f32 b)
{
    PBGLOBAL* g = gWinGlobals;
    g->attribute_p->lmod_noshade0 = a;
    g->attribute_p->lmod_noshade1 = b;
}

/* Set the current window's second UV pair. */
void MBLightmapMod(f32 a, f32 b)
{
    PBGLOBAL* g = gWinGlobals;
    g->attribute_p->lmod_lmap0 = a;
    g->attribute_p->lmod_lmap1 = b;
}

/* -2048.0f lives in an 8-byte .sdata2 slot in the original (4B zero pad). */
const struct Neg2048 {
    f32 v;
    f32 pad;
} sPbLightZFar = { -2048.0f, 0.0f };

/* second 1.0f pair object (does not dedup with the scalar literal pool) */
const struct Neg2048 sPbBlitOne = { 1.0f, 0.0f };

/* Reset the whole window context to defaults. */
void pbResetLights(void)
{
    PBGLOBAL* g = gWinGlobals;

    g->attribute_p->zmod_multiplier = sPbLightZFar.v;
    g->attribute_p->ndlights = 0;
    g->attribute_p->amb0 = 1.0f;
    g->attribute_p->amb1 = 1.0f;
    g->attribute_p->amb2 = 1.0f;
    g->attribute_p->amb3 = 0.0f;
    g->attribute_p->dlights0 = 1.0f;
    g->attribute_p->dlights1 = 1.0f;
    g->attribute_p->dlights2 = 1.0f;
    g->attribute_p->dlights3 = 0.0f;
    g->attribute_p->dlights4 = 1.0f;
    g->attribute_p->dlights5 = 0.0f;
    g->attribute_p->dlights6 = 0.0f;
    g->attribute_p->dlights7 = 0.0f;
    MBPosLightDeleteAll();
    g->attribute_p->lmod_noshade1 = 0.0f;
    g->attribute_p->lmod_noshade0 = 1.0f;
    g->attribute_p->lmod_lmap1 = 0.0f;
    g->attribute_p->lmod_lmap0 = 1.0f;
    g->attribute_p->lmod_dlights1 = 0.0f;
    g->attribute_p->lmod_dlights0 = 1.0f;
    g->attribute_p->scale_plights = 1.0f;
    g->attribute_p->chrome_acos_mode = 1;
}

/* Install the default window ctx if unset, then reset it
 * (referenced from pb_global.c). */
void pbResetAttribute(void)
{
    PBGLOBAL* g = gWinGlobals;
    if (g->attribute_p == 0) {
        g->attribute_p = &pb_global_attribute;
    }
    pbResetLights();
}

/* Force the default window ctx and reset it
 * (referenced from pb_global.c). */
void pbInitAttribute(void)
{
    gWinGlobals->attribute_p = &pb_global_attribute;
    pbResetLights();
}

/* Install the default projection block if unset
 * (referenced from pb_global.c). */
void pbResetBlit(void)
{
    PBGLOBAL* g = gWinGlobals;
    if (g->blit_p) {
        return;
    }
    g->blit_p = &pb_global_blit;
}

/* Force the default projection block and reset it
 * (referenced from pb_global.c). */
void pbInitBlit(void)
{
    PBGLOBAL* g = gWinGlobals;
    f32 one;
    g->blit_p = &pb_global_blit;
    one = sPbBlitOne.v;
    g->blit_p->scale_x = one;
    g->blit_p->scale_y = one;
    g->blit_p->screen_left = 0x800;
    g->blit_p->screen_top = 0x800;
    g->blit_p->screen_width = pb_screen_width;
    g->blit_p->screen_height = pb_screen_height;
}

void pbDiagMenu(void)
{
}

/* Install the default hook28 block if unset
 * (referenced from pb_global.c). */
void pbResetDiag(void)
{
    PBGLOBAL* g = gWinGlobals;
    if (g->diag_p) {
        return;
    }
    g->diag_p = pb_global_diag;
}

/* Advance the per-frame texture-stamp flip and clear the matching bit
 * out of every loaded bank's slot stamps (u64 per slot). */
void pbNextTexPage(void)
{
    PBGLOBAL* g = gWinGlobals;
    s32 t;
    s32 i;

    t = sTexPage + 1;
    sPrevTexPage = sTexPage;
    sTexPage = t;
    if (t >= 2) {
        sTexPage = 0;
    }
    if (sTexPage >= 0) {
        u32 b = 1 << sTexPage;
        u32 m;
        u32 mm[2];
        u64 mk;

        m = ~(((b & 0xFF) << 24) | ((b & 0xFF) << 16) |
              ((b & 0xFF) << 8) | (b & 0xFF));
        mm[0] = m;
        mm[1] = mm[0];
        mk = *(u64*)mm;
        for (i = 0; i < g->model_p->count; i++) {
            PBMODELINFO* ref = &g->model_p->info[i];
            if (g->model_p->info[i].unready == 0) {
                MODELHEADER* bank = ref->header;
                if (bank->romtex_cnt != 0) {
                    u64* stamps = (u64*)bank->texbits;
                    s32 nwords = (bank->romtex_cnt + 7) >> 3;
                    s32 k;
                    for (k = 0; k < nwords; k++) {
                        stamps[k] &= mk;
                    }
                }
            }
        }
    }
    sTexPageCur[sTexPage] = sTexPageStart[sTexPage];
}

/* Per-frame window maintenance driver. */
void pbPageEnd(s32 unused)
{
    mbBlitStub51E0();
    pbResetDORegs();
    pbNextTexPage();
}

/* Deci2Call(unused, (u16)flags, data). */
s32 pbGsSyncPath(s32 unused, s32 flags, const char *data)
{
    return Deci2Call(unused, (u16)flags, (void *)data);
}

void pbPathWait(s32 code, const char *file)
{
}

void pbDmaSchedule(s32 path, void *packet, s32 count)
{
}
