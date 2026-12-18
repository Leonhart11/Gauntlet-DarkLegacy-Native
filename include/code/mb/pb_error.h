#ifndef CODE_MB_PB_ERROR_H
#define CODE_MB_PB_ERROR_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern const char sPbErrorLineTag[];
/* dispenv is a PS2 sceGsDBuff view local to pb_error.c. */
extern s32 LFtest1;
extern s32 LFtest2;
extern u32 bp_error_rgb;
extern u32 pb_global_error;
extern volatile s32 pb_error_die_mode;

void fb_all_clear(void);
/* bulletproof_printf(const char *str, s32 errorCode) is not declared here:
 * ml_error.c calls it with two arguments and with one, unprototyped. */
void pbErrorDie(void);
void pbResetError(void);
void pbInitError(void);

#ifdef __cplusplus
}
#endif

#endif
