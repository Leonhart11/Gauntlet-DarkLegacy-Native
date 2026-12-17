/* game/ps2/ml_text.c: 0x800BFC80-0x800C031C (Xbox ML_TEXT.OBJ): formatted debug text.
 * buf[70] in the printf functions: the GC code matches with any size from 69 to
 * 72 (64-68, 73 and 80 tested: all differ); 70 is the Xbox PDB local
 * (char[70] at bp-72, as the sibling project read it with its PDB locals tool). */
#include "types.h"
#include "game/ps2/ml_text.h"
#include "game/mb/mb_font.h"
#include "game/crt/vsprintf.h"
#include "__va_arg.h"

enum { DEBUG_TEXT_DEFAULT_COLOR = 0x00FF0000 };

/* Xbox ML_TEXT.OBJ statics are text_y, text_color and screen_dirty; the
 * other five names in the comments below are Xbox globals the sibling project
 * gives from the PDB/PS2 symbols (not in research/xbox_symbols). The uses
 * agree: DoPrint (Xbox GAMEDEFS.OBJ has UpdateDoPrint) gates all output, and
 * XYPrintPriority sets text flag 8, which MBRenderText draws in a second
 * pass on top of all other text. */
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
