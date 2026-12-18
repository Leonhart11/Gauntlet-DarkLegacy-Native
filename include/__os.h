#ifndef ___OS_H_
#define ___OS_H_

/* Dolphin OS: library-private symbols shared between the OS sources and other SDK libraries. */

#include <dolphin/os.h>

#ifdef __cplusplus
extern "C" {
#endif

/* OS.c */
extern OSTime __OSStartTime;
extern BOOL __OSInIPL;
void __OSPSInit(void);
u32 __OSGetDIConfig(void);
void OSDefaultExceptionHandler(__OSException exception, OSContext* context);

/* OSAudioSystem.c */
void __OSInitAudioSystem(void);
void __OSStopAudioSystem(void);

/* OSCache.c */
void DMAErrorHandler(OSError error, OSContext* context, ...);
void __OSCacheInit(void);

/* OSContext.c: __OSContextInit is in <dolphin/os/OSContext.h> */

/* OSError.c */
extern OSErrorHandler __OSErrorTable[OS_ERROR_MAX];
void __OSUnhandledException(__OSException exception, OSContext* context, u32 dsisr, u32 dar);

/* OSInterrupt.c */
extern volatile OSTime __OSLastInterruptTime;
extern volatile __OSInterrupt __OSLastInterrupt;
extern volatile u32 __OSLastInterruptSrr0;
void __OSInterruptInit(void);
void __OSDispatchInterrupt(__OSException exception, OSContext* context);

/* OSLink.c */
void __OSModuleInit(void);

/* OSMemory.c */
void __OSInitMemoryProtection(void);

/* OSReboot.c */
void __OSReboot(u32 resetCode, u32 bootDol);

/* OSReset.c */
void __OSDoHotReset(int resetCode);

/* OSResetSW.c */
void __OSResetSWInterruptHandler(__OSInterrupt exception, OSContext* context);

/* OSSync.c */
void __OSInitSystemCall(void);

/* OSThread.c */
void __OSThreadInit(void);

/* OSTime.c */
OSTime __OSGetSystemTime(void);

/* __start.c: __init_hardware and __flush_cache are declared there with __declspec(section ".init");
 * a plain declaration seen first would put their definitions in .text. */

#ifdef __cplusplus
}
#endif

#endif /* ___OS_H_ */
