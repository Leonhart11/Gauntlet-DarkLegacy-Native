/* game/ps2/ml_text.c: 0x800BFC80-0x800C031C (Xbox ML_TEXT.OBJ): formatted debug text.
 * buf[70] in the printf functions: the GC code matches with any size from 69 to
 * 72 (64-68, 73 and 80 tested: all differ); 70 is the sibling project's Xbox
 * reading (GUESS: research/ has no Xbox locals to check it). */
#include "types.h"
#include "game/ps2/ml_text.h"
#include "game/mb_font.h"
#include "game/mb/mb_font.h"
#include "game/crt/vsprintf.h"
/* ---- va_list support (same block as Runtime.PPCEABI.H/__va_arg.c; there is no
 * shared __va_arg.h in include/) ---- */
#ifndef __VA_ARG_H
#define __VA_ARG_H

typedef struct __va_list_struct {
    char gpr;
    char fpr;
    char reserved[2];
    char* input_arg_area;
    char* reg_save_area;
} _va_list_struct;

typedef _va_list_struct __va_list[1];

#ifdef __cplusplus
extern "C" void* __va_arg(_va_list_struct*, u8);
#else
void* __va_arg(_va_list_struct*, u8);
#endif

#ifndef __MWERKS__
#define __builtin_va_info(...)
#define _var_arg_typeof(...)
#endif

// from defined-string in mwcceppc.exe:
// __builtin_va_info: initialize the __va_list_struct
// _var_arg_typeof: convert type to integer for __va_arg
#define __va_start(list, fmt) __builtin_va_info(&list)
#define __va_arg(list, type) (*((type*)__va_arg(list, _var_arg_typeof(type))))
#define va_start __va_start
#define va_arg __va_arg
#define va_end __va_end
#define va_list __va_list
#define __va_end(list) ((void)0)

#define __va_copy(a, b) (*(a) = *(b))

#endif /* __VA_ARG_H */

/* ---- end __va_arg.h ---- */

enum { DEBUG_TEXT_DEFAULT_COLOR = 0x00FF0000 };

/* Xbox ML_TEXT.OBJ data has text_y, text_color and screen_dirty; the other
 * five names in the comments below are not in research/xbox_symbols (GUESS,
 * from the sibling project; a PS2/Xbox symbol list with them would settle it). */
s32 gDbgTextOn = 1;       /* DoPrint */
s32 dbgTextActive;       /* screen_dirty */
s32 dbgTextFlagB;        /* XYPrintPriority */
s32 dbgTextFlagA;        /* XYPrintBlackBG */
s32 gFontsInited;        /* XYPrintfUseMBFonts */
s32 dbgTextEnable;       /* DoDebug */
s32 dbgTextLine;         /* text_y */
s32 dbgTextColor;        /* text_color */


/* Reset the overlay state. */
void dbgTextInit(void)
{
    dbgTextColor = DEBUG_TEXT_DEFAULT_COLOR;
    dbgTextActive = 0;
    dbgTextLine = 0;
}

/* Formatted debug text at (cell x, cell line) while dbgTextEnable; line==-1 auto-advances. */
void dbgTextPrintfCell(s32 color, s32 x, s32 line, const char* fmt, ...)
{
    char buf[70];
    MBTextMsg* h;
    u32 old;
    va_list ap;

    if (!gDbgTextOn) {
        return;
    }
    if (dbgTextEnable) {
        if (line == -1) {
            line = dbgTextLine;
            dbgTextLine = line + 1;
        } else {
            dbgTextLine = line + 1;
        }
        va_start(ap, fmt);
        vsprintf(buf, fmt, ap);
        va_end(ap);
        old = MBSetFontColor(color);
        h = MBDrawSysText(x << 3, line << 3, buf);
        MBSetFontColor(old);
        if (h && dbgTextFlagA) {
            h->flags |= 0x40000;
        }
        if (h && dbgTextFlagB) {
            h->flags |= 0x8;
        }
        dbgTextActive = 1;
    } else if (dbgTextActive) {
        dbgTextActive = 0;
    }
}

/* Formatted debug text in the current colour at cell coordinates. */
void dbgTextPrintfCol(s32 x, s32 line, const char* fmt, ...)
{
    char buf[70];
    MBTextMsg* h;
    u32 old;
    va_list ap;

    if (!gDbgTextOn) {
        return;
    }
    if (dbgTextEnable) {
        if (line == -1) {
            line = dbgTextLine;
            dbgTextLine = line + 1;
        } else {
            dbgTextLine = line + 1;
        }
        va_start(ap, fmt);
        vsprintf(buf, fmt, ap);
        va_end(ap);
        old = MBSetFontColor(dbgTextColor);
        h = MBDrawSysText(x << 3, line << 3, buf);
        MBSetFontColor(old);
        if (h && dbgTextFlagA) {
            h->flags |= 0x40000;
        }
        if (h && dbgTextFlagB) {
            h->flags |= 0x8;
        }
        dbgTextActive = 1;
    } else if (dbgTextActive) {
        dbgTextActive = 0;
    }
}

/* Formatted debug text at pixel coordinates. */
void dbgTextPrintfPx(s32 color, s32 x, s32 line, const char* fmt, ...)
{
    char buf[70];
    MBTextMsg* h;
    u32 old;
    va_list ap;

    if (!gDbgTextOn) {
        return;
    }
    if (line == -1) {
        line = dbgTextLine;
        dbgTextLine = line + 1;
    } else {
        dbgTextLine = line + 1;
    }
    va_start(ap, fmt);
    vsprintf(buf, fmt, ap);
    va_end(ap);
    old = MBSetFontColor(color);
    h = MBDrawSysText(x, line, buf);
    MBSetFontColor(old);
    if (h && dbgTextFlagA) {
        h->flags |= 0x40000;
    }
    if (h && dbgTextFlagB) {
        h->flags |= 0x8;
    }
}

void xyechofc(s32 color, s32 x, s32 line, const char* fmt, ...)
{
    char buf[70];
    MBTextMsg* h;
    u32 old;
    va_list ap;

    if (!gDbgTextOn) {
        return;
    }
    if (line == -1) {
        line = dbgTextLine;
        dbgTextLine = line + 1;
    } else {
        dbgTextLine = line + 1;
    }
    va_start(ap, fmt);
    vsprintf(buf, fmt, ap);
    va_end(ap);
    old = MBSetFontColor(color);
    h = MBDrawSysText(x << 3, line << 3, buf);
    MBSetFontColor(old);
    if (h && dbgTextFlagA) {
        h->flags |= 0x40000;
    }
    if (h && dbgTextFlagB) {
        h->flags |= 0x8;
    }
}

void xyechof(s32 x, s32 line, const char* fmt, ...)
{
    char buf[70];
    MBTextMsg* h;
    u32 old;
    va_list ap;

    if (!gDbgTextOn) {
        return;
    }
    if (line == -1) {
        line = dbgTextLine;
        dbgTextLine = line + 1;
    } else {
        dbgTextLine = line + 1;
    }
    va_start(ap, fmt);
    vsprintf(buf, fmt, ap);
    va_end(ap);
    old = MBSetFontColor(dbgTextColor);
    h = MBDrawSysText(x << 3, line << 3, buf);
    MBSetFontColor(old);
    if (h && dbgTextFlagA) {
        h->flags |= 0x40000;
    }
    if (h && dbgTextFlagB) {
        h->flags |= 0x8;
    }
}

/* Set the overlay colour (-1 resets to DEBUG_TEXT_DEFAULT_COLOR); returns the previous colour. */
s32 text_set_color(s32 color)
{
    s32 old = dbgTextColor;
    if (color == -1) {
        color = DEBUG_TEXT_DEFAULT_COLOR;
    }
    dbgTextColor = color;
    return old;
}

/* Clear the drawn flag. */
void text_clear(void)
{
    dbgTextActive = 0;
}
