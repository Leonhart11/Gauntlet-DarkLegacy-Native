#ifndef GAME_SKINFX_H
#define GAME_SKINFX_H

#include "types.h"

/* -- skinfx (misc.h Id=3250, 0x18): skin/texture FX playback -- */
typedef struct skinfx {
    f32 nframes;             /* 0x00 */
    f32 frame;               /* 0x04 */
    f32 rate;                /* 0x08 */
    s32 texidx;              /* 0x0C */
    s32 repeat;              /* 0x10 */
    f32 ambientadd;          /* 0x14 */
} skinfx;                    /* size 0x18 */

#endif /* GAME_SKINFX_H */
