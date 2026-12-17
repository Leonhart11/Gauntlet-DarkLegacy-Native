#ifndef GAME_PS2_ML_ERROR_H
#define GAME_PS2_ML_ERROR_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Error log and on-screen error ring. */
extern char strLogfile[0x100]; /* log file path (empty: no log file) */
extern char errorlist[0x240];      /* error line ring (64-byte lines) */
extern char empty_line[0x840];
extern s32 fdLog;           /* log file descriptor, -1 if none */
extern s32 ErrorLine;
extern s32 DoPrintErrors;
extern s32 max_scrolling_errors;
extern s32 logSema;
extern s32 errors_inited;
extern u8 num_errors;
extern u8 next_error;
extern u8 first_error;

void bulletproof_printf(const char* format, ...);
void InitErrors(s32 startLine, s32 count);
void ClearErrors(void);
void ClearErrorsSub(void);
void FatalErrorC(const char* text, s32 errorCode);
void FatalErrorf(const char* format, ...);
void Errorf(const char* format, ...);
void PrintErrors(s32 print);

#ifdef __cplusplus
}
#endif

#endif
