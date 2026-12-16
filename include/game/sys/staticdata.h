#ifndef GAME_SYS_STATICDATA_H
#define GAME_SYS_STATICDATA_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Embedded asset blobs (config.yml extract:). GUESS: the names
 * gStaticModelData and gStaticAnimData (see staticdata.c). */
extern u8 gStaticModelData[0x10E460]; /* static objects.ngc + textures.ngc */
extern u8 gStaticAnimData[0xC0];      /* static anim.ps2 */
extern u8 gDefaultFontData[0x630];    /* font8x8.fnt */

#ifdef __cplusplus
}
#endif

#endif
