#ifndef CODE_MB_PB_TEXTURE_H
#define CODE_MB_PB_TEXTURE_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern s32 sCurrentWidth;
extern s32 sCurrentHeight;
extern s32 tex_load_page;
extern s32 tex_draw_page;
extern s32 tex_last_width;
extern s32 tex_last_height;
extern s32 pb_last_tex;
extern s32 pb_last_drawmode;
extern const u64 sTlutRegionMasks[2];
extern const s32 sTlutRegionFirst[2];
extern const s32 sTlutRegionEnd[2];
extern const s32 sTlutTexFormats[2];
extern const s32 sTlutNameBase[2];
extern u8 sTexCacheFormatted;
extern s32 sTexCacheLast;
extern s32 sSpecialTlutState;
extern s32 loading_lightmaps;
extern s32 sNum256EntryPalettes;
extern s32 sNum16EntryPalettes;
extern u8 sBlitTexChanged;
/* u32[2] in pb_texture.c. Unsized on purpose: pb_dma.c addresses them
 * as non-small data, and a sized declaration moves them to r13 there. */
extern u32 tex_page_addr[];
extern u32 tex_page_start[];
extern s32 pb_default_tex_idx;
extern u16 * sSpecialTlut256;
extern u16 * sSpecialTlut16;
extern u64 sTlutRegionsLocked;
extern u64 sTlutRegionsUsed;
extern s32 texfmt[26];

void sSetTexture(s32 TexIndex, s32 Stage);
void pbTextureFormatTextureCache(s32 Mode);
s32 pbAllocTlutRegion(u8 type, u32 id);
s32 pbLoadTex(u32 texidx);
void pbDeleteModelTextures(s32 model);
void pbInitTlutRegions(void);
void pbSetupTextures(s32 id);
void pbResetTextures(void);
void pbDeleteTexture(s32 texidx);
void pbSetupTexture(s32 model);
void pbLoadLightMaps(void);
void pbLoadPalettes(void);
/* pbTexLoaded(s32, s32, s32) is not declared here: mb_blit.c calls it as
 * (u32, u16, s32), which schedules its call site differently. */
void MBSetTexMipK(s32 k);
s32 MBGetTexMipK(void);
void pbRemoveAllTextures(s32 level);
void pbGetCurrentTextureDim(s32 *Width, s32 *Height);
void pbSetTexture(s32 texidx, s32 Stage);
void pbResetTexture(void);
void pbInitTexture(void);

#ifdef __cplusplus
}
#endif

#endif
