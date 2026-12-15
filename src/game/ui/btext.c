/* game/ui/btext.c: bitmap/box text and the SCROLLS message-resource system. */
#include "types.h"
#include "game/mb_font.h"

#define TRUE 1

/* ---- message-resource structures (SCROLLS files) ---- */

typedef struct MsgEnt {   /* 0x14 - one message */
    /* 0x00 */ s32 count; /* number of sub-lines */
    /* 0x04 */ s32 first; /* first index into the text-offset table */
    /* 0x08 */ s32 font;  /* font-descriptor index, -1 = inherit */
    /* 0x0C */ f32 scale;
    /* 0x10 */ f32 shScale;
} MsgEnt;

typedef struct ListEnt {  /* 0x08 - one nested message list */
    /* 0x00 */ s32 count;
    /* 0x04 */ s32 first;
} ListEnt;

typedef struct FontDesc { /* 0x14 - one font descriptor */
    /* 0x00 */ u8 _pad[0x10];
    /* 0x10 */ u32 color;
} FontDesc;

typedef struct StrList {  /* 0x44 - a loaded SCROLLS resource */
    /* 0x00 */ u8 arc[0xC];   /* archive handle */
    /* 0x0C */ FontDesc* fontDesc;
    /* 0x10 */ u8* textData;
    /* 0x14 */ s32* textOff;
    /* 0x18 */ MsgEnt* msgs;
    /* 0x1C */ s32* listOff;
    /* 0x20 */ ListEnt* lists;
    /* 0x24 */ u8* nameData;
    /* 0x28 */ s32* nameOff;
    /* 0x2C */ u8* ldef;
    /* 0x30 */ s32 nFont;
    /* 0x34 */ s32 nMsg;
    /* 0x38 */ s32 nList;
    /* 0x3C */ s32 nName;
    /* 0x40 */ s32 nLdef;
} StrList;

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

extern void* font_info[14];
extern char gTextWorkBuf[0x800];
extern StrList gScrollMsgList[2];
extern StrList gStringMsgList;
extern char gTextFormatBuf[0x404];

extern s32 gFontsInited;
extern u32 pbLoad;
extern u8 gDefaultFontData[];

/* ---- external primitives ---- */

s32 MBFontHeight(s32 font);
s32 MBFontStringWidth(char *str);
s32 MBSetFont(s32 font);
void MBSetFontColor(u32 color);
s32 MBSetFontFlags(s32 flags);
void MBSetFontAlpha(s32 alpha);
void MBSetFontScale(f32 sx, f32 sy);
void MBSetFontScaleSpace(f32 sx, f32 sy);
MBTextMsg* MBDrawText(s32 x, s32 y, char *str);
s32 MBNewFont(void *def, s32 space, s32 nglyphs, s32 perRow);
void MBInitFonts(void);
char *strcpy(char *, const char *);
char *strcat(char *, const char *);
int strcmp(const char *, const char *);
s32 stricmp(const char *a, const char *b);
char *AllocFile(char *directory, char *name);
u8 MBSetupWad(void *wad, char *base);
void *MBGetFromWad(void *wad, u32 tag, s32 *sizeOut);
void ErrorPrintf(const char *fmt, ...);
int sprintf(char *, const char *, ...);
int vsprintf(char *buf, const char *fmt, va_list args);

/* ---- forward declarations (one real signature per function) ---- */

s32 FixMLineText(char *src, char *buf, char **lines);
void DrawGlowText(f32 scale, s32 x, s32 y, char *str);
s32 StringTextHeightSub(f32 scale, StrList *p, s32 msg, s32 idx, s32 spacing);
s32 StringTextWidthSub(f32 scale, StrList *p, s32 msg, s32 idx);
MBTextMsg *DrawTextSub(f32 scale, f32 shScale, s32 x, s32 y, s32 flags, s32 color, char *str);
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

/* ===== 0x8001EAE0 ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
s32 DrawGlowTextMLines(f32 scale, s32 arg0, s32 arg1, char *arg2) {
    s32 step;
    s32 count;
    s32 i;
    char *toks[16];
    f32 w;

    w = FontHeightF(glow_font);
    w *= scale;
    step = w;
    count = FixMLineText(arg2, gTextFormatBuf, toks);
    if (arg1 < 0) {
        arg1 = -(arg1 + step * count / 2);
    }
    for (i = 0; i < count; i++) {
        DrawGlowText(scale, arg0, arg1, toks[i]);
        arg1 += step;
    }
    gDrawTextY = arg1 + count * step;
    return count * step;
}
#pragma pop

/* ===== 0x8001EBCC ===== */
#pragma push
static inline s32 pulse_time(void) {
    s32 t = pbLoad % (glow_period + glow_radius * 2);
    if (t > glow_radius * 2) {
        t = 0;
    } else if (t > glow_radius) {
        t = glow_radius * 2 - t;
    }
    return t;
}

#pragma exceptions on
#pragma optimize_for_size on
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
#pragma pop

/* ===== 0x8001ED24 ===== */
s32 ScrollTextNum(s32 arg0, s32 arg1) {
    StrList *table = &gStringMsgList;
    if (arg0 >= 0) {
        table = &gScrollMsgList[arg0];
    }
    return table->msgs[arg1].count;
}

s32 StringTextNum(s32 arg0) {
    return gStringMsgList.msgs[arg0].count;
}

/* ===== 0x8001ED70 ===== */
s32 ScrollTextHeight(f32 scale, s32 arg0, s32 arg1, s32 arg2, s32 arg3) {
    StrList *ptr;

    ptr = &gStringMsgList;
    if (arg0 >= 0) {
        ptr = &gScrollMsgList[arg0];
    }
    if (arg1 < 0) {
        arg1 = scroll_level_msg;
    }
    if (arg1 < 0) {
        return 0;
    }
    return StringTextHeightSub(scale, ptr, arg1, arg2, arg3);
}

/* ===== 0x8001EDD0 ===== */
#pragma push
#pragma exceptions on
s32 StringTextHeight(s32 arg0, s32 arg1, s32 arg2, f32 scale) {
    return StringTextHeightSub(scale, &gStringMsgList, arg0, arg1, arg2);
}
#pragma pop

/* ===== 0x8001EE04 ===== */
#pragma push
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

#pragma exceptions on
#pragma optimize_for_size on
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
#pragma optimize_for_size reset
#pragma pop

/* ===== 0x8001EFC0 ===== */
s32 ScrollTextWidth(f32 scale, s32 arg0, s32 arg1, s32 arg2) {
    StrList *ptr;

    ptr = &gStringMsgList;
    if (arg0 >= 0) {
        ptr = &gScrollMsgList[arg0];
    }
    if (arg1 < 0) {
        arg1 = scroll_level_msg;
    }
    if (arg1 < 0) {
        return 0;
    }
    return StringTextWidthSub(scale, ptr, arg1, arg2);
}

/* ===== 0x8001F020 ===== */
#pragma push
#pragma exceptions on
s32 StringTextWidth(s32 arg0, s32 arg1, f32 scale) {
    return StringTextWidthSub(scale, &gStringMsgList, arg0, arg1);
}
#pragma pop

/* ===== 0x8001F050 ===== */
#pragma push
#pragma exceptions on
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

#pragma optimize_for_size on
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
#pragma optimize_for_size reset
#pragma pop

/* ===== 0x8001F234 ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
s32 DrawStringTextMLines(s32 arg0, s32 x, s32 spacing, s32 size, s32 arg4, s32 id, ...) {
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
    if (x & 0x1000) {
        x &= ~0x1000;
        x -= (w + spacing * (t->count - 1)) / 2;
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
        DrawTextSub(scale, f30, arg0, x, size, arg4, lines[j]);
        x += spacing;
    }
    gDrawTextY = x;
    return x;
}
#pragma pop

/* ===== 0x8001F48C ===== */
#pragma push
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

#pragma optimize_for_size on
s32 DrawStringTextMulti(s32 arg0, s32 x, s32 spacing, s32 size, s32 arg4, s32 id) {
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
    if (x & 0x1000) {
        x &= ~0x1000;
        x -= (w + spacing * (t->count - 1)) / 2;
    }
    for (i = 0;; i++) {
        str = getStringP(base, texts, styles, id, i, pstyle);
        if (str == 0) {
            if (i == 0) {
                ErrorPrintf("DrawStringTextMulti: Msg=%d idx=%d > max", id, i);
            }
            break;
        }
        DrawTextSub(scale, f30, arg0, x, size, arg4, str);
        x += spacing;
    }
    gDrawTextY = x;
    return x;
}
#pragma pop

static inline StrList *getEntry(BTextPoolView *base, s32 i) {
    u8 *e = (u8 *)base + i * sizeof(StrList);

    e += 0x838;
    return (StrList *)e;
}

/* ===== 0x8001F660 ===== */
s32 ScrollTextListNum(s32 arg0, s32 arg1) {
    return gScrollMsgList[arg0].lists[arg1].count;
}

#pragma push
#pragma opt_propagation off
s32 GetScrollListMsg(s32 arg0, s32 arg1, s32 arg2) {
    BTextPoolView *base = (BTextPoolView *)font_info;
    u8 *e;
    ListEnt *r;
    s32 idx;

    e = (u8 *)&base->stringList;
    if (arg0 >= 0) {
        e = (u8 *)font_info + arg0 * sizeof(StrList);
        e += 0x838;
    }
    r = &((StrList *)e)->lists[arg1];
    if (arg2 >= r->count) {
        idx = -1;
    } else {
        idx = ((StrList *)e)->listOff[r->first + arg2];
    }
    return base->scrollLists[arg0].msgs[idx].count;
}
#pragma opt_propagation reset
#pragma pop

/* ===== 0x8001F6EC ===== */
#pragma push
#pragma exceptions on
static inline s32 getIndex(BTextPoolView *base, s32 arg0, s32 arg1, s32 arg2) {
    StrList *e = &base->stringList;
    ListEnt *r;

    if (arg0 >= 0) {
        e = getEntry(base, arg0);
    }
    r = &e->lists[arg1];
    if (arg2 >= r->count) {
        return -1;
    }
    return e->listOff[r->first + arg2];
}

typedef struct SlotView {
    u8 pad0[0x838];
    StrList entry;
} SlotView;

static inline SlotView *getSlot(BTextPoolView *base, s32 i) {
    return (SlotView *)((u8 *)base + i * sizeof(StrList));
}

#pragma opt_propagation off
void DrawScrollListText(s32 arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4, s32 arg5, s32 arg6, s32 arg7, s32 arg8) {
    BTextPoolView *base = (BTextPoolView *)font_info;
    s32 idx = getIndex(base, arg0, arg6, arg7);
    s32 pad[4];

    if (arg2 < 0) {
        arg2 = -(arg2 + StringTextHeightSub(DrawStringScale, &getSlot(base, arg0)->entry, idx, arg8, arg3) / 2);
    }
    DrawScrollText(arg0, arg1, arg2, arg3, arg4, arg5, idx, arg8);
}
#pragma opt_propagation reset
#pragma pop

/* ===== 0x8001F7DC ===== */
#pragma push
static inline char *getData3(StrList *e, s32 idx, s32 arg2, s32 *arg3) {
    MsgEnt *s = &e->msgs[idx];
    char *ret;
    if (arg2 >= s->count) {
        ret = 0;
    } else {
        s32 k;
        s32 off;
        off = e->textOff[s->first + arg2];
        k = s->font;
        if (k >= 0) {
            *arg3 = e->fontDesc[k].color;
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

#pragma exceptions on
MBTextMsg *DrawScrollText(s32 arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4, s32 arg5, s32 arg6, s32 arg7) {
    BTextPoolView *base = (BTextPoolView *)font_info;
    StrList *e;
    char *data;
    char *tmp;
    s32 val;
    s32 *pval = &val;

    e = &base->stringList;
    if (arg0 >= 0) {
        e = &((StrList *)((u8 *)base + 0x838))[arg0];
    }
    if (arg6 < 0) {
        arg6 = scroll_level_msg;
    }
    if (arg6 < 0) {
        return 0;
    }
    tmp = getData3(selectEntryA(base, arg0), arg6, arg7, pval);
    data = tmp;
    if (tmp == NULL) {
        ErrorPrintf("DrawScrollText: Msg=%d idx=%d > max", arg6, arg7);
        return 0;
    }
    if (arg4 < 0 || (arg4 < 10 && val >= 10)) {
        arg4 = val;
    }
    strcpy(base->formatBuf, data);
    return DrawStringTextSub(e, arg6, arg1, arg2, arg3, arg4, arg5);
}
#pragma pop

/* ===== 0x8001F93C ===== */
#pragma push
static inline char *getTextC(StrList *e, s32 idx, s32 arg2, s32 *arg3) {
    MsgEnt *s = &e->msgs[idx];
    char *ret;
    if (arg2 >= s->count) {
        ret = 0;
    } else {
        s32 k;
        s32 off;
        off = e->textOff[s->first + arg2];
        k = s->font;
        if (k >= 0) {
            *arg3 = e->fontDesc[k].color;
        }
        ret = (char *)e->textData + off;
    }
    return ret;
}

#pragma exceptions on
MBTextMsg *DrawStringText(s32 arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4, s32 arg5, ...) {
    BTextPoolView *base = (BTextPoolView *)font_info;
    StrList *e = &base->stringList;
    s32 val;
    s32 *pval = &val;
    char *data;
    va_list args;

    data = getTextC(&base->stringList, arg4, arg5, pval);
    if (data == NULL) {
        ErrorPrintf("DrawStringText: Msg=%d idx=%d > max", arg4, arg5);
        return 0;
    }
    if (arg2 < 0 || (arg2 < 10 && val >= 10)) {
        arg2 = val;
    }
    va_start(args, arg5);
    vsprintf(base->formatBuf, data, args);
    return DrawStringTextSub(e, arg4, arg0, arg1, -1, arg2, arg3);
}
#pragma pop

/* ===== 0x8001FAB0 ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
MBTextMsg *DrawStringTextSub(StrList *arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4, s32 arg5, s32 arg6) {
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
    if (arg4 < 0) {
        arg4 = gLineSpacing;
    }
    e = &arg0->msgs[arg1];
    sx = DrawStringScale * e->scale;
    sy = e->shScale;
    w = FontHeightF(arg5);
    w *= sx;
    arg4 += (s32)w;
    count = FixMLineText(gTextFormatBuf, gTextWorkBuf, toks);
    for (i = 0; i < count; i++) {
        MBTextMsg *r = DrawTextSub(sx, sy, arg2, arg3, arg5, arg6, toks[i]);
        if (ret == 0) {
            ret = r;
        }
        arg3 += arg4;
    }
    gDrawTextY = arg3;
    return ret;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== 0x8001FBCC ===== */
f32 RestoreDrawStringScale(void) {
    DrawStringScale = OldStringScale;
    return DrawStringScale;
}

f32 SetDrawStringScale(f32 arg0) {
    OldStringScale = DrawStringScale;
    DrawStringScale = arg0;
    return OldStringScale;
}

/* ===== 0x8001FBF0 ===== */
void SetScrollLevelMsgList(s32 arg0, char *arg1) {
    char buf[0x20];

    sprintf(buf, "SCROLLS%s", arg1);
    scroll_level_msg = FindStringMessageSub(&gScrollMsgList[arg0], buf);
}

/* ===== 0x8001FC4C ===== */
#pragma push
#pragma exceptions on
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

#pragma optimize_for_size on
s32 FindStringMessageListSub_8001FC4C(s32 idx, char *name) {
    return NameTable_Find(idx, name);
}
#pragma pop

/* ===== 0x8001FCE4 ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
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
#pragma optimize_for_size reset
#pragma pop

/* ===== 0x8001FD64 ===== */
#pragma push
static inline char *getData(StrList *e, s32 idx, s32 arg2, s32 *arg3) {
    MsgEnt *s = &e->msgs[idx];
    s32 off;
    if (arg2 >= s->count) {
        return 0;
    }
    off = e->textOff[s->first + arg2];
    if (arg3 != NULL && s->font >= 0) {
        *arg3 = e->fontDesc[s->font].color;
    }
    return (char *)e->textData + off;
}

f32 GetScrollScale(s32 arg0, s32 arg1) {
    StrList *e = &gStringMsgList;
    if (arg0 >= 0) {
        e = &gScrollMsgList[arg0];
    }
    return ((f32 *)e->msgs)[arg1 * 5 + 3];
}

char *GetStringListText(s32 arg0, s32 arg1, s32 arg2, s32 *arg3) {
    BTextPoolView *base = (BTextPoolView *)font_info;
    ListEnt *r;
    s32 idx;

    r = &base->stringList.lists[arg0];
    if (arg1 >= r->count) {
        idx = -1;
    } else {
        idx = base->stringList.listOff[r->first + arg1];
    }
    if (idx < 0) {
        return 0;
    }
    return getData(&base->stringList, idx, arg2, arg3);
}

s32 GetStringListMsg(s32 arg0, s32 arg1) {
    StrList *e = &gStringMsgList;
    ListEnt *r = &e->lists[arg0];
    if (arg1 >= r->count) {
        return -1;
    }
    return e->listOff[r->first + arg1];
}

char *GetScrollText(s32 arg0, s32 arg1, s32 arg2, s32 *arg3) {
    StrList *e = &gStringMsgList;

    if (arg0 >= 0) {
        e = &gScrollMsgList[arg0];
    }
    return getData(e, arg1, arg2, arg3);
}

char *GetStringText(s32 arg0, s32 arg1, s32 *arg2) {
    BTextPoolView *base = (BTextPoolView *)font_info;
    return getData(&base->stringList, arg0, arg1, arg2);
}

char *GetStringTextSub(StrList *e, s32 idx, s32 arg2, s32 *arg3) {
    MsgEnt *s = &e->msgs[idx];
    s32 off;
    if (arg2 >= s->count) {
        return 0;
    }
    off = e->textOff[s->first + arg2];
    if (arg3 != NULL && s->font >= 0) {
        *arg3 = e->fontDesc[s->font].color;
    }
    return (char *)e->textData + off;
}
#pragma pop

/* ===== 0x8001FFF4 ===== */
#pragma push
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

#pragma opt_lifetimes on
#pragma optimize_for_size on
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
#define p list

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

    swapped = MBSetupWad(p, AllocFile("text", name));
    p->fontDesc = MBGetFromWad(p, TAG("FONT"), &p->nFont);
    p->textData = MBGetFromWad(p, TAG("TEXT"), &textSize);
    p->textOff = MBGetFromWad(p, TAG("TOFF"), &textOffsetCount);
    p->msgs = MBGetFromWad(p, TAG("STRS"), &p->nMsg);
    p->listOff = MBGetFromWad(p, TAG("LOFF"), &listOffsetCount);
    p->lists = MBGetFromWad(p, TAG("LIST"), &p->nList);
    p->nameData = MBGetFromWad(p, TAG("DEFS"), &definitionSize);
    p->nameOff = MBGetFromWad(p, TAG("SDEF"), &p->nName);
    p->ldef = MBGetFromWad(p, TAG("LDEF"), &p->nLdef);

    if (swapped != 0) {
        textOffsetCount = ((s32)p->msgs - (s32)p->textOff) / 4;
        listOffsetCount = ((s32)p->lists - (s32)p->listOff) / 4;

        for (i = 0; i < p->nFont; i++) {
            FontDesc *desc = &p->fontDesc[i];

            desc->color = swap32(desc->color);
        }
        for (i = 0; i < textOffsetCount; i++) {
            p->textOff[i] = swap32(p->textOff[i]);
        }
        for (i = 0; i < p->nMsg; i++) {
            MsgEnt *entry = &p->msgs[i];
            entry->count = swap32(entry->count);
            entry->first = swap32(entry->first);
            entry->font = swap32(entry->font);
            entry->scale = swapf(entry->scale);
            entry->shScale = swapf(entry->shScale);
        }
        for (i = 0; i < listOffsetCount; i++) {
            p->listOff[i] = swap32(p->listOff[i]);
        }
        for (i = 0; i < p->nList; i++) {
            ListEnt *entry = &p->lists[i];
            entry->count = swap32(entry->count);
            entry->first = swap32(entry->first);
        }
        for (i = 0; i < p->nName; i++) {
            p->nameOff[i] = swap32(p->nameOff[i]);
        }
        for (i = 0; i < p->nLdef; i++) {
            ((u32 *)p->ldef)[i] = swap32(((u32 *)p->ldef)[i]);
        }
    }

    for (i = 0; i < p->nFont; i++) {
        p->fontDesc[i].color = 0;
        for (font = 0; font < 13; font++) {
            if (strcmp((char *)&p->fontDesc[i], gFontDefs8x8[font]) == 0) {
                p->fontDesc[i].color = font;
                break;
            }
        }
    }

#undef p
}
#pragma pop

/* ===== 0x80020764 ===== */
#pragma push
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
#pragma pop

/* ===== 0x8002081C ===== */
#pragma push
#pragma optimization_level 1
s32 FontHeight(s32 font, f32 arg0) {
    f32 val = MBFontHeight(font);
    val *= arg0;
    return val;
}
#pragma pop

/* ===== 0x80020874 ===== */
#pragma push
#pragma optimize_for_size on
s32 DrawNormalText(f32 farg0, char *arg0, u8 arg1) {
    s32 ret;
    s32 old;
    s32 id = arg1;

    old = MBSetFont(id);
    MBSetFontScaleSpace(farg0, 0.0f);
    ret = MBFontStringWidth(arg0);
    if (old != id) {
        MBSetFont(old);
    }
    return ret;
}
#pragma pop

/* ===== 0x800208E4 ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
s32 DrawTextMLines(f32 scale, s32 arg0, s32 arg1, s32 arg2, s32 arg3, char *arg4) {
    char *toks[16];
    s32 step;
    s32 count;
    s32 i;
    f32 w;
    s32 unused[1];

    w = FontHeightF(arg2);
    w *= scale;
    step = w;
    count = FixMLineText(arg4, gTextFormatBuf, toks);
    for (i = 0; i < count; i++) {
        DrawTextSub(scale, 1.0f, arg0, arg1, arg2, arg3, toks[i]);
        arg1 += step;
    }
    return count * step;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== 0x800209BC ===== */
MBTextMsg *DrawTextKeepScale(f32 scale, s32 arg0, s32 arg1, s32 arg2, s32 arg3, char *arg4) {
    return DrawTextSub(scale, 1.0f, arg0, arg1, arg2, arg3, arg4);
}

/* ===== 0x800209E0 ===== */
#pragma push
#pragma exceptions on
void DrawText(s32 arg0, s32 arg1, s32 arg2, s32 arg3, const char *fmt, ...) {
    va_list args;
    s32 x;
    va_start(args, fmt);
    vsprintf(gTextFormatBuf, fmt, args);
    x = arg0;
    DrawTextSub(1.0f, 1.0f, x, arg1, arg2, arg3, gTextFormatBuf);
}
#pragma pop

/* ===== 0x80020AAC ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
MBTextMsg *DrawTextSub(f32 scale, f32 farg1, s32 x, s32 y, s32 flags, s32 arg3, char *str) {
    f32 var_f31;
    MBTextMsg *result;
    s32 old;
    u8 font;

    font = flags;
    old = 0;
    if (y > 0 && (y & 0x1000)) {
        y &= ~0x1000;
        y -= line_height(flags, scale) / 2;
    }
    if (farg1 > 0.0) {
        var_f31 = farg1 * scale;
    } else if (farg1 < 0.0) {
        var_f31 = -farg1;
    } else {
        var_f31 = 1.0f;
    }
    MBSetFont(font);
    if (flags & 0x200) {
        old = MBSetFontFlags(0);
        MBSetFontFlags(old | 0x100);
    }
    if (flags & 0x100) {
        MBSetFontColor(shadow_color);
        MBSetFontScaleSpace(1.18 * scale, 1.18 * scale);
        MBSetFontScale(var_f31, scale);
        MBDrawText(x - 2, y - 2, str);
    }
    MBSetFontColor(arg3);
    MBSetFontScaleSpace(scale, scale);
    MBSetFontScale(var_f31, scale);
    result = MBDrawText(x, y, str);
    if (flags & 0x200) {
        MBSetFontFlags(old);
    }
    if (1.0 != var_f31) {
        MBSetFontScale(1.0f, 1.0f);
    }
    return result;
}
#pragma pop

/* ===== 0x80020C3C ===== */
s32 TextMLines(char *arg0) {
    s32 count = 0;

    while (1) {
        arg0 = findNewline(arg0);
        if (arg0 == NULL || count >= 15) {
            break;
        }
        arg0++;
        count++;
    }
    return count + 1;
}

/* ===== 0x80020C8C ===== */
#pragma push
#pragma optimize_for_size on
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
#pragma optimize_for_size reset
#pragma pop

/* ===== 0x80020D3C ===== */
void FontSetShadowColor(s32 arg0) {
    shadow_color = arg0;
}

/* ===== 0x80020D44 ===== */
void FontInitSpecial(s32 arg0, s32 arg1) {
    LoadFonts(0xD, arg0, arg1);
}

/* ===== 0x80020D70 ===== */
#pragma push
#pragma exceptions on
void FontInitDefault(void) {
    char **p = gFontDefs8x8;
    LoadFonts(0, (s32)*p, gFontDefs[0]);
}
#pragma pop

/* ===== 0x80020DA8 ===== */
#pragma push
#pragma exceptions on
static inline void loadTables(void) {
    s32 i;

    for (i = 0; i < 2; i++) {
        StringInitSub(gScrollModes[i], &gScrollMsgList[i]);
    }
}

#pragma optimize_for_size on
void FontInit(void) {
    u32 j;

    StringInitSub(0, &gStringMsgList);
    loadTables();
    for (j = 1; j < 13; j++) {
        LoadFonts(j, (s32)gFontDefs8x8[j], gFontDefs[j]);
    }
    gFontsInited = 1;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== 0x80020E5C ===== */
#pragma push
#pragma exceptions on
void FontEndFrame(void) {
    MBInitFonts();
    shadow_color = 0;
}
#pragma pop

/* ===== 0x80020E84 ===== */
#pragma push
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

#pragma exceptions on
#pragma optimize_for_size on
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
    MBNewFont(h, arg2, count, size);
    font_info[idx] = h;
}
#pragma optimize_for_size reset
#pragma pop

/* .bss pool: defined after its uses; MWCC then lays it out in reverse definition order. */
char gTextFormatBuf[0x404];
StrList gStringMsgList;
StrList gScrollMsgList[2];
char gTextWorkBuf[0x800];
void* font_info[14];
