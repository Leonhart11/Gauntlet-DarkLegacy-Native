/* game/ps2/ml_error.c: 0x800BC2EC-0x800BC8D8. From sabishii-bit's Gauntlet decomp (game/ps2/ml_error.c), names mapped to this project's symbols. */
/*
 * ml_error.c - Midway error/log subsystem (ML_ERROR.OBJ).
 *
 * The game-level error logging + fatal-error path: bulletproof_printf (formats
 * via vsprintf, echoes to stdout AND appends to a logfile via sce* file API),
 * ErrorPrintf (accumulates '--> ERROR:' lines), FatalErrorf (formats + prints the
 * '========== FATAL ERROR ===========' banner then halts via pbFatalErrorf), and
 * the on-screen error dump (MBSetFontColor/MBDrawText). Strings: 'MATH ERROR',
 * '>>> BREAKPOINT! <<<', ' VERSION %s'.
 *
 * Range 0x800BC2EC..0x800BC8D8 (8 fns). Owns .sbss globals 0x80344EF0..0x80344F04.
 * FatalError/bulletproof_printf/ErrorPrintf were named by prior sessions; sits
 * ABOVE the low-level pb error TU (PB_ERROR.OBJ @0x800C1174 which it calls into).
 * Names from Xbox shell3D PDB (ML_ERROR.OBJ). cflags_demo, C++ exceptions on.
 *
 * Status: NonMatching. All eight bodies are reconstructed; byte matching is
 * tracked function-by-function while section ownership is recovered.
 */

/* ---- from types.h ---- */
#ifndef TYPES_H
#define TYPES_H

typedef signed char s8;
typedef signed short s16;
typedef signed long s32;
typedef signed long long s64;
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long u32;
typedef unsigned long long u64;

typedef volatile u8 vu8;
typedef volatile u16 vu16;
typedef volatile u32 vu32;
typedef volatile u64 vu64;
typedef volatile s8 vs8;
typedef volatile s16 vs16;
typedef volatile s32 vs32;
typedef volatile s64 vs64;

typedef float f32;
typedef double f64;
typedef volatile f32 vf32;
typedef volatile f64 vf64;

typedef int BOOL;
typedef unsigned int uint;
typedef unsigned long size_t;

#define TRUE 1
#define FALSE 0

#ifndef NULL
#define NULL 0
#endif

#ifdef __MWERKS__
#define DECL_SECT(name) __declspec(section name)
#define WEAKFUNC __declspec(weak)
#define ASM asm
#else
#define DECL_SECT(name)
#define WEAKFUNC
#define ASM
#endif

#define SECTION_INIT DECL_SECT(".init")

#ifdef __MWERKS__
#define ATTRIBUTE_ALIGN(n) __attribute__((aligned(n)))
#else
#define ATTRIBUTE_ALIGN(n)
#endif

#endif

/* ---- end types.h ---- */
/* ---- from __va_arg.h ---- */
#ifndef __VA_ARG_H
#define __VA_ARG_H

/* types.h: already included above */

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

typedef struct MLErrorScreen {
    u8 pad00[0x24];
    s32 height;
} MLErrorScreen;

typedef struct MLErrorWinGlobals {
    u8 pad00[0x10];
    MLErrorScreen* screen;
} MLErrorWinGlobals;

extern char Version[];
extern s32 gErrorCode;

/* .data */
char error_log_path[0x100] = "";  /* log file path (empty: no log file) */

/* .bss */
char errorlist[0x240];       /* error line ring (64-byte lines) */
char empty_line[0x840];

/* .sdata */
s32 error_log_fd = -1;          /* log file descriptor */

/* .sbss (emitted in reverse definition order) */
s32 error_row;
s32 gDiag_F00;
s32 error_max_lines;
s32 error_sema;
s32 errors_inited;
u8 num_errors;
u8 next_error;
u8 first_error;
extern s32 dbgTextFlagA;
extern s32 dbgTextFlagB;
extern MLErrorWinGlobals* gWinGlobals;

int vsprintf(char* dst, const char* format, va_list args);
int sprintf(char* dst, const char* format, ...);
int printf(const char* format, ...);
u32 strlen(const char* text);
char* strcat(char* dst, const char* src);
int sceOpen(const char* path, int flags, ...);
int sceLseek(int fd, int offset, int whence);
int sceWrite(int fd, const void* data, int length);
int sceClose(int fd);
void WaitSema(s32 sema);
void SignalSema(s32 sema);
void ClearMemLocks(void);
void pbFatalErrorf();
void pbErrorDie(void);
u32 MBSetFontColor(u32 color);
void MBDrawText(s32 x, s32 y, char* text);

void ClearErrorsSub(void);
void PrintErrors(s32 print);

/* 0x800BC2EC */
void bulletproof_printf(const char* format, ...)
{
    char* base;
    va_list args;

    base = errorlist;
    if (error_sema != 0) {
        WaitSema(error_sema);
    }

    va_start(args, format);
    vsprintf(base + 0x280, format, args);
    base[0xA7F] = 0;
    printf(base + 0x280);

    if (error_log_path[0] != 0) {
        error_log_fd = sceOpen(error_log_path, 2);
    }
    if (error_log_fd >= 0) {
        sceLseek(error_log_fd, 0, 2);
        sceWrite(error_log_fd, base + 0x280, strlen(base + 0x280));
        sceClose(error_log_fd);
    }

    if (error_sema != 0) {
        SignalSema(error_sema);
    }
}

/* 0x800BC418 */
void InitErrors(s32 startLine, s32 count)
{
    MLErrorWinGlobals* globals;
    s32 i;

    globals = gWinGlobals;
    if (errors_inited == 0) {
        errors_inited = 1;
        for (i = 0; i < 64; i++) {
            empty_line[i] = ' ';
        }
        empty_line[63] = 0;
        gDiag_F00 = 0;
        ClearErrorsSub();
        error_max_lines = 8;
        ClearMemLocks();
    }

    if (startLine >= 0) {
        error_row = error_max_lines + startLine;
    } else {
        error_row = globals->screen->height / 8 - 2;
    }
    if (count > 0) {
        error_max_lines = count;
    }
}

/* 0x800BC4E4 */
void ClearErrors(void)
{
    s32 i;

    gDiag_F00 = 0;
    for (i = 0; i < 8; i++) {
        errorlist[i * 64] = 0;
    }
    first_error = 0;
    next_error = 0;
    num_errors = 0;
    error_max_lines = 8;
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
void FatalError(char* text, s32 errorCode)
{
    gErrorCode = errorCode;
    pbFatalErrorf(text, errorCode);
    pbErrorDie();
}

/* GUESS: an unreferenced static helper. MWCC drops the function but still
 * emits its string literal, which heads this file's .rodata pool (the base
 * FatalErrorf addresses its strings from). Body not recovered. */
static void MathError(void)
{
    FatalError("MATH ERROR", 0);
}

/* 0x800BC590 */
void FatalErrorf(const char* format, ...)
{
    va_list args;
    char version[32];
    char* error;
    u8 index;
    s32 limit;
    s32 next;

    index = next_error;
    limit = error_max_lines;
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
    va_start(args, format);
    vsprintf(error, format, args);
    error[63] = 0;
    PrintErrors(1);
    sprintf(version, " VERSION %s", Version);
    strcat(error, version);
    pbFatalErrorf(error);
    bulletproof_printf("\n========== FATAL ERROR ===========\n");
    bulletproof_printf(error);
    bulletproof_printf("\n==================================\n");
    pbErrorDie();
}

/* 0x800BC6E0 */
void ErrorPrintf(const char* format, ...)
{
    char* error;
    u8 index;
    s32 limit;
    s32 next;
    va_list args;

    index = next_error;
    limit = error_max_lines;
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
    va_start(args, format);
    vsprintf(error, format, args);
    error[63] = 0;
    bulletproof_printf("\n--> ERROR: ");
    bulletproof_printf(error);
    bulletproof_printf("\n");
    gDiag_F00 = 1;
}

/* 0x800BC7FC */
void PrintErrors(s32 print)
{
    s32 i;
    s32 index;
    s32 row;

    row = error_row - (num_errors - 1);
    dbgTextFlagA = 1;
    dbgTextFlagB = 1;
    MBSetFontColor(0x00FF0000);
    if (print != 0) {
        bulletproof_printf("\n========== ERRORS ========== \n");
    }

    index = first_error;
    for (i = 0; i < num_errors; i++) {
        if (print != 0) {
            bulletproof_printf("%s\n", errorlist + index * 64);
        }
        MBDrawText(2, row << 3, errorlist + index * 64);
        index++;
        if (index >= error_max_lines) {
            index = 0;
        }
        row++;
    }
    dbgTextFlagA = 0;
    dbgTextFlagB = 0;
}

/* GUESS: an unreferenced static helper whose literal ends this file's .rodata
 * (MWCC drops the function, keeps the literal). Body not recovered. */
static void Breakpoint(void)
{
    bulletproof_printf("\n>>> BREAKPOINT! <<<\n\n");
}
