/* code/mb/pb_attribute.c: .text 0x800C0ADC-0x800C0F70 (Xbox pb_attribute.obj,
 * PS2 pb_attribute.c): positional lights, pbResetLights, pbInit/ResetAttribute.
 *
 * The positional-light pool: 12 PBPOSLIGHTs in pbg->attribute_p
 * (PBGLOBAL+0x1C; default pb_global_attribute), with a free list
 * (plight_free) and an active list (plight_list).
 */

#include "types.h"
#include "code/mb/pb_attribute.h"
#include "game/pbwindow.h"
#include "code/fakeps2/fakelib.h"


#ifdef PC_PTR8
#define PLIGHT_LIST_OFF offsetof(PBGLOBAL_ATTRIBUTE, plight_list)
#else
#define PLIGHT_LIST_OFF 180
#endif
PBGLOBAL_ATTRIBUTE pb_global_attribute;          /* default attribute_p block (0x650) */

s32 seq = 1;          /* Xbox/PS2: MBPosLightNew static `seq`; light id generation: counts down, wraps 0 -> 0xFFF1 */

s32 MBPosLightDelete(u32 id);
void MBPosLightDeleteAll(void);
void pbResetLights(void);

/* Take a light from plight_free (deleting the oldest active one if none is
 * free), give it id (seq << 16) + slot, push it on plight_list and
 * set its color, position, radius and attenuation.  Returns the id. */
s32 MBPosLightNew(f32* pos, f32* color, f32 radius, f32 atten)
{
    PBGLOBAL* g = pbg;
    PBPOSLIGHT** head;
    PBPOSLIGHT* w;
    u32 id;

    if (g->attribute_p->plight_free == 0) {
        MBPosLightDelete(0);
    }
    head = &g->attribute_p->plight_free;
    w = *head;
    *head = w->next;
    seq = seq - 1;
    if (seq == 0) {
        seq = 0xFFF1;
    }
    id = (seq << 16) + (w - g->attribute_p->plights);
    w->id = id;
    w->next = g->attribute_p->plight_list;
    g->attribute_p->plight_list = w;
    sceVu0CopyVector(w->color, color);
    sceVu0CopyVector(w->pos, pos);
    w->radius = radius;
    w->atten = atten;
    return id;
}

/* Return a light to plight_free, by id, or the oldest active one when
 * sel == 0.  Returns 0, or 1 if there was nothing to delete. */
s32 MBPosLightDelete(u32 id)
{
    PBGLOBAL* g = pbg;
    PBPOSLIGHT* t;
    PBPOSLIGHT** head;
    PBPOSLIGHT* cur;

    if (id != 0) {
        PBGLOBAL_ATTRIBUTE* ctx;
        if ((id & 0xFFFF) > 12) {
            return 1;
        }
        ctx = g->attribute_p;
        t = &ctx->plights[id & 0xFFFF];
        if (t->id != id) {
            return 1;
        }
        head = (PBPOSLIGHT**)((u8*)ctx + PLIGHT_LIST_OFF); /* &ctx->plight_list reorders the loads */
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
    PBGLOBAL* g = pbg;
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

void MBNoShadeMod(f32 scale, f32 ambient_add)
{
    PBGLOBAL* g = pbg;
    g->attribute_p->lmod_noshade.scale = scale;
    g->attribute_p->lmod_noshade.ambient_add = ambient_add;
}

void MBLightmapMod(f32 scale, f32 ambient_add)
{
    PBGLOBAL* g = pbg;
    g->attribute_p->lmod_lmap.scale = scale;
    g->attribute_p->lmod_lmap.ambient_add = ambient_add;
}

/* Reset the attribute block: lights, ambient and the lighting modifiers. */
void pbResetLights(void)
{
    PBGLOBAL* g = pbg;

    g->attribute_p->zmod_multiplier = -2048.0f;
    g->attribute_p->ndlights = 0;
    g->attribute_p->amb.color[0] = 1.0f;
    g->attribute_p->amb.color[1] = 1.0f;
    g->attribute_p->amb.color[2] = 1.0f;
    g->attribute_p->amb.color[3] = 0.0f;
    g->attribute_p->dlights[0].color[0] = 1.0f;
    g->attribute_p->dlights[0].color[1] = 1.0f;
    g->attribute_p->dlights[0].color[2] = 1.0f;
    g->attribute_p->dlights[0].color[3] = 0.0f;
    g->attribute_p->dlights[0].dir[0] = 1.0f;
    g->attribute_p->dlights[0].dir[1] = 0.0f;
    g->attribute_p->dlights[0].dir[2] = 0.0f;
    g->attribute_p->dlights[0].dir[3] = 0.0f;
    MBPosLightDeleteAll();
    g->attribute_p->lmod_noshade.ambient_add = 0.0f;
    g->attribute_p->lmod_noshade.scale = 1.0f;
    g->attribute_p->lmod_lmap.ambient_add = 0.0f;
    g->attribute_p->lmod_lmap.scale = 1.0f;
    g->attribute_p->lmod_dlights.ambient_add = 0.0f;
    g->attribute_p->lmod_dlights.scale = 1.0f;
    g->attribute_p->scale_plights = 1.0f;
    g->attribute_p->chrome_acos_mode = 1;
}

/* Install pb_global_attribute if attribute_p is unset, then reset it. */
void pbResetAttribute(void)
{
    PBGLOBAL* g = pbg;
    if (g->attribute_p == 0) {
        g->attribute_p = &pb_global_attribute;
    }
    pbResetLights();
}

/* Install pb_global_attribute and reset it. */
void pbInitAttribute(void)
{
    pbg->attribute_p = &pb_global_attribute;
    pbResetLights();
}
