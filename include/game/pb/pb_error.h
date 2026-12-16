#ifndef GAME_PB_PB_ERROR_H
#define GAME_PB_PB_ERROR_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern const char sPbErrorLineTag[];
/* pb_error_dbuff is a PS2 sceGsDBuff view local to pb_error.c. */
extern s32 fb_clear_flush;
extern s32 fb_clear_sync;
extern u32 gErrorCode;
extern u32 pb_global_error;
extern volatile s32 pb_error_die_mode;

void fb_all_clear(void);
/* pbFatalErrorf(const char *str, s32 errorCode) is not declared here:
 * ml_error.c calls it with two arguments and with one, unprototyped. */
void pbErrorDie(void);
void pbResetError(void);
void pbInitError(void);

#ifdef __cplusplus
}
#endif

#endif
