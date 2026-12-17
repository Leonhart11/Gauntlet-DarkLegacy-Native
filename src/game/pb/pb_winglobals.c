/* game/pb/pb_winglobals.c: .text 0x800C0ADC-0x800C1174.  The Xbox modules
 * pb_attribute.obj (positional lights, pbResetLights, pbInit/ResetAttribute),
 * PB_BLIT.OBJ (pbInit/ResetBlit), PB_DIAG.OBJ (pbDiagMenu, pbResetDiag) and
 * PB_DMA.OBJ (pbNextTexPage .. pbDmaSchedule), in Xbox link order.
 *
 * The positional-light pool: 12 PBPOSLIGHTs in gWinGlobals->attribute_p
 * (PBGLOBAL+0x1C; default pb_global_attribute), with a free list
 * (plight_free) and an active list (plight_list).
 */

#include "types.h"
#include "game/pb/pb_winglobals.h"
#include "game/ps2/fakelib.h"
#include "game/mb/mb_blit.h"
#include "game/pb/pb_frame.h"
#include "game/pb/pb_texture.h"
#include "game/pb/pb_objregs.h"
#include "game/pbwindow.h"

/* g3d/g3dMath3D.cpp, by mangled C++ name; that unit has no header. */
void __as__4vec4FRC4vec4(f32* dst, f32* src); /* vec4::operator= */

/* Xbox PBPOSLIGHT, 0x50 bytes; the last 0x20 are Xbox vu_pos/vu_color, unused here */
typedef struct PBPOSLIGHT {
    f32 color[4];             /* 0x00 : vec4 */
    f32 pos[4];             /* 0x10 : vec4 */
    f32 radius;               /* 0x20 */
    f32 atten;               /* 0x24 */
    struct PBPOSLIGHT* next;  /* 0x28 */
    u32 id;                /* 0x2C */
    u8  _pad30[0x20];
} PBPOSLIGHT;

/* Xbox PBGLOBAL_ATTRIBUTE (0x678).  The GC env block is 0x28 bytes shorter
 * (0x78 vs 0xA0), so every later field sits 0x28 earlier; GC size 0x650. */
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

/* objects.ngc header, the two fields read here (pb_texture.c and pb_diag.c
 * have their own copies) */
typedef struct MODELHEADER {
    u8   _pad00[0x48];
    u32  romtex_cnt;           /* 0x48 : cmplwi/srwi; s32 changes the code */
    u8   _pad4c[0x2c];
    u8*  texbits;           /* 0x78 : one byte per texture, a bit per tex page */
} MODELHEADER;

PBGLOBAL_ATTRIBUTE pb_global_attribute;          /* default attribute_p block (0x650) */
PBGLOBAL_BLIT pb_global_blit;         /* default blit_p block */

s32 pos_light_id = 1;          /* light id generation: counts down, wraps 0 -> 0xFFF1 */

u32 pb_global_diag[2];           /* default diag_p block (PBGLOBAL+0x28) */
/* pb_texture.c's u32[2] tables.  Unsized, so they are addressed absolutely;
 * declared [2] they move to r13 and main.dol changes. */
extern u32 sTexPageStart[];     /* per-flip source values */
extern u32 sTexPageCur[];     /* per-flip current values */

s32 MBPosLightDelete(u32 sel);
void MBPosLightDeleteAll(void);
void pbResetLights(void);
void pbNextTexPage(void);

/* Take a light from plight_free (deleting the oldest active one if none is
 * free), give it id (pos_light_id << 16) + slot, push it on plight_list and
 * set its color, position, radius and attenuation.  Returns the id. */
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

/* Return a light to plight_free, by id, or the oldest active one when
 * sel == 0.  Returns 0, or 1 if there was nothing to delete. */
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
        head = (PBPOSLIGHT**)((u8*)ctx + 180); /* &ctx->plight_list reorders the loads */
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

/* Reset all 12 lights and rebuild the free list (slot 11 first). */
void MBPosLightDeleteAll(void)
{
    PBGLOBAL* g = gWinGlobals;
    s32 i;
    PBPOSLIGHT* prev;

    prev = 0;
    for (i = 0; i < 12; i++) {
        g->attribute_p->plights[i].color[0] = 1.0f;
        g->attribute_p->plights[i].color[1] = 1.0f;
        g->attribute_p->plights[i].color[2] = 1.0f;
        g->attribute_p->plights[i].color[3] = 0.0f;
        g->attribute_p->plights[i].pos[0] = 0.0f;
        g->attribute_p->plights[i].pos[1] = 0.0f;
        g->attribute_p->plights[i].pos[2] = 0.0f;
        g->attribute_p->plights[i].pos[3] = 0.0f;
        g->attribute_p->plights[i].radius = 0.0f;
        g->attribute_p->plights[i].atten = 1.0f;
        g->attribute_p->plights[i].next = prev;
        g->attribute_p->plights[i].id = 0;
        prev = &g->attribute_p->plights[i];
    }
    g->attribute_p->plight_free = prev;
    g->attribute_p->plight_list = 0;
    g->attribute_p->nplights = 0;
}

void MBNoShadeMod(f32 a, f32 b)
{
    PBGLOBAL* g = gWinGlobals;
    g->attribute_p->lmod_noshade0 = a;
    g->attribute_p->lmod_noshade1 = b;
}

void MBLightmapMod(f32 a, f32 b)
{
    PBGLOBAL* g = gWinGlobals;
    g->attribute_p->lmod_lmap0 = a;
    g->attribute_p->lmod_lmap1 = b;
}

/* 8-byte .sdata2 objects (value, 4 zero bytes); plain -2048.0f / 1.0f literals
 * do not reproduce them. */
const struct Neg2048 {
    f32 v;
    f32 pad;
} sPbLightZFar = { -2048.0f, 0.0f };

const struct Neg2048 sPbBlitOne = { 1.0f, 0.0f };

/* Reset the attribute block: lights, ambient and the lighting modifiers. */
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

/* Install pb_global_attribute if attribute_p is unset, then reset it. */
void pbResetAttribute(void)
{
    PBGLOBAL* g = gWinGlobals;
    if (g->attribute_p == 0) {
        g->attribute_p = &pb_global_attribute;
    }
    pbResetLights();
}

/* Install pb_global_attribute and reset it. */
void pbInitAttribute(void)
{
    gWinGlobals->attribute_p = &pb_global_attribute;
    pbResetLights();
}

/* Install pb_global_blit if blit_p is unset. */
void pbResetBlit(void)
{
    PBGLOBAL* g = gWinGlobals;
    if (g->blit_p) {
        return;
    }
    g->blit_p = &pb_global_blit;
}

/* Install pb_global_blit and set its defaults. */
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

/* Install pb_global_diag if diag_p is unset. */
void pbResetDiag(void)
{
    PBGLOBAL* g = gWinGlobals;
    if (g->diag_p) {
        return;
    }
    g->diag_p = pb_global_diag;
}

/* Flip sTexPage between 0 and 1 and clear its bit in every loaded model's
 * texbits bytes (eight at a time, as u64). */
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

/* End of a render page (pb_objects.c): reset the DO registers, flip the tex page. */
void pbPageEnd(s32 unused)
{
    mbBlitStub51E0();
    pbResetDORegs();
    pbNextTexPage();
}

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
