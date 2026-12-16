#ifndef GAME_SYS_TEXPALETTE_H
#define GAME_SYS_TEXPALETTE_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Dolphin charPipeline texture palette (.tpl) structures. */
typedef struct CLUTHeader {
    /* 0x00 */ u16 numEntries;
    /* 0x02 */ u8 unpacked;
    /* 0x03 */ u8 pad8;
    /* 0x04 */ u32 format;
    /* 0x08 */ char* data;
} CLUTHeader, *CLUTHeaderPtr;

typedef struct TEXHeader {
    /* 0x00 */ u16 height;
    /* 0x02 */ u16 width;
    /* 0x04 */ u32 format;
    /* 0x08 */ char* data;
    /* 0x0C */ u32 wrapS;
    /* 0x10 */ u32 wrapT;
    /* 0x14 */ u32 minFilter;
    /* 0x18 */ u32 magFilter;
    /* 0x1C */ f32 LODBias;
    /* 0x20 */ u8 edgeLODEnable;
    /* 0x21 */ u8 minLOD;
    /* 0x22 */ u8 maxLOD;
    /* 0x23 */ u8 unpacked;
} TEXHeader, *TEXHeaderPtr;

typedef struct TEXDescriptor {
    /* 0x00 */ TEXHeaderPtr textureHeader;
    /* 0x04 */ CLUTHeaderPtr CLUTHeader;
} TEXDescriptor, *TEXDescriptorPtr;

typedef struct TEXPalette {
    /* 0x00 */ u32 versionNumber;
    /* 0x04 */ u32 numDescriptors;
    /* 0x08 */ TEXDescriptorPtr descriptorArray;
} TEXPalette, *TEXPalettePtr;

void TEXGetPalette(TEXPalettePtr* pal, char* name);
TEXDescriptorPtr TEXGet(TEXPalettePtr pal, u32 id);

#ifdef __cplusplus
}
#endif

#endif
