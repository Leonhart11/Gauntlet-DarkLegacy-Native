/* code/game/btext.c (Xbox BTEXT.OBJ): fonts, text drawing, and the text/*.rom message lists
 * (scroll and hint lists, the string list). */
#include "types.h"
#include "code/game/btext.h"
#include "code/mb/ml_text.h"
#include "code/mb/ml_error.h"
#include "code/mb/ml_mem.h"
#include "gc/staticdata.h"
#include "code/mb/mb_font.h"
#include "code/mb/pb_utils.h"
#include "code/mb/vsprintf.h"
#include "game/libc.h"
#include "__va_arg.h"

#define TRUE 1
#ifdef PC_PTR8
#define SCROLL_LISTS_OFF ((s32)__builtin_offsetof(BTextPoolView, scrollLists))
#else
#define SCROLL_LISTS_OFF 0x838
#endif



/* Address view used where the original code addressed the whole pool
 * through its font_info anchor. */
typedef struct BTextPoolView {
    void* fonts[14];
    char workBuf[0x800];
    STRINGINFO scrollLists[2];
    STRINGINFO stringList;
    char formatBuf[0x404];
} BTextPoolView;

/* ---- data ---- */

char* font_desc[13] = {
    "font8x8", "8Hifonts", "bars", "arrows", "score", "scoratt", "font32",
    "initials", "scoratt8", "namefont", "kanji10a", "kanji10b", "kanji20a"
};
s32 font_space[13] = {8, 8, 4, 8, 9, 12, 16, 12, 8, 8, 10, 10, 20};
static char* ScrollTextDesc[2] = {"scroll", "hints"};

s32 scroll_level_msg = -1;
f32 DrawStringScale = 1.0f;
f32 OldStringScale = 1.0f;
u32 hilite_color = 0x008200EA;
f32 hilite_scale = 0.33f; /* used by options.c */
s32 hilite_fade = 40;
s32 hilite_fade_hold = 5;
s32 glow_font = 6;

/* .sbss is allocated in reverse order of definition */
s32 language;
s32 hilite_tex;
s32 stringtext_dy;
s32 stringtext_y;
s32 shadow_color;



/* ---- external primitives ---- */


/* ---- forward declarations (one real signature per function) ---- */

s32 FixMLineText(char *instr, char *outstr, char **strp);
void DrawGlowText(f32 scale, s32 x, s32 y, char *text);
s32 StringTextHeightSub(f32 scale, STRINGINFO *sinfo, s32 msg, s32 idx, s32 dy);
s32 StringTextWidthSub(f32 scale, STRINGINFO *sinfo, s32 msg, s32 idx);
MBTextMsg *DrawTextSub(s32 x, s32 y, s32 font, f32 scale, s32 color, f32 spscale, char *str);
char *GetStringTextSub(STRINGINFO *sinfo, s32 msg, s32 idx, s32 *font);
MBTextMsg *DrawStringTextSub(STRINGINFO *sinfo, s32 msg, s32 x, s32 y, s32 dy, s32 font, s32 color);
MBTextMsg *DrawScrollText(s32 sidx, s32 x, s32 y, s32 dy, s32 font, s32 color, s32 msg, s32 idx);
s32 FindStringMessageSub(STRINGINFO *sinfo, char *desc);
void font_init_desc(s32 idx, char *fontdesc, s32 space);
void StringInitSub(char *prefix, STRINGINFO *sinfo);

static inline f32 FontHeightF(s32 font) {
    return MBFontHeight(font);
}

static inline char *findNewline(char *s) {
    while (*s != 0) {
        if (*s == '\n') {
            return s;
        }
        s++;
    }
    return NULL;
}

s32 DrawGlowTextMLines(f32 scale, s32 x, s32 y, char *text) {
    s32 step;
    s32 count;
    s32 i;
    char *mstrp[16];
    f32 w;

    w = FontHeightF(glow_font);
    w *= scale;
    step = w;
    count = FixMLineText(text, gTextFormatBuf, mstrp);
    if (y < 0) {
        y = -(y + step * count / 2);
    }
    for (i = 0; i < count; i++) {
        DrawGlowText(scale, x, y, mstrp[i]);
        y += step;
    }
    stringtext_y = y + count * step;
    return count * step;
}

static inline s32 pulse_time(void) {
    s32 t = pbLoad % (hilite_fade_hold + hilite_fade * 2);
    if (t > hilite_fade * 2) {
        t = 0;
    } else if (t > hilite_fade) {
        t = hilite_fade * 2 - t;
    }
    return t;
}

void DrawGlowText(f32 scale, s32 x, s32 y, char *text) {
    s32 t = pulse_time();
    s32 old;
    char *s;
    MBTextMsg *o;
    f32 h;

    MBSetFontScale(scale, scale);
    old = MBSetFontFlags(0x4000);
    s = text;
    MBSetFont(glow_font);
    MBSetFontColor(hilite_color);
    MBSetFontAlpha(0x7F - ((t * 0xFF + hilite_fade - 1) / hilite_fade) / 2);
    o = MBDrawText(x, y, s);
    o->seq = hilite_tex;
    MBSetFontFlags(old);
    MBSetFontColor(0xFFFFFF);
    MBSetFontAlpha(0);
    MBDrawText(x, y, s);
    MBSetFontScale(1.0f, 1.0f);
    h = MBFontHeight(glow_font);
    h *= scale;
    stringtext_y = y + (s32)h;
}

s32 ScrollTextNum(s32 sidx, s32 msg) {
    STRINGINFO *table = &GameText;
    if (sidx >= 0) {
        table = &ScrollText[sidx];
    }
    return table->Messages[msg].num;
}

s32 StringTextNum(s32 msg) {
    return GameText.Messages[msg].num;
}

s32 ScrollTextHeight(f32 scale, s32 sidx, s32 msg, s32 idx, s32 dy) {
    STRINGINFO *ptr;

    ptr = &GameText;
    if (sidx >= 0) {
        ptr = &ScrollText[sidx];
    }
    if (msg < 0) {
        msg = scroll_level_msg;
    }
    if (msg < 0) {
        return 0;
    }
    return StringTextHeightSub(scale, ptr, msg, idx, dy);
}

s32 StringTextHeight(s32 msg, s32 idx, s32 dy, f32 scale) {
    return StringTextHeightSub(scale, &GameText, msg, idx, dy);
}

static inline s32 fontScaledHeight(s32 font, f32 s) {
    s32 h = MBFontHeight(font);
    return h * s;
}

static inline char *lineText(STRINGINFO *t, STRINGMSG *e, s32 i) {
    return (char *)t->Text + t->TextOff[e->first + i];
}

static inline s32 textHeight(char *p, s32 lineHeight) {
    s32 n = 0;
    for (;;) {
        p = findNewline(p);
        if (p == NULL || n >= 15) {
            break;
        }
        p++;
        n++;
    }
    return (n + 1) * lineHeight;
}

static inline s32 entryLines(STRINGMSG *e) {
    return e->num;
}

s32 StringTextHeightSub(f32 scale, STRINGINFO *sinfo, s32 msg, s32 idx, s32 dy) {
    STRINGMSG *e = &sinfo->Messages[msg];
    s32 font = sinfo->Fonts[e->font].fontid;
    s32 total;
    s32 h;

    if (dy < 0) {
        dy = stringtext_dy;
    }
    h = fontScaledHeight(font, scale * e->scale);
    total = 0;
    if (idx >= 0) {
        if (idx >= entryLines(e)) {
            return 0;
        }
        total += textHeight(lineText(sinfo, e, idx), h + dy);
    } else {
        idx = 0;
        for (;;) {
            if (idx >= entryLines(e)) {
                break;
            }
            total += textHeight(lineText(sinfo, e, idx), h + dy);
            idx++;
        }
    }
    return total;
}

s32 ScrollTextWidth(f32 scale, s32 sidx, s32 msg, s32 idx) {
    STRINGINFO *ptr;

    ptr = &GameText;
    if (sidx >= 0) {
        ptr = &ScrollText[sidx];
    }
    if (msg < 0) {
        msg = scroll_level_msg;
    }
    if (msg < 0) {
        return 0;
    }
    return StringTextWidthSub(scale, ptr, msg, idx);
}

s32 StringTextWidth(s32 msg, s32 idx, f32 scale) {
    return StringTextWidthSub(scale, &GameText, msg, idx);
}

static inline s32 FontStringWidthCopy(char *s, s32 font, f32 scale) {
    u8 id = font;
    s32 ret;
    s32 old;

    old = MBSetFont(id);
    MBSetFontScale(scale, 0.0f);
    ret = MBFontStringWidth(s);
    if (old != id) {
        MBSetFont(old);
    }
    return ret;
}

static inline s32 ScrollTextWidthSub(char *str, u32 font, f32 scale) {
    s32 max;
    char *mstrp[16];
    s32 j;
    s32 maxw = 0;
    max = FixMLineText(str, gTextWorkBuf, mstrp);
    for (j = 0; j < max; j++) {
        s32 width = FontStringWidthCopy(mstrp[j], font, scale);
        if (width > maxw) {
            maxw = width;
        }
    }
    return maxw;
}

static inline f32 GetEntryScale(STRINGMSG *e, f32 scale) {
    return scale * e->scale;
}

s32 StringTextWidthSub(f32 scale, STRINGINFO *sinfo, s32 msg, s32 idx) {
    s32 result = 0;
    STRINGMSG *e = &sinfo->Messages[msg];
    f32 s = GetEntryScale(e, scale);
    s32 font = sinfo->Fonts[e->font].fontid;
    s32 i;

    if (idx >= 0) {
        if (idx >= e->num) {
            return 0;
        }
        result = ScrollTextWidthSub((char *)sinfo->Text + sinfo->TextOff[e->first + idx], font, s);
    } else {
        i = 0;
        while (1) {
            s32 w;
            if (i >= e->num) {
                break;
            }
            w = ScrollTextWidthSub((char *)sinfo->Text + sinfo->TextOff[e->first + i], font, s);
            if (w > result) {
                result = w;
            }
            i++;
        }
    }
    return result;
}

s32 DrawStringTextMLines(s32 x, s32 y, s32 dy, s32 font, s32 color, s32 msg, ...) {
    BTextPoolView *base = (BTextPoolView *)font_info;
    STRINGMSG *t;
    f32 scale;
    f32 spscale;
    s32 style;
    s32 w;
    s32 j;
    s32 i;
    char *str;
    uptr rv;
    va_list args;
    char *mstrp[16];
    u8 pad[0x14];

    j = 0;
    t = &base->stringList.Messages[msg];
    if (dy < 0) {
        dy = stringtext_dy;
    }
    scale = t->scale * DrawStringScale;
    spscale = t->sscale;
    style = base->stringList.Fonts[t->font].fontid;
    if (font < 0 || (font < 10 && style >= 10)) {
        font = style;
    }
    w = MBFontHeight(font);
    w *= scale;
    dy += w;
    if (y & 0x1000) {
        y &= ~0x1000;
        y -= (w + dy * (t->num - 1)) / 2;
    }
    base->workBuf[0x400] = 0;
    for (i = 0; i < t->num; i++) {
        if (i == 16) {
            break;
        }
        rv = (uptr)GetStringTextSub(&base->stringList, msg, j++, 0);
        str = (char *)rv;
        if (rv == 0) {
            if (i == 0) {
                Errorf("DrawStringTextMLines: Msg=%d idx=%d > max", msg, j);
            }
            break;
        }
        strcat(&base->workBuf[0x400], str);
        strcat(&base->workBuf[0x400], "\n");
    }
    va_start(args, msg);
    vsprintf(base->workBuf, &base->workBuf[0x400], args);
    FixMLineText(base->workBuf, base->formatBuf, mstrp);
    for (j = 0; j < i; j++) {
        DrawTextSub(x, y, font, scale, color, spscale, mstrp[j]);
        y += dy;
    }
    stringtext_y = y;
    return y;
}

static inline char *GetStringTextSubCopy4(BTextPoolView *base, STRINGMSG **texts, STRINGFONT **styles, s32 idx, s32 j, s32 *style) {
    STRINGMSG *s = *texts + idx;
    s32 off;
    s32 st;
    if (j >= s->num) {
        return 0;
    }
    off = base->stringList.TextOff[s->first + j];
    st = s->font;
    if (st >= 0) {
        *style = (*styles)[st].fontid;
    }
    return (char *)base->stringList.Text + off;
}

s32 DrawStringTextMulti(s32 x, s32 y, s32 dy, s32 font, s32 color, s32 msg) {
    BTextPoolView *base = (BTextPoolView *)font_info;
    STRINGMSG **texts;
    STRINGFONT **styles;
    STRINGMSG *t;
    f32 scale;
    f32 spscale;
    s32 style;
    s32 *pstyle = &style;
    s32 w;
    s32 i;
    char *str;
    u8 pad[0x14];

    t = &(*(texts = &base->stringList.Messages))[msg];
    if (dy < 0) {
        dy = stringtext_dy;
    }
    scale = t->scale * DrawStringScale;
    spscale = t->sscale;
    style = (*(styles = &base->stringList.Fonts))[t->font].fontid;
    if (font < 0 || (font < 10 && style >= 10)) {
        font = style;
    }
    w = MBFontHeight(font);
    w *= scale;
    dy += w;
    if (y & 0x1000) {
        y &= ~0x1000;
        y -= (w + dy * (t->num - 1)) / 2;
    }
    for (i = 0;; i++) {
        str = GetStringTextSubCopy4(base, texts, styles, msg, i, pstyle);
        if (str == 0) {
            if (i == 0) {
                Errorf("DrawStringTextMulti: Msg=%d idx=%d > max", msg, i);
            }
            break;
        }
        DrawTextSub(x, y, font, scale, color, spscale, str);
        y += dy;
    }
    stringtext_y = y;
    return y;
}

/* Names by Xbox BTEXT.OBJ body and size: ScrollTextListMax (0x15) returns a list's item
 * count, ScrollTextListNum (0x5A) the line count of an item's message, and
 * GetScrollListMsg (0x39) an item's message index (inlined here on GC). */
s32 ScrollTextListMax(s32 scroll, s32 list) {
    return ScrollText[scroll].Lists[list].num;
}

static inline s32 GetScrollListMsg(s32 sidx, s32 list, s32 idx1) {
    BTextPoolView *base = (BTextPoolView *)font_info;
    u8 *e = (u8 *)&base->stringList;
    STRINGLIST *r;
    s32 idx;

    if (sidx >= 0) {
        e = (u8 *)base + sidx * sizeof(STRINGINFO);
        e += SCROLL_LISTS_OFF;
    }
    r = &((STRINGINFO *)e)->Lists[list];
    if (idx1 >= r->num) {
        idx = -1;
    } else {
        idx = ((STRINGINFO *)e)->ListOff[r->first + idx1];
    }
    return idx;
}

/* Three parameters: Xbox PDB ScrollTextListNum(int sidx, int list, int msg). */
s32 ScrollTextListNum(s32 sidx, s32 list, s32 msg) {
    BTextPoolView *base = (BTextPoolView *)font_info;
    s32 idx = GetScrollListMsg(sidx, list, msg);
    return base->scrollLists[sidx].Messages[idx].num;
}

static inline BTextPoolView *getSlot(BTextPoolView *base, s32 i) {
    return (BTextPoolView *)((u8 *)base + i * sizeof(STRINGINFO));
}

void DrawScrollListText(s32 sidx, s32 x, s32 y, s32 dy, s32 font, s32 color, s32 list, s32 msg, s32 idx) {
    BTextPoolView *base = (BTextPoolView *)font_info;
    s32 smsg = GetScrollListMsg(sidx, list, msg);
    s32 pad[2];

    if (y < 0) {
        y = -(y + StringTextHeightSub(DrawStringScale, getSlot(base, sidx)->scrollLists, smsg, idx, dy) / 2);
    }
    DrawScrollText(sidx, x, y, dy, font, color, smsg, idx);
}

static inline char *GetStringTextSubCopy2(STRINGINFO *e, s32 idx, s32 line, s32 *font) {
    STRINGMSG *s = &e->Messages[idx];
    char *ret;
    if (line >= s->num) {
        ret = 0;
    } else {
        s32 k;
        s32 off;
        off = e->TextOff[s->first + line];
        k = s->font;
        if (k >= 0) {
            *font = e->Fonts[k].fontid;
        }
        ret = (char *)e->Text + off;
    }
    return ret;
}

static inline STRINGINFO *selectEntryA(BTextPoolView *base, s32 i) {
    STRINGINFO *e = &base->stringList;
    if (i >= 0) {
        e = &((STRINGINFO *)((u8 *)base + SCROLL_LISTS_OFF))[i];
    }
    return e;
}

MBTextMsg *DrawScrollText(s32 sidx, s32 x, s32 y, s32 dy, s32 font, s32 color, s32 msg, s32 idx) {
    BTextPoolView *base = (BTextPoolView *)font_info;
    STRINGINFO *e;
    char *data;
    char *tmp;
    s32 sfont;
    s32 *pval = &sfont;

    e = &base->stringList;
    if (sidx >= 0) {
        e = &((STRINGINFO *)((u8 *)base + SCROLL_LISTS_OFF))[sidx];
    }
    if (msg < 0) {
        msg = scroll_level_msg;
    }
    if (msg < 0) {
        return 0;
    }
    tmp = GetStringTextSubCopy2(selectEntryA(base, sidx), msg, idx, pval);
    data = tmp;
    if (tmp == NULL) {
        Errorf("DrawScrollText: Msg=%d idx=%d > max", msg, idx);
        return 0;
    }
    if (font < 0 || (font < 10 && sfont >= 10)) {
        font = sfont;
    }
    strcpy(base->formatBuf, data);
    return DrawStringTextSub(e, msg, x, y, dy, font, color);
}

static inline char *GetStringTextSubCopy3(STRINGINFO *e, s32 idx, s32 line, s32 *font) {
    STRINGMSG *s = &e->Messages[idx];
    char *ret;
    if (line >= s->num) {
        ret = 0;
    } else {
        s32 k;
        s32 off;
        off = e->TextOff[s->first + line];
        k = s->font;
        if (k >= 0) {
            *font = e->Fonts[k].fontid;
        }
        ret = (char *)e->Text + off;
    }
    return ret;
}

MBTextMsg *DrawStringText(s32 x, s32 y, s32 font, s32 color, s32 msg, s32 idx, ...) {
    BTextPoolView *base = (BTextPoolView *)font_info;
    STRINGINFO *e = &base->stringList;
    s32 sfont;
    s32 *pval = &sfont;
    char *data;
    va_list args;

    data = GetStringTextSubCopy3(&base->stringList, msg, idx, pval);
    if (data == NULL) {
        Errorf("DrawStringText: Msg=%d idx=%d > max", msg, idx);
        return 0;
    }
    if (font < 0 || (font < 10 && sfont >= 10)) {
        font = sfont;
    }
    va_start(args, idx);
    vsprintf(base->formatBuf, data, args);
    return DrawStringTextSub(e, msg, x, y, -1, font, color);
}

MBTextMsg *DrawStringTextSub(STRINGINFO *sinfo, s32 msg, s32 x, s32 y, s32 dy, s32 font, s32 color) {
    char *mstrp[16];
    s32 max;
    s32 i;
    MBTextMsg *ret;
    f32 scale;
    f32 spscale;
    f32 w;
    STRINGMSG *e;
    s32 unused[3];

    ret = 0;
    if (dy < 0) {
        dy = stringtext_dy;
    }
    e = &sinfo->Messages[msg];
    scale = DrawStringScale * e->scale;
    spscale = e->sscale;
    w = FontHeightF(font);
    w *= scale;
    dy += (s32)w;
    max = FixMLineText(gTextFormatBuf, gTextWorkBuf, mstrp);
    for (i = 0; i < max; i++) {
        MBTextMsg *r = DrawTextSub(x, y, font, scale, color, spscale, mstrp[i]);
        if (ret == 0) {
            ret = r;
        }
        y += dy;
    }
    stringtext_y = y;
    return ret;
}

f32 RestoreDrawStringScale(void) {
    DrawStringScale = OldStringScale;
    return DrawStringScale;
}

f32 SetDrawStringScale(f32 scale) {
    OldStringScale = DrawStringScale;
    DrawStringScale = scale;
    return OldStringScale;
}

void SetScrollLevelMsgList(s32 sidx, char *leveldesc) {
    char tbuf[0x20];

    sprintf(tbuf, "SCROLLS%s", leveldesc);
    scroll_level_msg = FindStringMessageSub(&ScrollText[sidx], tbuf);
}

static inline s32 FindStringMessageSubCopy(s32 idx, char *name) {
    STRINGINFO *t = &ScrollText[idx];
    s32 i;

    for (i = 0; i < t->NMsgDefs; i++) {
        s32 off = t->MsgDefOff[i];
        if (stricmp((char *)t->Defs + off, name) == 0) {
            break;
        }
    }
    if (i >= ScrollText[idx].NMsgDefs) {
        i = -1;
    }
    return i;
}

/* Xbox FindScrollMessage: in the Xbox order reversed (as this file is), it
 * follows SetScrollLevelMsgList; its body is FindStringMessageSub on a scroll list. */
s32 FindScrollMessage(s32 sidx, char *desc) {
    return FindStringMessageSubCopy(sidx, desc);
}

s32 FindStringMessageSub(STRINGINFO *sinfo, char *desc) {
    s32 i;

    for (i = 0; i < sinfo->NMsgDefs; i++) {
        s32 off = sinfo->MsgDefOff[i];
        if (stricmp((char *)sinfo->Defs + off, desc) == 0) {
            break;
        }
    }
    if (i >= sinfo->NMsgDefs) {
        i = -1;
    }
    return i;
}

static inline char *GetStringTextSubCopy(STRINGINFO *e, s32 idx, s32 line, s32 *font) {
    STRINGMSG *s = &e->Messages[idx];
    s32 off;
    if (line >= s->num) {
        return 0;
    }
    off = e->TextOff[s->first + line];
    if (font != NULL && s->font >= 0) {
        *font = e->Fonts[s->font].fontid;
    }
    return (char *)e->Text + off;
}

/* line is not read, but it is a real parameter: auxscreen.c CaptionText loads
 * caption_msgidx into r5 for the call (dropping the argument removes that lwz). */
f32 GetScrollScale(s32 list, s32 msg, s32 line) {
    STRINGINFO *e = &GameText;
    if (list >= 0) {
        e = &ScrollText[list];
    }
    return ((f32 *)e->Messages)[msg * 5 + 3];
}

char *GetStringListText(s32 list, s32 idx1, s32 idx2, s32 *font) {
    BTextPoolView *base = (BTextPoolView *)font_info;
    STRINGLIST *r;
    s32 idx;

    r = &base->stringList.Lists[list];
    if (idx1 >= r->num) {
        idx = -1;
    } else {
        idx = base->stringList.ListOff[r->first + idx1];
    }
    if (idx < 0) {
        return 0;
    }
    return GetStringTextSubCopy(&base->stringList, idx, idx2, font);
}

s32 GetStringListMsg(s32 list, s32 idx1) {
    STRINGINFO *e = &GameText;
    STRINGLIST *r = &e->Lists[list];
    if (idx1 >= r->num) {
        return -1;
    }
    return e->ListOff[r->first + idx1];
}

char *GetScrollText(s32 sidx, s32 msg, s32 idx, s32 *font) {
    STRINGINFO *e = &GameText;

    if (sidx >= 0) {
        e = &ScrollText[sidx];
    }
    return GetStringTextSubCopy(e, msg, idx, font);
}

char *GetStringText(s32 msg, s32 idx, s32 *font) {
    BTextPoolView *base = (BTextPoolView *)font_info;
    return GetStringTextSubCopy(&base->stringList, msg, idx, font);
}

char *GetStringTextSub(STRINGINFO *sinfo, s32 msg, s32 idx, s32 *font) {
    STRINGMSG *s = &sinfo->Messages[msg];
    s32 off;
    if (idx >= s->num) {
        return 0;
    }
    off = sinfo->TextOff[s->first + idx];
    if (font != NULL && s->font >= 0) {
        *font = sinfo->Fonts[s->font].fontid;
    }
    return (char *)sinfo->Text + off;
}

static inline u32 swap32(u32 v) {
#ifdef PLATFORM_PC /* the files are little-endian (PS2 tools), as the PC is: nothing to swap */
    return v;
#endif
    u32 out;
    u8 *src = (u8 *)&v;
    u8 *dst = (u8 *)&out;
    dst[0] = src[3];
    dst[1] = src[2];
    dst[2] = src[1];
    dst[3] = src[0];
    return out;
}

static inline f32 swapf(f32 v) {
    u32 w = swap32(*(u32 *)&v);
    return *(f32 *)&w;
}

#define TAG(s) (((s)[0] << 24) | ((s)[1] << 16) | ((s)[2] << 8) | (s)[3])

void StringInitSub(char *prefix, STRINGINFO *sinfo) {
    char tbuf[64];
    s32 ntext;
    s32 ntextoff;
    s32 nlistoff;
    s32 ndefs;
    s32 i;
    u32 font;
    u8 swapped;

    STRINGINFO *list = sinfo;

    {
        if (prefix != 0) {
            if (language == 1) {
                sprintf(tbuf, "%s_j.rom", prefix);
            } else {
                sprintf(tbuf, "%s_e.rom", prefix);
            }
        } else if (language == 1) {
            strcpy(tbuf, "japanese.rom");
        } else {
            strcpy(tbuf, "english.rom");
        }
    }

    swapped = MBSetupWad(list, AllocFile("text", tbuf));
    list->Fonts = MBGetFromWad(list, TAG("FONT"), &list->NFonts);
    list->Text = MBGetFromWad(list, TAG("TEXT"), &ntext);
    list->TextOff = MBGetFromWad(list, TAG("TOFF"), &ntextoff);
    list->Messages = MBGetFromWad(list, TAG("STRS"), &list->NMessages);
    list->ListOff = MBGetFromWad(list, TAG("LOFF"), &nlistoff);
    list->Lists = MBGetFromWad(list, TAG("LIST"), &list->NLists);
    list->Defs = MBGetFromWad(list, TAG("DEFS"), &ndefs);
    list->MsgDefOff = MBGetFromWad(list, TAG("SDEF"), &list->NMsgDefs);
    list->ListDefOff = MBGetFromWad(list, TAG("LDEF"), &list->NListDefs);

    if (swapped != 0) {
        ntextoff = ((s32)(uptr)list->Messages - (s32)(uptr)list->TextOff) / 4;
        nlistoff = ((s32)(uptr)list->Lists - (s32)(uptr)list->ListOff) / 4;

        for (i = 0; i < list->NFonts; i++) {
            STRINGFONT *desc = &list->Fonts[i];

            desc->fontid = swap32(desc->fontid);
        }
        for (i = 0; i < ntextoff; i++) {
            list->TextOff[i] = swap32(list->TextOff[i]);
        }
        for (i = 0; i < list->NMessages; i++) {
            STRINGMSG *entry = &list->Messages[i];
            entry->num = swap32(entry->num);
            entry->first = swap32(entry->first);
            entry->font = swap32(entry->font);
            entry->scale = swapf(entry->scale);
            entry->sscale = swapf(entry->sscale);
        }
        for (i = 0; i < nlistoff; i++) {
            list->ListOff[i] = swap32(list->ListOff[i]);
        }
        for (i = 0; i < list->NLists; i++) {
            STRINGLIST *entry = &list->Lists[i];
            entry->num = swap32(entry->num);
            entry->first = swap32(entry->first);
        }
        for (i = 0; i < list->NMsgDefs; i++) {
            list->MsgDefOff[i] = swap32(list->MsgDefOff[i]);
        }
        for (i = 0; i < list->NListDefs; i++) {
            ((u32 *)list->ListDefOff)[i] = swap32(((u32 *)list->ListDefOff)[i]);
        }
    }

    for (i = 0; i < list->NFonts; i++) {
        list->Fonts[i].fontid = 0;
        for (font = 0; font < 13; font++) {
            if (strcmp((char *)&list->Fonts[i], font_desc[font]) == 0) {
                list->Fonts[i].fontid = font;
                break;
            }
        }
    }

}

static inline char *my_strchr(char *str, char c) {
    char ch;
    char *p;

    for (p = str; (ch = *p) != 0; p++) {
        if (ch == c) {
            return p;
        }
    }
    return NULL;
}

static inline s32 count_newlines(char *p) {
    s32 lines;

    lines = 0;
    while (TRUE) {
        p = my_strchr(p, '\n');
        if (p == NULL || lines >= 15) {
            break;
        }
        p++;
        lines++;
    }
    return lines;
}

static inline s32 FontHeightCopy(s32 font, f32 scale) {
    f32 val = MBFontHeight(font);
    val *= scale;
    return val;
}

s32 TextHeightMLines(s32 font, char *str, f32 scale) {
    s32 height;
    s32 lines;

    height = FontHeightCopy(font, scale);
    lines = count_newlines(str);
    return (lines + 1) * height;
}

/* needs optimization_level 1: without it FontHeight's epilogue loads (lwz r0, mtlr, lfd f31) are not interleaved with the float-to-int conversion ; no pragma-free source found */
#pragma push
#pragma optimization_level 1
s32 FontHeight(s32 font, f32 scale) {
    f32 val = MBFontHeight(font);
    val *= scale;
    return val;
}
#pragma pop

s32 FontStringWidth(char *s, s32 font, f32 scale) {
    s32 ret;
    s32 old;
    s32 id = font & 0xFF; /* font is a byte; callers pass an int */

    old = MBSetFont(id);
    MBSetFontScale(scale, 0.0f);
    ret = MBFontStringWidth(s);
    if (old != id) {
        MBSetFont(old);
    }
    return ret;
}

s32 DrawTextMLines(f32 scale, s32 x, s32 y, s32 font, s32 color, char *str) {
    char *mstrp[16];
    s32 step;
    s32 count;
    s32 i;
    f32 w;
    s32 unused[1];

    w = FontHeightF(font);
    w *= scale;
    step = w;
    count = FixMLineText(str, gTextFormatBuf, mstrp);
    for (i = 0; i < count; i++) {
        DrawTextSub(x, y, font, scale, color, 1.0f, mstrp[i]);
        y += step;
    }
    return count * step;
}

MBTextMsg *DrawTextScaled(s32 x, s32 y, s32 font, s32 color, f32 scale, char *str) {
    return DrawTextSub(x, y, font, scale, color, 1.0f, str);
}

MBTextMsg *DrawText(s32 xpos, s32 y, s32 font, s32 color, const char *fmt, ...) {
    va_list args;
    s32 x;
    va_start(args, fmt);
    vsprintf(gTextFormatBuf, fmt, args);
    x = xpos;
    return DrawTextSub(x, y, font, 1.0f, color, 1.0f, gTextFormatBuf);
}

MBTextMsg *DrawTextSub(s32 x, s32 y, s32 font, f32 scale, s32 color, f32 spscale, char *str) {
    f32 scaleX;
    MBTextMsg *result;
    s32 oldflags;
    u8 fontid;

    fontid = font;
    oldflags = 0;
    if (y > 0 && (y & 0x1000)) {
        y &= ~0x1000;
        y -= FontHeightCopy(font, scale) / 2;
    }
    if (spscale > 0.0) {
        scaleX = spscale * scale;
    } else if (spscale < 0.0) {
        scaleX = -spscale;
    } else {
        scaleX = 1.0f;
    }
    MBSetFont(fontid);
    if (font & 0x200) {
        oldflags = MBSetFontFlags(0);
        MBSetFontFlags(oldflags | 0x100);
    }
    if (font & 0x100) {
        MBSetFontColor(shadow_color);
        MBSetFontScale(1.18 * scale, 1.18 * scale);
        MBSetFontScaleSpace(scaleX, scale);
        MBDrawText(x - 2, y - 2, str);
    }
    MBSetFontColor(color);
    MBSetFontScale(scale, scale);
    MBSetFontScaleSpace(scaleX, scale);
    result = MBDrawText(x, y, str);
    if (font & 0x200) {
        MBSetFontFlags(oldflags);
    }
    if (1.0 != scaleX) {
        MBSetFontScaleSpace(1.0f, 1.0f);
    }
    return result;
}

s32 TextMLines(char *instr) {
    s32 count = 0;

    while (1) {
        instr = findNewline(instr);
        if (instr == NULL || count >= 15) {
            break;
        }
        instr++;
        count++;
    }
    return count + 1;
}

s32 FixMLineText(char *instr, char *outstr, char **strp) {
    s32 n;

    if (outstr != 0) {
        strcpy(outstr, instr);
        instr = outstr;
    }
    n = 0;
    while (1) {
        if (strp != 0) {
            strp[n] = instr;
        }
        instr = findNewline(instr);
        if (instr == 0) {
            break;
        }
        if (outstr != 0) {
            *instr = 0;
        }
        if (n >= 15) {
            break;
        }
        instr++;
        n++;
    }
    return n + 1;
}

void FontSetShadowColor(s32 color) {
    shadow_color = color;
}

void FontInitSpecial(char *desc, s32 space) {
    font_init_desc(0xD, desc, space);
}

void FontInitDefault(void) {
    char **p = font_desc;
    font_init_desc(0, *p, font_space[0]);
}

static inline void loadTables(void) {
    s32 i;

    for (i = 0; i < 2; i++) {
        StringInitSub(ScrollTextDesc[i], &ScrollText[i]);
    }
}

void FontInit(void) {
    u32 j;

    StringInitSub(0, &GameText);
    loadTables();
    for (j = 1; j < 13; j++) {
        font_init_desc(j, font_desc[j], font_space[j]);
    }
    XYPrintfUseMBFonts = 1;
}

void FontEndFrame(void) {
    MBInitFonts();
    shadow_color = 0;
}

typedef struct FontLetter {
    u32 Letter;
    u32 Width;
    u32 X;
    u32 Y;
} FontLetter;

typedef struct FontInfo {
    sptr Name;
    u32 Height;
    FontLetter *Letters;
} FontInfo;

void font_init_desc(s32 idx, char *fontdesc, s32 space) {
    char desc[0x80];
    u8 *data;
    FontInfo *h;
    FontLetter *e;
    s32 size;
    s32 count;
    s32 i;

    sprintf(desc, "%s.fnt", fontdesc);
    if (idx == 0) {
        data = gDefaultFontData;
    } else {
        data = (u8 *)AllocFile("fonts", desc);
    }
#ifdef PC_PTR8 /* the letters stay in the file, behind its own 12-byte head */
    {
        static FontInfo defs[14];
        h = &defs[idx];
        h->Height = ((u32 *)data)[1];
        h->Letters = (FontLetter *)(data + 12);
    }
#else
    h = (FontInfo *)data;
    h->Height = swap32(h->Height);
    h->Letters = (FontLetter *)swap32((u32)h->Letters);
#endif
    h->Name = (sptr)fontdesc;
#ifndef PC_PTR8
    h->Letters = (FontLetter *)(data + sizeof(FontInfo));
#endif
    if (idx >= 10 && idx <= 11) {
        count = 0x100;
        size = 0xD2;
    } else if (idx == 12) {
        count = 0x100;
        size = 0x64;
    } else {
        count = 0x80;
        size = 0x80;
    }
    for (i = 0; i < count; i++) {
        e = &h->Letters[i];
        if ((s32)e->Letter == 0) {
            break;
        }
        e->Letter = swap32(e->Letter);
        e->Width = swap32(e->Width);
        e->X = swap32(e->X);
        e->Y = swap32(e->Y);
    }
    MBNewFont((MBFontDef *)h, space, count, size);
    font_info[idx] = h;
}

/* .bss pool (0x8023EAE0..), in reverse definition order; defined after its uses: defining it
 * before them changes main.dol. */
/* (BTextPoolView reads all five through font_info: GC_ORDERED_BSS keeps the GameCube order on the PC) */
char gTextFormatBuf[0x404] GC_ORDERED_BSS(gdltxt, 05);
STRINGINFO GameText GC_ORDERED_BSS(gdltxt, 04);
STRINGINFO ScrollText[2] GC_ORDERED_BSS(gdltxt, 03);
char gTextWorkBuf[0x800] GC_ORDERED_BSS(gdltxt, 02);
void* font_info[14] GC_ORDERED_BSS(gdltxt, 01);
#ifdef PLATFORM_PC
void OSPanic(const char* file, int line, const char* msg, ...);
__attribute__((constructor)) static void pc_check_text_block(void) {
    if (!GC_AT_OFFSET(font_info, __builtin_offsetof(BTextPoolView, workBuf), gTextWorkBuf) ||
        !GC_AT_OFFSET(font_info, __builtin_offsetof(BTextPoolView, scrollLists), ScrollText) ||
        !GC_AT_OFFSET(font_info, __builtin_offsetof(BTextPoolView, stringList), &GameText) ||
        !GC_AT_OFFSET(font_info, __builtin_offsetof(BTextPoolView, formatBuf), gTextFormatBuf))
        OSPanic("btext.c", 0, "text pool layout differs from the GameCube");
}
#endif

#ifdef PLATFORM_PC
#include "code/game/glue.h"
#include "code/mb/mb_camera.h"

/* ---- text that follows the picture's shape: the 2D screen is 512 wide in 4:3, and as much more, half on each side, as
   the picture is wider ---- */
float gfx_wide_factor(void);

/* the scale at which a text is no wider than `room` */
f32 pc_fit_scale(const char *text, s32 font, f32 scale, s32 room) {
    s32 w = FontStringWidth((char *)text, font, scale);
    return w > room ? scale * room / w : scale;
}

static void pc_prompt_line(f32 scale, s32 y, s32 glow, char *text) {
    if (glow) {
        DrawGlowText(scale, -256, y, text);
    } else {
        DrawTextScaled(-256, y, glow_font, 0xFFFFFF, scale, text);
    }
}

/* A prompt in the middle of the screen: on one line when the picture is wide enough for it, else on two of about the same
   length, `step` apart. Returns how many. (A line still too wide is made smaller by MBDrawText.) */
s32 pc_draw_prompt(f32 scale, s32 y, s32 step, s32 glow, const char *text) {
    char buf[128];
    s32 room = (s32)(512.0f * gfx_wide_factor()) - 32, i, cut = -1, best = 0x7FFF;
    strncpy(buf, text, sizeof buf - 1);
    buf[sizeof buf - 1] = 0;
    if (FontStringWidth(buf, glow_font, scale) > room) {
        for (i = 1; buf[i] != 0; i++) {
            s32 a, b;
            if (buf[i] != ' ') {
                continue;
            }
            buf[i] = 0;
            a = FontStringWidth(buf, glow_font, scale);
            b = FontStringWidth(buf + i + 1, glow_font, scale);
            buf[i] = ' ';
            if ((a > b ? a : b) < best) {
                best = a > b ? a : b;
                cut = i;
            }
        }
    }
    if (cut < 0) {
        pc_prompt_line(scale, y, glow, buf);
        return 1;
    }
    buf[cut] = 0;
    pc_prompt_line(scale, y, glow, buf);
    pc_prompt_line(scale, y + step, glow, buf + cut + 1);
    return 2;
}

/* A text by something in the world, its middle at cx, which is below 0 left of the 4:3 part. It is moved in from the
   picture's sides, always (keep) or only while its middle is in the picture. */
MBTextMsg *pc_draw_label(s32 cx, s32 y, s32 font, s32 color, f32 scale, const char *text, s32 keep) {
    s32 half = FontStringWidth((char *)text, font, scale) / 2, side = (s32)(256.0f * gfx_wide_factor());
    MBTextMsg *msg;
    if (keep || (cx >= 256 - side && cx <= 256 + side)) {
        s32 far = side - 6 - half;
        cx = far < 0 ? 256 : cx < 256 - far ? 256 - far : cx > 256 + far ? 256 + far : cx;
    }
    msg = DrawTextScaled(1, y, font, color, scale, (char *)text);
    if (msg != NULL) {
        msg->x = (s16)(cx - half);   /* MBDrawText takes an x below 0 for "centred there" */
    }
    return msg;
}

/* Such a text that follows a hero or a place in the world. The game draws it before the hero and the camera move, at a
   whole step of the 512x384 screen: it was a frame behind and hopped by several pixels of a big picture. So it is placed
   once more when both stand for this frame (pc_place_labels), and exactly. */
typedef struct PCLabel {
    OBJGRP *obj;    /* follows this object, `offset` from its origin (Player.col_pos); NULL: stays at pos */
    f32 *offset;
    f32 pos[4];
    f32 dy, low, half;
    s32 keep;       /* always in the picture, between 24 and `low` */
    s32 hidden;     /* off the picture's top or bottom, as the game leaves such a text out */
} PCLabel;
static PCLabel pc_label[64];
static u32 pc_label_next;

static void pc_label_place(MBTextMsg *msg) {
    PCLabel *l = msg->label;
    f32 screen[4], cx, y, side = 256.0f * gfx_wide_factor(), far = side - 6.0f - l->half;
    if (l->obj != NULL) {
        OBJGRP now = *l->obj;   /* a copy: the game's own is made at the start of each frame */
        GetObjWorldMat(&now, NULL, l->offset);
        l->pos[0] = now.attn_pos[0];
        l->pos[1] = now.attn_pos[1];
        l->pos[2] = now.attn_pos[2];
    }
    MBWorldToScreen(screen, l->pos);
    cx = screen[0] < -4000.0f ? -4000.0f : screen[0] > 4000.0f ? 4000.0f : screen[0];
    y = screen[1];
    if (l->keep) {
        y = y < 24.0f ? 24.0f : y > l->low ? l->low : y;
    }
    if (l->keep || (cx >= 256.0f - side && cx <= 256.0f + side)) {
        cx = far < 0.0f ? 256.0f : cx < 256.0f - far ? 256.0f - far : cx > 256.0f + far ? 256.0f + far : cx;
    }
    y += l->dy;
    if (l->hidden) {
        msg->flags &= ~1;
    }
    l->hidden = y < 0.0f || y >= 384.0f;
    if (l->hidden) {
        msg->flags |= 1;
        y = 0.0f;
    }
    msg->fx = cx - l->half;
    msg->fy = y;
    msg->x = (s32)msg->fx;
    msg->y = (s32)msg->fy;
    msg->exact = 1;
}

MBTextMsg *pc_draw_world_label(OBJGRP *obj, f32 *offset, const f32 *pos, s32 dy, f32 low, s32 font, f32 scale, const char *text, s32 keep) {
    MBTextMsg *msg = DrawTextScaled(1, 0, font, 0xFFFFFF, scale, (char *)text);
    PCLabel *l;
    if (msg == NULL) {
        return NULL;
    }
    l = &pc_label[pc_label_next++ % 64];
    l->obj = obj;
    l->offset = offset;
    if (pos != NULL) {
        l->pos[0] = pos[0];
        l->pos[1] = pos[1];
        l->pos[2] = pos[2];
    }
    l->pos[3] = 1.0f;
    l->dy = dy;
    l->low = low;
    l->half = FontStringWidth((char *)text, font, scale) / 2;
    l->keep = keep;
    l->hidden = 0;
    msg->label = l;
    pc_label_place(msg);
    return msg;
}

void pc_place_labels(void) {
    pc_text_labels(pc_label_place);
}
#endif
