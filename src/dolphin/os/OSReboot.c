/* dolphin/os/OSReboot.c: 0x80107A78-0x80107C90. From sabishii-bit's Gauntlet decomp (dolphin/os/OSReboot.c), names mapped to this project's symbols. */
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

typedef struct DVDCommandBlock DVDCommandBlock;
typedef void (*DVDCBCallback)(s32 result, DVDCommandBlock* block);

struct DVDCommandBlock {
    /* 0x00 */ DVDCommandBlock* next;
    /* 0x04 */ DVDCommandBlock* prev;
    /* 0x08 */ u32 command;
    /* 0x0C */ s32 state;
    /* 0x10 */ u32 offset;
    /* 0x14 */ u32 length;
    /* 0x18 */ void* addr;
    /* 0x1C */ u32 currTransferSize;
    /* 0x20 */ u32 transferredSize;
    /* 0x24 */ void* id;
    /* 0x28 */ DVDCBCallback callback;
    /* 0x2C */ void* userData;
};

int OSDisableInterrupts(void);
int OSEnableInterrupts(void);
u32 __OSMaskInterrupts(u32 global);
u32 __OSUnmaskInterrupts(u32 global);
void ICFlashInvalidate(void);
void ICInvalidateRange(void* addr, u32 nBytes);
void DVDInit(void);
void DVDSetAutoInvalidation(int autoInval);
void __DVDPrepareResetAsync(DVDCBCallback callback);
int DVDCheckDisk(void);
int DVDReadAbsAsyncForBS(DVDCommandBlock* block, void* addr, u32 length, u32 offset,
                         DVDCBCallback callback);
void __OSDoHotReset(int resetCode);

static void* SaveStart;
static void* SaveEnd;
static volatile int Prepared;

u8 OS_REBOOT_BOOL : 0x800030E2;
u32 UNK_817FFFF8 : 0x817FFFF8;
u32 UNK_817FFFFC : 0x817FFFFC;
void* BOOT_REGION_START : 0x812FDFF0;
void* BOOT_REGION_END : 0x812FDFEC;

#define OS_BOOTROM_ADDR ((void*)0x81300000)
#define OSRoundUp32B(x) (((u32)(x) + 32 - 1) & ~(32 - 1))

typedef struct _ApploaderHeader {
    /* 0x00 */ char date[16];
    /* 0x10 */ u32 entry;
    /* 0x14 */ u32 size;
    /* 0x18 */ u32 rebootSize;
    /* 0x1C */ u32 reserved2;
} ApploaderHeader; // Size: 0x20

static ApploaderHeader Header __attribute__((aligned(32)));

/* clang-format off */
ASM static void Run(register void (*addr)()) {
#ifdef __MWERKS__
    fralloc

    bl OSDisableInterrupts
    bl ICFlashInvalidate
    sync
    isync
    mtlr addr
    blr

    frfree
    blr
#endif
}
/* clang-format on */

inline void ReadApploader(DVDCommandBlock* dvdCmd, void* addr, u32 offset, u32 numBytes) {
    while (Prepared == FALSE) {}
    DVDReadAbsAsyncForBS(dvdCmd, addr, numBytes, offset + 0x2440, NULL);

    while (TRUE) {
        switch (dvdCmd->state) {
        case 0:
            break;
        case 1:
        default:
            continue;
        case -1:
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
        case 8:
        case 9:
        case 10:
        case 11:
            __OSDoHotReset(UNK_817FFFFC);
            continue;
        }
        break;
    }
}

static void Callback(s32 result, struct DVDCommandBlock* block) {
    Prepared = TRUE;
}

void __OSReboot(u32 resetCode, u32 bootDol) {
    OSContext exceptionContext;
    DVDCommandBlock dvdCmd;
    DVDCommandBlock dvdCmd2;
    u32 numBytes;
    u32 offset;

    OSDisableInterrupts();

    UNK_817FFFFC = resetCode;
    UNK_817FFFF8 = 0;
    OS_REBOOT_BOOL = TRUE;
    BOOT_REGION_START = SaveStart;
    BOOT_REGION_END = SaveEnd;
    OSClearContext(&exceptionContext);
    OSSetCurrentContext(&exceptionContext);
    DVDInit();
    DVDSetAutoInvalidation(TRUE);

    __DVDPrepareResetAsync(Callback);

    if (!DVDCheckDisk()) {
        __OSDoHotReset(UNK_817FFFFC);
    }

    __OSMaskInterrupts(0xFFFFFFE0);
    __OSUnmaskInterrupts(0x400);

    OSEnableInterrupts();

    offset = 0;
    numBytes = 32;
    ReadApploader(&dvdCmd, (void*)&Header, offset, numBytes);

    offset = Header.size + 0x20;
    numBytes = OSRoundUp32B(Header.rebootSize);
    ReadApploader(&dvdCmd2, OS_BOOTROM_ADDR, offset, numBytes);

    ICInvalidateRange(OS_BOOTROM_ADDR, numBytes);
    Run(OS_BOOTROM_ADDR);
}
