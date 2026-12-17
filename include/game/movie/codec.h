#ifndef GAME_MOVIE_CODEC_H
#define GAME_MOVIE_CODEC_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* YCbCr -> RGB convert and the little-endian readers (codec.cpp). */
extern u8 *gDTextBuf;
extern u32 gDTextInitCount;

void VQYCbCrToRGB(void *unused, u8 *p);
u16 ReadU16LE(u8 *src);
u32 ReadU32LE(u8 *src);
u32 ReadF32LE(u8 *src);

#ifdef __cplusplus
}
#endif

#endif
