#ifndef CODE_MB_PB_DIAG_H
#define CODE_MB_PB_DIAG_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern u32 pb_global_diag[2];

void pbDiagMenu(void);
void pbResetDiag(void);

#ifdef __cplusplus
}
#endif

#endif
