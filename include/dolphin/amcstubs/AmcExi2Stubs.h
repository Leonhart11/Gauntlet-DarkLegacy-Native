#ifndef _DOLPHIN_AMCSTUBS_AMCEXI2STUBS_H_
#define _DOLPHIN_AMCSTUBS_AMCEXI2STUBS_H_

#include <dolphin/types.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int AmcExiError;
typedef void (*AmcEXICallback)(int chan, void* context);

void EXI2_Init(volatile unsigned char** inputPendingPtrRef, AmcEXICallback monitorCallback);
void EXI2_EnableInterrupts(void);
int EXI2_Poll(void);
AmcExiError EXI2_ReadN(void* bytes, unsigned long length);
AmcExiError EXI2_WriteN(const void* bytes, unsigned long length);
void EXI2_Reserve(void);
void EXI2_Unreserve(void);
BOOL AMC_IsStub(void);

#ifdef __cplusplus
}
#endif

#endif
