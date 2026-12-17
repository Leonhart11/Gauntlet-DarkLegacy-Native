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

/* Names: PS2 ml_text.c statics text_y, text_color, screen_dirty and globals
 * DoDebug, DoPrint, XYPrintfUseMBFonts, XYPrintBlackBG, XYPrintPriority (PS2
 * mdebug). The functions follow the PS2 list (text_clear, text_set_color,
 * xyechof, xyechofc, xyechofc1, [xyechofdc, not on GC], xyprintf, xyprintfc,
 * text_init; reversed here) and the Xbox signatures. The uses agree: DoPrint (Xbox GAMEDEFS.OBJ has UpdateDoPrint) gates all output, and
 * XYPrintPriority sets text flag 8, which MBRenderText draws in a second
 * pass on top of all other text. */
s32 DoPrint = 1;
s32 screen_dirty;
s32 XYPrintPriority;
s32 XYPrintBlackBG;
s32 XYPrintfUseMBFonts;
s32 DoDebug;
s32 text_y;
s32 text_color;


/* Reset the overlay state. */
void text_init(void)
{
    text_color = DEBUG_TEXT_DEFAULT_COLOR;
    screen_dirty = 0;
    text_y = 0;
}

/* Formatted debug text at (cell x, cell line) while DoDebug; line==-1 auto-advances. */
void xyprintfc(s32 color, s32 x, s32 line, const char* fmt, ...)
{
    char buf[70];
    MBTextMsg* h;
    u32 old;
    va_list ap;

    if (!DoPrint) {
        return;
    }
    if (DoDebug) {
        if (line == -1) {
            line = text_y;
            text_y = line + 1;
        } else {
            text_y = line + 1;
        }
        va_start(ap, fmt);
        vsprintf(buf, fmt, ap);
        va_end(ap);
        old = MBSetFontColor(color);
        h = MBDrawSysText(x << 3, line << 3, buf);
        MBSetFontColor(old);
        if (h && XYPrintBlackBG) {
            h->flags |= 0x40000;
        }
        if (h && XYPrintPriority) {
            h->flags |= 0x8;
        }
        screen_dirty = 1;
    } else if (screen_dirty) {
        screen_dirty = 0;
    }
}

/* Formatted debug text in the current colour at cell coordinates. */
void xyprintf(s32 x, s32 line, const char* fmt, ...)
{
    char buf[70];
    MBTextMsg* h;
    u32 old;
    va_list ap;

    if (!DoPrint) {
        return;
    }
    if (DoDebug) {
        if (line == -1) {
            line = text_y;
            text_y = line + 1;
        } else {
            text_y = line + 1;
        }
        va_start(ap, fmt);
        vsprintf(buf, fmt, ap);
        va_end(ap);
        old = MBSetFontColor(text_color);
        h = MBDrawSysText(x << 3, line << 3, buf);
        MBSetFontColor(old);
        if (h && XYPrintBlackBG) {
            h->flags |= 0x40000;
        }
        if (h && XYPrintPriority) {
            h->flags |= 0x8;
        }
        screen_dirty = 1;
    } else if (screen_dirty) {
        screen_dirty = 0;
    }
}

/* Formatted debug text at pixel coordinates. */
void xyechofc1(s32 color, s32 x, s32 line, const char* fmt, ...)
{
    char buf[70];
    MBTextMsg* h;
    u32 old;
    va_list ap;

    if (!DoPrint) {
        return;
    }
    if (line == -1) {
        line = text_y;
        text_y = line + 1;
    } else {
        text_y = line + 1;
    }
    va_start(ap, fmt);
    vsprintf(buf, fmt, ap);
    va_end(ap);
    old = MBSetFontColor(color);
    h = MBDrawSysText(x, line, buf);
    MBSetFontColor(old);
    if (h && XYPrintBlackBG) {
        h->flags |= 0x40000;
    }
    if (h && XYPrintPriority) {
        h->flags |= 0x8;
    }
}

void xyechofc(s32 color, s32 x, s32 line, const char* fmt, ...)
{
    char buf[70];
    MBTextMsg* h;
    u32 old;
    va_list ap;

    if (!DoPrint) {
        return;
    }
    if (line == -1) {
        line = text_y;
        text_y = line + 1;
    } else {
        text_y = line + 1;
    }
    va_start(ap, fmt);
    vsprintf(buf, fmt, ap);
    va_end(ap);
    old = MBSetFontColor(color);
    h = MBDrawSysText(x << 3, line << 3, buf);
    MBSetFontColor(old);
    if (h && XYPrintBlackBG) {
        h->flags |= 0x40000;
    }
    if (h && XYPrintPriority) {
        h->flags |= 0x8;
    }
}

void xyechof(s32 x, s32 line, const char* fmt, ...)
{
    char buf[70];
    MBTextMsg* h;
    u32 old;
    va_list ap;

    if (!DoPrint) {
        return;
    }
    if (line == -1) {
        line = text_y;
        text_y = line + 1;
    } else {
        text_y = line + 1;
    }
    va_start(ap, fmt);
    vsprintf(buf, fmt, ap);
    va_end(ap);
    old = MBSetFontColor(text_color);
    h = MBDrawSysText(x << 3, line << 3, buf);
    MBSetFontColor(old);
    if (h && XYPrintBlackBG) {
        h->flags |= 0x40000;
    }
    if (h && XYPrintPriority) {
        h->flags |= 0x8;
    }
}

/* Set the overlay colour (-1 resets to DEBUG_TEXT_DEFAULT_COLOR); returns the previous colour. */
s32 text_set_color(s32 color)
{
    s32 old = text_color;
    if (color == -1) {
        color = DEBUG_TEXT_DEFAULT_COLOR;
    }
    text_color = color;
    return old;
}

/* Clear the drawn flag. */
void text_clear(void)
{
    screen_dirty = 0;
}
