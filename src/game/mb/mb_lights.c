/*
 * game/mb/mb_lights.c: MB scene lighting (Xbox mb_lights.obj), .text
 * 0x800B6CDC-0x800B6ED8, between mb_font.c and mb_main.cpp.
 *
 * Directional lights and ambient colour live in pbg->attribute_p, the
 * clear colour in pbg->frame_p.  MBInitLights zeroes the light count
 * (called from MBInit and InitLighting); MBAddLight adds up to three
 * directional lights (colour scaled by intensity, direction normalised);
 * MBSetAmbient and MBSetBGColor set the ambient RGB and the clear colour.
 *
 * The four functions are in reverse Xbox order (Xbox: MBAddLight,
 * MBInitLights, MBSetBGColor, MBSetAmbient).  light_default_dir is at 0x80115D70
 * (.rodata, 12 bytes).
 */
#include "types.h"
#include "game/mb/mb_lights.h"
#include "game/ps2/ml_fmath.h"
#include "game/ps2/ml_error.h"
#include "game/pbwindow.h"




/* Xbox light_default_dir (0x80115D70) */
static const f32 light_default_dir[3] = {-0.3f, -1.4f, 1.0f};

/* 0x800B6CDC - MBSetAmbient */
void MBSetAmbient(f32 inten, f32* color)
{
    PBGLOBAL* wg = pbg;

    if (color) {
        wg->attribute_p->amb.color[0] = color[0] * inten;
        wg->attribute_p->amb.color[1] = color[1] * inten;
        wg->attribute_p->amb.color[2] = color[2] * inten;
    } else {
        wg->attribute_p->amb.color[0] = inten;
        wg->attribute_p->amb.color[1] = inten;
        wg->attribute_p->amb.color[2] = inten;
    }
}

/* 0x800B6D38 - MBSetBGColor */
void MBSetBGColor(int r, int g, int b)
{
    PBGLOBAL* wg = pbg;

    *(u32*)wg->frame_p->clear_color = (r << 16) | (g << 8) | b;
    wg->frame_p->dirty = 1;
}

/* 0x800B6D64 - MBInitLights */
void MBInitLights(void)
{
    pbg->attribute_p->ndlights = 0;
}

/* 0x800B6D78 - MBAddLight */
int MBAddLight(f32* dir, f32* color, f32 inten)
{
    PBGLOBAL* wg = pbg;
    int idx;

    if (wg->attribute_p->ndlights >= 3) {
        Errorf("Too many lights");
        return -1;
    }
    idx = wg->attribute_p->ndlights++;

    if (color) {
        wg->attribute_p->dlights[idx].color[0] = color[0] * inten;
        wg->attribute_p->dlights[idx].color[1] = color[1] * inten;
        wg->attribute_p->dlights[idx].color[2] = color[2] * inten;
    } else {
        wg->attribute_p->dlights[idx].color[0] = inten;
        wg->attribute_p->dlights[idx].color[1] = inten;
        wg->attribute_p->dlights[idx].color[2] = inten;
    }

    if (dir) {
        wg->attribute_p->dlights[idx].dir[0] = dir[0];
        wg->attribute_p->dlights[idx].dir[1] = dir[1];
        wg->attribute_p->dlights[idx].dir[2] = dir[2];
    } else {
        wg->attribute_p->dlights[idx].dir[0] = light_default_dir[0];
        wg->attribute_p->dlights[idx].dir[1] = light_default_dir[1];
        wg->attribute_p->dlights[idx].dir[2] = light_default_dir[2];
    }

    NormalVector(wg->attribute_p->dlights[idx].dir);
    return idx;
}
