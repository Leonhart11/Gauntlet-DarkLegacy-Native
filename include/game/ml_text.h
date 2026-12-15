#ifndef GAME_ML_TEXT_H
#define GAME_ML_TEXT_H

#include "types.h"

/* ML_TEXT entry points. Existing GC exports are retained until a coordinated
 * rename; in particular the color setter returns the previous signed color. */
void dbgTextInit(void);
void dbgTextPrintfCell(s32 color, s32 x, s32 line, const char* fmt, ...);
void dbgTextPrintfCol(s32 x, s32 line, const char* fmt, ...);
void dbgTextPrintfPx(s32 color, s32 x, s32 line, const char* fmt, ...);
void xyechofc(s32 color, s32 x, s32 line, const char* fmt, ...);
void xyechof(s32 x, s32 line, const char* fmt, ...);
s32 text_set_color(s32 color);
void text_clear(void);

#endif
