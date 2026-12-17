/* game/ui/btext.c (Xbox BTEXT.OBJ): fonts, text drawing, and the text/*.rom message lists
 * (scroll and hint lists, the string list). */
#include "types.h"
#include "game/ui/btext.h"
#include "game/ps2/ml_text.h"
#include "game/ps2/ml_error.h"
#include "game/sys/ml_mem.h"
#include "game/sys/staticdata.h"
#include "game/mb/mb_font.h"
#include "game/pb/pbutils.h"
#include "game/crt/vsprintf.h"

#define TRUE 1


typedef struct __va_list_struct {
    char gpr;
    char fpr;
    char reserved[2];
    char *input_arg_area;
    char *reg_save_area;
} va_list[1];

#define va_start(ap, fmt) ((void)fmt, __builtin_va_info(&ap))

/* Address view used where the original code addressed the whole pool
 * through its font_info anchor. */
typedef struct BTextPoolView {
    void* fonts[14];
    char workBuf[0x800];
    StrList scrollLists[2];
    StrList stringList;
    char formatBuf[0x404];
} BTextPoolView;

/* ---- data ---- */

char* gFontDefs8x8[13] = {
    "font8x8", "8Hifonts", "bars", "arrows", "score", "scoratt", "font32",
    "initials", "scoratt8", "namefont", "kanji10a", "kanji10b", "kanji20a"
};
s32 gFontDefs[13] = {8, 8, 4, 8, 9, 12, 16, 12, 8, 8, 10, 10, 20};
static char* gScrollModes[2] = {"scroll", "hints"};

s32 scroll_level_msg = -1;
f32 DrawStringScale = 1.0f;
f32 OldStringScale = 1.0f;
u32 glow_color = 0x008200EA;
f32 glow_scale = 0.33f; /* used by options.c */
s32 glow_radius = 40;
s32 glow_period = 5;
s32 glow_font = 6;

/* .sbss is allocated in reverse order of definition */
s32 gLanguageId;
s32 glow_tex;
s32 gLineSpacing;
s32 gDrawTextY;
s32 shadow_color;



/* ---- external primitives ---- */

char *strcpy(char *, const char *);
char *strcat(char *, const char *);
int strcmp(const char *, const char *);

/* ---- forward declarations (one real signature per function) ---- */

s32 FixMLineText(char *src, char *buf, char **lines);
void DrawGlowText(f32 scale, s32 x, s32 y, char *str);
s32 StringTextHeightSub(f32 scale, StrList *p, s32 msg, s32 idx, s32 spacing);
s32 StringTextWidthSub(f32 scale, StrList *p, s32 msg, s32 idx);
MBTextMsg *DrawTextSub(s32 x, s32 y, s32 flags, f32 scale, s32 color, f32 shScale, char *str);
char *GetStringTextSub(StrList *p, s32 msg, s32 idx, s32 *fontOut);
MBTextMsg *DrawStringTextSub(StrList *p, s32 msg, s32 x, s32 y, s32 spacing, s32 font, s32 color);
MBTextMsg *DrawScrollText(s32 list, s32 x, s32 y, s32 spacing, s32 font, s32 color, s32 msg, s32 idx);
s32 FindStringMessageSub(StrList *p, char *name);
void LoadFonts(s32 mode, s32 suffix, s32 space);
void StringInitSub(char *mode, StrList *p);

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

s32 DrawGlowTextMLines(f32 scale, s32 x, s32 y, char *str) {
    s32 step;
    s32 count;
    s32 i;
    char *toks[16];
    f32 w;

    w = FontHeightF(glow_font);
    w *= scale;
    step = w;
    count = FixMLineText(str, gTextFormatBuf, toks);
    if (y < 0) {
        y = -(y + step * count / 2);
    }
    for (i = 0; i < count; i++) {
        DrawGlowText(scale, x, y, toks[i]);
        y += step;
    }
    gDrawTextY = y + count * step;
    return count * step;
}

static inline s32 pulse_time(void) {
    s32 t = pbLoad % (glow_period + glow_radius * 2);
    if (t > glow_radius * 2) {
        t = 0;
    } else if (t > glow_radius) {
        t = glow_radius * 2 - t;
    }
    return t;
}

void DrawGlowText(f32 scale, s32 x, s32 y, char *str) {
    s32 t = pulse_time();
    s32 old;
    char *s;
    MBTextMsg *o;
    f32 h;

    MBSetFontScaleSpace(scale, scale);
    old = MBSetFontFlags(0x4000);
    s = str;
    MBSetFont(glow_font);
    MBSetFontColor(glow_color);
    MBSetFontAlpha(0x7F - ((t * 0xFF + glow_radius - 1) / glow_radius) / 2);
    o = MBDrawText(x, y, s);
    o->seq = glow_tex;
    MBSetFontFlags(old);
    MBSetFontColor(0xFFFFFF);
    MBSetFontAlpha(0);
    MBDrawText(x, y, s);
    MBSetFontScaleSpace(1.0f, 1.0f);
    h = MBFontHeight(glow_font);
    h *= scale;
    gDrawTextY = y + (s32)h;
}

s32 ScrollTextNum(s32 list, s32 msg) {
    StrList *table = &gStringMsgList;
    if (list >= 0) {
        table = &gScrollMsgList[list];
    }
    return table->msgs[msg].count;
}

s32 StringTextNum(s32 msg) {
    return gStringMsgList.msgs[msg].count;
}

s32 ScrollTextHeight(f32 scale, s32 list, s32 msg, s32 line, s32 spacing) {
    StrList *ptr;

    ptr = &gStringMsgList;
    if (list >= 0) {
        ptr = &gScrollMsgList[list];
    }
    if (msg < 0) {
        msg = scroll_level_msg;
    }
    if (msg < 0) {
        return 0;
    }
    return StringTextHeightSub(scale, ptr, msg, line, spacing);
}

s32 StringTextHeight(s32 msg, s32 line, s32 spacing, f32 scale) {
    return StringTextHeightSub(scale, &gStringMsgList, msg, line, spacing);
}

static inline s32 fontScaledHeight(s32 font, f32 s) {
    s32 h = MBFontHeight(font);
    return h * s;
}

static inline char *lineText(StrList *t, MsgEnt *e, s32 i) {
    return (char *)t->textData + t->textOff[e->first + i];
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

static inline s32 entryLines(MsgEnt *e) {
    return e->count;
}

s32 StringTextHeightSub(f32 scale, StrList *t, s32 idx, s32 line, s32 spacing) {
    MsgEnt *e = &t->msgs[idx];
    s32 font = t->fontDesc[e->font].color;
    s32 total;
    s32 h;

    if (spacing < 0) {
        spacing = gLineSpacing;
    }
    h = fontScaledHeight(font, scale * e->scale);
    total = 0;
    if (line >= 0) {
        if (line >= entryLines(e)) {
            return 0;
        }
        total += textHeight(lineText(t, e, line), h + spacing);
    } else {
        line = 0;
        for (;;) {
            if (line >= entryLines(e)) {
                break;
            }
            total += textHeight(lineText(t, e, line), h + spacing);
            line++;
        }
    }
    return total;
}

s32 ScrollTextWidth(f32 scale, s32 list, s32 msg, s32 line) {
    StrList *ptr;

    ptr = &gStringMsgList;
    if (list >= 0) {
        ptr = &gScrollMsgList[list];
    }
    if (msg < 0) {
        msg = scroll_level_msg;
    }
    if (msg < 0) {
        return 0;
    }
    return StringTextWidthSub(scale, ptr, msg, line);
}

s32 StringTextWidth(s32 msg, s32 line, f32 scale) {
    return StringTextWidthSub(scale, &gStringMsgList, msg, line);
}

static inline s32 GetWordWidth(char *str, s32 font, f32 scale) {
    u8 id = font;
    s32 ret;
    s32 old;

    old = MBSetFont(id);
    MBSetFontScaleSpace(scale, 0.0f);
    ret = MBFontStringWidth(str);
    if (old != id) {
        MBSetFont(old);
    }
    return ret;
}

static inline s32 GetLineWidth(char *str, u32 font, f32 scale) {
    s32 n;
    char *words[16];
    s32 j;
    s32 max = 0;
    n = FixMLineText(str, gTextWorkBuf, words);
    for (j = 0; j < n; j++) {
        s32 width = GetWordWidth(words[j], font, scale);
        if (width > max) {
            max = width;
        }
    }
    return max;
}

static inline f32 GetEntryScale(MsgEnt *e, f32 scale) {
    return scale * e->scale;
}

s32 StringTextWidthSub(f32 scale, StrList *p, s32 idx, s32 line) {
    s32 result = 0;
    MsgEnt *e = &p->msgs[idx];
    f32 s = GetEntryScale(e, scale);
    s32 font = p->fontDesc[e->font].color;
    s32 i;

    if (line >= 0) {
        if (line >= e->count) {
            return 0;
        }
        result = GetLineWidth((char *)p->textData + p->textOff[e->first + line], font, s);
    } else {
        i = 0;
        while (1) {
            s32 w;
            if (i >= e->count) {
                break;
            }
            w = GetLineWidth((char *)p->textData + p->textOff[e->first + i], font, s);
            if (w > result) {
                result = w;
            }
            i++;
        }
    }
    return result;
}

s32 DrawStringTextMLines(s32 x, s32 y, s32 spacing, s32 size, s32 color, s32 id, ...) {
    BTextPoolView *base = (BTextPoolView *)font_info;
    MsgEnt *t;
    f32 scale;
    f32 f30;
    s32 style;
    s32 w;
    s32 j;
    s32 i;
    char *str;
    u32 rv;
    va_list args;
    char *lines[16];
    u8 pad[0x14];

    j = 0;
    t = &base->stringList.msgs[id];
    if (spacing < 0) {
        spacing = gLineSpacing;
    }
    scale = t->scale * DrawStringScale;
    f30 = t->shScale;
    style = base->stringList.fontDesc[t->font].color;
    if (size < 0 || (size < 10 && style >= 10)) {
        size = style;
    }
    w = MBFontHeight(size);
    w *= scale;
    spacing += w;
    if (y & 0x1000) {
        y &= ~0x1000;
        y -= (w + spacing * (t->count - 1)) / 2;
    }
    base->workBuf[0x400] = 0;
    for (i = 0; i < t->count; i++) {
        if (i == 16) {
            break;
        }
        rv = (u32)GetStringTextSub(&base->stringList, id, j++, 0);
        str = (char *)rv;
        if (rv == 0) {
            if (i == 0) {
                ErrorPrintf("DrawStringTextMLines: Msg=%d idx=%d > max", id, j);
            }
            break;
        }
        strcat(&base->workBuf[0x400], str);
        strcat(&base->workBuf[0x400], "\n");
    }
    va_start(args, id);
    vsprintf(base->workBuf, &base->workBuf[0x400], args);
    FixMLineText(base->workBuf, base->formatBuf, lines);
    for (j = 0; j < i; j++) {
        DrawTextSub(x, y, size, scale, color, f30, lines[j]);
        y += spacing;
    }
    gDrawTextY = y;
    return y;
}

static inline char *getStringP(BTextPoolView *base, MsgEnt **texts, FontDesc **styles, s32 idx, s32 j, s32 *style) {
    MsgEnt *s = *texts + idx;
    s32 off;
    s32 st;
    if (j >= s->count) {
        return 0;
    }
    off = base->stringList.textOff[s->first + j];
    st = s->font;
    if (st >= 0) {
        *style = (*styles)[st].color;
    }
    return (char *)base->stringList.textData + off;
}

s32 DrawStringTextMulti(s32 x, s32 y, s32 spacing, s32 size, s32 color, s32 id) {
    BTextPoolView *base = (BTextPoolView *)font_info;
    MsgEnt **texts;
    FontDesc **styles;
    MsgEnt *t;
    f32 scale;
    f32 f30;
    s32 style;
    s32 *pstyle = &style;
    s32 w;
    s32 i;
    char *str;
    u8 pad[0x14];

    t = &(*(texts = &base->stringList.msgs))[id];
    if (spacing < 0) {
        spacing = gLineSpacing;
    }
    scale = t->scale * DrawStringScale;
    f30 = t->shScale;
    style = (*(styles = &base->stringList.fontDesc))[t->font].color;
    if (size < 0 || (size < 10 && style >= 10)) {
        size = style;
    }
    w = MBFontHeight(size);
    w *= scale;
    spacing += w;
    if (y & 0x1000) {
        y &= ~0x1000;
        y -= (w + spacing * (t->count - 1)) / 2;
    }
    for (i = 0;; i++) {
        str = getStringP(base, texts, styles, id, i, pstyle);
        if (str == 0) {
            if (i == 0) {
                ErrorPrintf("DrawStringTextMulti: Msg=%d idx=%d > max", id, i);
            }
            break;
        }
        DrawTextSub(x, y, size, scale, color, f30, str);
        y += spacing;
    }
    gDrawTextY = y;
    return y;
}

static inline StrList *getEntry(BTextPoolView *base, s32 i) {
    u8 *e = (u8 *)base + i * sizeof(StrList);

    e += 0x838;
    return (StrList *)e;
}

s32 ScrollTextListNum(s32 scroll, s32 list) {
    return gScrollMsgList[scroll].lists[list].count;
}

s32 GetScrollListMsg(s32 scroll, s32 list, s32 item, s32 unused) { /* `unused` is not read; options.c passes a 4th argument. GUESS: the original declared it */
    BTextPoolView *base = (BTextPoolView *)font_info;
    u8 *e;
    ListEnt *r;
    s32 idx;

    e = (u8 *)&base->stringList;
    if (scroll >= 0) {
        e = (u8 *)font_info + scroll * sizeof(StrList);
        e += 0x838;
    }
    r = &((StrList *)e)->lists[list];
    if (item >= r->count) {
        idx = -1;
    } else {
        idx = ((StrList *)e)->listOff[r->first + item];
    }
    return base->scrollLists[scroll].msgs[idx].count;
}

#pragma push
static inline s32 getIndex(BTextPoolView *base, s32 scroll, s32 list, s32 item) {
    StrList *e = &base->stringList;
    ListEnt *r;

    if (scroll >= 0) {
        e = getEntry(base, scroll);
    }
    r = &e->lists[list];
    if (item >= r->count) {
        return -1;
    }
    return e->listOff[r->first + item];
}

static inline BTextPoolView *getSlot(BTextPoolView *base, s32 i) {
    return (BTextPoolView *)((u8 *)base + i * sizeof(StrList));
}

/* needs opt_propagation off: without it DrawScrollListText computes the inlined getEntry address as base + (i*68 + 0x838) instead of (base + i*68) + 0x838, and the stack frame grows from 88 to 104 bytes ; no pragma-free source found */
#pragma opt_propagation off
void DrawScrollListText(s32 scroll, s32 x, s32 y, s32 spacing, s32 font, s32 color, s32 list, s32 item, s32 line) {
    BTextPoolView *base = (BTextPoolView *)font_info;
    s32 idx = getIndex(base, scroll, list, item);
    s32 pad[4];

    if (y < 0) {
        y = -(y + StringTextHeightSub(DrawStringScale, getSlot(base, scroll)->scrollLists, idx, line, spacing) / 2);
    }
    DrawScrollText(scroll, x, y, spacing, font, color, idx, line);
}
#pragma pop

static inline char *getData3(StrList *e, s32 idx, s32 line, s32 *font) {
    MsgEnt *s = &e->msgs[idx];
    char *ret;
    if (line >= s->count) {
        ret = 0;
    } else {
        s32 k;
        s32 off;
        off = e->textOff[s->first + line];
        k = s->font;
        if (k >= 0) {
            *font = e->fontDesc[k].color;
        }
        ret = (char *)e->textData + off;
    }
    return ret;
}

static inline StrList *selectEntryA(BTextPoolView *base, s32 i) {
    StrList *e = &base->stringList;
    if (i >= 0) {
        e = &((StrList *)((u8 *)base + 0x838))[i];
    }
    return e;
}

MBTextMsg *DrawScrollText(s32 scroll, s32 x, s32 y, s32 spacing, s32 font, s32 color, s32 msg, s32 line) {
    BTextPoolView *base = (BTextPoolView *)font_info;
    StrList *e;
    char *data;
    char *tmp;
    s32 val;
    s32 *pval = &val;

    e = &base->stringList;
    if (scroll >= 0) {
        e = &((StrList *)((u8 *)base + 0x838))[scroll];
    }
    if (msg < 0) {
        msg = scroll_level_msg;
    }
    if (msg < 0) {
        return 0;
    }
    tmp = getData3(selectEntryA(base, scroll), msg, line, pval);
    data = tmp;
    if (tmp == NULL) {
        ErrorPrintf("DrawScrollText: Msg=%d idx=%d > max", msg, line);
        return 0;
    }
    if (font < 0 || (font < 10 && val >= 10)) {
        font = val;
    }
    strcpy(base->formatBuf, data);
    return DrawStringTextSub(e, msg, x, y, spacing, font, color);
}

static inline char *getTextC(StrList *e, s32 idx, s32 line, s32 *font) {
    MsgEnt *s = &e->msgs[idx];
    char *ret;
    if (line >= s->count) {
        ret = 0;
    } else {
        s32 k;
        s32 off;
        off = e->textOff[s->first + line];
        k = s->font;
        if (k >= 0) {
            *font = e->fontDesc[k].color;
        }
        ret = (char *)e->textData + off;
    }
    return ret;
}

MBTextMsg *DrawStringText(s32 x, s32 y, s32 font, s32 color, s32 msg, s32 line, ...) {
    BTextPoolView *base = (BTextPoolView *)font_info;
    StrList *e = &base->stringList;
    s32 val;
    s32 *pval = &val;
    char *data;
    va_list args;

    data = getTextC(&base->stringList, msg, line, pval);
    if (data == NULL) {
        ErrorPrintf("DrawStringText: Msg=%d idx=%d > max", msg, line);
        return 0;
    }
    if (font < 0 || (font < 10 && val >= 10)) {
        font = val;
    }
    va_start(args, line);
    vsprintf(base->formatBuf, data, args);
    return DrawStringTextSub(e, msg, x, y, -1, font, color);
}

MBTextMsg *DrawStringTextSub(StrList *list, s32 msg, s32 x, s32 y, s32 spacing, s32 font, s32 color) {
    char *toks[16];
    s32 count;
    s32 i;
    MBTextMsg *ret;
    f32 sx;
    f32 sy;
    f32 w;
    MsgEnt *e;
    s32 unused[3];

    ret = 0;
    if (spacing < 0) {
        spacing = gLineSpacing;
    }
    e = &list->msgs[msg];
    sx = DrawStringScale * e->scale;
    sy = e->shScale;
    w = FontHeightF(font);
    w *= sx;
    spacing += (s32)w;
    count = FixMLineText(gTextFormatBuf, gTextWorkBuf, toks);
    for (i = 0; i < count; i++) {
        MBTextMsg *r = DrawTextSub(x, y, font, sx, color, sy, toks[i]);
        if (ret == 0) {
            ret = r;
        }
        y += spacing;
    }
    gDrawTextY = y;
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

void SetScrollLevelMsgList(s32 list, char *name) {
    char buf[0x20];

    sprintf(buf, "SCROLLS%s", name);
    scroll_level_msg = FindStringMessageSub(&gScrollMsgList[list], buf);
}

static inline s32 NameTable_Find(s32 idx, char *name) {
    StrList *t = &gScrollMsgList[idx];
    s32 i;

    for (i = 0; i < t->nName; i++) {
        s32 off = t->nameOff[i];
        if (stricmp((char *)t->nameData + off, name) == 0) {
            break;
        }
    }
    if (i >= gScrollMsgList[idx].nName) {
        i = -1;
    }
    return i;
}

/* Xbox FindScrollMessage: in the Xbox order reversed (as this file is), it
 * follows SetScrollLevelMsgList; its body is FindStringMessageSub on a scroll list. */
s32 FindScrollMessage(s32 idx, char *name) {
    return NameTable_Find(idx, name);
}

s32 FindStringMessageSub(StrList *t, char *name) {
    s32 i;

    for (i = 0; i < t->nName; i++) {
        s32 off = t->nameOff[i];
        if (stricmp((char *)t->nameData + off, name) == 0) {
            break;
        }
    }
    if (i >= t->nName) {
        i = -1;
    }
    return i;
}

static inline char *getData(StrList *e, s32 idx, s32 line, s32 *font) {
    MsgEnt *s = &e->msgs[idx];
    s32 off;
    if (line >= s->count) {
        return 0;
    }
    off = e->textOff[s->first + line];
    if (font != NULL && s->font >= 0) {
        *font = e->fontDesc[s->font].color;
    }
    return (char *)e->textData + off;
}

f32 GetScrollScale(s32 list, s32 msg, s32 line) { /* line not read; auxscreen.c passes it. GUESS: the original declared it */
    StrList *e = &gStringMsgList;
    if (list >= 0) {
        e = &gScrollMsgList[list];
    }
    return ((f32 *)e->msgs)[msg * 5 + 3];
}

char *GetStringListText(s32 list, s32 item, s32 line, s32 *font) {
    BTextPoolView *base = (BTextPoolView *)font_info;
    ListEnt *r;
    s32 idx;

    r = &base->stringList.lists[list];
    if (item >= r->count) {
        idx = -1;
    } else {
        idx = base->stringList.listOff[r->first + item];
    }
    if (idx < 0) {
        return 0;
    }
    return getData(&base->stringList, idx, line, font);
}

s32 GetStringListMsg(s32 list, s32 item) {
    StrList *e = &gStringMsgList;
    ListEnt *r = &e->lists[list];
    if (item >= r->count) {
        return -1;
    }
    return e->listOff[r->first + item];
}

char *GetScrollText(s32 list, s32 msg, s32 line, s32 *font) {
    StrList *e = &gStringMsgList;

    if (list >= 0) {
        e = &gScrollMsgList[list];
    }
    return getData(e, msg, line, font);
}

char *GetStringText(s32 msg, s32 line, s32 *font) {
    BTextPoolView *base = (BTextPoolView *)font_info;
    return getData(&base->stringList, msg, line, font);
}

char *GetStringTextSub(StrList *e, s32 idx, s32 line, s32 *font) {
    MsgEnt *s = &e->msgs[idx];
    s32 off;
    if (line >= s->count) {
        return 0;
    }
    off = e->textOff[s->first + line];
    if (font != NULL && s->font >= 0) {
        *font = e->fontDesc[s->font].color;
    }
    return (char *)e->textData + off;
}

static inline u32 swap32(u32 v) {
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

void StringInitSub(char *mode, StrList *p) {
    char name[64];
    s32 textSize;
    s32 textOffsetCount;
    s32 listOffsetCount;
    s32 definitionSize;
    s32 i;
    u32 font;
    u8 swapped;

    register StrList *list = p;

    {
        if (mode != 0) {
            if (gLanguageId == 1) {
                sprintf(name, "%s_j.rom", mode);
            } else {
                sprintf(name, "%s_e.rom", mode);
            }
        } else if (gLanguageId == 1) {
            strcpy(name, "japanese.rom");
        } else {
            strcpy(name, "english.rom");
        }
    }

    swapped = MBSetupWad(list, AllocFile("text", name));
    list->fontDesc = MBGetFromWad(list, TAG("FONT"), &list->nFont);
    list->textData = MBGetFromWad(list, TAG("TEXT"), &textSize);
    list->textOff = MBGetFromWad(list, TAG("TOFF"), &textOffsetCount);
    list->msgs = MBGetFromWad(list, TAG("STRS"), &list->nMsg);
    list->listOff = MBGetFromWad(list, TAG("LOFF"), &listOffsetCount);
    list->lists = MBGetFromWad(list, TAG("LIST"), &list->nList);
    list->nameData = MBGetFromWad(list, TAG("DEFS"), &definitionSize);
    list->nameOff = MBGetFromWad(list, TAG("SDEF"), &list->nName);
    list->ldef = MBGetFromWad(list, TAG("LDEF"), &list->nLdef);

    if (swapped != 0) {
        textOffsetCount = ((s32)list->msgs - (s32)list->textOff) / 4;
        listOffsetCount = ((s32)list->lists - (s32)list->listOff) / 4;

        for (i = 0; i < list->nFont; i++) {
            FontDesc *desc = &list->fontDesc[i];

            desc->color = swap32(desc->color);
        }
        for (i = 0; i < textOffsetCount; i++) {
            list->textOff[i] = swap32(list->textOff[i]);
        }
        for (i = 0; i < list->nMsg; i++) {
            MsgEnt *entry = &list->msgs[i];
            entry->count = swap32(entry->count);
            entry->first = swap32(entry->first);
            entry->font = swap32(entry->font);
            entry->scale = swapf(entry->scale);
            entry->shScale = swapf(entry->shScale);
        }
        for (i = 0; i < listOffsetCount; i++) {
            list->listOff[i] = swap32(list->listOff[i]);
        }
        for (i = 0; i < list->nList; i++) {
            ListEnt *entry = &list->lists[i];
            entry->count = swap32(entry->count);
            entry->first = swap32(entry->first);
        }
        for (i = 0; i < list->nName; i++) {
            list->nameOff[i] = swap32(list->nameOff[i]);
        }
        for (i = 0; i < list->nLdef; i++) {
            ((u32 *)list->ldef)[i] = swap32(((u32 *)list->ldef)[i]);
        }
    }

    for (i = 0; i < list->nFont; i++) {
        list->fontDesc[i].color = 0;
        for (font = 0; font < 13; font++) {
            if (strcmp((char *)&list->fontDesc[i], gFontDefs8x8[font]) == 0) {
                list->fontDesc[i].color = font;
                break;
            }
        }
    }

}

static inline char *find_char(char *str, char c) {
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
        p = find_char(p, '\n');
        if (p == NULL || lines >= 15) {
            break;
        }
        p++;
        lines++;
    }
    return lines;
}

static inline s32 line_height(s32 font, f32 scale) {
    f32 val = MBFontHeight(font);
    val *= scale;
    return val;
}

s32 TextHeightMLines(s32 font, char *str, f32 scale) {
    s32 height;
    s32 lines;

    height = line_height(font, scale);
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

s32 DrawNormalText(char *str, s32 font, f32 scale) {
    s32 ret;
    s32 old;
    s32 id = font & 0xFF; /* font is a byte; callers pass an int */

    old = MBSetFont(id);
    MBSetFontScaleSpace(scale, 0.0f);
    ret = MBFontStringWidth(str);
    if (old != id) {
        MBSetFont(old);
    }
    return ret;
}

s32 DrawTextMLines(f32 scale, s32 x, s32 y, s32 font, s32 color, char *str) {
    char *toks[16];
    s32 step;
    s32 count;
    s32 i;
    f32 w;
    s32 unused[1];

    w = FontHeightF(font);
    w *= scale;
    step = w;
    count = FixMLineText(str, gTextFormatBuf, toks);
    for (i = 0; i < count; i++) {
        DrawTextSub(x, y, font, scale, color, 1.0f, toks[i]);
        y += step;
    }
    return count * step;
}

MBTextMsg *DrawTextKeepScale(s32 x, s32 y, s32 font, s32 color, f32 scale, char *str) {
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

MBTextMsg *DrawTextSub(s32 x, s32 y, s32 flags, f32 scale, s32 color, f32 xscale, char *str) {
    f32 scaleX;
    MBTextMsg *result;
    s32 old;
    u8 font;

    font = flags;
    old = 0;
    if (y > 0 && (y & 0x1000)) {
        y &= ~0x1000;
        y -= line_height(flags, scale) / 2;
    }
    if (xscale > 0.0) {
        scaleX = xscale * scale;
    } else if (xscale < 0.0) {
        scaleX = -xscale;
    } else {
        scaleX = 1.0f;
    }
    MBSetFont(font);
    if (flags & 0x200) {
        old = MBSetFontFlags(0);
        MBSetFontFlags(old | 0x100);
    }
    if (flags & 0x100) {
        MBSetFontColor(shadow_color);
        MBSetFontScaleSpace(1.18 * scale, 1.18 * scale);
        MBSetFontScale(scaleX, scale);
        MBDrawText(x - 2, y - 2, str);
    }
    MBSetFontColor(color);
    MBSetFontScaleSpace(scale, scale);
    MBSetFontScale(scaleX, scale);
    result = MBDrawText(x, y, str);
    if (flags & 0x200) {
        MBSetFontFlags(old);
    }
    if (1.0 != scaleX) {
        MBSetFontScale(1.0f, 1.0f);
    }
    return result;
}

s32 TextMLines(char *str) {
    s32 count = 0;

    while (1) {
        str = findNewline(str);
        if (str == NULL || count >= 15) {
            break;
        }
        str++;
        count++;
    }
    return count + 1;
}

s32 FixMLineText(char *src, char *buf, char **lines) {
    s32 n;

    if (buf != 0) {
        strcpy(buf, src);
        src = buf;
    }
    n = 0;
    while (1) {
        if (lines != 0) {
            lines[n] = src;
        }
        src = findNewline(src);
        if (src == 0) {
            break;
        }
        if (buf != 0) {
            *src = 0;
        }
        if (n >= 15) {
            break;
        }
        src++;
        n++;
    }
    return n + 1;
}

void FontSetShadowColor(s32 color) {
    shadow_color = color;
}

void FontInitSpecial(char *name, s32 arg1) {
    LoadFonts(0xD, (s32)name, arg1);
}

void FontInitDefault(void) {
    char **p = gFontDefs8x8;
    LoadFonts(0, (s32)*p, gFontDefs[0]);
}

static inline void loadTables(void) {
    s32 i;

    for (i = 0; i < 2; i++) {
        StringInitSub(gScrollModes[i], &gScrollMsgList[i]);
    }
}

void FontInit(void) {
    u32 j;

    StringInitSub(0, &gStringMsgList);
    loadTables();
    for (j = 1; j < 13; j++) {
        LoadFonts(j, (s32)gFontDefs8x8[j], gFontDefs[j]);
    }
    gFontsInited = 1;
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
    s32 Name;
    u32 Height;
    FontLetter *Letters;
} FontInfo;

void LoadFonts(s32 idx, s32 id, s32 arg2) {
    char buf[0x80];
    u8 *data;
    FontInfo *h;
    FontLetter *e;
    s32 size;
    s32 count;
    s32 i;

    sprintf(buf, "%s.fnt", id);
    if (idx == 0) {
        data = gDefaultFontData;
    } else {
        data = (u8 *)AllocFile("fonts", buf);
    }
    h = (FontInfo *)data;
    h->Height = swap32(h->Height);
    h->Letters = (FontLetter *)swap32((u32)h->Letters);
    h->Name = id;
    h->Letters = (FontLetter *)(data + sizeof(FontInfo));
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
    MBNewFont((MBFontDef *)h, arg2, count, size);
    font_info[idx] = h;
}

/* .bss pool (0x8023EAE0..), in reverse definition order; defined after its uses: defining it
 * before them changes main.dol. */
char gTextFormatBuf[0x404];
StrList gStringMsgList;
StrList gScrollMsgList[2];
char gTextWorkBuf[0x800];
void* font_info[14];
