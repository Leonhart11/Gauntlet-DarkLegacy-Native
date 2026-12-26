/* PC version of the Nintendo SDK: OS (heap, time, threads, locks, interrupts, reset) and the data cache calls. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include "types.h"
#include <dolphin/os.h>
#include "../host/host.h"
#include "../host/lowmem.h"

/* ---- heap ----
 * The game asks how much its heap holds (OSCheckHeap) and takes nearly all of it for its own allocator
 * (InitMemHandler in ml_mem.c). The GameCube had 24 MB; after the program, the frame buffers and the SDK's
 * own buffers about 20 MB were left, and the PC
 * adds 28 MB for the longer lists more enemies need and the models of players 5 to 8. */
#define PC_HEAP_FREE 0x03000000

OSHeapHandle OSCreateHeap(void* start, void* end) { return 0; }
void OSDestroyHeap(OSHeapHandle heap) {}
OSHeapHandle OSSetCurrentHeap(OSHeapHandle heap) {
    OSHeapHandle old = __OSCurrHeap;
    __OSCurrHeap = heap;
    return old;
}
s32 OSCheckHeap(OSHeapHandle heap) { return PC_HEAP_FREE; }

void* OSAllocFromHeap(OSHeapHandle heap, u32 size) {
    /* 32-byte aligned as on the GameCube, zeroed so nothing depends on leftover data */
    void* p = low_alloc(size);
    if (!p) host_log("OSAllocFromHeap: out of memory (%u bytes)\n", size);
    return p;
}
void OSFreeToHeap(OSHeapHandle heap, void* ptr) { low_free(ptr); }

/* ---- data cache: nothing to do on a PC ---- */
void DCFlushRange(void* addr, u32 nBytes) {}
void DCInvalidateRange(void* addr, u32 nBytes) {}
void DCStoreRange(void* addr, u32 nBytes) {}

/* ---- time: the GameCube's timebase runs at a quarter of the 162 MHz bus clock ---- */
#define TIMEBASE_HZ 40500000LL
OSTime OSGetTime(void) {
    static LARGE_INTEGER freq;
    LARGE_INTEGER t;
    if (host_test_clock()) { /* 34 ms a frame, and a little for each look, so that waiting for a time ends */
        static OSTime looks;
        return ((OSTime)host_frame_number() * 34000 + ++looks * 50) * TIMEBASE_HZ / 1000000;
    }
    if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t);
    /* split to keep the multiplication in range */
    return (OSTime)((t.QuadPart / freq.QuadPart) * TIMEBASE_HZ + (t.QuadPart % freq.QuadPart) * TIMEBASE_HZ / freq.QuadPart);
}

/* ---- interrupts: one lock that code which turned interrupts off holds against the audio and card threads ---- */
static CRITICAL_SECTION s_intr;
static volatile LONG s_intr_ready;
static void intr_init(void) {
    if (InterlockedCompareExchange(&s_intr_ready, 1, 0) == 0) {
        InitializeCriticalSection(&s_intr);
        s_intr_ready = 2;
    }
    while (s_intr_ready != 2) Sleep(0);
}
BOOL OSDisableInterrupts(void) {
    intr_init();
    EnterCriticalSection(&s_intr);
    return TRUE;
}
BOOL OSRestoreInterrupts(BOOL level) {
    LeaveCriticalSection(&s_intr);
    return TRUE;
}

/* ---- mutexes and condition variables: Win32 ones, kept in the first word of the SDK's structures ---- */
void OSInitMutex(OSMutex* mutex) {
    CRITICAL_SECTION* cs = (CRITICAL_SECTION*)low_alloc(sizeof *cs);
    InitializeCriticalSection(cs);
    memset(mutex, 0, sizeof *mutex);
    mutex->queue.head = (OSThread*)cs;
}
void OSLockMutex(OSMutex* mutex) { EnterCriticalSection((CRITICAL_SECTION*)mutex->queue.head); }
void OSUnlockMutex(OSMutex* mutex) { LeaveCriticalSection((CRITICAL_SECTION*)mutex->queue.head); }

void OSInitCond(OSCond* cond) {
    CONDITION_VARIABLE* cv = (CONDITION_VARIABLE*)low_alloc(sizeof *cv);
    InitializeConditionVariable(cv);
    cond->queue.head = (OSThread*)cv;
    cond->queue.tail = NULL;
}
void OSWaitCond(OSCond* cond, OSMutex* mutex) {
    SleepConditionVariableCS((CONDITION_VARIABLE*)cond->queue.head, (CRITICAL_SECTION*)mutex->queue.head, INFINITE);
}
void OSSignalCond(OSCond* cond) { WakeAllConditionVariable((CONDITION_VARIABLE*)cond->queue.head); }

/* ---- threads: a Win32 thread per OSThread, created suspended like the GameCube's ---- */
typedef struct PcThread { void* (*func)(void*); void* param; HANDLE handle; } PcThread;
static DWORD WINAPI thread_entry(LPVOID p) {
    PcThread* t = (PcThread*)p;
    t->func(t->param);
    return 0;
}
BOOL OSCreateThread(OSThread* thread, void* (*func)(void*), void* param, void* stack, u32 stackSize,
                    OSPriority priority, u16 attr) {
    PcThread* t = (PcThread*)calloc(1, sizeof *t);
    t->func = func;
    t->param = param;
    t->handle = (HANDLE)low_thread(thread_entry, t, 1);
    *(PcThread**)thread = t;   /* in the (unused) register context at the start of OSThread */
    host_log("OSCreateThread: priority %d\n", (int)priority);
    return t->handle != NULL;
}
s32 OSResumeThread(OSThread* thread) {
    PcThread* t = *(PcThread**)thread;
    return t ? (s32)ResumeThread(t->handle) : 0;
}

/* ---- errors, reset, settings ---- */
void OSPanic(const char* file, int line, const char* msg, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, msg);
    vsnprintf(buf, sizeof buf, msg, ap);
    va_end(ap);
    host_fatal("OSPanic in %s line %d: %s", file, line, buf);
}

void OSResetSystem(BOOL reset, u32 resetCode, BOOL forceMenu) {
    /* the GameCube restarts the game or returns to its menu; the PC version closes */
    host_log("OSResetSystem(%d, 0x%X, %d): quitting\n", reset, resetCode, forceMenu);
    ExitProcess(0);
}

BOOL OSGetResetButtonState(void) { return FALSE; }

static u32 s_sound_mode = 1; /* stereo */
u32 OSGetSoundMode(void) { return s_sound_mode; }
void OSSetSoundMode(u32 mode) { s_sound_mode = mode; }
