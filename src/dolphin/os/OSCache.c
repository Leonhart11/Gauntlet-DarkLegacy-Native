/* dolphin/os/OSCache.c: 0x80105ACC-0x80105F18. From sabishii-bit's Gauntlet decomp (dolphin/os/OSCache.c), names mapped to this project's symbols. */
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
/* ---- from dolphin/os/OSContext.h ---- */
#ifndef DOLPHIN_OS_OSCONTEXT_H
#define DOLPHIN_OS_OSCONTEXT_H

/* ---- from dolphin/types.h ---- */
#ifndef DOLPHIN_TYPES_H
#define DOLPHIN_TYPES_H

/* types.h: already included above */

#endif

/* ---- end dolphin/types.h ---- */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct OSContext {
    /* 0x000 */ u32 gpr[32];
    /* 0x080 */ u32 cr;
    /* 0x084 */ u32 lr;
    /* 0x088 */ u32 ctr;
    /* 0x08C */ u32 xer;
    /* 0x090 */ f64 fpr[32];
    /* 0x190 */ u32 fpscr_pad;
    /* 0x194 */ u32 fpscr;
    /* 0x198 */ u32 srr0;
    /* 0x19C */ u32 srr1;
    /* 0x1A0 */ u16 mode;
    /* 0x1A2 */ u16 state;
    /* 0x1A4 */ u32 gqr[8];
    /* 0x1C4 */ u32 psf_pad;
    /* 0x1C8 */ f64 psf[32];
} OSContext;

#define OS_CONTEXT_STATE_FPSAVED 0x1
#define OS_CONTEXT_STATE_EXC 0x2

OSContext* OSGetCurrentContext(void);
u32 OSSaveContext(OSContext* context);
void OSLoadContext(OSContext* context);
void OSSetCurrentContext(OSContext* context);
void OSClearContext(OSContext* context);
void OSInitContext(OSContext* context, u32 pc, u32 newsp);
void OSDumpContext(OSContext* context);
u32 OSGetStackPointer(void);
void __OSContextInit(void);

#ifdef __cplusplus
}
#endif

#endif /* DOLPHIN_OS_OSCONTEXT_H */

/* ---- end dolphin/os/OSContext.h ---- */

typedef void (*OSErrorHandler)(int exception, ...);

u32 PPCMfmsr(void);
void PPCMtmsr(u32 msr);
u32 PPCMfhid0(void);
u32 PPCMfhid2(void);
void PPCMthid2(u32 hid2);
u32 PPCMfl2cr(void);
void PPCMtl2cr(u32 l2cr);
void PPCHalt(void);
void OSReport(const char* msg, ...);
void DBPrintf(char*, ...);
OSErrorHandler OSSetErrorHandler(u16 error, OSErrorHandler handler);

#define HID2 920

#define __sync() asm { sync }

/* clang-format off */
ASM void DCEnable(void) {
#ifdef __MWERKS__
    nofralloc

    sync
    mfspr r3, HID0
    ori r3, r3, 0x4000
    mtspr HID0, r3
    blr
#endif
}

ASM void DCInvalidateRange(register void* addr, register u32 nBytes) {
#ifdef __MWERKS__
    nofralloc

    cmplwi nBytes, 0
    blelr
    clrlwi. r5, addr, 27
    beq _aligned
    addi nBytes, nBytes, 0x20
_aligned:
    addi nBytes, nBytes, 0x1f
    srwi nBytes, nBytes, 5
    mtctr nBytes
_loop:
    dcbi r0, addr
    addi addr, addr, 0x20
    bdnz _loop
    blr
#endif
}

ASM void DCFlushRange(register void* addr, register u32 nBytes) {
#ifdef __MWERKS__
    nofralloc

    cmplwi nBytes, 0
    blelr
    clrlwi. r5, addr, 27
    beq _aligned
    addi nBytes, nBytes, 0x20
_aligned:
    addi nBytes, nBytes, 0x1f
    srwi nBytes, nBytes, 5
    mtctr nBytes
_loop:
    dcbf r0, addr
    addi addr, addr, 0x20
    bdnz _loop
    sc
    blr
#endif
}

ASM void DCStoreRange(register void* addr, register u32 nBytes) {
#ifdef __MWERKS__
    nofralloc

    cmplwi nBytes, 0
    blelr
    clrlwi. r5, addr, 27
    beq _aligned
    addi nBytes, nBytes, 0x20
_aligned:
    addi nBytes, nBytes, 0x1f
    srwi nBytes, nBytes, 5
    mtctr nBytes
_loop:
    dcbst r0, addr
    addi addr, addr, 0x20
    bdnz _loop
    sc
    blr
#endif
}

ASM void DCFlushRangeNoSync(register void* addr, register u32 nBytes) {
#ifdef __MWERKS__
    nofralloc

    cmplwi nBytes, 0
    blelr
    clrlwi. r5, addr, 27
    beq _aligned
    addi nBytes, nBytes, 0x20
_aligned:
    addi nBytes, nBytes, 0x1f
    srwi nBytes, nBytes, 5
    mtctr nBytes
_loop:
    dcbf r0, addr
    addi addr, addr, 0x20
    bdnz _loop
    blr
#endif
}

ASM void ICInvalidateRange(register void* addr, register u32 nBytes) {
#ifdef __MWERKS__
    nofralloc

    cmplwi nBytes, 0
    blelr
    clrlwi. r5, addr, 27
    beq _aligned
    addi nBytes, nBytes, 0x20
_aligned:
    addi nBytes, nBytes, 0x1f
    srwi nBytes, nBytes, 5
    mtctr nBytes
_loop:
    icbi r0, addr
    addi addr, addr, 0x20
    bdnz _loop
    sync
    isync
    blr
#endif
}

ASM void ICFlashInvalidate(void) {
#ifdef __MWERKS__
    nofralloc

    mfspr r3, HID0
    ori r3, r3, 0x800
    mtspr HID0, r3
    blr
#endif
}

ASM void ICEnable(void) {
#ifdef __MWERKS__
    nofralloc

    isync
    mfspr r3, HID0
    ori r3, r3, 0x8000
    mtspr HID0, r3
    blr
#endif
}

ASM void LCDisable(void) {
#ifdef __MWERKS__
    nofralloc

    lis r3, 0xe000
    li r4, 0x200
    mtctr r4
_loop:
    dcbi r0, r3
    addi r3, r3, 32
    bdnz _loop
    mfspr r4, HID2
    rlwinm r4, r4, 0, 4, 2
    mtspr HID2, r4
    blr
#endif
}
/* clang-format on */

static void L2Disable(void) {
    __sync();
    PPCMtl2cr(PPCMfl2cr() & ~0x80000000);
    __sync();
}

void L2GlobalInvalidate(void) {
    L2Disable();
    PPCMtl2cr(PPCMfl2cr() | 0x00200000);
    while (PPCMfl2cr() & 0x00000001u)
        ;
    PPCMtl2cr(PPCMfl2cr() & ~0x00200000);
    while (PPCMfl2cr() & 0x00000001u) {
        DBPrintf(">>> L2 INVALIDATE : SHOULD NEVER HAPPEN\n");
    }
}

void DMAErrorHandler(int error, OSContext* context, ...) {
    u32 hid2 = PPCMfhid2();

    OSReport("Machine check received\n");
    OSReport("HID2 = 0x%x   SRR1 = 0x%x\n", hid2, context->srr1);
    if (!(hid2 & 0x00F00000) || !(context->srr1 & 0x00200000)) {
        OSReport("Machine check was not DMA/locked cache related\n");
        OSDumpContext(context);
        PPCHalt();
    }

    OSReport("DMAErrorHandler(): An error occurred while processing DMA.\n");
    OSReport("The following errors have been detected and cleared :\n");

    if (hid2 & 0x00800000) {
        OSReport("\t- Requested a locked cache tag that was already in the cache\n");
    }

    if (hid2 & 0x00400000) {
        OSReport("\t- DMA attempted to access normal cache\n");
    }

    if (hid2 & 0x00200000) {
        OSReport("\t- DMA missed in data cache\n");
    }

    if (hid2 & 0x00100000) {
        OSReport("\t- DMA queue overflowed\n");
    }

    PPCMthid2(hid2);
}

static void L2Init(void) {
    u32 oldMSR;
    oldMSR = PPCMfmsr();
    __sync();
    PPCMtmsr(0x30);
    __sync();
    L2Disable();
    L2GlobalInvalidate();
    PPCMtmsr(oldMSR);
}

static void L2Enable(void) {
    PPCMtl2cr((PPCMfl2cr() | 0x80000000) & ~0x00200000);
}

void __OSCacheInit(void) {
    if (!(PPCMfhid0() & 0x8000)) {
        ICEnable();
        DBPrintf("L1 i-caches initialized\n");
    }
    if (!(PPCMfhid0() & 0x4000)) {
        DCEnable();
        DBPrintf("L1 d-caches initialized\n");
    }

    if (!(PPCMfl2cr() & 0x80000000)) {
        L2Init();
        L2Enable();
        DBPrintf("L2 cache initialized\n");
    }

    OSSetErrorHandler(1, DMAErrorHandler);
    DBPrintf("Locked cache machine check handler installed\n");
}
