/* dolphin/si/SISamplingRate.c: 0x8010EAB4-0x8010EBBC. From sabishii-bit's Gauntlet decomp (dolphin/si/SISamplingRate.c), names mapped to this project's symbols. */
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
/* ---- from dolphin/si.h ---- */
#ifndef DOLPHIN_SI_H
#define DOLPHIN_SI_H

/* ---- from types.h ---- */
#ifndef DOLPHIN_TYPES_H
#define DOLPHIN_TYPES_H

/* types.h: already included above */

#endif

/* ---- end types.h ---- */
/* ---- from dolphin/os/OSContext.h ---- */
#ifndef DOLPHIN_OS_OSCONTEXT_H
#define DOLPHIN_OS_OSCONTEXT_H

/* dolphin/types.h: already included above */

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

#ifdef __cplusplus
extern "C" {
#endif

#define SI_MAX_CHAN 4

#define SI_CHAN0 0
#define SI_CHAN1 1
#define SI_CHAN2 2
#define SI_CHAN3 3

#define SI_CHAN0_BIT 0x80000000
#define SI_CHAN1_BIT 0x40000000
#define SI_CHAN2_BIT 0x20000000
#define SI_CHAN3_BIT 0x10000000

#define SI_ERROR_UNDER_RUN 0x0001
#define SI_ERROR_OVER_RUN 0x0002
#define SI_ERROR_COLLISION 0x0004
#define SI_ERROR_NO_RESPONSE 0x0008
#define SI_ERROR_WRST 0x0010
#define SI_ERROR_RDST 0x0020
#define SI_ERROR_UNKNOWN 0x0040
#define SI_ERROR_BUSY 0x0080

#define SI_TYPE_MASK 0x18000000u
#define SI_TYPE_N64 0x00000000u
#define SI_TYPE_DOLPHIN 0x08000000u
#define SI_TYPE_GC SI_TYPE_DOLPHIN

// GameCube specific
#define SI_GC_WIRELESS 0x80000000
#define SI_GC_NOMOTOR 0x20000000
#define SI_GC_STANDARD 0x01000000

// WaveBird specific
#define SI_WIRELESS_RECEIVED 0x40000000
#define SI_WIRELESS_IR 0x04000000
#define SI_WIRELESS_STATE 0x02000000
#define SI_WIRELESS_ORIGIN 0x00200000
#define SI_WIRELESS_FIX_ID 0x00100000
#define SI_WIRELESS_TYPE 0x000f0000
#define SI_WIRELESS_LITE_MASK 0x000c0000
#define SI_WIRELESS_LITE 0x00040000
#define SI_WIRELESS_CONT_MASK 0x00080000
#define SI_WIRELESS_CONT 0x00000000
#define SI_WIRELESS_ID 0x00c0ff00
#define SI_WIRELESS_TYPE_ID (SI_WIRELESS_TYPE | SI_WIRELESS_ID)

#define SI_N64_CONTROLLER (SI_TYPE_N64 | 0x05000000)
#define SI_N64_MIC (SI_TYPE_N64 | 0x00010000)
#define SI_N64_KEYBOARD (SI_TYPE_N64 | 0x00020000)
#define SI_N64_MOUSE (SI_TYPE_N64 | 0x02000000)
#define SI_GBA (SI_TYPE_N64 | 0x00040000)
#define SI_GC_CONTROLLER (SI_TYPE_GC | SI_GC_STANDARD)
#define SI_GC_RECEIVER (SI_TYPE_GC | SI_GC_WIRELESS)
#define SI_GC_WAVEBIRD \
    (SI_TYPE_GC | SI_GC_WIRELESS | SI_GC_STANDARD | SI_WIRELESS_STATE | SI_WIRELESS_FIX_ID)
#define SI_GC_KEYBOARD (SI_TYPE_GC | 0x00200000)
#define SI_GC_STEERING (SI_TYPE_GC | 0x00000000)

typedef void (*SICallback)(s32 chan, u32 sr, OSContext* context);
typedef void (*SITypeAndStatusCallback)(s32 chan, u32 type);
typedef void (*SIPollingHandler)(s16 interrupt, OSContext* context);

BOOL SIBusy(void);
BOOL SIIsChanBusy(s32 chan);
u32 SIGetStatus(s32 chan);
void SISetCommand(s32 chan, u32 command);
u32 SIGetCommand(s32 chan);
void SITransferCommands(void);
u32 SIEnablePolling(u32 poll);
u32 SIDisablePolling(u32 poll);
BOOL SIGetResponse(s32 chan, void* data);
BOOL SITransfer(s32 chan, void* output, u32 outputBytes, void* input, u32 inputBytes,
                SICallback callback, s64 delay);
u32 SIGetType(s32 chan);
u32 SIGetTypeAsync(s32 chan, SITypeAndStatusCallback callback);
u32 SISetXY(u32 x, u32 y);
void SISetSamplingRate(u32 msec);
void SIRefreshSamplingRate(void);
BOOL SIRegisterPollingHandler(SIPollingHandler handler);
BOOL SIUnregisterPollingHandler(SIPollingHandler handler);

#ifdef __cplusplus
}
#endif

#endif // DOLPHIN_SI_H

/* ---- end dolphin/si.h ---- */

int OSDisableInterrupts(void);
void OSRestoreInterrupts(int level);
void OSReport(const char* msg, ...);
u32 VIGetTvFormat(void);

volatile u16 __VIRegs[] : 0xCC002000;

#define VI_NTSC 0
#define VI_PAL 1
#define VI_MPAL 2
#define VI_EURGB60 5

static u32 SamplingRate = 0;

typedef struct XY {
    /* 0x0 */ u16 line;
    /* 0x2 */ u8 count;
} XY;

static XY XYNTSC[12] = {
    { 0x00F6, 0x02 }, { 0x000F, 0x12 }, { 0x001E, 0x09 }, { 0x002C, 0x06 },
    { 0x0034, 0x05 }, { 0x0041, 0x04 }, { 0x0057, 0x03 }, { 0x0057, 0x03 },
    { 0x0057, 0x03 }, { 0x0083, 0x02 }, { 0x0083, 0x02 }, { 0x0083, 0x02 },
};

static XY XYPAL[12] = {
    { 0x0128, 0x02 }, { 0x000F, 0x15 }, { 0x001D, 0x0B }, { 0x002D, 0x07 },
    { 0x0034, 0x06 }, { 0x003F, 0x05 }, { 0x004E, 0x04 }, { 0x0068, 0x03 },
    { 0x0068, 0x03 }, { 0x0068, 0x03 }, { 0x0068, 0x03 }, { 0x009C, 0x02 },
};

void SISetSamplingRate(u32 msec) {
    u32 tv;
    XY* xy;
    s32 x2;
    BOOL enabled;

    if (msec > 11) {
        msec = 11;
    }

    enabled = OSDisableInterrupts();
    SamplingRate = msec;

    tv = VIGetTvFormat();
    switch (tv) {
    case VI_NTSC:
    case VI_MPAL:
    case VI_EURGB60:
        xy = XYNTSC;
        break;
    case VI_PAL:
        xy = XYPAL;
        break;
    default:
        OSReport("SISetSamplingRate: unknown TV format. Use default.");
        msec = 0;
        xy = XYNTSC;
        break;
    }

    if (__VIRegs[54] & 1) {
        x2 = 2;
    } else {
        x2 = 1;
    }

    SISetXY(x2 * xy[msec].line, xy[msec].count);
    OSRestoreInterrupts(enabled);
}

void SIRefreshSamplingRate(void) {
    SISetSamplingRate(SamplingRate);
}
