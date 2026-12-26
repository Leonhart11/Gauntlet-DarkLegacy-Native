/*
 * mb_font.c - MB text / drawtext layer (MB_FONT.OBJ).
 *
 * Font registration (MBNewFont), per-frame drawtext message queue
 * (MBDrawText/MBDrawSysText), message lock/save-restore stack, the text
 * rasteriser (MBRenderText) and the current-font attribute setters
 * (their state is in .sbss 0x80344E10..0x80344E68).
 */
#include "types.h"
#include "code/mb/mb_font.h"
#include "code/mb/ml_error.h"
#include "code/mb/ml_mem.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_blit.h"
#include "game/pbwindow.h"
#include "game/libc.h"





/* .sdata */
s32 message_lock_level = -1;
f32 font_screen_scale = 2.0f;

/* .sbss (emitted in reverse definition order) */
f32 scaleX;
f32 scaleY;
f32 scaleX_sp;
f32 scaleY_sp;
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



/* .bss, laid out in declaration order; fonts is also read by
 * message.c. */
static s32 mbfont_space[35];
static s32 lock_font_count[8];
#ifdef PLATFORM_PC
#include "../../../port/host/cols.h"
#include "game/gamemode.h"
#define TEXTBUF_SIZE 16384
#define MAX_MESSAGES 2000
#else
#define TEXTBUF_SIZE 4096
#define MAX_MESSAGES 500
#endif
static char textbuf[TEXTBUF_SIZE];
static s32 lock_textbuf_count[8];
static MBTextMsg messages[MAX_MESSAGES];
static s32 lock_message_count[8];
MBFont* fonts[35];

s32 MBFontStringWidth(const char* ss);

#ifdef PLATFORM_PC
/* text drawn while pc_text_plain is set is what somebody typed: "*X" is no button picture there, "START" no button's name */
int pc_text_plain;

/* Such text is set in the menus' big letters, made small. They lack some signs of the keyboard: a few are put
 * together from others, the rest come from the small font that has them all. Places are exact, not whole steps. */
#define PLAIN_SPACE 13.0f          /* the gap between words, in the big letters' size */
#define PLAIN_SMALL 1              /* the font with every sign */
#define PLAIN_GROW 3.3f            /* its size against the big letters' */
#define PLAIN_DROP 1.0f            /* and how much lower it stands */
typedef struct PlainPart {
    s32 font, c;
    f32 x, y;
} PlainPart;
static s32 pc_plain_parts(s32 font, s32 c, PlainPart* out, f32* width) {
    s32 n = 1;
    out[0].font = out[1].font = font;
    out[0].c = out[1].c = c;
    out[0].x = out[0].y = out[1].x = out[1].y = 0;
    *width = PLAIN_SPACE;
    if (c == ' ') {
        return 0;
    }
    switch (c) {
    case ':':
    case ';':
        out[0].c = '.';
        out[0].y = -13;
        out[1].y = -3;
        out[1].c = c == ':' ? '.' : ',';
        n = 2;
        break;
    case '"':
        out[0].c = out[1].c = '\'';
        out[1].x = 7;
        n = 2;
        break;
    }
    if (out[0].c < fonts[font]->count && out[0].c != '~' && fonts[font]->cells[out[0].c].w != 0) {
        *width = fonts[font]->cells[out[0].c].w + out[1].x;
        return n;
    }
    out[0].font = PLAIN_SMALL;
    out[0].c = c;
    out[0].x = 0;
    out[0].y = PLAIN_DROP;
    if (c >= fonts[PLAIN_SMALL]->count) {
        return 0;
    }
    *width = fonts[PLAIN_SMALL]->cells[c].w * PLAIN_GROW;
    return *width > 0 ? 1 : 0;
}
f32 pc_plain_width(s32 font, s32 c, f32 scale) {
    PlainPart part[2];
    f32 w;
    pc_plain_parts(font, c, part, &w);
    return w * scale;
}
#define PC_TEXT_PLAIN 0x10000000   /* the message's flag for it */
#endif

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
#ifdef PLATFORM_PC
        switch (pc_text_plain && c == '*' ? 0x100 : c) {
#else
        switch (c) {
#endif
        case '*':
            if (p[1] >= 'A' && p[1] <= 'Z') {
                p++;
                w = scaleX_sp * (f32)fonts[current_font_index]->height;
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
            w = (f32)w * scaleX_sp;
            if (w == 0 && c == ' ') {
                w = scaleX_sp * (f32)mbfont_space[current_font_index];
            }
            break;
        }
        p++;
        width += w;
    }
    return width;
}

#ifdef PLATFORM_PC
extern int pc_blit_letter;
extern f32 pc_letter_box[4];
static void pc_render_plain(MBTextMsg* msg, MBBlitCell* ent) {
    const u8* t;
    f32 x = (f32)msg->x, w;
    f32 kx = pbg->blit_p->scale_x, ky = pbg->blit_p->scale_y;
    for (t = (const u8*)msg->text; *t != 0; t++) {
        PlainPart part[2];
        s32 n = pc_plain_parts(msg->font, *t, part, &w), i;
        for (i = 0; i < n; i++) {
            f32 grow = msg->xscale * (part[i].font == msg->font ? 1.0f : PLAIN_GROW);
            memcpy(&ent->tex, &fonts[part[i].font]->cells[part[i].c].tex, 0x18);
            pc_letter_box[0] = (x + part[i].x * msg->xscale) * kx;
            pc_letter_box[1] = (msg->y + part[i].y * msg->xscale) * ky;
            pc_letter_box[2] = ent->width * grow;
            pc_letter_box[3] = ent->height * grow;
            ent->x = (s16)pc_letter_box[0];
            ent->y = (s16)pc_letter_box[1];
            ent->depth = (s32)(32.0 * msg->z);
            pc_blit_letter = 1;
            DrawBlit((MBBlit*)ent);
            pc_blit_letter = 0;
        }
        x += w * msg->xscale;
    }
    pc_letter_box[2] = 0;
}
#endif

#ifdef PLATFORM_PC
void pc_text_labels(void (*place)(MBTextMsg* msg)) {
    s32 i;
    for (i = 0; i < message_count; i++) {
        if (messages[i].label != NULL) {
            place(&messages[i]);
        }
    }
}
#endif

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
    PBGLOBAL *wg = pbg;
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
    const u8* text;
    s32 hb;
    MBFont* font;
    s32 glyph;
    s32 glyphValue;
    MBTextMsg* msg;
    u32 ch;
#ifdef PLATFORM_PC
    f32 left;
#endif

    if (fonts_just_removed) {
        fonts_just_removed = 0;
        return;
    }
    sx = (s32)(0.5 + font_screen_scale * wg->blit_p->scale_x);
    sy = (s32)(0.5 + font_screen_scale * wg->blit_p->scale_y);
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
            clip[0] = msg->xscale;
            clip[1] = msg->yscale;
            if (font == NULL) {
                continue;
            }
            ent->color = msg->color;
            ent->flags = msg->flags;
#ifdef PLATFORM_PC
            ent->flags &= ~PC_TEXT_PLAIN;
            if (msg->flags & PC_TEXT_PLAIN) {
                pc_render_plain(msg, ent);
                continue;
            }
#endif
            doClip = (1.0f != msg->xscale || 1.0 != msg->yscale) ? 1 : 0;
            spaceW = (s32)(msg->xspace * (f32)mbfont_space[t]);
#ifdef PLATFORM_PC
#endif
            text = (const u8*)msg->text;
            for (; (ch = *text) != 0; text++) {
                y = baseY;
                c = ch;
                hb = -1;
                extra = 0;
#ifdef PLATFORM_PC
                if ((s32)ch == '*' && !(msg->flags & PC_TEXT_PLAIN)) {
#else
                if ((s32)ch == '*') {
#endif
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
                        continue;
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
                            continue;
                        }
                        glyph = font->cells[c].w;
                    } else {
                        if (c == 0) {
                            continue;
                        }
                        if (c >= font->count) {
                            continue;
                        }
                        glyphValue = font->cells[c].w;
                        glyph = glyphValue;
                        if (glyphValue == 0) {
                            if (c == 0x20) {
                                x += spaceW;
                            }
                            continue;
                        }
                    }
                }
                memcpy(pRec, (u8*)&font->cells[c].tex, 0x18);
                if (hb > 0) {
                    text++;
                    glyph = font->height + 4;
                    if (msg->flags & 0x4000) {
                        x += (s32)((f32)glyph * msg->xspace);
                        continue;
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
#ifdef PLATFORM_PC
                left = msg->fx + (x - msg->x);   /* the letter's own place, for a text with an exact one */
#endif
                ent->x = (s16)(s32)(0.5 + (f32)x * wg->blit_p->scale_x);
                ent->y = (s16)(s32)(0.5 + (f32)y * wg->blit_p->scale_y);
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
                x += (s32)((f32)glyph * msg->xspace);
#ifdef PLATFORM_PC
                if (msg->exact) {
                    pc_letter_box[0] = left * wg->blit_p->scale_x;
                    pc_letter_box[1] = (msg->fy + (y - baseY)) * wg->blit_p->scale_y;
                    if (msg->flags & 0x4000) {
                        pc_letter_box[0] -= sx;
                        pc_letter_box[1] -= sy;
                    }
                    pc_letter_box[2] = ent->width;
                    pc_letter_box[3] = ent->height;
                }
                pc_blit_letter = 1;   /* a letter has only the start of an MBBlit */
                DrawBlit((MBBlit*)ent);
                pc_blit_letter = 0;
                pc_letter_box[2] = 0;
#else
                DrawBlit((MBBlit*)ent);
#endif
                if (hb > 0) {
                    ent->color = msg->color;
                }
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
    fontColor |= ((color >> 1) & 0x7F7F7F) + 0x10101;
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

/* PS2/Xbox: MBSetFontScaleSpace sets only the spacing scale (scaleX_sp, used
 * by MBFontStringWidth and message +0x18), MBSetFontScale sets both. */
void MBSetFontScaleSpace(f32 scale_x, f32 scale_y) {
    if (scale_x > 0.0f) {
        scaleX_sp = scale_x;
    }
    if (scale_y > 0.0f) {
        scaleY_sp = scale_y;
    }
}

void MBSetFontScale(f32 scale_x, f32 scale_y) {
    if (scale_x > 0.0f) {
        scaleX = scale_x;
        scaleX_sp = scale_x;
    }
    if (scale_y > 0.0f) {
        scaleY = scale_y;
        scaleY_sp = scale_y;
    }
}

MBTextMsg* MBDrawSysText(s32 x, s32 y, char* str) {
    s32 len;
    MBTextMsg* e;

    if (message_count >= MAX_MESSAGES - 1) {
        return NULL;
    }
    len = strlen(str) + 1;
    if (textbuf_count + len >= TEXTBUF_SIZE - 1) {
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
    e->xscale = e->yscale = 1.0f;
    e->xspace = e->yspace = 1.0f;
    e->text = textbuf + textbuf_count;
    e->color = fontColor;
    e->flags = fontFlags;
#ifdef PLATFORM_PC
    e->exact = 0;
    e->label = NULL;
    e->flags |= pc_cols_now();
#endif
    e->seq = -1;
    strcpy(e->text, str);
    textbuf_count += len;
    return e;
}

#ifdef PLATFORM_PC
/* "START" in the game's text names the device's own button (prompts.c): MENU, OPTIONS, +, ENTER. In a column of the hero
   pick or the shop it is that player's own device */
static const char* pc_start_text(s32 x, const char* str) {
    const char* prompt_start_name(int player);
    extern s32 game_mode;
    s32 column = pc_cols_now() == PC_COLS_SCREEN && (game_mode == MG_PLAYER_SELECT || game_mode == MG_SHOP);
    static char buf[256];
    const char* name;
    const char* p = strstr(str, "START");
    char* d;
    if (p == NULL || (name = prompt_start_name(column ? (x < 0 ? -x : x) / 128 + 1 : 0)) == NULL || strlen(str) > 200) {
        return str;
    }
    d = buf;
    for (p = str; *p != 0;) {
        if (strncmp(p, "START", 5) == 0 && (p == str || !isalpha((u8)p[-1])) && !isalpha((u8)p[5])) {
            if (strcmp(name, "ENTER") == 0 && strncmp(p, "START BUTTON", 12) == 0) {
                strcpy(d, "ENTER KEY");
                d += 9;
                p += 12;
                continue;
            }
            strcpy(d, name);
            d += strlen(name);
            p += 5;
            continue;
        }
        *d++ = *p++;
    }
    *d = 0;
    return buf;
}
#endif

#ifdef PLATFORM_PC
/* how wide a centred line may be: the picture, which is 512 in 4:3 and more in widescreen; on the hero select screen and
   in the shop the player's own column. 0: any width */
static s32 pc_centre_room(void) {
    float gfx_wide_factor(void);
    extern s32 game_mode;
    s32 cols = pc_cols_now();
    if (pc_text_plain) {
        return 0;
    }
    if (cols == 0) {
        return (s32)(512.0f * gfx_wide_factor()) - 16;
    }
    return cols == PC_COLS_SCREEN && (game_mode == MG_PLAYER_SELECT || game_mode == MG_SHOP) ? 124 : 0;
}
#endif

MBTextMsg* MBDrawText(s32 x, s32 y, const char* str) {
    s32 len;
    MBTextMsg* e;
#ifdef PLATFORM_PC
    f32 fit;
    if (!pc_text_plain) {
        str = pc_start_text(x, str);
    }
#endif

    if (message_count >= MAX_MESSAGES - 1) {
        Errorf("TOO MANY DRAWTEXT MESSAGES: %d", message_count);
        return NULL;
    }
    len = strlen(str) + 1;
    if (textbuf_count + len >= TEXTBUF_SIZE - 1) {
        Errorf("TOO MANY DRAWTEXT CHARACTERS: %d", textbuf_count + len);
        return NULL;
    }
#ifdef PLATFORM_PC
    fit = 1.0f;
    if (x < 0) {
        s32 wide = MBFontStringWidth(str), room = pc_centre_room();
        if (room > 0 && wide > room) {
            fit = (f32)room / wide;
            wide = room;
            if (y >= 0) {
                y += (s32)((1.0f - fit) * scaleY * fonts[current_font_index]->height / 2);
            }
        }
        x = -x - (wide >> 1);
    }
#else
    if (x < 0) {
        x = -x - (MBFontStringWidth(str) >> 1);
    }
#endif
    if (y < 0 || y >= 0x180) {
        return NULL;
    }
    e = &messages[message_count++];
    e->x = x;
    e->y = y;
    e->z = fontZ;
    e->font = current_font_index;
    e->xscale = scaleX;
    e->yscale = scaleY;
    e->xspace = scaleX_sp;
    e->yspace = scaleY_sp;
    e->text = textbuf + textbuf_count;
    e->color = fontColor;
    e->flags = fontFlags;
#ifdef PLATFORM_PC
    e->exact = 0;
    e->label = NULL;
    e->xscale *= fit;
    e->yscale *= fit;
    e->xspace *= fit;
    e->yspace *= fit;
    if (pc_text_plain) {
        e->flags |= PC_TEXT_PLAIN;
    }
    e->flags |= pc_cols_now();
#endif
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
    TEXDEF* tex;
    MBGlyphDef* c;

    invwidth = 0.125f;
    tex = NULL;
    invheight = invwidth;
#ifdef PLATFORM_PC
    {
        /* the PC draws font pages from a sharpened 4x copy (port/host/gfx_gl.c) */
        void gfx_mark_text_texture(const void* start, int bytes);
        /* the font and the copies of it the menus draw with (glow, parchment, gargoyle burn-in) */
        static const char* const variants[] = {"%s", "%s_GLOW", "%s_PARCH", "%sGAR0", "%sGAR1", "%sGAR2",
                                               "%sGAR3", "%sGAR4", "%sGAR5"};
        char vname[48];
        s32 glyphs = 0, page, v, texidx, bytes;
        for (c = font_info->glyphs; glyphs < font_max && c->code != 0; c++) {
            glyphs++;
        }
        for (v = 0; v < (s32)(sizeof variants / sizeof variants[0]); v++) {
            snprintf(vname, sizeof vname, variants[v], font_info->texname);
            tex = NULL;
            texidx = MBOX_FindTexture_Err(vname, &tex, 0);
            if (tex == NULL) {
                continue;
            }
            bytes = tex->Width * tex->Height * 2 + 1024;
            for (page = 0; blit_max > 0 && page <= (v == 0 ? (glyphs - 1) / blit_max : 0); page++) {
                MBRomTexture* rom = MBRomTexPtr(texidx + page);
                if (rom != NULL && rom->data != NULL) {
                    gfx_mark_text_texture(rom->data, bytes);
                }
            }
        }
        tex = NULL;
    }
#endif
    blit = MBNewBlit(0, MBOX_FindTexture_Err(font_info->texname, &tex, 1), 0, 0, -1, -1);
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
    scaleY = 1.0f;
    scaleX = 1.0f;
    scaleY_sp = 1.0f;
    scaleX_sp = 1.0f;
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
    scaleY = 1.0f;
    scaleX = 1.0f;
    scaleY_sp = 1.0f;
    scaleX_sp = 1.0f;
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
