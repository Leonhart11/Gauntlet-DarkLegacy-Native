#ifndef GAME_PS2_ML_TEXT_H
#define GAME_PS2_ML_TEXT_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Debug-text state. Xbox names in comments: text_y, text_color and screen_dirty
 * are Xbox ML_TEXT.OBJ statics; the other five are Xbox globals (see ml_text.c). */
extern s32 DoPrint;
extern s32 screen_dirty;
extern s32 XYPrintPriority;
extern s32 XYPrintBlackBG;
extern s32 XYPrintfUseMBFonts;
extern s32 DoDebug;
extern s32 text_y;
extern s32 text_color;

/* ML_TEXT entry points. The color setter returns the previous color. */
void text_init(void);
void xyprintfc(s32 color, s32 x, s32 line, const char* fmt, ...);
void xyprintf(s32 x, s32 line, const char* fmt, ...);
void xyechofc1(s32 color, s32 x, s32 line, const char* fmt, ...);
void xyechofc(s32 color, s32 x, s32 line, const char* fmt, ...);
void xyechof(s32 x, s32 line, const char* fmt, ...);
s32 text_set_color(s32 color);
void text_clear(void);

#ifdef __cplusplus
}
#endif

#endif
