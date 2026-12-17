/*
 * Assets compiled into the executable: the "static" model, its animation
 * set and the default font. The game uses them in place of files:
 *   MBOX_AllocModelMem(.., "static") -> gStaticModelData (mb_model.c)
 *   LoadModel("static", ...)         -> gStaticAnimData  (glue.c)
 *   LoadFonts(0, ...)                -> gDefaultFontData (btext.c)
 * All three are raw little-endian tool output (the model still carries its
 * "E:/GPS2/Disk/static/" source path) and are byte-swapped at load time.
 * The bytes are extracted from the original executable by dtk (config.yml
 * `extract:`) into build/GUNE5D/include/assets/.
 *
 * The file name and gStaticModelData/gStaticAnimData are descriptive: GC-only
 * data with no Xbox counterpart, so nothing records the original names.
 * GUESS: 32-byte alignment (GX wants 32-byte aligned texture data); 16 builds
 * the same, as the blobs start 32-aligned and their sizes are multiples of 32;
 * 8 or none changes main.dol.
 */
#include "types.h"
#include "game/sys/staticdata.h"

u8 gStaticModelData[0x10E460] ATTRIBUTE_ALIGN(32) = {
#include "assets/static_model.inc"
};

u8 gStaticAnimData[0xC0] ATTRIBUTE_ALIGN(32) = {
#include "assets/static_anim.inc"
};

u8 gDefaultFontData[0x630] ATTRIBUTE_ALIGN(32) = {
#include "assets/default_font.inc"
};
