#ifndef GAME_PS2_ML_ERROR_H
#define GAME_PS2_ML_ERROR_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Error log and on-screen error ring. */
extern char error_log_path[0x100]; /* log file path (empty: no log file) */
extern char errorlist[0x240];      /* error line ring (64-byte lines) */
extern char empty_line[0x840];
extern s32 error_log_fd;           /* log file descriptor, -1 if none */
extern s32 error_row;
extern s32 gDiag_F00;
extern s32 error_max_lines;
extern s32 error_sema;
extern s32 errors_inited;
extern u8 num_errors;
extern u8 next_error;
extern u8 first_error;

void bulletproof_printf(const char* format, ...);
void InitErrors(s32 startLine, s32 count);
void ClearErrors(void);
void ClearErrorsSub(void);
void FatalError(const char* text, s32 errorCode);
void FatalErrorf(const char* format, ...);
void ErrorPrintf(const char* format, ...);
void PrintErrors(s32 print);

#ifdef __cplusplus
}
#endif

#endif
