/*
 * mb_font.c - MB text / drawtext layer (MB_FONT.OBJ).
 *
 * Font registration (MBNewFont), per-frame drawtext message queue
 * (MBDrawText/MBDrawSysText), message lock/save-restore stack, the text
 * rasteriser (MBRenderText) and the current-font attribute setters
 * (all held in the 0x80344E10.. sdata block).
 */
#include "types.h"

/* Queued text message: 44-byte records. */
typedef struct MBTextMsg {
    u32 flags;    /* 0x00: 0x02000000 marks the record; bit 0 hides it */
    s32 x;        /* 0x04 */
    s32 y;        /* 0x08 */
    f32 z;        /* 0x0C */
    char* text;   /* 0x10 */
    f32 xspace;   /* 0x14 */
    f32 xscale;   /* 0x18 */
    f32 yspace;   /* 0x1C */
    f32 yscale;   /* 0x20 */
    s16 font;     /* 0x24 */
    s16 seq;      /* 0x26: alternate texture index; -1 uses the font */
    u32 color;    /* 0x28 */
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
    MBBlitCell* cells; /* 0x4  maxCode+1 blit cells, 36B each */
    s32 count;         /* 0x8 */
    u32 flags;         /* 0xC  bit0 = remap punctuation/extended chars */
} MBFont;


/* .sdata */
s32 message_lock_level = -1;
f32 font_screen_scale = 2.0f;

/* .sbss (emitted in reverse definition order) */
f32 font_xspace;
f32 font_yspace;
f32 font_xscale;
f32 font_yscale;
u32 font_color;
s32 font_flags;
f32 font_z;
s32 button_x_tex;
s32 button_tri_tex;
s32 button_sq_tex;
s32 button_o_tex;
s32 button_l_tex;
s32 button_r_tex;
s32 button_u_tex;
s32 button_d_tex;
s32 fonts_changed;
s32 save_message_count;
s32 message_count;
s32 save_textbuf_count;
s32 textbuf_count;
s32 current_font_index;
s32 font_count;
extern u8* gWinGlobals;


extern void FatalError(const char* msg, s32 code);
extern void ErrorPrintf(const char* fmt, ...);
extern u32 strlen(const char* s);
extern char* strcpy(char* d, const char* s);
extern void* MBCreateBlit(s32, s32, s32, s32, s32, s32);
extern void MBRemoveBlit(void*);
extern void* AllocMem(s32);
extern void* memset(void* p, s32 c, u32 n);
extern void* memcpy(void* d, const void* s, u32 n);
extern void mbInitBlitEntry(void*, s32, s32);
extern void mbBlitProject(void*, s32, s32);
extern void mbBlitSetupVerts(void*, f32, f32, f32, f32);
extern void mbBlitCalcClip(void*, f32, f32);
extern void mbBlitCalcX(void*, s32*, s32*);
extern void mbBlitGetPage(void);
extern void mbBlitSetPage(void);
extern void DrawBlit(void*);
extern s32 MBOX_FindTexture_Err(const char* name, void* out, s32 err);

/* .bss, in GameCube order. The statics are laid out in declaration order
 * (before the global); the font table is shared with other units. */
static s32 mbfont_space[35];
static s32 lockFontCount[8];
static char textbuf[4096];
static s32 lockTextbufCount[8];
static MBTextMsg messages[500];
static s32 lockMessageCount[8];
MBFont* mbfonts[35];

s32 MBFontStringWidth(const char* str);

s32 MBFontMsgSetAlpha(MBTextMsg* arg0, u32 arg1) {
    u32 old = arg0->color;
    arg1 = 0x80 - (arg1 >> 1);
    arg0->color = old & 0xFFFFFF;
    old = (old >> 24) << 1;
    arg0->color |= arg1 << 24;
    return old;
}

s32 MBFontHeight(s32 arg0) {
    if (arg0 < 0) {
        arg0 = current_font_index;
    }
    return mbfonts[arg0]->height;
}

#pragma opt_strength_reduction off
#pragma opt_loop_invariants off
s32 MBFontStringWidth(const char* str) {
    s32 total = 0;
    const u8* p = (const u8*)str;
    MBFont* font;
    s32 c;
    s32 width;

    if (current_font_index < 0) {
        current_font_index = 0;
    }
    font = mbfonts[current_font_index];
    while (*p != 0) {
        c = *p;
        switch (c) {
        case '*':
            if (p[1] >= 'A' && p[1] <= 'Z') {
                p++;
                width = font_xscale * (f32)mbfonts[current_font_index]->height;
            }
            break;
        default:
            if (font->flags & 1) {
                if (c >= 0x80) {
                    c = *++p;
                } else if (c >= '0' && c <= '9') {
                } else if (c == '.') {
                    c = 0x3A;
                } else if (c == '-') {
                    c = 0x3B;
                } else {
                    break;
                }
            }
            mbBlitCalcX(&font->cells[c], &width, 0);
            width = (f32)width * font_xscale;
            if (width == 0 && c == ' ') {
                width = font_xscale * (f32)mbfont_space[current_font_index];
            }
            break;
        }
        p++;
        total += width;
    }
    return total;
}
#pragma opt_loop_invariants reset
#pragma opt_strength_reduction reset

void MBUnlockMessages(s32 arg0) {
    message_lock_level = arg0 - 1;
    if (message_lock_level < 0) {
        message_count = 0;
        textbuf_count = 0;
        return;
    }
    textbuf_count = lockTextbufCount[message_lock_level];
    message_count = lockMessageCount[message_lock_level];
}

void MBLockMessages(s32 arg0) {
    if (arg0 >= 8) {
        FatalError("MBLockMessages > max", 0x800000);
    }
    lockTextbufCount[arg0] = textbuf_count;
    lockMessageCount[arg0] = message_count;
    message_lock_level = arg0;
}

void MBClearText(void) {
    s32 idx = message_lock_level;

    save_textbuf_count = textbuf_count;
    save_message_count = message_count;
    if (idx < 0) {
        message_count = 0;
        textbuf_count = 0;
        return;
    }
    textbuf_count = lockTextbufCount[idx];
    message_count = lockMessageCount[idx];
}

/* 0x800B5DEC - MBRenderText : rasterise queued messages through the pb blit
 * pipeline in two layer passes (flag-8 messages render on the second). */
void MBRenderText(void)
{
    u8* wg = gWinGlobals;
    s32 layer = 2;
    MBBlitCell e;
    u8 unused[20];
    MBBlitCell* ent = &e;
    u8* pRec;
    s32 sx2;
    s32 sy2;
    s32 baseY;
    s32 spaceW;
    u32 white;
    s32 sx;
    s32 sy;
    s32 i;
    s32 x;
    s32 y;
    s32 c;
    s32 extra;
    s32 doClip;
    s32 t;
    f32 clipX;
    f32 clipY;
    f32* wp;
    const u8* text;
    s32 hb;
    MBFont* font;
    s32 glyph;
    s32 glyphValue;
    MBTextMsg* msg;
    u32 ch;

    if (fonts_changed) {
        fonts_changed = 0;
        return;
    }
    wp = *(f32**)(wg + 0x38);
    sx = (s32)(0.5 + font_screen_scale * wp[0]);
    sy = (s32)(0.5 + font_screen_scale * wp[1]);
    mbBlitGetPage();
    pRec = (u8*)&e.tex;
    sx2 = sx << 1;
    sy2 = sy << 1;
    white = 0x80808080;
    do {
        for (i = 0; i < message_count; i++) {
            msg = &messages[i];
            if (msg->flags & 1) {
                continue;
            }
            if (msg->flags & 8) {
                if (layer != 0) {
                    layer = 1;
                    continue;
                }
            } else {
                if (layer == 0) {
                    continue;
                }
            }
            t = msg->font;
            y = msg->y;
            x = msg->x;
            font = mbfonts[t];
            baseY = y;
            clipX = msg->xspace;
            clipY = msg->yspace;
            if (font == NULL) {
                continue;
            }
            ent->color = msg->color;
            ent->flags = msg->flags;
            doClip = (1.0f != msg->xspace || 1.0 != msg->yspace) ? 1 : 0;
            spaceW = (s32)(msg->xscale * (f32)mbfont_space[t]);
            text = (const u8*)msg->text;
            while ((ch = *text) != 0) {
                y = baseY;
                c = ch;
                hb = -1;
                extra = 0;
                if ((s32)ch == 0x2a) {
                    switch (text[1]) {
                    case 'X':
                        hb = button_x_tex;
                        break;
                    case 'T':
                        hb = button_tri_tex;
                        break;
                    case 'O':
                        hb = button_o_tex;
                        break;
                    case 'S':
                        hb = button_sq_tex;
                        break;
                    case 'L':
                        hb = button_l_tex;
                        break;
                    case 'R':
                        hb = button_r_tex;
                        break;
                    case 'U':
                        hb = button_u_tex;
                        break;
                    case 'D':
                        hb = button_d_tex;
                        break;
                    default:
                        if (c < font->count) {
                            glyph = font->cells[c].w;
                        } else {
                            glyph = 0;
                        }
                        break;
                    }
                    if (hb <= 0 && glyph == 0) {
                        goto next_char;
                    }
                } else {
                    if (font->flags & 1) {
                        if (c >= 0x80) {
                            extra = c - 0x80;
                            c = *++text;
                        } else if (c >= '0' && c <= '9') {
                        } else if (c == '.') {
                            c = 0x3a;
                        } else if (c == '-') {
                            c = 0x3b;
                        } else {
                            goto next_char;
                        }
                        glyph = font->cells[c].w;
                    } else {
                        if (c == 0) {
                            goto next_char;
                        }
                        if (c >= font->count) {
                            goto next_char;
                        }
                        glyphValue = font->cells[c].w;
                        glyph = glyphValue;
                        if (glyphValue == 0) {
                            if (c == 0x20) {
                                x += spaceW;
                            }
                            goto next_char;
                        }
                    }
                }
                memcpy(pRec, (u8*)&font->cells[c].tex, 0x18);
                if (hb > 0) {
                    text++;
                    glyph = font->height + 4;
                    if (msg->flags & 0x4000) {
                        x += (s32)((f32)glyph * msg->xscale);
                        goto next_char;
                    }
                    y -= 2;
                    mbInitBlitEntry(ent, hb, 0);
                    mbBlitProject(ent, glyph, glyph);
                    mbBlitSetupVerts(ent, 0.0f, 1.0f, 0.0f, 1.0f);
                    ent->color = white;
                    glyph -= 2;
                } else {
                    if (msg->seq >= 0) {
                        mbInitBlitEntry(ent, msg->seq, 0);
                    } else if (extra > 0) {
                        mbInitBlitEntry(ent, -1, extra);
                    }
                }
                wp = *(f32**)(wg + 0x38);
                ent->x =
                    (s16)(s32)(0.5 + (f32)x * wp[0]);
                wp = *(f32**)(wg + 0x38);
                ent->y =
                    (s16)(s32)(0.5 + (f32)y * wp[1]);
                ent->depth = (s32)(32.0 * msg->z);
                if (doClip) {
                    mbBlitCalcClip(ent, clipX, clipY);
                }
                if (msg->flags & 0x4000) {
                    ent->x -= sx;
                    ent->y -= sy;
                    ent->width += sx2;
                    ent->height += sy2;
                }
                x += (s32)((f32)glyph * msg->xscale);
                DrawBlit(ent);
                if (hb > 0) {
                    ent->color = msg->color;
                }
            next_char:
                text++;
            }
        }
    } while (--layer == 0);
    mbBlitSetPage();
}

s32 MBSetFont(s32 arg0) {
    s32 temp_r0;

    temp_r0 = current_font_index;
    current_font_index = arg0;
    return temp_r0;
}

s32 MBSetFontColor(u32 arg0) {
    s32 temp_r5;

    temp_r5 = font_color;
    font_color = temp_r5 & 0xFF000000;
    font_color |= ((arg0 >> 1U) & 0x7F7F7F) + 0x10101;
    return temp_r5 & 0xFFFFFF;
}

f32 MBSetFontZ(f32 farg0) {
    f32 temp_f0;

    temp_f0 = font_z;
    font_z = farg0;
    return temp_f0;
}

s32 MBSetFontFlags(s32 arg0) {
    s32 temp_r0;

    temp_r0 = font_flags;
    font_flags = arg0;
    return temp_r0;
}

s32 MBSetFontAlpha(u32 arg0) {
    u32 old = font_color;
    arg0 >>= 1;
    font_color = old & 0xFFFFFF;
    old = 0x80 - (old >> 24);
    font_color |= (0x80 - arg0) << 24;
    return old << 1;
}

void MBSetFontScale(f32 farg0, f32 farg1) {
    if (farg0 > 0.0f) {
        font_xscale = farg0;
    }
    if (farg1 > 0.0f) {
        font_yscale = farg1;
    }
}

void MBSetFontScaleSpace(f32 farg0, f32 farg1) {
    if (farg0 > 0.0f) {
        font_xspace = farg0;
        font_xscale = farg0;
    }
    if (farg1 > 0.0f) {
        font_yspace = farg1;
        font_yscale = farg1;
    }
}

#pragma push
MBTextMsg* MBDrawSysText(s32 x, s32 y, char* str) {
    s32 len;
    MBTextMsg* e;

    if (message_count >= 499) {
        return NULL;
    }
    len = strlen(str) + 1;
    if (textbuf_count + len >= 0xFFF) {
        return NULL;
    }
    if (x < 0) {
        x = -x - (MBFontStringWidth(str) >> 1);
    }
    if (y < 0 || y >= 0x180) {
        return NULL;
    }
    if (x < 0 || x >= 0x200) {
        return NULL;
    }
    e = &messages[message_count++];
    e->x = x;
    e->y = y;
    e->z = font_z;
    e->font = 0;
    e->xspace = e->yspace = 1.0f;
    e->xscale = e->yscale = 1.0f;
    e->text = textbuf + textbuf_count;
    e->color = font_color;
    e->flags = font_flags;
    e->seq = -1;
    strcpy(e->text, str);
    textbuf_count += len;
    return e;
}
#pragma pop

#pragma push
#pragma optimize_for_size on
MBTextMsg* MBDrawText(s32 x, s32 y, const char* str) {
    s32 len;
    MBTextMsg* e;

    if (message_count >= 499) {
        ErrorPrintf("TOO MANY DRAWTEXT MESSAGES: %d", message_count);
        return NULL;
    }
    len = strlen(str) + 1;
    if (textbuf_count + len >= 0xFFF) {
        ErrorPrintf("TOO MANY DRAWTEXT CHARACTERS: %d", textbuf_count + len);
        return NULL;
    }
    if (x < 0) {
        x = -x - (MBFontStringWidth(str) >> 1);
    }
    if (y < 0 || y >= 0x180) {
        return NULL;
    }
    e = &messages[message_count++];
    e->x = x;
    e->y = y;
    e->z = font_z;
    e->font = current_font_index;
    e->xspace = font_xspace;
    e->yspace = font_yspace;
    e->xscale = font_xscale;
    e->yscale = font_yscale;
    e->text = textbuf + textbuf_count;
    e->color = font_color;
    e->flags = font_flags;
    e->seq = -1;
    strcpy(e->text, str);
    textbuf_count += len;
    return e;
}
#pragma optimize_for_size reset
#pragma pop

typedef struct MBGlyphDef {
    s32 code;
    s32 w;
    s32 u;
    s32 v;
} MBGlyphDef;

typedef struct MBFontDef {
    char* texname;
    u32 flags;          /* low byte = glyph height; 0x100 = additive */
    MBGlyphDef* glyphs;
} MBFontDef;

typedef struct MBTexHdr {
    char Name[30];
    s16 Index;
    u16 Width;
    u16 Height;
} MBTexHdr;

#pragma push
#pragma optimize_for_size on
s32 MBNewFont(MBFontDef* desc, s32 key, s32 n, s32 perRow) {
    s32 i;
    MBGlyphDef* cell;
    MBFont* set;
    void* base;
    s32 max;
    u8* item;
    s32 id;
    s32 j;
    f32 su;
    f32 sv;
    MBTexHdr* tex;
    MBGlyphDef* c;

    su = 0.125f;
    tex = NULL;
    sv = su;
    base = MBCreateBlit(0, MBOX_FindTexture_Err(desc->texname, &tex, 1), 0, 0, -1, -1);
    if (base == NULL) {
        FatalError("MBNewFont: MBNewBlit failed", 0x800000);
    }
    if (tex != NULL) {
        su = 1.0 / tex->Width;
        sv = 1.0 / tex->Height;
    }

    c = desc->glyphs;
    max = 0;
    for (j = 0; j < n && (id = c->code) != 0; j++, c++) {
        if (id > max) {
            max = id;
        }
    }

    set = AllocMem(sizeof(MBFont));
    memset(set, 0, sizeof(MBFont));
    max++;
    set->cells = AllocMem(max * 0x24);
    set->count = max;
    memset(set->cells, 0, max * 0x24);
    if (desc->flags & 0x100) {
        set->flags |= 1;
    }
    set->height = desc->flags & 0xFF;

    cell = desc->glyphs;
    for (i = 0; i < n && (id = cell->code) != 0; i++, cell++) {
        item = (u8*)set->cells + id * 0x24;
        memcpy(item, base, 0x24);
        mbInitBlitEntry(item, -1, i / perRow);
        mbBlitProject(item, cell->w, set->height);
        *(u16*)(item + 0x20) = cell->w;
        *(u16*)(item + 0x22) = set->height;
        mbBlitSetupVerts(item, (f32)cell->u * su, su * (f32)(cell->u + cell->w),
                    (f32)cell->v * sv, sv * (f32)(cell->v + set->height));
    }
    MBRemoveBlit(base);

    if (current_font_index < 0) {
        current_font_index = font_count;
    }
    mbfont_space[font_count] = key;
    mbfonts[font_count] = set;
    font_count++;
    if (font_count >= 0x23) {
        FatalError("Too many fonts", 0x800000);
    }
    return font_count - 1;
}
#pragma pop

/* Unsigned view of the blit record: the window rescale reads x/y with lhz
 * (the renderer's glow adjustment reads the same halfwords with lha). */
typedef struct MBBlitCellU {
    u32 flags;
    u32 tex;
    u16 x;
    u16 y;
    s32 depth;
    u16 width;
    u16 height;
    u8 pad[0x10];
} MBBlitCellU;

void MBFontUpdateWindow(f32 sx, f32 sy) {
    s32 i, j;

    for (i = 0; i < font_count; i++) {
        MBFont* g = mbfonts[i];
        for (j = 0; j < g->count; j++) {
            MBBlitCellU* e = &((MBBlitCellU*)g->cells)[j];
            if (e->width != 0 && !(e->flags & 0x40)) {
                e->x = (s32)(e->x * sx);
                e->y = (s32)(e->y * sy);
                e->width = (s32)(e->width * sx);
                if (!(e->flags & 0x100)) {
                    e->height = (s32)(e->height * sy);
                }
            }
        }
    }
    {
        s32 pad[2];
    }
}

void MBInitFonts(void) {
    s32 i;

    font_count = 0;
    for (i = 0; i < 8; i++) {
        lockFontCount[i] = 0;
    }
    fonts_changed = 1;
    message_count = 0;
    textbuf_count = 0;
    current_font_index = -1;
    font_yspace = 1.0f;
    font_xspace = 1.0f;
    font_yscale = 1.0f;
    font_xscale = 1.0f;
    font_flags = 0;
    font_z = 0.25f;
    font_color = 0x80808080;
}

void MBHideMarkedMessages(void) {
    s32 i;

    for (i = 0; i < message_count; i++) {
        if (messages[i].flags & 0x02000000) {
            messages[i].flags |= 1;
        }
    }
}

void MBResetFonts(void) {
    message_count = 0;
    textbuf_count = 0;
    current_font_index = -1;
    font_yspace = 1.0f;
    font_xspace = 1.0f;
    font_yscale = 1.0f;
    font_xscale = 1.0f;
    font_flags = 0;
    font_z = 0.25f;
    font_color = 0x80808080;
}

void MBLockFonts(s32 arg0) {
    lockFontCount[arg0] = font_count;
}

void MBResetUnlockedFonts(s32 arg0) {
    if (font_count != lockFontCount[arg0]) {
        font_count = lockFontCount[arg0];
        fonts_changed = 1;
    }
    MBResetFonts();
    message_lock_level = -1;
}

void MBResetFontData(void) {
    MBResetFonts();
    message_lock_level = -1;
}
