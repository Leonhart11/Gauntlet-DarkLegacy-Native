/* game/mb/mb_struct.c: 0x800B9EBC-0x800BA084. From sabishii-bit's Gauntlet decomp (game/mb/mb_struct.c), names mapped to this project's symbols. */
/*
 * mb_struct.c - MB rom-texture descriptor management (mb_struct.obj).
 *
 * The MB library's ROM-texture table accessors: MBRomTexPtr returns a pointer
 * to a texture descriptor entry (indexed via the model-manager's texture table,
 * asserting texidx >= 0 with 'MBRomTexPtr: texidx < 0' via FatalError), and the
 * Set/Copy helpers move 16-byte descriptors between slots. MBInitStats, the
 * counter reset before them, is in mb_stats.c.
 *
 * Range 0x800B9EBC..0x800BA084 (3 fns), between mb_stats.c (ends 0x800B9EBC)
 * and mb_tree.c (starts 0x800BA084). Names from the Xbox shell3D PDB
 * (mb_struct.obj: MBRomTexPtr/MBGetRomTexture/MBSetRomTexture/MBCopyTexture;
 * MBGetRomTexture appears inlined on GC). cflags_demo, C++ exceptions on.
 *
 * Status: NonMatching wired skeleton (stubs). Full bodies not reconstructed.
 */

#include "types.h"
#include "game/mb/mb_struct.h"
#include "game/ps2/ml_error.h"
#include "game/pb/pb_texture.h"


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

typedef struct MBStructGlobals {
    u8 _pad00[0x30];
    MBRomTexturePage* texturePages;
} MBStructGlobals;

/* This file's own view of *gWinGlobals; the shared one is PBWINGLOBALS in game/pbwindow.h. */
extern MBStructGlobals* gWinGlobals;

static inline MBRomTexture* romTexPtr(s32 texidx, MBStructGlobals* globals)
{
    MBRomTexturePage* page;
    s32 pageOffset;

    if (texidx < 0) {
        FatalError("MBRomTexPtr: texidx < 0", 0x800000);
    }
    pageOffset = (texidx >> 16) << 4;
    page = globals->texturePages;
    page = (MBRomTexturePage*) ((u8*) page + pageOffset);
    return &page->data->textures[(u32) texidx & 0xFFFF];
}

/* 0x800B9EBC */
void MBCopyTexture(s32 sourceIndex, s32 destinationIndex)
{
    MBRomTexture* source;
    MBRomTexture* destination;
    u8 unused[16];

    pbDeleteTexture(destinationIndex);
    source = romTexPtr(sourceIndex, gWinGlobals);
    destination = romTexPtr(destinationIndex, gWinGlobals);
    *destination = *source;
}

/* 0x800B9F88 */
void MBSetRomTexture(s32 texidx, volatile MBRomTexture* texture)
{
    u8 unused[8];
    register u16 keep8;
    register u16 keep2;
    MBRomTexture* destination;
    MBStructGlobals* globals;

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
    u8 unused[8];

    return romTexPtr(texidx, gWinGlobals);
}
