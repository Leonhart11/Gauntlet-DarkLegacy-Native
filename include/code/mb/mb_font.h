#ifndef CODE_MB_MB_FONT_H
#define CODE_MB_MB_FONT_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Queued text message: 44-byte records. */
typedef struct MBTextMsg {
    u32 flags;    /* 0x00: bit 0 hides it; MBHideMarkedMessages sets bit 0 where 0x02000000 is set */
    s32 x;        /* 0x04 */
    s32 y;        /* 0x08 */
    f32 z;        /* 0x0C */
    char* text;   /* 0x10: copied text in the message character buffer */
    f32 xscale;   /* 0x14 */
    f32 xspace;   /* 0x18 */
    f32 yscale;   /* 0x1C */
    f32 yspace;   /* 0x20 */
    s16 font;     /* 0x24 */
    s16 seq;      /* 0x26: alternate texture index; -1 uses the font */
    u32 color;    /* 0x28 */
#ifdef PLATFORM_PC
    s32 exact;    /* 1: the text stands at fx, fy, between whole steps of the 512x384 screen too, not at x, y */
    f32 fx, fy;
    struct PCLabel *label;   /* it follows a place in the world (btext.c) */
#endif
} MBTextMsg;

/* GC letter record: 36-byte stride in MBNewFont / MBRenderText's local. */
typedef struct MBBlitCell {
    u32 flags;     /* 0x00 */
    u32 tex;       /* 0x04 */
    s16 x;         /* 0x08 */
    s16 y;         /* 0x0A */
    s32 depth;     /* 0x0C */
    u16 width;     /* 0x10 */
    u16 height;    /* 0x12 */
    u16 s_left;    /* 0x14 */
    u16 s_right;   /* 0x16 */
    u16 t_top;     /* 0x18 */
    u16 t_bot;     /* 0x1A */
    u32 color;     /* 0x1C */
    u16 w;         /* 0x20: original glyph width */
    u16 h;         /* 0x22: original glyph height */
} MBBlitCell;

typedef struct MBFont {
    s32 height;        /* 0x0 */
    MBBlitCell* cells; /* 0x4  maxCode+1 blit cells, 36B each, indexed by code */
    s32 count;         /* 0x8 */
    u32 flags;         /* 0xC  bit0: only digits, '.'->0x3A, '-'->0x3B and two-byte
                        *       (>= 0x80) codes have glyphs (MBFontStringWidth) */
} MBFont;

typedef struct MBGlyphDef {
    s32 code;
    s32 w;
    s32 u;
    s32 v;
} MBGlyphDef;

typedef struct MBFontDef {
    char* texname;
    u32 flags;          /* low byte = glyph height; 0x100 sets MBFont.flags bit0 */
    MBGlyphDef* glyphs;
} MBFontDef;

extern s32 message_lock_level;
extern f32 font_screen_scale;
extern f32 scaleX;
extern f32 scaleY;
extern f32 scaleX_sp;
extern f32 scaleY_sp;
extern u32 fontColor;
extern s32 fontFlags;
extern f32 fontZ;
extern s32 button_x_tex;
extern s32 button_tri_tex;
extern s32 button_sq_tex;
extern s32 button_o_tex;
extern s32 button_l_tex;
extern s32 button_r_tex;
extern s32 button_u_tex;
extern s32 button_d_tex;
extern s32 fonts_just_removed;
extern s32 save_message_count;
extern s32 message_count;
extern s32 save_textbuf_count;
extern s32 textbuf_count;
extern s32 current_font_index;
extern s32 font_count;
extern MBFont* fonts[35];

s32 MBFontStringWidth(const char* ss);
s32 MBFontMsgSetAlpha(MBTextMsg* msg, u32 alpha);
s32 MBFontHeight(s32 fontidx);
void MBUnlockMessages(s32 level);
void MBLockMessages(s32 level);
void MBClearText(void);
void MBRenderText(void);
s32 MBSetFont(s32 index);
s32 MBSetFontColor(u32 color);
f32 MBSetFontZ(f32 z);
s32 MBSetFontFlags(s32 flags);
s32 MBSetFontAlpha(u32 alpha);
void MBSetFontScaleSpace(f32 scale_x, f32 scale_y);
void MBSetFontScale(f32 scale_x, f32 scale_y);
MBTextMsg* MBDrawSysText(s32 x, s32 y, char* str);
MBTextMsg* MBDrawText(s32 x, s32 y, const char* str);
s32 MBNewFont(MBFontDef* font_info, s32 space, s32 font_max, s32 blit_max);
void MBFontUpdateWindow(f32 scalex, f32 scaley);
void MBInitFonts(void);
void MBHideMarkedMessages(void);
#ifdef PLATFORM_PC
void pc_text_labels(void (*place)(MBTextMsg* msg));   /* calls it for every text that follows a place */
#endif
void MBResetFonts(void);
void MBLockFonts(s32 level);
void MBResetUnlockedFonts(s32 level);
void MBResetFontData(void);

#ifdef __cplusplus
}
#endif

#endif
