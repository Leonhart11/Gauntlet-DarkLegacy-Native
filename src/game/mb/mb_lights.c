/* game/mb/mb_lights.c: 0x800B6CDC-0x800B6ED8. From sabishii-bit's Gauntlet decomp (game/mb/mb_lights.c), names mapped to this project's symbols. */
/*
 * mb_lights.c - MB scene lighting (mb_lights.obj).
 *
 * A tiny TU sitting just below mb_main in the MB graphics library: it owns the
 * per-scene light list and ambient/background colour held in the g3d render
 * context (gWinGlobals->attribute_p / gWinGlobals->screen). MBInitLights clears the
 * light count each frame; MBAddLight installs up to three directional lights
 * (colour scaled by intensity, direction normalised); MBSetAmbient/MBSetBGColor
 * set the scene ambient RGB and clear colour.
 *
 * Address range 0x800B6CDC..0x800B6ED8 (4 functions, reverse-Xbox order:
 * MBSetAmbient, MBSetBGColor, MBInitLights, MBAddLight). Names come from the
 * Xbox shell3D PDB (mb_lights.obj); MBAddLight's "Too many lights" assert and
 * the light_default_dir {-0.3,-1.4,1.0} constant (@0x80115D70) pin the TU.
 *
 * cflags_demo (-O4 no-peephole, -Cpp_exceptions on, -str reuse,readonly).
 */
#include "types.h"
#include "game/mb/mb_lights.h"
#include "game/ps2/ml_fmath.h"
#include "game/ps2/ml_error.h"
#include "game/pbwindow.h"

/* g3d scene / render context reached via gWinGlobals (window/model-mgr ctx). */
typedef struct MBLight {   /* 0x20 */
    /* 0x00 */ f32 color[3];   /* colour * intensity */
    /* 0x0C */ f32 unk0C;
    /* 0x10 */ f32 dir[3];     /* normalised direction */
    /* 0x1C */ f32 unk1C;
} MBLight;

typedef struct PBGLOBAL_ATTRIBUTE {
    /* 0x00 */ u8 _pad0[0x9C];
    /* 0x9C */ s32 lightCount;
    /* 0xA0 */ f32 _padA0;
    /* 0xA4 */ f32 ambient[3];
    /* 0xB0 */ u8 _padB0[0xC];
    /* 0xBC */ MBLight lights[3];
} PBGLOBAL_ATTRIBUTE;



/* light_default_dir @0x80115D70 : {-0.3f, -1.4f, 1.0f} */
static const f32 light_default_dir[3] = {-0.3f, -1.4f, 1.0f};

/* 0x800B6CDC - MBSetAmbient */
void MBSetAmbient(f32 intensity, f32* rgb)
{
    PBGLOBAL* wg = gWinGlobals;

    if (rgb) {
        wg->attribute_p->ambient[0] = rgb[0] * intensity;
        wg->attribute_p->ambient[1] = rgb[1] * intensity;
        wg->attribute_p->ambient[2] = rgb[2] * intensity;
    } else {
        wg->attribute_p->ambient[0] = intensity;
        wg->attribute_p->ambient[1] = intensity;
        wg->attribute_p->ambient[2] = intensity;
    }
}

/* 0x800B6D38 - MBSetBGColor */
void MBSetBGColor(int r, int g, int b)
{
    PBGLOBAL* wg = gWinGlobals;

    *(u32*)wg->frame_p->clear_color = (r << 16) | (g << 8) | b;
    wg->frame_p->dirty = 1;
}

/* 0x800B6D64 - MBInitLights */
void MBInitLights(void)
{
    gWinGlobals->attribute_p->lightCount = 0;
}

/* 0x800B6D78 - MBAddLight */
int MBAddLight(f32* dir, f32* color, f32 intensity)
{
    PBGLOBAL* wg = gWinGlobals;
    int idx;

    if (wg->attribute_p->lightCount >= 3) {
        ErrorPrintf("Too many lights");
        return -1;
    }
    idx = wg->attribute_p->lightCount++;

    if (color) {
        wg->attribute_p->lights[idx].color[0] = color[0] * intensity;
        wg->attribute_p->lights[idx].color[1] = color[1] * intensity;
        wg->attribute_p->lights[idx].color[2] = color[2] * intensity;
    } else {
        wg->attribute_p->lights[idx].color[0] = intensity;
        wg->attribute_p->lights[idx].color[1] = intensity;
        wg->attribute_p->lights[idx].color[2] = intensity;
    }

    if (dir) {
        wg->attribute_p->lights[idx].dir[0] = dir[0];
        wg->attribute_p->lights[idx].dir[1] = dir[1];
        wg->attribute_p->lights[idx].dir[2] = dir[2];
    } else {
        wg->attribute_p->lights[idx].dir[0] = light_default_dir[0];
        wg->attribute_p->lights[idx].dir[1] = light_default_dir[1];
        wg->attribute_p->lights[idx].dir[2] = light_default_dir[2];
    }

    NormalVector(wg->attribute_p->lights[idx].dir);
    return idx;
}
