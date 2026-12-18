#ifndef GAME_PBWINDOW_H
#define GAME_PBWINDOW_H

/* pbwindow.h: the pb module-global block
 * (*pbg, Xbox struct PBGLOBAL), included by most mb and pb units.
 * The window types (PBWINDOW, PBGLOBAL_WINDOW, PBWINSTATIC) and the
 * pb_window.c globals are in game/pb/pb_window.h. */

#include "types.h"
#include "game/pb/pb_window.h"
#include "game/pb/pb_model.h" /* PBGLOBAL_MODEL */

/* The per-module global blocks the pointers below lead to (Xbox names; the
 * offsets are GC's: Xbox's PBGLOBAL_TEXTURE is 0x370 with last_tex at 0x358). */
typedef struct PBGLOBAL_FRAME {
    /* 0x00 */ s32 flags;
    /* 0x04 */ s32 frame_cnt;
    /* 0x08 */ s32 odd_frame;
    /* 0x0C */ u8* buf;
    /* 0x10 */ s32 mode;
    /* 0x14 */ s32 new_mode;
    /* 0x18 */ s32 default_mode;
    /* 0x1C */ u8 clear_color[4];
    /* 0x20 */ s32 width;
    /* 0x24 */ s32 height;
    /* 0x28 */ s32 virtual_width;
    /* 0x2C */ s32 virtual_height;
    /* 0x30 */ s32 zmin;
    /* 0x34 */ s32 zmax;
    /* 0x38 */ f32 center_x;
    /* 0x3C */ f32 center_y;
    /* 0x40 */ s32 dirty;
    /* 0x44 */ s32 vram_tex_base;
    /* 0x48 */ s32 reset;
} PBGLOBAL_FRAME;

typedef struct PBGLOBAL_BLIT {
    /* 0x00 */ f32 scale_x;
    /* 0x04 */ f32 scale_y;
    /* 0x08 */ s32 screen_left;
    /* 0x0C */ s32 screen_top;
    /* 0x10 */ s32 screen_width;
    /* 0x14 */ s32 screen_height;
} PBGLOBAL_BLIT;

typedef struct PBGLOBAL_TEXTURE {
    /* 0x000 */ u8 _pad00[0x2B0];
    /* 0x2B0 */ s32 last_tex;
    /* 0x2B4 */ s32 mip_k;
    /* 0x2B8 */ s32 mip_l;
    /* 0x2BC */ s32 mip_minfilter;
    /* 0x2C0 */ s32 mip_magfilter;
    /* 0x2C4 */ u8 _pad2c4[4];
} PBGLOBAL_TEXTURE;

/* Lighting block (pbg->attribute_p; default pb_global_attribute in
 * pb_attribute.c). Xbox struct PBGLOBAL_ATTRIBUTE (0x678) and its member types,
 * names from the Xbox PDB. The GC env block is 0x28 bytes shorter (0x78 vs
 * 0xA0), so every later field sits 0x28 earlier; GC size 0x650. */

/* Xbox PB_LIGHTMOD: per-lighting-mode scale and ambient offset (MBNoShadeMod,
 * MBLightmapMod; read by pb_objregs.cpp setPrimColor). */
typedef struct PB_LIGHTMOD {
    /* 0x0 */ f32 scale;
    /* 0x4 */ f32 ambient_add;
} PB_LIGHTMOD;

/* Xbox PBAMBLIGHT */
typedef struct PBAMBLIGHT {
    /* 0x0 */ f32 color[4];
} PBAMBLIGHT;

/* Xbox PBDIRLIGHT: colour * intensity, normalised direction (MBAddLight). */
typedef struct PBDIRLIGHT {
    /* 0x00 */ f32 color[4];
    /* 0x10 */ f32 dir[4];
} PBDIRLIGHT;

/* Xbox PBPOSLIGHTVU (pos[4], color[4]): the per-frame positional-light packet
 * pbWinSetup builds; GC keeps 1/radius^2 in pos's w and the light's
 * attenuation * scale_plights in color's w. */
typedef struct PBPOSLIGHTVU {
    /* 0x00 */ f32 pos[3];
    /* 0x0C */ f32 k;          /* 1 / (radius * radius) */
    /* 0x10 */ f32 color[3];   /* colour * 128 */
    /* 0x1C */ f32 intensity;  /* atten * scale_plights */
} PBPOSLIGHTVU;

/* Xbox PBPOSLIGHT, 0x50 bytes; GC never reads vu_pos/vu_color. */
typedef struct PBPOSLIGHT {
    /* 0x00 */ f32 color[4];
    /* 0x10 */ f32 pos[4];
    /* 0x20 */ f32 radius;
    /* 0x24 */ f32 atten;
    /* 0x28 */ struct PBPOSLIGHT* next;
    /* 0x2C */ u32 id;
    /* 0x30 */ f32 vu_pos[4];
    /* 0x40 */ f32 vu_color[4];
} PBPOSLIGHT;

typedef struct PBGLOBAL_ATTRIBUTE {
    /* 0x000 */ u8 env[0x78];          /* Xbox PBENV_PACKET env (0xA0); GC never reads it */
    /* 0x078 */ f32 zmod_multiplier;
    /* 0x07C */ s32 chrome_acos_mode;
    /* 0x080 */ PB_LIGHTMOD lmod_noshade;
    /* 0x088 */ PB_LIGHTMOD lmod_lmap;
    /* 0x090 */ PB_LIGHTMOD lmod_dlights;
    /* 0x098 */ f32 scale_plights;
    /* 0x09C */ s32 ndlights;
    /* 0x0A0 */ s32 nplights;
    /* 0x0A4 */ PBAMBLIGHT amb;
    /* 0x0B4 */ PBPOSLIGHT* plight_list;
    /* 0x0B8 */ PBPOSLIGHT* plight_free;
    /* 0x0BC */ PBDIRLIGHT dlights[1]; /* MBAddLight writes up to 3, into plights_vu (as on Xbox) */
    /* 0x0DC */ PBPOSLIGHTVU plights_vu[12];
    /* 0x25C */ f32 plights_radius[12];
    /* 0x28C */ PBPOSLIGHT plights[12];
    /* 0x64C */ u8 pad64C[4];          /* GC object is 0x650 bytes; nothing accesses this */
} PBGLOBAL_ATTRIBUTE;

struct PBGLOBAL_MEM; /* scratch-buffer pool; defined in pb_mem.c */

/* Module-global state block (*pbg). Xbox: struct PBGLOBAL (Size=0x48),
 * the table of per-module global pointers; field names and order from it. */
typedef struct PBGLOBAL {
    /* 0x00 */ void* initialized;   /* enum PBMODULELIST                    */
    /* 0x04 */ PBWINDOW* cwin_p;    /* current window                      */
    /* 0x08 */ void* cfrm_p;        /* Xbox: PBFRAMEBUF *                  */
    /* 0x0C */ void* error_p;
    /* 0x10 */ PBGLOBAL_FRAME* frame_p;
    /* 0x14 */ void* render_p;
    /* 0x18 */ PBGLOBAL_WINDOW* window_p;
    /* 0x1C */ struct PBGLOBAL_ATTRIBUTE* attribute_p;
    /* 0x20 */ void* screen_p;
    /* 0x24 */ void* stats_p;
    /* 0x28 */ void* diag_p;
    /* 0x2C */ struct PBGLOBAL_MEM* mem_p;
    /* 0x30 */ PBGLOBAL_MODEL* model_p;
    /* 0x34 */ void* text_p;
    /* 0x38 */ PBGLOBAL_BLIT* blit_p;
    /* 0x3C */ void* geom_p;
    /* 0x40 */ PBGLOBAL_TEXTURE* texture_p;
    /* 0x44 */ void* utils_p;       /* Xbox: PBGLOBAL_UTILS * (one int, dummy);
                                     * GC points it at pb_global_utils (pb_utils.c) */
} PBGLOBAL;


/* Defined in pb_global.c (as PBGlobal *volatile; see pb_global.h). */
extern PBGLOBAL* pbg;   /* .sbss 0x80344FC0 */

#endif /* GAME_PBWINDOW_H */
