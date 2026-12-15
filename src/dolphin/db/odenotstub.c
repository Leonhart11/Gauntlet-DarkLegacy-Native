/* dolphin/db/odenotstub.c: 0x8010C91C-0x8010D39C. From sabishii-bit's Gauntlet decomp (dolphin/db/odenotstub.c), names mapped to this project's symbols. */
/*
 * odenotstub.c - real ODEMU debugger EXI driver (Dolphin SDK).
 * Reference: melee extern/dolphin/src/dolphin/odenotstub/odenotstub.c
 */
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

#define ALIGN_PREV(X, N) ((X) & ~((N) - 1))
#define ALIGN_NEXT(X, N) ALIGN_PREV(((X) + (N) - 1), N)

typedef s16 __OSInterrupt;
typedef void (*__OSInterruptHandler)(__OSInterrupt interrupt, OSContext* context);

BOOL OSDisableInterrupts(void);
BOOL OSRestoreInterrupts(BOOL enabled);
u32 __OSMaskInterrupts(u32 mask);
u32 __OSUnmaskInterrupts(u32 mask);
__OSInterruptHandler __OSSetInterruptHandler(__OSInterrupt interrupt, __OSInterruptHandler handler);

volatile u32 __EXIRegs[] : 0xCC006800;
volatile u32 __PIRegs[] : 0xCC003000;

static u8 SendCount = 0x80;

static __OSInterruptHandler MTRCallback;
static void (*DBGCallback)(u32, OSContext*);
static u32 SendMailData;
static s32 RecvDataLeng;
static u8* pEXIInputFlag;
static u8 EXIInputFlag;

static void DBGEXIInit(void)
{
    __OSMaskInterrupts(0x18000);
    __EXIRegs[10] = 0;
}

static BOOL DBGEXISelect(u32 v)
{
    u32 regs = __EXIRegs[10];
    regs &= 0x405;
    regs |= 0x80 | (v << 4);
    __EXIRegs[10] = regs;
    return TRUE;
}

static BOOL DBGEXIDeselect(void)
{
    __EXIRegs[10] &= 0x405;
    return TRUE;
}

static BOOL DBGEXISync(void)
{
    while (__EXIRegs[13] & 1) {
    }
    return TRUE;
}

static BOOL DBGEXIImm(void* data, s32 byte_size, u32 write)
{
    u32 writeVal;
    u32 readVal;
    int i;

    if (write) {
        writeVal = 0;
        for (i = 0; i < byte_size; ++i) {
            u8* nextWordPtr = (u8*) data + i;
            writeVal |= *nextWordPtr << ((3 - i) << 3);
        }
        __EXIRegs[14] = writeVal;
    }

    __EXIRegs[13] = 1 | (write << 2) | ((byte_size - 1U) << 4);

    DBGEXISync();
    if (!write) {
        u8* dataPtr = (u8*) data;
        readVal = __EXIRegs[14];
        for (i = 0; i < byte_size; ++i) {
            *dataPtr++ = readVal >> ((3 - i) << 3);
        }
    }

    return TRUE;
}

static BOOL DBGReadMailbox(void* param1)
{
    BOOL error = FALSE;
    u32 cmd;

    if (!DBGEXISelect(4)) {
        return FALSE;
    }

    cmd = 0x60000000;
    error |= !DBGEXIImm((u8*) &cmd, 2, 1);
    error |= !DBGEXISync();
    error |= !DBGEXIImm(param1, sizeof(param1), 0);
    error |= !DBGEXISync();
    error |= !DBGEXIDeselect();

    return !error;
}

static BOOL DBGWriteMailbox(u32 param1)
{
    BOOL error = FALSE;
    u32 value;

    if (!DBGEXISelect(4)) {
        return FALSE;
    }

    value = (param1 & 0x1FFFFFFF) | 0xC0000000;
    error |= !DBGEXIImm((u8*) &value, sizeof(value), 1);
    error |= !DBGEXISync();
    error |= !DBGEXIDeselect();

    return !error;
}

static BOOL DBGRead(u32 param1, u32* data, s32 byte_size)
{
    BOOL error = FALSE;
    u32* dataPtr = (u32*) data;
    u32 writeValue;
    u32 readValue;

    if (!DBGEXISelect(4)) {
        return FALSE;
    }

    writeValue = (u32) (param1 << 8) & 0x1FFFC00 | 0x20000000;
    error |= !DBGEXIImm((u8*) &writeValue, sizeof(writeValue), 1);
    error |= !DBGEXISync();

    while (byte_size != 0) {
        error |= !DBGEXIImm((u8*) &readValue, sizeof(readValue), 0);
        error |= !DBGEXISync();

        *dataPtr++ = readValue;

        byte_size -= 4;
        if (byte_size < 0) {
            byte_size = 0;
        }
    }
    error |= !DBGEXIDeselect();

    return !error;
}

static BOOL DBGWrite(u32 param1, u32* data, s32 byte_size)
{
    BOOL error = FALSE;
    u32* dataPtr = (u32*) data;
    u32 value;
    u32 nextWord;

    if (!DBGEXISelect(4)) {
        return FALSE;
    }

    value = (param1 & 0x1FFFC) << 8 | 0xA0000000;
    error = !DBGEXIImm((u8*) &value, sizeof(value), 1);
    error |= !DBGEXISync();

    while (byte_size != 0) {
        nextWord = *dataPtr++;

        error |= !DBGEXIImm((u8*) &nextWord, sizeof(nextWord), 1);
        error |= !DBGEXISync();

        byte_size -= 4;
        if (byte_size < 0) {
            byte_size = 0;
        }
    }

    error |= !DBGEXIDeselect();

    return !error;
}

static BOOL DBGReadStatus(void* param1)
{
    BOOL error = FALSE;
    u32 cmd;

    if (!DBGEXISelect(4)) {
        return FALSE;
    }

    cmd = 0x40000000;
    error |= !DBGEXIImm((u8*) &cmd, 2, 1);
    error |= !DBGEXISync();
    error |= !DBGEXIImm(param1, sizeof(param1), 0);
    error |= !DBGEXISync();
    error |= !DBGEXIDeselect();

    return !error;
}

static void MWCallback(u32 interrupt, OSContext* context)
{
    EXIInputFlag = 1;
    if (MTRCallback) {
        (*MTRCallback)(0, context);
    }
}

static void DBGHandler(__OSInterrupt interrupt, OSContext* context)
{
    __PIRegs[0] = 0x1000;
    if (DBGCallback) {
        (*DBGCallback)(interrupt, context);
    }
}

static void CheckMailBox(void)
{
    u32 mail[2];

    DBGReadStatus(mail);
    if (mail[0] & 1) {
        DBGReadMailbox(mail);
        mail[0] &= ~0xE0000000;
        if ((mail[0] & 0x1F000000) == 0x1F000000) {
            SendMailData = mail[0];
            RecvDataLeng = mail[0] & 0x7FFF;
            EXIInputFlag = 1;
        }
    }
}

void DBInitComm(int* inputFlagPtr, int* mtrCallback)
{
    BOOL enabled;

    enabled = OSDisableInterrupts();
    pEXIInputFlag = &EXIInputFlag;
    *inputFlagPtr = (int) pEXIInputFlag;
    MTRCallback = (__OSInterruptHandler) mtrCallback;
    DBGEXIInit();
    OSRestoreInterrupts(enabled);
}

int DBInitInterrupts(void)
{
    __OSMaskInterrupts(0x18000);
    __OSMaskInterrupts(0x40);
    DBGCallback = MWCallback;
    __OSSetInterruptHandler(0x19, DBGHandler);
    __OSUnmaskInterrupts(0x40);
}

int DBQueryData(void)
{
    BOOL enable;

    EXIInputFlag = 0;
    if (RecvDataLeng == 0) {
        enable = OSDisableInterrupts();
        CheckMailBox();
    }
    OSRestoreInterrupts(enable);
    return RecvDataLeng;
}

int DBRead(void* data, u32 size)
{
    BOOL enabled;
    u32 offset;

    enabled = OSDisableInterrupts();
    if (SendMailData & 0x10000) {
        offset = 0x1000;
    } else {
        offset = 0;
    }
    DBGRead(offset + 0x1E000, data, size + 3U & 0xFFFFFFFC);
    RecvDataLeng = 0;
    EXIInputFlag = 0;
    OSRestoreInterrupts(enabled);
    return 0;
}

int DBWrite(const void* data, u32 size)
{
    u32 value;
    u32 busyFlag;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    do {
        DBGReadStatus(&busyFlag);
    } while (busyFlag & 2);

    ++SendCount;

    value = ((SendCount & 1) ? 0x1000 : 0);
    while (!DBGWrite(value | 0x1C000, (u32*) data, ALIGN_NEXT(size, 4))) {
    }

    do {
        DBGReadStatus(&busyFlag);
    } while (busyFlag & 2);

    value = (SendCount << 0x10) | 0x1F000000 | size;
    while (!DBGWriteMailbox(value)) {
    }

    do {
        while (!DBGReadStatus(&busyFlag)) {
        }
    } while (busyFlag & 2);

    OSRestoreInterrupts(enabled);

    return 0;
}

void DBOpen(void)
{
}

void DBClose(void)
{
}
