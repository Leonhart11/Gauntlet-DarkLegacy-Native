#ifndef GAME_UI_BTEXT_H
#define GAME_UI_BTEXT_H

#include "types.h"
#include "game/mb/mb_font.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- message resources: text/*.rom WADs (FONT TEXT TOFF STRS LOFF LIST DEFS SDEF LDEF) ---- */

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

typedef struct StrList {  /* 0x44 - one loaded text/*.rom message WAD */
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

/* Text drawing, fonts and the SCROLLS message lists (BTEXT.OBJ). */
extern void *font_info[14];
extern char gTextWorkBuf[0x800];
extern char gTextFormatBuf[0x404];
extern StrList gScrollMsgList[2];
extern StrList gStringMsgList;
extern char *gFontDefs8x8[13];
extern s32 gFontDefs[13];
extern s32 gLanguageId;
extern s32 scroll_level_msg;
extern s32 shadow_color;
extern s32 gDrawTextY;
extern s32 gLineSpacing;
extern f32 DrawStringScale;
extern f32 OldStringScale;
extern s32 glow_tex;
extern u32 glow_color;
extern f32 glow_scale;
extern s32 glow_radius;
extern s32 glow_period;
extern s32 glow_font;

/* fonts */
void FontInit(void);
void FontInitDefault(void);
void FontInitSpecial(char *name, s32 arg1);
void FontEndFrame(void);
void FontSetShadowColor(s32 color);
void LoadFonts(s32 idx, s32 id, s32 arg2);
s32 FontHeight(s32 font, f32 scale);

/* plain text */
MBTextMsg *DrawText(s32 xpos, s32 y, s32 font, s32 color, const char *fmt, ...);
MBTextMsg *DrawTextSub(s32 x, s32 y, s32 flags, f32 scale, s32 color, f32 xscale, char *str);
MBTextMsg *DrawTextKeepScale(s32 x, s32 y, s32 font, s32 color, f32 scale, char *str);
s32 DrawTextMLines(f32 scale, s32 x, s32 y, s32 font, s32 color, char *str);
s32 DrawNormalText(char *str, s32 font, f32 scale);
void DrawGlowText(f32 scale, s32 x, s32 y, char *str);
s32 DrawGlowTextMLines(f32 scale, s32 x, s32 y, char *str);
s32 TextMLines(char *str);
s32 TextHeightMLines(s32 font, char *str, f32 scale);
s32 FixMLineText(char *src, char *buf, char **lines);

/* message lists */
void StringInitSub(char *mode, StrList *p);
void SetScrollLevelMsgList(s32 list, char *name);
f32 SetDrawStringScale(f32 scale);
f32 RestoreDrawStringScale(void);
s32 FindStringMessageSub(StrList *t, char *name);
s32 FindScrollMessage(s32 idx, char *name);
char *GetStringText(s32 msg, s32 line, s32 *font);
char *GetStringTextSub(StrList *e, s32 idx, s32 line, s32 *font);
char *GetStringListText(s32 list, s32 item, s32 line, s32 *font);
s32 GetStringListMsg(s32 list, s32 item);
s32 StringTextNum(s32 msg);
s32 StringTextWidth(s32 msg, s32 line, f32 scale);
s32 StringTextWidthSub(f32 scale, StrList *p, s32 idx, s32 line);
s32 StringTextHeight(s32 msg, s32 line, s32 spacing, f32 scale);
s32 StringTextHeightSub(f32 scale, StrList *t, s32 idx, s32 line, s32 spacing);
MBTextMsg *DrawStringText(s32 x, s32 y, s32 font, s32 color, s32 msg, s32 line, ...);
MBTextMsg *DrawStringTextSub(StrList *list, s32 msg, s32 x, s32 y, s32 spacing, s32 font, s32 color);
s32 DrawStringTextMulti(s32 x, s32 y, s32 spacing, s32 size, s32 color, s32 id);
s32 DrawStringTextMLines(s32 x, s32 y, s32 spacing, s32 size, s32 color, s32 id, ...);
char *GetScrollText(s32 list, s32 msg, s32 line, s32 *font);
f32 GetScrollScale(s32 list, s32 msg, s32 line);
s32 ScrollTextListNum(s32 scroll, s32 list, s32 item, s32 unused);
s32 ScrollTextNum(s32 list, s32 msg);
s32 ScrollTextListMax(s32 scroll, s32 list);
s32 ScrollTextWidth(f32 scale, s32 list, s32 msg, s32 line);
s32 ScrollTextHeight(f32 scale, s32 list, s32 msg, s32 line, s32 spacing);
MBTextMsg *DrawScrollText(s32 scroll, s32 x, s32 y, s32 spacing, s32 font, s32 color, s32 msg, s32 line);
void DrawScrollListText(s32 scroll, s32 x, s32 y, s32 spacing, s32 font, s32 color, s32 list, s32 item, s32 line);

#ifdef __cplusplus
}
#endif

#endif
