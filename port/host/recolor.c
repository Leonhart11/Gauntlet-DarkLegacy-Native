/* The colours of players 5 to 8 (recolor.h).
 *
 * The disc has every hero in yellow, blue, red and green, in all ten looks (a new one every ten levels). Each new colour
 * is made from one of those: teal from green, purple from blue, orange-red from red, white from yellow (pc_base_color,
 * player.c). Only the hero's colour itself is changed, picked out by its hue and strength, so skin, hair, leather, steel
 * and gold trim stay as they were painted. Nearly all the art has a palette, so this is a few hundred colours per hero. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <dolphin/gx.h>
#include "types.h"
#include "code/mb/mb_model.h"
#include "game/pbwindow.h"
#include "code/mb/pb_model.h"
#include "lowmem.h"
#include "recolor.h"

typedef struct Recipe {
    float h0, h1, h2, h3;      /* the old hue, full from h1 to h2, nothing beyond h0 and h3 */
    float s0, s1;              /* paler than s0 stays, stronger than s1 changes fully */
    float hue, spread;         /* the new hue; how much of the old one's variation is kept */
    float sat, power, value;   /* saturation times sat; brightness to this power, times value */
} Recipe;
static const Recipe s_recipe[NUM_COLORS - 4] = {
    {62, 78, 165, 180, .22f, .42f, 174, .25f, .92f, .80f, 1.05f},   /* teal */
    {172, 186, 262, 280, .22f, .42f, 292, .20f, .84f, .80f, .82f},  /* Tyrian purple */
    {330, 342, 370, 376, .50f, .68f, 15, .35f, 1.0f, .72f, 1.12f},  /* orange-red */
    {38, 44, 72, 84, .35f, .55f, 48, .20f, .10f, .75f, 1.08f},      /* white */
};

static float ramp(float x, float a, float b) {
    float t = (x - a) / (b - a);
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return t * t * (3 - 2 * t);
}

void recolor_rgb(int colour, unsigned char* rgb) {
    const Recipe* k;
    float p[3], hi, lo, h, s, w, v;
    int i;
    if (colour < 4 || colour >= NUM_COLORS) return;
    k = &s_recipe[colour - 4];
    for (i = 0; i < 3; i++) p[i] = rgb[i] / 255.0f;
    hi = p[0] > p[1] ? p[0] : p[1];
    if (p[2] > hi) hi = p[2];
    lo = p[0] < p[1] ? p[0] : p[1];
    if (p[2] < lo) lo = p[2];
    if (hi - lo < 1e-4f) return;
    if (hi == p[0]) h = (p[1] - p[2]) / (hi - lo);
    else if (hi == p[1]) h = (p[2] - p[0]) / (hi - lo) + 2;
    else h = (p[0] - p[1]) / (hi - lo) + 4;
    h *= 60;
    if (h < 0) h += 360;
    if (k->h3 > 360 && h < 180) h += 360;
    s = (hi - lo) / hi;
    w = ramp(h, k->h0, k->h1) * (1 - ramp(h, k->h2, k->h3)) * ramp(s, k->s0, k->s1);
    if (w <= 0) return;
    h = fmodf(k->hue + (h - (k->h1 + k->h2) / 2) * k->spread + 360, 360) / 60;
    s *= k->sat;
    v = k->value * powf(hi, k->power);
    if (v > 1) v = 1;
    for (i = 0; i < 3; i++) {
        float n = fmodf((i == 0 ? 5 : i == 1 ? 3 : 1) + h, 6), m = n < 4 - n ? n : 4 - n;
        m = m < 0 ? 0 : m > 1 ? 1 : m;
        rgb[i] = (unsigned char)((p[i] + (v - v * s * m - p[i]) * w) * 255 + 0.5f);
    }
}

/* n colours in the GameCube's RGB5A3, high byte first; what does not change keeps its exact bits */
static void recolor_5a3(int colour, unsigned char* at, int n) {
    unsigned last = 0x10000, made = 0;
    for (; n > 0; n--, at += 2) {
        unsigned c = at[0] << 8 | at[1];
        if (c != last) {
            unsigned char rgb[3], old[3];
            last = made = c;
            if (c & 0x8000) {
                rgb[0] = (c >> 10 & 31) * 255 / 31; rgb[1] = (c >> 5 & 31) * 255 / 31; rgb[2] = (c & 31) * 255 / 31;
            } else {
                rgb[0] = (c >> 8 & 15) * 17; rgb[1] = (c >> 4 & 15) * 17; rgb[2] = (c & 15) * 17;
            }
            memcpy(old, rgb, 3);
            recolor_rgb(colour, rgb);
            if (memcmp(old, rgb, 3) != 0) {
                if (c & 0x8000) made = 0x8000 | (rgb[0] * 31 + 127) / 255 << 10 | (rgb[1] * 31 + 127) / 255 << 5 | (rgb[2] * 31 + 127) / 255;
                else made = (c & 0x7000) | (rgb[0] * 15 + 127) / 255 << 8 | (rgb[1] * 15 + 127) / 255 << 4 | (rgb[2] * 15 + 127) / 255;
            }
        }
        at[0] = made >> 8;
        at[1] = made;
    }
}

/* pb_texture.c pbSetupTextures: what a texture's format holds. 0: not one of ours */
static int layout(const MBRomTexture* t, int* colours, int* palette_bytes, int* bits) {
    static const int bytes[5] = {0, 0x20, 0x40, 0x200, 0x400};
    int type = t->format >> 4;
    if (t->data == NULL || (t->flags & 0x100) || type > 4) return 0;
    *palette_bytes = bytes[type];
    *colours = type == 0 ? t->width * t->height : type < 3 ? 16 : 256;
    *bits = type == 0 ? 16 : type < 3 ? 4 : 8;
    return 1;
}

void recolor_model(int model, int colour) {
    MODELHEADER* m = pbg->model_p->info[model].header;
    int i, colours, palette_bytes, bits;
    if (colour < 4 || colour >= NUM_COLORS || pbg->model_p->info[model].unready != 0) return;
    for (i = 0; i < (int)m->romtex_cnt; i++) {
        MBRomTexture* t = &m->romtexs[i];
        if (t->index == i && layout(t, &colours, &palette_bytes, &bits)) recolor_5a3(colour, (unsigned char*)t->data, colours);
    }   /* (another index: it shares the data of an earlier one) */
}

/* ---- copies of shared 2D art ---- */
#define COPIES 48
#define CHECK 512
typedef struct Copy {
    const void* from;
    int colour, w, h, format, size, check;
    unsigned used;
    unsigned char* data;       /* the copy, then the first `check` bytes of the original: another file may load there */
    GXTexObj tex;
    GXTlutObj tlut;
} Copy;
static Copy s_copy[COPIES];
static unsigned s_clock;

int recolor_bind(int texidx, int colour, int stage) {
    MODELHEADER* m = pbg->model_p->info[texidx >> 16].header;
    const MBRomTexture* t = &m->romtexs[texidx & 0xFFFF];
    int i, colours, palette_bytes, bits;
    Copy* c = NULL;
    if (colour < 4 || colour >= NUM_COLORS || !layout(t, &colours, &palette_bytes, &bits)) return 0;
    for (i = 0; i < COPIES && c == NULL; i++)
        if (s_copy[i].data != NULL && s_copy[i].from == t->data && s_copy[i].colour == colour) c = &s_copy[i];
    if (c == NULL || c->w != t->width || c->h != t->height || c->format != t->format || memcmp(c->data + c->size, t->data, c->check) != 0) {
        if (c == NULL) {
            c = &s_copy[0];
            for (i = 1; i < COPIES; i++)
                if (s_copy[i].used < c->used) c = &s_copy[i];
        }
        low_free(c->data);
        c->from = t->data;
        c->colour = colour;
        c->w = t->width;
        c->h = t->height;
        c->format = t->format;
        c->size = palette_bytes + c->w * c->h * bits / 8;
        c->check = c->size < CHECK ? c->size : CHECK;
        c->data = (unsigned char*)low_alloc(c->size + c->check);   /* the texture objects point at it */
        if (c->data == NULL) return 0;
        memcpy(c->data, t->data, c->size);
        memcpy(c->data + c->size, t->data, c->check);
        recolor_5a3(colour, c->data, colours);
        if (palette_bytes) {
            int name = 960 + (int)(c - s_copy);   /* the game uses the first hundred or so */
            GXInitTlutObj(&c->tlut, c->data, GX_TL_RGB5A3, colours);
            GXInitTexObjCI(&c->tex, c->data + palette_bytes, c->w, c->h, bits == 4 ? GX_TF_C4 : GX_TF_C8, GX_REPEAT, GX_REPEAT, 0, name);
        } else {
            GXInitTexObj(&c->tex, c->data, c->w, c->h, GX_TF_RGB5A3, GX_REPEAT, GX_REPEAT, 0);
        }
    }
    c->used = ++s_clock;
    if (palette_bytes) GXLoadTlut(&c->tlut, 960 + (int)(c - s_copy));
    GXLoadTexObj(&c->tex, (GXTexMapID)stage);
    return 1;
}
