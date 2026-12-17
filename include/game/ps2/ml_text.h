#ifndef GAME_PS2_ML_TEXT_H
#define GAME_PS2_ML_TEXT_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Debug-text state. Xbox names in comments: text_y, text_color and screen_dirty
 * are Xbox ML_TEXT.OBJ statics; the other five are Xbox globals (see ml_text.c). */
extern s32 gDbgTextOn;    /* DoPrint */
extern s32 dbgTextActive; /* screen_dirty */
extern s32 dbgTextFlagB;  /* XYPrintPriority */
extern s32 dbgTextFlagA;  /* XYPrintBlackBG */
extern s32 gFontsInited;  /* XYPrintfUseMBFonts */
extern s32 dbgTextEnable; /* DoDebug */
extern s32 dbgTextLine;   /* text_y */
extern s32 dbgTextColor;  /* text_color */

/* ML_TEXT entry points. The color setter returns the previous color. */
void dbgTextInit(void);
void dbgTextPrintfCell(s32 color, s32 x, s32 line, const char* fmt, ...);
void dbgTextPrintfCol(s32 x, s32 line, const char* fmt, ...);
void dbgTextPrintfPx(s32 color, s32 x, s32 line, const char* fmt, ...);
void xyechofc(s32 color, s32 x, s32 line, const char* fmt, ...);
void xyechof(s32 x, s32 line, const char* fmt, ...);
s32 text_set_color(s32 color);
void text_clear(void);

#ifdef __cplusplus
}
#endif

#endif
