#ifndef GAME_UI_BTEXT_H
#define GAME_UI_BTEXT_H

#include "types.h"
#include "game/mb/mb_font.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- message resources: text/*.rom WADs (FONT TEXT TOFF STRS LOFF LIST DEFS SDEF LDEF) ---- */

typedef struct STRINGMSG {   /* 0x14 - one message (Xbox STRINGMSG) */
    /* 0x00 */ s32 num;   /* number of sub-lines */
    /* 0x04 */ s32 first; /* first index into the text-offset table */
    /* 0x08 */ s32 font;  /* font-descriptor index, -1 = inherit */
    /* 0x0C */ f32 scale;
    /* 0x10 */ f32 sscale;
} STRINGMSG;

typedef struct STRINGLIST {  /* 0x08 - one nested message list (Xbox STRINGLIST) */
    /* 0x00 */ s32 num;
    /* 0x04 */ s32 first;
} STRINGLIST;

typedef struct STRINGFONT { /* 0x14 - one font descriptor (Xbox STRINGFONT) */
    /* 0x00 */ char desc[0x10]; /* font name */
    /* 0x10 */ u32 fontid;
} STRINGFONT;

typedef struct STRINGINFO {  /* 0x44 - one loaded text/*.rom message WAD (Xbox STRINGINFO) */
    /* 0x00 */ u8 Wad[0xC];   /* archive handle */
    /* 0x0C */ STRINGFONT* Fonts;
    /* 0x10 */ u8* Text;
    /* 0x14 */ s32* TextOff;
    /* 0x18 */ STRINGMSG* Messages;
    /* 0x1C */ s32* ListOff;
    /* 0x20 */ STRINGLIST* Lists;
    /* 0x24 */ u8* Defs;
    /* 0x28 */ s32* MsgDefOff;
    /* 0x2C */ u8* ListDefOff;
    /* 0x30 */ s32 NFonts;
    /* 0x34 */ s32 NMessages;
    /* 0x38 */ s32 NLists;
    /* 0x3C */ s32 NMsgDefs;
    /* 0x40 */ s32 NListDefs;
} STRINGINFO;

/* Text drawing, fonts and the SCROLLS message lists (BTEXT.OBJ). */
extern void *font_info[14];
extern char gTextWorkBuf[0x800];
extern char gTextFormatBuf[0x404];
extern STRINGINFO ScrollText[2];
extern STRINGINFO GameText;
extern char *font_desc[13];
extern s32 font_space[13];
extern s32 language;
extern s32 scroll_level_msg;
extern s32 shadow_color;
extern s32 stringtext_y;
extern s32 stringtext_dy;
extern f32 DrawStringScale;
extern f32 OldStringScale;
extern s32 hilite_tex;
extern u32 hilite_color;
extern f32 hilite_scale;
extern s32 hilite_fade;
extern s32 hilite_fade_hold;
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
void StringInitSub(char *mode, STRINGINFO *p);
void SetScrollLevelMsgList(s32 list, char *name);
f32 SetDrawStringScale(f32 scale);
f32 RestoreDrawStringScale(void);
s32 FindStringMessageSub(STRINGINFO *t, char *name);
s32 FindScrollMessage(s32 idx, char *name);
char *GetStringText(s32 msg, s32 line, s32 *font);
char *GetStringTextSub(STRINGINFO *e, s32 idx, s32 line, s32 *font);
char *GetStringListText(s32 list, s32 item, s32 line, s32 *font);
s32 GetStringListMsg(s32 list, s32 item);
s32 StringTextNum(s32 msg);
s32 StringTextWidth(s32 msg, s32 line, f32 scale);
s32 StringTextWidthSub(f32 scale, STRINGINFO *p, s32 idx, s32 line);
s32 StringTextHeight(s32 msg, s32 line, s32 spacing, f32 scale);
s32 StringTextHeightSub(f32 scale, STRINGINFO *t, s32 idx, s32 line, s32 spacing);
MBTextMsg *DrawStringText(s32 x, s32 y, s32 font, s32 color, s32 msg, s32 line, ...);
MBTextMsg *DrawStringTextSub(STRINGINFO *list, s32 msg, s32 x, s32 y, s32 spacing, s32 font, s32 color);
s32 DrawStringTextMulti(s32 x, s32 y, s32 spacing, s32 size, s32 color, s32 id);
s32 DrawStringTextMLines(s32 x, s32 y, s32 spacing, s32 size, s32 color, s32 id, ...);
char *GetScrollText(s32 list, s32 msg, s32 line, s32 *font);
f32 GetScrollScale(s32 list, s32 msg, s32 line);
s32 ScrollTextListNum(s32 sidx, s32 list, s32 msg);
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
