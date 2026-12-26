#include "code/mb/ml_text.h"
#include "code/mb/ml_error.h"
#include "code/fakeps2/fakelib.h"
#include "code/mb/ml_mem.h"
#include "code/game/version.h"
#include "code/mb/mb_font.h"
#include "code/mb/pb_error.h"
#include "code/mb/vsprintf.h"
#include "game/pbwindow.h"
#include "game/libc.h"
#ifdef PLATFORM_PC
void pc_fatal_error(const char *text); /* port/host/host.c: into the log */
#endif
void bulletproof_printf(); /* called with two arguments and with one; see pb_error.h */
/*
 * code/mb/ml_error.c: Xbox ML_ERROR.OBJ, .text 0x800BC2EC-0x800BC8D8 (8
 * functions). Midway error/log subsystem: LogfilePrintf (vsprintf,
 * printf, and append to the log file strLogfile through the sce* file
 * API; PS2 ml_error.c and Xbox ML_ERROR LogfilePrintf: the PS2 FatalErrorf,
 * setChrome, saveMount etc. call it where the GC code calls this one), Errorf (adds a line to the error ring and prints it after
 * "--> ERROR: "), FatalErrorf (adds the line, prints all errors, appends
 * " VERSION %s", calls bulletproof_printf (the PS2 pb_error.c screen printer,
 * as PS2 FatalErrorf and FatalErrorC do), prints a FATAL ERROR banner and stops
 * in pbErrorDie; both in pb_error.c), and
 * the on-screen error list (PrintErrors: MBSetFontColor/MBDrawText).
 * InitErrors, ClearErrors, ClearErrorsSub, PrintErrors, FatalErrorf,
 * FatalErrorC (const char *, uint) and Errorf are PS2/Xbox ML_ERROR names, in
 * the PS2 list's order (reversed here; LogErrorf, after Errorf, is not on GC).
 * Data: PS2 ml_error.c globals strLogfile, fdLog, logSema, max_scrolling_errors
 * (InitErrors' max_scroll_err), ErrorLine (its errline), DoPrintErrors (set when
 * an error is added).
 */

#include "__va_arg.h"


/* .data */
char strLogfile[0x100] = "";  /* log file path (empty: no log file) */

/* .bss */
#ifdef PLATFORM_PC
/* one block: LogfilePrintf writes its text through errorlist + 0x280, inside
 * empty_line, and a linker may put separate variables anywhere */
static struct {
    char errorlist[0x240];
    char empty_line[0x840];
} error_block;
#define errorlist error_block.errorlist
#define empty_line error_block.empty_line
#else
char errorlist[0x240];       /* error line ring (64-byte lines) */
char empty_line[0x840];
#endif

/* .sdata */
s32 fdLog = -1;          /* log file descriptor, -1 if none */

/* .sbss 0x80344EF0..0x80344F08 (emitted in reverse definition order) */
s32 ErrorLine;
s32 DoPrintErrors;
s32 max_scrolling_errors;
s32 logSema;
s32 errors_inited;
u8 num_errors;
u8 next_error;
u8 first_error;



/* 0x800BC2EC */
void LogfilePrintf(const char* format, ...)
{
    char* base;
    va_list args;

    base = errorlist;
    if (logSema != 0) {
        WaitSema(logSema);
    }

    va_start(args, format);
    vsprintf(base + 0x280, format, args);
    base[0xA7F] = 0;
    printf(base + 0x280);

    if (strLogfile[0] != 0) {
        fdLog = sceOpen(strLogfile, 2);
    }
    if (fdLog >= 0) {
        sceLseek(fdLog, 0, 2);
        sceWrite(fdLog, base + 0x280, strlen(base + 0x280));
        sceClose(fdLog);
    }

    if (logSema != 0) {
        SignalSema(logSema);
    }
}

/* 0x800BC418 */
void InitErrors(s32 errline, s32 max_scroll_err)
{
    PBGLOBAL* globals;
    s32 i;

    globals = pbg;
    if (errors_inited == 0) {
        errors_inited = 1;
        for (i = 0; i < 64; i++) {
            empty_line[i] = ' ';
        }
        empty_line[63] = 0;
        DoPrintErrors = 0;
        ClearErrorsSub();
        max_scrolling_errors = 8;
        ResetAllocTot();
    }

    if (errline >= 0) {
        ErrorLine = max_scrolling_errors + errline;
    } else {
        ErrorLine = globals->frame_p->height / 8 - 2;
    }
    if (max_scroll_err > 0) {
        max_scrolling_errors = max_scroll_err;
    }
}

/* 0x800BC4E4 */
void ClearErrors(void)
{
    s32 i;

    DoPrintErrors = 0;
    for (i = 0; i < 8; i++) {
        errorlist[i * 64] = 0;
    }
    first_error = 0;
    next_error = 0;
    num_errors = 0;
    max_scrolling_errors = 8;
}

/* 0x800BC52C */
void ClearErrorsSub(void)
{
    s32 i;

    for (i = 0; i < 8; i++) {
        errorlist[i * 64] = 0;
    }
    first_error = 0;
    next_error = 0;
    num_errors = 0;
}

/* 0x800BC568 */
void FatalErrorC(const char* str, s32 color)
{
    bp_error_rgb = color;
#ifdef PLATFORM_PC
    pc_fatal_error(str);
#endif
    bulletproof_printf(str, color);
    pbErrorDie();
}

/* Xbox ML_ERROR.OBJ __matherror (PDB: double(void *ptr, char *name, double arg1,
 * double arg2, int type, double ret), 0x14 bytes, no locals). Unreferenced on GC:
 * MWCC drops the function but still emits its string literal, which heads this
 * file's .rodata (without it main.dol fails). The DOL keeps no code for it, so
 * the body is a stand-in that emits that literal, not a recovered body. */
static double __matherror(void* ptr, char* name, double arg1, double arg2, s32 type, double ret)
{
    FatalErrorC("MATH ERROR", 0);
    return ret;
}

/* 0x800BC590 */
void FatalErrorf(const char* fmt, ...)
{
    va_list args;
    char version[32];
    char* error;
    u8 index;
    s32 limit;
    s32 next;

    index = next_error;
    limit = max_scrolling_errors;
    next = index + 1;
    next_error = next;
    if ((u8)next >= limit) {
        next_error = 0;
    }
    if (num_errors < limit) {
        num_errors++;
    } else {
        first_error = next_error;
    }

    error = errorlist + index * 64;
    va_start(args, fmt);
    vsprintf(error, fmt, args);
    error[63] = 0;
    PrintErrors(1);
    sprintf(version, " VERSION %s", Version);
    strcat(error, version);
#ifdef PLATFORM_PC
    pc_fatal_error(error);
#endif
    bulletproof_printf(error);
    LogfilePrintf("\n========== FATAL ERROR ===========\n");
    LogfilePrintf(error);
    LogfilePrintf("\n==================================\n");
    pbErrorDie();
}

/* 0x800BC6E0 */
void Errorf(const char* fmt, ...)
{
    char* error;
    u8 index;
    s32 limit;
    s32 next;
    va_list args;

    index = next_error;
    limit = max_scrolling_errors;
    next = index + 1;
    next_error = next;
    if ((u8)next >= limit) {
        next_error = 0;
    }
    if (num_errors < limit) {
        num_errors++;
    } else {
        first_error = next_error;
    }

    error = errorlist + index * 64;
    va_start(args, fmt);
    vsprintf(error, fmt, args);
    error[63] = 0;
    LogfilePrintf("\n--> ERROR: ");
    LogfilePrintf(error);
    LogfilePrintf("\n");
    DoPrintErrors = 1;
}

/* 0x800BC7FC */
void PrintErrors(s32 fatal)
{
    s32 i;
    s32 index;
    s32 row;

    row = ErrorLine - (num_errors - 1);
    XYPrintBlackBG = 1;
    XYPrintPriority = 1;
    MBSetFontColor(0x00FF0000);
    if (fatal != 0) {
        LogfilePrintf("\n========== ERRORS ========== \n");
    }

    index = first_error;
    for (i = 0; i < num_errors; i++) {
        if (fatal != 0) {
            LogfilePrintf("%s\n", errorlist + index * 64);
        }
        MBDrawText(2, row << 3, errorlist + index * 64);
        index++;
        if (index >= max_scrolling_errors) {
            index = 0;
        }
        row++;
    }
    XYPrintBlackBG = 0;
    XYPrintPriority = 0;
}

/* Xbox ML_ERROR.OBJ breakpoint (PDB: void(), 0x23 bytes, no locals),
 * unreferenced on GC: its literal ends this file's .rodata (MWCC drops the
 * function, keeps the literal; without it main.dol fails). The DOL keeps no
 * code for it, so the body is a stand-in that emits that literal. */
static void breakpoint(void)
{
    LogfilePrintf("\n>>> BREAKPOINT! <<<\n\n");
}
