#ifndef GAME_MB_MB_STRUCT_H
#define GAME_MB_MB_STRUCT_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* One 16-byte entry of a model's ROM texture table (GameCube layout; the
 * Xbox ROMTEX is 0x40 bytes). Field names describe pb_texture.c's use of
 * format/model/flags/data/width/height/index; mb_blit, mb_poly, select and
 * screensaver read width at 0x0A and height at 0x0C. */
typedef struct MBRomTexture {
    /* 0x00 */ u8 format;
    /* 0x01 */ s8 model;
    /* 0x02 */ u16 flags;
    /* 0x04 */ void *data;
    /* 0x08 */ u16 _unk08;
    /* 0x0A */ u16 width;
    /* 0x0C */ u16 height;
    /* 0x0E */ s16 index;
} MBRomTexture;

void MBCopyTexture(s32 sourceIndex, s32 destinationIndex);
void MBSetRomTexture(s32 texidx, volatile MBRomTexture* texture);
MBRomTexture* MBRomTexPtr(s32 texidx);

#ifdef __cplusplus
}
#endif

#endif
