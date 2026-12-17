/*
 * mb_struct.c (.text 0x800B9EBC..0x800BA084, between mb_stats.c and mb_tree.c):
 * the MB library's ROM-texture table accessors. MBRomTexPtr returns a pointer
 * to a texture's 16-byte entry (FatalError "MBRomTexPtr: texidx < 0" for a
 * negative index); MBCopyTexture copies one entry over another;
 * MBSetRomTexture stores a caller's entry but keeps the slot's flags and
 * _unk08. Names from the Xbox mb_struct.obj (MBRomTexPtr, MBGetRomTexture,
 * MBSetRomTexture, MBCopyTexture); MBGetRomTexture has no GC symbol.
 */

#include "types.h"
#include "game/mb/mb_struct.h"
#include "game/ps2/ml_error.h"
#include "game/pb/pb_texture.h"
#include "game/pbwindow.h"


typedef struct MBRomTexturePageData {
    u8 _pad00[0x58];
    MBRomTexture* textures;
} MBRomTexturePageData;

typedef struct MBRomTexturePage {
    u32 unk00;
    MBRomTexturePageData* data;
    u32 unk08;
    u32 unk0C;
} MBRomTexturePage;


static inline MBRomTexture* romTexPtr(s32 texidx, PBGLOBAL* globals)
{
    MBRomTexturePage* page;
    s32 pageOffset;
    MBRomTexturePageData* data;
    MBRomTexture* tex;

    if (texidx < 0) {
        FatalError("MBRomTexPtr: texidx < 0", 0x800000);
    }
    pageOffset = (texidx >> 16) << 4;
    page = (MBRomTexturePage*)globals->model_p;
    page = (MBRomTexturePage*) ((u8*) page + pageOffset);
    data = page->data;
    tex = &data->textures[(u32) texidx & 0xFFFF];
    return tex;
}

/* 0x800B9EBC */
void MBCopyTexture(s32 sourceIndex, s32 destinationIndex)
{
    MBRomTexture* source;
    MBRomTexture* destination;

    pbDeleteTexture(destinationIndex);
    source = romTexPtr(sourceIndex, gWinGlobals);
    destination = romTexPtr(destinationIndex, gWinGlobals);
    *destination = *source;
}

/* 0x800B9F88 */
void MBSetRomTexture(s32 texidx, volatile MBRomTexture* texture)
{
    register u16 keep8;
    register u16 keep2;
    MBRomTexture* destination;
    PBGLOBAL* globals;

    pbDeleteTexture(texidx);
    globals = gWinGlobals;
    destination = romTexPtr(texidx, globals);
    keep2 = destination->flags;
    keep8 = destination->_unk08;
    *destination = *texture;
    destination->flags = keep2;
    destination->_unk08 = keep8;
}

/* 0x800BA024 */
MBRomTexture* MBRomTexPtr(s32 texidx)
{
    return romTexPtr(texidx, gWinGlobals);
}
