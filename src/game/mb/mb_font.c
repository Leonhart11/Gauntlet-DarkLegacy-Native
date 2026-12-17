/*
 * mb_font.c - MB text / drawtext layer (MB_FONT.OBJ).
 *
 * Font registration (MBNewFont), per-frame drawtext message queue
 * (MBDrawText/MBDrawSysText), message lock/save-restore stack, the text
 * rasteriser (MBRenderText) and the current-font attribute setters
 * (their state is in .sbss 0x80344E10..0x80344E68).
 */
#include "types.h"
#include "game/mb/mb_font.h"
#include "game/ps2/ml_error.h"
#include "game/sys/ml_mem.h"
#include "game/mb/mb_model.h"
#include "game/mb/mb_blit.h"
#include "game/pbwindow.h"





/* .sdata */
s32 message_lock_level = -1;
f32 font_screen_scale = 2.0f;

/* .sbss (emitted in reverse definition order) */
f32 scaleX_sp;
f32 scaleY_sp;
f32 scaleX;
f32 scaleY;
u32 fontColor;
s32 fontFlags;
f32 fontZ;
s32 button_x_tex;
s32 button_tri_tex;
s32 button_sq_tex;
s32 button_o_tex;
s32 button_l_tex;
s32 button_r_tex;
s32 button_u_tex;
s32 button_d_tex;
s32 fonts_just_removed;
s32 save_message_count;
s32 message_count;
s32 save_textbuf_count;
s32 textbuf_count;
s32 current_font_index;
s32 font_count;


extern u32 strlen(const char* s);
extern char* strcpy(char* d, const char* s);
extern void* memset(void* p, s32 c, u32 n);
extern void* memcpy(void* d, const void* s, u32 n);

/* .bss, laid out in declaration order; fonts is also read by
 * message.c. */
static s32 mbfont_space[35];
static s32 lock_font_count[8];
static char textbuf[4096];
static s32 lock_textbuf_count[8];
static MBTextMsg messages[500];
static s32 lock_message_count[8];
MBFont* fonts[35];

s32 MBFontStringWidth(const char* ss);

s32 MBFontMsgSetAlpha(MBTextMsg* msg, u32 alpha) {
    u32 old = msg->color;
    alpha = 0x80 - (alpha >> 1);
    msg->color = old & 0xFFFFFF;
    old = (old >> 24) << 1;
    msg->color |= alpha << 24;
    return old;
}

s32 MBFontHeight(s32 fontidx) {
    if (fontidx < 0) {
        fontidx = current_font_index;
    }
    return fonts[fontidx]->height;
}

s32 MBFontStringWidth(const char* ss) {
    s32 width = 0;
    const u8* p = (const u8*)ss;
    MBFont* font;
    s32 c;
    s32 w;

    if (current_font_index < 0) {
        current_font_index = 0;
    }
    font = fonts[current_font_index];
    while (*p != 0) {
        c = *p;
        switch (c) {
        case '*':
            if (p[1] >= 'A' && p[1] <= 'Z') {
                p++;
                w = scaleX * (f32)fonts[current_font_index]->height;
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
            MBBlitGetSize((MBBlit *)&font->cells[c], &w, 0);
            w = (f32)w * scaleX;
            if (w == 0 && c == ' ') {
                w = scaleX * (f32)mbfont_space[current_font_index];
            }
            break;
        }
        p++;
        width += w;
    }
    return width;
}

void MBUnlockMessages(s32 level) {
    message_lock_level = level - 1;
    if (message_lock_level < 0) {
        message_count = 0;
        textbuf_count = 0;
        return;
    }
    textbuf_count = lock_textbuf_count[message_lock_level];
    message_count = lock_message_count[message_lock_level];
}

void MBLockMessages(s32 level) {
    if (level >= 8) {
        FatalErrorC("MBLockMessages > max", 0x800000);
    }
    lock_textbuf_count[level] = textbuf_count;
    lock_message_count[level] = message_count;
    message_lock_level = level;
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
    textbuf_count = lock_textbuf_count[idx];
    message_count = lock_message_count[idx];
}

/* 0x800B5DEC - MBRenderText : draw the queued messages as blits. Messages
 * with flag 8 are skipped in the first pass; if there are any, a second pass
 * draws only them. */
void MBRenderText(void)
{
    PBGLOBAL *wg = (PBGLOBAL *)((u8*)pbg);
    s32 layer = 2;
    MBBlitCell e;
    u8 unused[12];
    f32 clip[2];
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
    f32* wp;
    const u8* text;
    s32 hb;
    MBFont* font;
    s32 glyph;
    s32 glyphValue;
    MBTextMsg* msg;
    u32 ch;

    if (fonts_just_removed) {
        fonts_just_removed = 0;
        return;
    }
    wp = (f32 *)wg->blit_p;
    sx = (s32)(0.5 + font_screen_scale * wp[0]);
    sy = (s32)(0.5 + font_screen_scale * wp[1]);
    MBStartBlits();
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
            font = fonts[t];
            baseY = y;
            clip[0] = msg->xspace;
            clip[1] = msg->yspace;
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
                    MBBlitSetTex((MBBlit *)ent, hb, 0);
                    MBBlitSetSize((MBBlit *)ent, glyph, glyph);
                    MBBlitSetCrop((MBBlit *)ent, 0.0f, 1.0f, 0.0f, 1.0f);
                    ent->color = white;
                    glyph -= 2;
                } else {
                    if (msg->seq >= 0) {
                        MBBlitSetTex((MBBlit *)ent, msg->seq, 0);
                    } else if (extra > 0) {
                        MBBlitSetTex((MBBlit *)ent, -1, extra);
                    }
                }
                wp = (f32 *)wg->blit_p;
                ent->x =
                    (s16)(s32)(0.5 + (f32)x * wp[0]);
                wp = (f32 *)wg->blit_p;
                ent->y =
                    (s16)(s32)(0.5 + (f32)y * wp[1]);
                ent->depth = (s32)(32.0 * msg->z);
                if (doClip) {
                    MBBlitScaleSize((MBBlit *)ent, clip[0], clip[1]);
                }
                if (msg->flags & 0x4000) {
                    ent->x -= sx;
                    ent->y -= sy;
                    ent->width += sx2;
                    ent->height += sy2;
                }
                x += (s32)((f32)glyph * msg->xscale);
                DrawBlit((MBBlit*)ent);
                if (hb > 0) {
                    ent->color = msg->color;
                }
            next_char:
                text++;
            }
        }
    } while (--layer == 0);
    MBEndBlits();
}

s32 MBSetFont(s32 index) {
    s32 prevFont;

    prevFont = current_font_index;
    current_font_index = index;
    return prevFont;
}

s32 MBSetFontColor(u32 color) {
    s32 prevColor;

    prevColor = fontColor;
    fontColor = prevColor & 0xFF000000;
    fontColor |= ((color >> 1U) & 0x7F7F7F) + 0x10101;
    return prevColor & 0xFFFFFF;
}

f32 MBSetFontZ(f32 z) {
    f32 prevZ;

    prevZ = fontZ;
    fontZ = z;
    return prevZ;
}

s32 MBSetFontFlags(s32 flags) {
    s32 prevFlags;

    prevFlags = fontFlags;
    fontFlags = flags;
    return prevFlags;
}

s32 MBSetFontAlpha(u32 alpha) {
    u32 old = fontColor;
    alpha >>= 1;
    fontColor = old & 0xFFFFFF;
    old = 0x80 - (old >> 24);
    fontColor |= (0x80 - alpha) << 24;
    return old << 1;
}

void MBSetFontScale(f32 scale_x, f32 scale_y) {
    if (scale_x > 0.0f) {
        scaleX = scale_x;
    }
    if (scale_y > 0.0f) {
        scaleY = scale_y;
    }
}

void MBSetFontScaleSpace(f32 scale_x, f32 scale_y) {
    if (scale_x > 0.0f) {
        scaleX_sp = scale_x;
        scaleX = scale_x;
    }
    if (scale_y > 0.0f) {
        scaleY_sp = scale_y;
        scaleY = scale_y;
    }
}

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
    e->z = fontZ;
    e->font = 0;
    e->xspace = e->yspace = 1.0f;
    e->xscale = e->yscale = 1.0f;
    e->text = textbuf + textbuf_count;
    e->color = fontColor;
    e->flags = fontFlags;
    e->seq = -1;
    strcpy(e->text, str);
    textbuf_count += len;
    return e;
}

MBTextMsg* MBDrawText(s32 x, s32 y, const char* str) {
    s32 len;
    MBTextMsg* e;

    if (message_count >= 499) {
        Errorf("TOO MANY DRAWTEXT MESSAGES: %d", message_count);
        return NULL;
    }
    len = strlen(str) + 1;
    if (textbuf_count + len >= 0xFFF) {
        Errorf("TOO MANY DRAWTEXT CHARACTERS: %d", textbuf_count + len);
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
    e->z = fontZ;
    e->font = current_font_index;
    e->xspace = scaleX_sp;
    e->yspace = scaleY_sp;
    e->xscale = scaleX;
    e->yscale = scaleY;
    e->text = textbuf + textbuf_count;
    e->color = fontColor;
    e->flags = fontFlags;
    e->seq = -1;
    strcpy(e->text, str);
    textbuf_count += len;
    return e;
}




s32 MBNewFont(MBFontDef* font_info, s32 space, s32 font_max, s32 blit_max) {
    s32 i;
    MBGlyphDef* cell;
    MBFont* font;
    void* blit;
    s32 max;
    MBBlitCell *item;
    s32 id;
    s32 j;
    f32 invwidth;
    f32 invheight;
    MBTexDef* tex;
    MBGlyphDef* c;

    invwidth = 0.125f;
    tex = NULL;
    invheight = invwidth;
    blit = MBCreateBlit(0, MBOX_FindTexture_Err(font_info->texname, &tex, 1), 0, 0, -1, -1);
    if (blit == NULL) {
        FatalErrorC("MBNewFont: MBNewBlit failed", 0x800000);
    }
    if (tex != NULL) {
        invwidth = 1.0 / tex->Width;
        invheight = 1.0 / tex->Height;
    }

    c = font_info->glyphs;
    max = 0;
    for (j = 0; j < font_max && (id = c->code) != 0; j++, c++) {
        if (id > max) {
            max = id;
        }
    }

    font = AllocMem(sizeof(MBFont));
    memset(font, 0, sizeof(MBFont));
    max++;
    font->cells = AllocMem(max * 0x24);
    font->count = max;
    memset(font->cells, 0, max * 0x24);
    if (font_info->flags & 0x100) {
        font->flags |= 1;
    }
    font->height = font_info->flags & 0xFF;

    cell = font_info->glyphs;
    for (i = 0; i < font_max && (id = cell->code) != 0; i++, cell++) {
        item = (MBBlitCell *)((u8*)font->cells + id * 0x24);
        memcpy(item, blit, 0x24);
        MBBlitSetTex((MBBlit *)item, -1, i / blit_max);
        MBBlitSetSize((MBBlit *)item, cell->w, font->height);
        item->w = cell->w;
        item->h = font->height;
        MBBlitSetCrop((MBBlit *)item, (f32)cell->u * invwidth, invwidth * (f32)(cell->u + cell->w),
                    (f32)cell->v * invheight, invheight * (f32)(cell->v + font->height));
    }
    MBRemoveBlit(blit);

    if (current_font_index < 0) {
        current_font_index = font_count;
    }
    mbfont_space[font_count] = space;
    fonts[font_count] = font;
    font_count++;
    if (font_count >= 0x23) {
        FatalErrorC("Too many fonts", 0x800000);
    }
    return font_count - 1;
}

/* Unsigned view of MBBlitCell: MBFontUpdateWindow reads x/y with lhz, while
 * MBRenderText reads them signed (lha). With MBBlitCell here the loads become
 * lha and the int-to-float constant changes. */
typedef struct MBBlitCellU {
    u32 flags;
    u32 tex;
    u16 x;
    u16 y;
    s32 depth;
    u16 width;
    u16 height;
    u16 s_left;
    u16 s_right;
    u16 t_top;
    u16 t_bot;
    u32 color;
    u16 w;
    u16 h;
} MBBlitCellU;

void MBFontUpdateWindow(f32 scalex, f32 scaley) {
    s32 f, i;

    for (f = 0; f < font_count; f++) {
        MBFont* g = fonts[f];
        for (i = 0; i < g->count; i++) {
            MBBlitCellU* e = &((MBBlitCellU*)g->cells)[i];
            if (e->width != 0 && !(e->flags & 0x40)) {
                e->x = (s32)(e->x * scalex);
                e->y = (s32)(e->y * scaley);
                e->width = (s32)(e->width * scalex);
                if (!(e->flags & 0x100)) {
                    s32 h = e->height * scaley;
                    e->height = h;
                }
            }
        }
    }
}

void MBInitFonts(void) {
    s32 i;

    font_count = 0;
    for (i = 0; i < 8; i++) {
        lock_font_count[i] = 0;
    }
    fonts_just_removed = 1;
    message_count = 0;
    textbuf_count = 0;
    current_font_index = -1;
    scaleY_sp = 1.0f;
    scaleX_sp = 1.0f;
    scaleY = 1.0f;
    scaleX = 1.0f;
    fontFlags = 0;
    fontZ = 0.25f;
    fontColor = 0x80808080;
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
    scaleY_sp = 1.0f;
    scaleX_sp = 1.0f;
    scaleY = 1.0f;
    scaleX = 1.0f;
    fontFlags = 0;
    fontZ = 0.25f;
    fontColor = 0x80808080;
}

void MBLockFonts(s32 level) {
    lock_font_count[level] = font_count;
}

void MBResetUnlockedFonts(s32 level) {
    if (font_count != lock_font_count[level]) {
        font_count = lock_font_count[level];
        fonts_just_removed = 1;
    }
    MBResetFonts();
    message_lock_level = -1;
}

void MBResetFontData(void) {
    MBResetFonts();
    message_lock_level = -1;
}
