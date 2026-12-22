#ifndef _DOLPHIN_OS_H_
#define _DOLPHIN_OS_H_

/* Dolphin OS: public interface (dolphin/os.h and its os/ sub-headers, laid out as the SDK's).
 * Declarations follow the definitions in src/dolphin/os. Library-private symbols are in <__os.h>. */

#include <dolphin/types.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef s64 OSTime;
typedef u32 OSTick;

/* release build: SDK asserts compile out */
#define ASSERTLINE(line, cond) ((void) 0)
#define ASSERTMSGLINE(line, cond, msg) ((void) 0)
#define ASSERTMSG1LINE(line, cond, msg, arg1) ((void) 0)
#define ASSERTMSG2LINE(line, cond, msg, arg1, arg2) ((void) 0)
#define OSSetErrorHandler_UNUSED_

#define OS_BASE_CACHED 0x80000000
#define OS_BASE_UNCACHED 0xC0000000
#define OSRoundUp32B(x) (((u32) (x) + 31) & ~31)
#define OSRoundDown32B(x) ((u32) (x) & ~31)
#define OSPhysicalToCached(paddr) ((void*) ((u32) (paddr) + OS_BASE_CACHED))
#define OSPhysicalToUncached(paddr) ((void*) ((u32) (paddr) + OS_BASE_UNCACHED))
#define OSCachedToPhysical(caddr) ((u32) (caddr) - OS_BASE_CACHED)
#define OSUncachedToPhysical(ucaddr) ((u32) (ucaddr) - OS_BASE_UNCACHED)

/* low-memory clock words (set by the IPL) */
extern u32 __OSBusClock AT_ADDRESS(0x800000F8);
extern u32 __OSCoreClock AT_ADDRESS(0x800000FC);
#define OS_BUS_CLOCK __OSBusClock
#define OS_CORE_CLOCK __OSCoreClock
#define OS_TIMER_CLOCK (OS_BUS_CLOCK / 4)

#define OSTicksToCycles(ticks) (((ticks) * ((OS_CORE_CLOCK * 2) / OS_TIMER_CLOCK)) / 2)
#define OSTicksToSeconds(ticks) ((ticks) / OS_TIMER_CLOCK)
#define OSTicksToMilliseconds(ticks) ((ticks) / (OS_TIMER_CLOCK / 1000))
#define OSTicksToMicroseconds(ticks) (((ticks) * 8) / (OS_TIMER_CLOCK / 125000))
#define OSTicksToNanoseconds(ticks) (((ticks) * 8000) / (OS_TIMER_CLOCK / 125000))
#define OSSecondsToTicks(sec) ((sec) * (OS_TIMER_CLOCK))
#define OSMillisecondsToTicks(msec) ((msec) * (OS_TIMER_CLOCK / 1000))
#define OSMicrosecondsToTicks(usec) (((OS_TIMER_CLOCK / 125000) * (usec)) / 8)
#define OSNanosecondsToTicks(nsec) (((nsec) * (OS_TIMER_CLOCK / 125000)) / 8000)

#define OS_CONSOLE_MASK 0xF0000000
#define OS_CONSOLE_RETAIL 0x00000000
#define OS_CONSOLE_DEVELOPMENT 0x10000000
#define OS_CONSOLE_TDEV 0x20000000

/* OS.c */
void OSInit(void);
u32 OSGetConsoleType(void);

/* OSArena.c */
void* OSGetArenaHi(void);
void* OSGetArenaLo(void);
void OSSetArenaHi(void* newHi);
void OSSetArenaLo(void* newLo);

/* OSMemory.c */
u32 OSGetPhysicalMemSize(void);
u32 OSGetConsoleSimulatedMemSize(void);

/* OSTime.c */
OSTime OSGetTime(void);
OSTick OSGetTick(void);

/* OSError.c */
void OSReport(const char* msg, ...);
void OSPanic(const char* file, int line, const char* msg, ...);
#define OSHalt(msg) OSPanic(__FILE__, __LINE__, msg)

#ifdef __cplusplus
}
#endif

#include <dolphin/os/OSAlarm.h>
#include <dolphin/os/OSAlloc.h>
#include <dolphin/os/OSCache.h>
#include <dolphin/os/OSContext.h>
#include <dolphin/os/OSError.h>
#include <dolphin/os/OSException.h>
#include <dolphin/os/OSFont.h>
#include <dolphin/os/OSInterrupt.h>
#include <dolphin/os/OSReset.h>
#include <dolphin/os/OSResetSW.h>
#include <dolphin/os/OSRtc.h>
#include <dolphin/os/OSThread.h>

#endif
