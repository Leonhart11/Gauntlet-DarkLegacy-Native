/* TRK_MINNOW_DOLPHIN/ppc/Generic/targimpl.c: 0x800E1164-0x800E2740. From sabishii-bit's Gauntlet decomp (TRK_MINNOW_DOLPHIN/ppc/Generic/targimpl.c), names mapped to this project's symbols. */
/* ---- from trk.h ---- */
#ifndef __METROTRK_TRK_H__
#define __METROTRK_TRK_H__

/* ---- from dolphin/types.h ---- */
#ifndef DOLPHIN_TYPES_H
#define DOLPHIN_TYPES_H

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

#endif

/* ---- end dolphin/types.h ---- */

#ifdef __cplusplus
extern "C" {
#endif

//////////// TRK ENUMS /////////////
// Hardware types.
typedef enum {
    HARDWARE_AMC_DDH = 0,
    HARDWARE_GDEV = 1,
    HARDWARE_BBA = 2,
} HardwareType;

// DS Error returns.
typedef enum {
    DS_NoError = 0x0,
    DS_StepError = 0x1,
    DS_ParameterError = 0x2,

    DS_EventQueueFull = 0x100,

    DS_NoMessageBufferAvailable = 0x300,
    DS_MessageBufferOverflow = 0x301,
    DS_MessageBufferReadError = 0x302,

    DS_DispatchError = 0x500,

    DS_InvalidMemory = 0x700,
    DS_InvalidRegister = 0x701,
    DS_CWDSException = 0x702,
    DS_UnsupportedError = 0x703,
    DS_InvalidProcessID = 0x704,
    DS_InvalidThreadID = 0x705,
    DS_OSError = 0x706,

    DS_Error800 = 0x800,
} DSError;

// Where to read/write.
typedef enum {
    DS_Stdin = 0,
    DS_Stdout = 1,
    DS_Stderr = 2,
} DSFileHandle;

// IO returns.
typedef enum {
    DS_IONoError = 0,
    DS_IOError = 1,
    DS_IOEOF = 2,
} DSIOResult;

// Message command IDs
typedef enum {
    DSMSG_Ping = 0x0,
    DSMSG_Connect = 0x1,
    DSMSG_Disconnect = 0x2,
    DSMSG_Reset = 0x3,
    DSMSG_Versions = 0x4,
    DSMSG_SupportMask = 0x5,
    DSMSG_Override = 0x7,

    DSMSG_ReadMemory = 0x10,
    DSMSG_WriteMemory = 0x11,
    DSMSG_ReadRegisters = 0x12,
    DSMSG_WriteRegisters = 0x13,
    DSMSG_SetOption = 0x17,
    DSMSG_Continue = 0x18,
    DSMSG_Step = 0x19,
    DSMSG_Stop = 0x1A,

    DSMSG_ReplyACK = 0x80,

    DSMSG_NotifyStopped = 0x90,
    DSMSG_NotifyException = 0x91,

    DSMSG_WriteFile = 0xD0,
    DSMSG_ReadFile = 0xD1,
    DSMSG_OpenFile = 0xD2,
    DSMSG_CloseFile = 0xD3,
    DSMSG_PositionFile = 0xD4,

    DSMSG_ReplyNAK = 0xFF,
} MessageCommandID;

// Register commands.
typedef enum {
    DSREG_Default = 0,
    DSREG_FP = 1,
    DSREG_Extended1 = 2,
    DSREG_Extended2 = 3,
} DSMessageRegisterOptions;

// Step commands.
typedef enum {
    DSSTEP_IntoCount = 0x0,
    DSSTEP_IntoRange = 0x1,
    DSSTEP_OverCount = 0x10,
    DSSTEP_OverRange = 0x11,
} DSMessageStepOptions;

typedef enum {
    DSREPLY_NoError = 0x0,
    DSREPLY_Error = 0x1,
    DSREPLY_PacketSizeError = 0x2,
    DSREPLY_CWDSError = 0x3,
    DSREPLY_EscapeError = 0x4,
    DSREPLY_BadFCS = 0x5,
    DSREPLY_Overflow = 0x6,
    DSREPLY_SequenceMissing = 0x7,

    DSREPLY_UnsupportedCommandError = 0x10,
    DSREPLY_ParameterError = 0x11,
    DSREPLY_UnsupportedOptionError = 0x12,
    DSREPLY_InvalidMemoryRange = 0x13,
    DSREPLY_InvalidRegisterRange = 0x14,
    DSREPLY_CWDSException = 0x15,
    DSREPLY_NotStopped = 0x16,
    DSREPLY_BreakpointsFull = 0x17,
    DSREPLY_BreakpointConflict = 0x18,

    DSREPLY_OSError = 0x20,
    DSREPLY_InvalidProcessID = 0x21,
    DSREPLY_InvalidThreadID = 0x22,
    DSREPLY_DebugSecurityError = 0x23,
} DSReplyError;

typedef enum {
    DSRECV_Wait = 0,
    DSRECV_Found = 1,
    DSRECV_InFrame = 2,
    DSRECV_FrameOverflow = 3,
} ReceiverState;

typedef enum {
    DSMSGMEMORY_Segmented = 0x01, /* non-flat addr space */
    DSMSGMEMORY_Extended = 0x02,  /* > 32-bit data addr */
    DSMSGMEMORY_Protected = 0x04, /* non-user memory */
    DSMSGMEMORY_Userview = 0x08,  /* breakpoints are invisible */
    DSMSGMEMORY_Space_program = 0x00,
    DSMSGMEMORY_Space_data = 0x40,
    DSMSGMEMORY_Space_io = 0x80
};

typedef enum {
    NUBEVENT_Null = 0,
    NUBEVENT_Shutdown = 1,
    NUBEVENT_Request = 2,
    NUBEVENT_Breakpoint = 3,
    NUBEVENT_Exception = 4,
    NUBEVENT_Support = 5,
} NubEventType;

typedef enum {
    VALIDMEM_Readable = 0,
    VALIDMEM_Writeable = 1,
} ValidMemoryOptions;

typedef enum {
    MEMACCESS_UserMemory = 0,
    MEMACCESS_DebuggerMemory = 1,
} MemoryAccessOptions;

typedef int UARTError;

typedef enum {
    UART_NoError = 0,
    UART_UnknownBaudRate = 1,
    UART_ConfigurationError = 2,
    UART_BufferOverflow = 3, // specified buffer was too small
    UART_NoData = 4,         // no data available from polling
} UARTErrorOptions;

typedef enum {
    kBaudHWSet = -1, // use HW settings such as DIP switches
    kBaud300 = 300,  // valid baud rates
    kBaud600 = 600,
    kBaud1200 = 1200,
    kBaud1800 = 1800,
    kBaud2000 = 2000,
    kBaud2400 = 2400,
    kBaud3600 = 3600,
    kBaud4800 = 4800,
    kBaud7200 = 7200,
    kBaud9600 = 9600,
    kBaud19200 = 19200,
    kBaud38400 = 38400,
    kBaud57600 = 57600,
    kBaud115200 = 115200,
    kBaud230400 = 230400
} UARTBaudRate;

////////////////////////////////////

typedef int MessageBufferID;

#define TRKMSGBUF_SIZE (0x800 + 0x80)

typedef struct TRKBuffer {
    /* 0x00 */ u32 _00;
    /* 0x04 */ BOOL isInUse;
    /* 0x08 */ u32 length;
    /* 0x0C */ u32 position;
    /* 0x10 */ u8 data[TRKMSGBUF_SIZE];
} TRKBuffer;

typedef struct TRKFramingState {
    MessageBufferID msgBufID;   // _00
    TRKBuffer* buffer;          // _04
    ReceiverState receiveState; // _08
    BOOL isEscape;              // _0C
    u8 fcsType;                 // _10
} TRKFramingState;

typedef struct TRKState_PPC {
    u32 GPR[32];         // 0x0
    u32 LR;              // 0x80
    u32 CTR;             // 0x84
    u32 XER;             // 0x88
    u32 MSR;             // 0x8c
    u32 DAR;             // 0x90
    u32 DSISR;           // 0x94
    BOOL stopped;        // 0x98
    BOOL inputActivated; // 0x9c
    u8* inputPendingPtr; // 0xA0
} TRKState_PPC;

typedef struct CommandReply {
    u32 _00; // _00
    union {
        u8 b;
        MessageCommandID m;
    } commandID; // _04, use MessageCommandID enum
    union {
        u8 b;
        DSReplyError r;
    } replyError; // _08, use DSReplyError enum - should be enum type? check size.
    u32 _0C;      // _0C
    u8 _10[0x30]; // _10, unknown
} CommandReply;

typedef struct ProcessorRestoreFlags_PPC {
    u8 TBR;
    u8 DEC;
    u8 linker_padding[0x9 - 0x2];
} ProcessorRestoreFlags_PPC;

void TRKSaveExtended1Block();

#define SPR_XER 1
#define SPR_LR 8
#define SPR_CTR 9
#define SPR_DSISR 18
#define SPR_DAR 19
#define SPR_DEC 22
#define SPR_SDR1 25
#define SPR_SRR0 26
#define SPR_SRR1 27
#define SPR_SPRG0 272
#define SPR_SPRG1 273
#define SPR_SPRG2 274
#define SPR_SPRG3 275
#define SPR_EAR 282
#define SPR_TBL 284
#define SPR_TBU 285
#define SPR_PVR 287
#define SPR_IBAT0U 528
#define SPR_IBAT0L 529
#define SPR_IBAT1U 530
#define SPR_IBAT1L 531
#define SPR_IBAT2U 532
#define SPR_IBAT2L 533
#define SPR_IBAT3U 534
#define SPR_IBAT3L 535
#define SPR_IBAT4U 560
#define SPR_IBAT4L 561
#define SPR_IBAT5U 562
#define SPR_IBAT5L 563
#define SPR_IBAT6U 564
#define SPR_IBAT6L 565
#define SPR_IBAT7U 566
#define SPR_IBAT7L 567
#define SPR_DBAT0U 536
#define SPR_DBAT0L 537
#define SPR_DBAT1U 538
#define SPR_DBAT1L 539
#define SPR_DBAT2U 540
#define SPR_DBAT2L 541
#define SPR_DBAT3U 542
#define SPR_DBAT3L 543
#define SPR_DBAT4U 568
#define SPR_DBAT4L 569
#define SPR_DBAT5U 570
#define SPR_DBAT5L 571
#define SPR_DBAT6U 572
#define SPR_DBAT6L 573
#define SPR_DBAT7U 574
#define SPR_DBAT7L 575
#define SPR_GQR0 912
#define SPR_GQR1 913
#define SPR_GQR2 914
#define SPR_GQR3 915
#define SPR_GQR4 916
#define SPR_GQR5 917
#define SPR_GQR6 918
#define SPR_GQR7 919
#define SPR_HID2 920
#define SPR_WPAR 921
#define SPR_DMA_U 922
#define SPR_DMA_L 923
#define SPR_UMMCR0 936
#define SPR_UPMC1 937
#define SPR_UPMC2 938
#define SPR_USIA 939
#define SPR_UMMCR1 940
#define SPR_UPMC3 941
#define SPR_UPMC4 942
#define SPR_USDA 943
#define SPR_MMCR0 952
#define SPR_PMC1 953
#define SPR_PMC2 954
#define SPR_SIA 955
#define SPR_MMCR1 956
#define SPR_PMC3 957
#define SPR_PMC4 958
#define SPR_SDA 959
#define SPR_HID0 1008
#define SPR_HID1 1009
#define SPR_IABR 1010
#define SPR_HID4 1011
#define SPR_DABR 1013
#define SPR_L2CR 1017
#define SPR_ICTC 1019
#define SPR_THRM1 1020
#define SPR_THRM2 1021
#define SPR_FPECR 1022

// PPC exceptions
// 0x000 is reserved
#define PPC_SystemReset 0x100
#define PPC_MachineCheck 0x200
#define PPC_DataStorage 0x300
#define PPC_InstructionStorage 0x400
#define PPC_ExternalInterrupt 0x500
#define PPC_Alignment 0x600
#define PPC_Program 0x700
#define PPC_FloatingPointUnavaiable 0x800
#define PPC_Decrementer 0x900
// 0xA00-0xB00 are reserved
#define PPC_SystemCall 0xC00
#define PPC_Trace 0xD00
#define PPC_FloatingPointAssist 0xE00 // unimplemented in 750CL
#define PPC_PerformanceMonitor 0xF00  // Dolphin/Broadway specific
// 0x1000-0x1200 are unimplemented in 750CL
#define PPC_InstructionAddressBreakpoint 0x1300 // Dolphin/Broadway specific
// 0x1400-0x2F00 are reserved, but TRK uses some
#define PPC_SystemManagementInterrupt 0x1400
// 0x1500-0x1600 are unimplemented in 750CL
#define PPC_ThermalManagementInterrupt 0x1700
#define PPC_1800Exception 0x1800
#define PPC_1900Exception 0x1900
#define PPC_1A00Exception 0x1A00
#define PPC_1B00Exception 0x1B00
#define PPC_1C00Exception 0x1C00 // Data breakpoint?
#define PPC_1D00Exception 0x1D00 // Instruction breakpoint?
#define PPC_1E00Exception 0x1E00 // Peripheral breakpoint?
#define PPC_1F00Exception 0x1F00 // Non maskable development port?
#define PPC_2000Exception 0x2000

#ifdef __cplusplus
}
#endif

#endif /* __METROTRK_TRK_H__ */

/* ---- end trk.h ---- */

/* ---- from TRK_MINNOW_DOLPHIN/MetroTRK/Portable/msgbuf.h ---- */
#ifndef METROTRK_PORTABLE_MSGBUF_H
#define METROTRK_PORTABLE_MSGBUF_H

/* trk.h: already included above */

#ifdef __cplusplus
extern "C" {
#endif

#define kMessageBufferSize TRKMSGBUF_SIZE
#define NUM_BUFFERS 3

typedef struct TRKMsgBufs {
    TRKBuffer buffers[NUM_BUFFERS];
} TRKMsgBufs;

extern TRKMsgBufs gTRKMsgBufs;

DSError TRKInitializeMessageBuffers(void);
DSError TRKGetFreeBuffer(int* bufferIndexPtr, TRKBuffer** destBufPtr);
void TRKReleaseBuffer(int index);
void TRKResetBuffer(TRKBuffer* buf, u8 keepData);
DSError TRKAppendBuffer(TRKBuffer* buf, const void* data, size_t length);
DSError TRKReadBuffer(TRKBuffer* buf, void* data, size_t length);
DSError TRKMessageSend(TRKBuffer* msg);
DSError TRKSetBufferPosition(TRKBuffer* msg, u32 pos);
TRKBuffer* TRKGetBuffer(int index);

static inline DSError TRKAppendBuffer1_ui8(TRKBuffer* buffer, const u8 data) {
    if (buffer->position >= kMessageBufferSize) {
        return DS_MessageBufferOverflow;
    }
    buffer->data[buffer->position++] = data;
    buffer->length++;
    return DS_NoError;
}

DSError TRKAppendBuffer1_ui16(TRKBuffer* buffer, const u16 data);
DSError TRKAppendBuffer1_ui32(TRKBuffer* buffer, const u32 data);
DSError TRKAppendBuffer1_ui64(TRKBuffer* buffer, const u64 data);

DSError TRKAppendBuffer_ui8(TRKBuffer* buffer, const u8* data, int count);
DSError TRKAppendBuffer_ui16(TRKBuffer* buffer, const u16* data, int count);
DSError TRKAppendBuffer_ui32(TRKBuffer* buffer, const u32* data, int count);
DSError TRKAppendBuffer_ui64(TRKBuffer* buffer, const u64* data, int count);

DSError TRKReadBuffer1_ui8(TRKBuffer* buffer, u8* data);
DSError TRKReadBuffer1_ui16(TRKBuffer* buffer, u16* data);
DSError TRKReadBuffer1_ui32(TRKBuffer* buffer, u32* data);
DSError TRKReadBuffer1_ui64(TRKBuffer* buffer, u64* data);

DSError TRKReadBuffer_ui8(TRKBuffer* buffer, u8* data, int count);
DSError TRKReadBuffer_ui16(TRKBuffer* buffer, u16* data, int count);
DSError TRKReadBuffer_ui32(TRKBuffer* buffer, u32* data, int count);
DSError TRKReadBuffer_ui64(TRKBuffer* buffer, u64* data, int count);

#ifdef __cplusplus
}
#endif

#endif /* METROTRK_PORTABLE_MSGBUF_H */

/* ---- end TRK_MINNOW_DOLPHIN/MetroTRK/Portable/msgbuf.h ---- */
/* ---- from TRK_MINNOW_DOLPHIN/MetroTRK/Portable/msghndlr.h ---- */
#ifndef METROTRK_PORTABLE_MSGHNDLR_H
#define METROTRK_PORTABLE_MSGHNDLR_H

/* trk.h: already included above */

typedef struct DSVersions {
    u8 kernelMajor;
    u8 kernelMinor;
    u8 protocolMajor;
    u8 protocolMinor;
} DSVersions;

typedef struct DSCPUType {
    u8 cpuMajor;
    u8 cpuMinor;
    u8 bigEndian;
    u8 defaultTypeSize;
    u8 fpTypeSize;
    u8 extended1TypeSize;
    u8 extended2TypeSize;
} DSCPUType;

typedef u8 DSSupportMask[32];

void TRKMessageIntoReply(TRKBuffer* b, MessageCommandID commandId, DSReplyError replyError);
DSError TRKStandardACK(TRKBuffer* b, MessageCommandID commandId, DSReplyError replyError);

/* targimpl.c (not yet decompiled) */
DSError TRKTargetVersions(DSVersions*);
DSError TRKTargetSupportMask(DSSupportMask*);
DSError TRKTargetCPUType(DSCPUType*);
DSError TRKTargetAccessMemory(void*, u32, size_t*, MemoryAccessOptions, BOOL);
DSError TRKTargetAccessDefault(u32, u32, TRKBuffer*, size_t*, BOOL);
DSError TRKTargetAccessFP(u32, u32, TRKBuffer*, size_t*, BOOL);
DSError TRKTargetAccessExtended1(u32, u32, TRKBuffer*, size_t*, BOOL);
DSError TRKTargetAccessExtended2(u32, u32, TRKBuffer*, size_t*, BOOL);
DSError TRKTargetFlushCache(u8, u32, u32);
u32 TRKTargetGetPC(void);
DSError TRKTargetSingleStep(u32, BOOL);
DSError TRKTargetStepOutOfRange(u32, u32, BOOL);
DSError TRKTargetStop(void);
DSError TRKTargetContinue(void);
BOOL TRKTargetStopped(void);

/* dolphin_trk.c (not yet decompiled) */
void __TRK_reset(void);

void SetTRKConnected(BOOL);
BOOL GetTRKConnected(void);
DSError TRKDoSetOption(TRKBuffer*);
DSError TRKDoStop(TRKBuffer*);
DSError TRKDoStep(TRKBuffer*);
DSError TRKDoContinue(TRKBuffer*);
DSError TRKDoWriteRegisters(TRKBuffer*);
DSError TRKDoReadRegisters(TRKBuffer*);
DSError TRKDoWriteMemory(TRKBuffer*);
DSError TRKDoReadMemory(TRKBuffer*);
DSError TRKDoSupportMask(TRKBuffer*);
DSError TRKDoVersions(TRKBuffer*);
DSError TRKDoOverride(TRKBuffer*);
DSError TRKDoReset(TRKBuffer*);
DSError TRKDoDisconnect(TRKBuffer*);
DSError TRKDoConnect(TRKBuffer*);

#endif /* METROTRK_PORTABLE_MSGHNDLR_H */

/* ---- end TRK_MINNOW_DOLPHIN/MetroTRK/Portable/msghndlr.h ---- */
/* ---- from TRK_MINNOW_DOLPHIN/MetroTRK/Portable/nubevent.h ---- */
#ifndef METROTRK_PORTABLE_NUBEVENT_H
#define METROTRK_PORTABLE_NUBEVENT_H

/* TRK_MINNOW_DOLPHIN/MetroTRK/Portable/msgbuf.h: already included above */

#ifdef __cplusplus
extern "C" {
#endif

typedef u32 NubEventID;

// GDL (TRK v0.5): eventType is stored as a byte.
typedef struct TRKEvent {
    u8 eventType;
    NubEventID eventID;
    MessageBufferID msgBufID;
} TRKEvent;

typedef struct TRKEventQueue {
    int _00;
    int count;
    int next;
    TRKEvent events[2];
    NubEventID eventID;
} TRKEventQueue;
extern TRKEventQueue gTRKEventQueue;

BOOL TRKGetNextEvent(TRKEvent* event);
void TRKDestructEvent(TRKEvent*);
void TRKConstructEvent(TRKEvent*, NubEventType);
DSError TRKPostEvent(TRKEvent*);
DSError TRKInitializeEventQueue();

#ifdef __cplusplus
}
#endif

#endif /* METROTRK_PORTABLE_NUBEVENT_H */

/* ---- end TRK_MINNOW_DOLPHIN/MetroTRK/Portable/nubevent.h ---- */
/* ---- from TRK_MINNOW_DOLPHIN/MetroTRK/Portable/support.h ---- */
#ifndef METROTRK_PORTABLE_SUPPORT_H
#define METROTRK_PORTABLE_SUPPORT_H

/* trk.h: already included above */

#ifdef __cplusplus
extern "C" {
#endif

DSError TRKSuppAccessFile(u32 file_handle, u8* data, size_t* count, u8* io_result,
                          BOOL need_reply, BOOL read);
DSError TRKRequestSend(TRKBuffer* msgBuf, int* bufferId, u32 p1, u32 p2, int p3);

#ifdef __cplusplus
}
#endif

#endif /* METROTRK_PORTABLE_SUPPORT_H */

/* ---- end TRK_MINNOW_DOLPHIN/MetroTRK/Portable/support.h ---- */
/* ---- from TRK_MINNOW_DOLPHIN/ppc/Generic/targimpl.h ---- */
#ifndef PPC_GENERIC_TARGIMPL_H
#define PPC_GENERIC_TARGIMPL_H

/* TRK_MINNOW_DOLPHIN/MetroTRK/Portable/nubevent.h: already included above */

#ifdef __cplusplus
extern "C" {
#endif

void TRKSwapAndGo();
void TRKTargetSetStopped(unsigned int);
DSError TRKTargetInterrupt(TRKEvent*);
DSError TRKTargetSupportRequest();
void TRKDestructEvent(TRKEvent*);
BOOL TRKTargetStopped(void);

typedef struct Default_PPC {
    u32 GPR[32];
    u32 PC;
    u32 LR;
    u32 CR;
    u32 CTR;
    u32 XER;
} Default_PPC;

typedef struct Float_PPC {
    u64 FPR[32];
    u64 FPSCR;
    u64 FPECR;
} Float_PPC;

typedef struct Extended1_PPC_6xx_7xx {
    u32 SR[16];
    u32 TBL;
    u32 TBU;
    u32 HID0;
    u32 HID1;
    u32 MSR;
    u32 PVR;
    u32 IBAT0U;
    u32 IBAT0L;
    u32 IBAT1U;
    u32 IBAT1L;
    u32 IBAT2U;
    u32 IBAT2L;
    u32 IBAT3U;
    u32 IBAT3L;
    u32 DBAT0U;
    u32 DBAT0L;
    u32 DBAT1U;
    u32 DBAT1L;
    u32 DBAT2U;
    u32 DBAT2L;
    u32 DBAT3U;
    u32 DBAT3L;
    u32 DMISS;
    u32 DCMP;
    u32 HASH1;
    u32 HASH2;
    u32 IMISS;
    u32 ICMP;
    u32 RPA;
    u32 SDR1;
    u32 DAR;
    u32 DSISR;
    u32 SPRG0;
    u32 SPRG1;
    u32 SPRG2;
    u32 SPRG3;
    u32 DEC;
    u32 IABR;
    u32 EAR;
    u32 DABR;
    u32 PMC1;
    u32 PMC2;
    u32 PMC3;
    u32 PMC4;
    u32 SIA;
    u32 MMCR0;
    u32 MMCR1;
    u32 THRM1;
    u32 THRM2;
    u32 THRM3;
    u32 ICTC;
    u32 L2CR;
    u32 UMMCR2;
    u32 UBAMR;
    u32 UMMCR0;
    u32 UPMC1;
    u32 UPMC2;
    u32 USIA;
    u32 UMMCR1;
    u32 UPMC3;
    u32 UPMC4;
    u32 USDA;
    u32 MMCR2;
    u32 BAMR;
    u32 SDA;
    u32 MSSCR0;
    u32 MSSCR1;
    u32 PIR;
    u32 exceptionID;
    u32 GQR[8];
    u32 HID_G;
    u32 WPAR;
    u32 DMA_U;
    u32 DMA_L;
} Extended1_PPC_6xx_7xx;

typedef struct Extended2_PPC_6xx_7xx {
    u32 PSR[32][2];
} Extended2_PPC_6xx_7xx;

typedef struct ProcessorState_PPC_6xx_7xx {
    Default_PPC Default;
    Float_PPC Float;
    Extended1_PPC_6xx_7xx Extended1;
    Extended2_PPC_6xx_7xx Extended2;
    u32 transport_handler_saved_ra;
} ProcessorState_PPC_6xx_7xx;

typedef ProcessorState_PPC_6xx_7xx ProcessorState_PPC;
ProcessorState_PPC gTRKCPUState;

typedef struct TRKState {
    u32 gpr[32];           // _00
    u32 lr;                // _80
    u32 ctr;               // _84
    u32 xer;               // _88
    u32 msr;               // _8C
    u32 dar;               // _90
    u32 dsisr;             // _94
    BOOL isStopped;        // _98
    BOOL inputActivated;   // _9C
    void* inputPendingPtr; // _A0
} TRKState;
TRKState gTRKState;

#ifdef __cplusplus
}
#endif

#endif /* PPC_GENERIC_TARGIMPL_H */

/* ---- end TRK_MINNOW_DOLPHIN/ppc/Generic/targimpl.h ---- */

// targimpl.c - TRK target implementation (PPC 6xx/7xx).

#define MSR_DR 0x10
#define TRK_DEFAULT_XER 36

#define DSFetch_u64(p) (*(u64*)(p))
#define DSFetch_u32(p) (*(u32*)(p))

typedef u32 InstructionType;
typedef u32 DefaultType;
typedef u64 FloatType;

typedef struct u128 {
    u32 x[4];
} u128;

typedef struct StopInfo_PPC {
    /* 0x00 */ u32 PC;
    /* 0x04 */ u32 PCInstruction;
    /* 0x08 */ u16 exceptionID;
} StopInfo_PPC;

typedef struct memRange {
    /* 0x00 */ u8* start;
    /* 0x04 */ u8* end;
    /* 0x08 */ BOOL readable;
    /* 0x0C */ BOOL writeable;
} memRange;

typedef struct TRKExceptionStatus {
    StopInfo_PPC exceptionInfo;
    u8 inTRK;
    u8 exceptionDetected;
} TRKExceptionStatus;

typedef struct TRKStepStatus {
    BOOL active;    // 0x0
    u8 type;        // 0x4
    u32 count;      // 0x8
    u32 rangeStart; // 0xC
    u32 rangeEnd;   // 0x10
} TRKStepStatus;

typedef void (*RegAccessFunc)(void* srcDestPtr, u128* val);

// Instruction encoders
#define INSTR_NOP 0x60000000
#define INSTR_BLR 0x4E800020
#define INSTR_PSQ_ST(psr, offset, rDest, w, gqr)                              \
    (0xF0000000 | (psr << 21) | (rDest << 16) | (w << 15) | (gqr << 12) |     \
     offset)
#define INSTR_PSQ_L(psr, offset, rSrc, w, gqr)                                \
    (0xE0000000 | (psr << 21) | (rSrc << 16) | (w << 15) | (gqr << 12) |      \
     offset)
#define INSTR_STW(rSrc, offset, rDest)                                        \
    (0x90000000 | (rSrc << 21) | (rDest << 16) | offset)
#define INSTR_LWZ(rDest, offset, rSrc)                                        \
    (0x80000000 | (rDest << 21) | (rSrc << 16) | offset)
#define INSTR_STFD(fprSrc, offset, rDest)                                     \
    (0xD8000000 | (fprSrc << 21) | (rDest << 16) | offset)
#define INSTR_LFD(fprDest, offset, rSrc)                                      \
    (0xC8000000 | (fprDest << 21) | (rSrc << 16) | offset)
#define INSTR_MFSPR(rDest, spr)                                               \
    (0x7C000000 | (rDest << 21) | ((spr & 0xFE0) << 6) |                      \
     ((spr & 0x1F) << 16) | 0x2A6)
#define INSTR_MTSPR(spr, rSrc)                                                \
    (0x7C000000 | (rSrc << 21) | ((spr & 0xFE0) << 6) |                       \
     ((spr & 0x1F) << 16) | 0x3A6)

// External globals (common BSS; owned by the auto-split .bss object)
extern BOOL gTRKBigEndian;
u128 TRKvalue128_temp;

// Helper functions from other TUs
u32 TRKTargetTranslate(u32 addr);
void TRK_flush_cache(u32 addr, u32 length);
u8 TRKTargetCPUMinorType(void);
DSError TRKDoNotifyStopped(MessageCommandID command);
void TRKUARTInterruptHandler(void);
void TRKRestoreExtended1Block(void);

// Common BSS (external linkage in GDL, unlike Melee's statics)
Default_PPC gTRKSaveState;
u16 TRK_saved_exceptionID;

void TRKExceptionHandler(u16 id);
void TRKInterruptHandlerEnableInterrupts(void);
void TRKPostInterruptEvent(void);

// Forward declarations
static DSError TRKValidMemory32(const void* addr, size_t length, int readWriteable);
static DSError TRKTargetReadInstruction(void* data, u32 start);
static DSError TRKTargetEnableTrace(BOOL enable);
static BOOL TRKTargetCheckStep(void);
DSError TRKPPCAccessSPR(void* srcDestPtr, u32 spr, BOOL read);
DSError TRKPPCAccessPairedSingleRegister(void* srcDestPtr, u32 psr, BOOL read);
DSError TRKPPCAccessFPRegister(void* srcDestPtr, u32 fpr, BOOL read);
DSError TRKPPCAccessSpecialReg(void* srcDestPtr, u32* instructionData, BOOL read);

const memRange gTRKMemMap[] = { { (u8*)0x00000000, (u8*)0xFFFFFFFF, TRUE, TRUE } };

ProcessorRestoreFlags_PPC gTRKRestoreFlags = { FALSE, FALSE };

static TRKExceptionStatus gTRKExceptionStatus = { { 0, 0, 0 }, TRUE, FALSE };
static TRKStepStatus gTRKStepStatus = { 0, DSSTEP_IntoCount, 0, 0, 0 };

ASM u32 __TRK_get_MSR(void) {
#ifdef __MWERKS__ // clang-format off
    nofralloc
    mfmsr r3
    blr
#endif // clang-format on
}

ASM void __TRK_set_MSR(register u32 val) {
#ifdef __MWERKS__ // clang-format off
    nofralloc
    mtmsr val
    blr
#endif // clang-format on
}

static DSError TRKValidMemory32(const void* addr, size_t length, int readWriteable) {
    DSError err = DS_InvalidMemory;
    const u8* start;
    const u8* end;
    int i;

    start = (const u8*)addr;
    end = ((const u8*)addr + (length - 1));

    if (end < start) {
        return DS_InvalidMemory;
    }

    for (i = 0; i < (int)(sizeof(gTRKMemMap) / sizeof(memRange)); i++) {
        if (start <= (const u8*)gTRKMemMap[i].end &&
            end >= (const u8*)gTRKMemMap[i].start)
        {
            if (((u8)readWriteable == VALIDMEM_Readable && !gTRKMemMap[i].readable) ||
                ((u8)readWriteable == VALIDMEM_Writeable && !gTRKMemMap[i].writeable))
            {
                err = DS_InvalidMemory;
            } else {
                err = DS_NoError;

                if (start < (const u8*)gTRKMemMap[i].start) {
                    err = TRKValidMemory32(
                        start, (u32)((const u8*)gTRKMemMap[i].start - start),
                        readWriteable);
                }

                if (err == DS_NoError && end > (const u8*)gTRKMemMap[i].end) {
                    err = TRKValidMemory32(
                        (const u8*)gTRKMemMap[i].end,
                        (u32)(end - (const u8*)gTRKMemMap[i].end), readWriteable);
                }
            }

            break;
        }
    }

    return err;
}

ASM static void TRK_ppc_memcpy(void* dest, const void* src, int n, u32 param_4, u32 param_5) {
#ifdef __MWERKS__ // clang-format off
    nofralloc

    mfmsr    r8
    li       r10, 0

loop:
    cmpw     r10, r5
    beq      end
    mtmsr    r7
    sync
    lbzx     r9, r10, r4
    mtmsr    r6
    sync
    stbx     r9, r10, r3
    addi     r10, r10, 1
    b        loop

end:
    mtmsr    r8
    sync
    blr
#endif // clang-format on
}

DSError TRKTargetAccessMemory(void* data, u32 start, size_t* length,
                              MemoryAccessOptions accessOptions, BOOL read) {
    DSError error;
    u32 uVar5;
    u32 addr;
    u32 param4;
    TRKExceptionStatus tempExceptionStatus;

    tempExceptionStatus = gTRKExceptionStatus;
    gTRKExceptionStatus.exceptionDetected = FALSE;

    addr = TRKTargetTranslate(start);
    error = TRKValidMemory32((void*)addr, *length,
                             read ? VALIDMEM_Readable : VALIDMEM_Writeable);

    if (error != DS_NoError) {
        *length = 0;
    } else {
        uVar5 = __TRK_get_MSR();
        param4 = uVar5 | (gTRKCPUState.Extended1.MSR & MSR_DR);

        if (read) {
            TRK_ppc_memcpy(data, (void*)addr, *length, uVar5, param4);
        } else {
            TRK_ppc_memcpy((void*)addr, data, *length, param4, uVar5);
            TRK_flush_cache(addr, *length);
            if (start != addr) {
                TRK_flush_cache(start, *length);
            }
        }
    }

    if (gTRKExceptionStatus.exceptionDetected) {
        *length = 0;
        error = DS_CWDSException;
    }

    gTRKExceptionStatus = tempExceptionStatus;
    return error;
}

static DSError TRKTargetReadInstruction(void* data, u32 start) {
    DSError error = DS_NoError;
    size_t registersLength = sizeof(InstructionType);

    error = TRKTargetAccessMemory(data, start, &registersLength, MEMACCESS_UserMemory, TRUE);

    if (error == DS_NoError && registersLength != sizeof(InstructionType)) {
        error = DS_InvalidMemory;
    }

    return error;
}

DSError TRKTargetAccessDefault(u32 firstRegister, u32 lastRegister, TRKBuffer* b,
                               size_t* registersLengthPtr, BOOL read) {
    DSError error;
    u32 count;
    u32* data;
    TRKExceptionStatus tempExceptionStatus;

    if (lastRegister > TRK_DEFAULT_XER) {
        return DS_InvalidRegister;
    }

    tempExceptionStatus = gTRKExceptionStatus;
    gTRKExceptionStatus.exceptionDetected = FALSE;

    data = gTRKCPUState.Default.GPR + firstRegister;
    count = (lastRegister - firstRegister) + 1;
    *registersLengthPtr = count * sizeof(DefaultType);

    if (read) {
        error = TRKAppendBuffer_ui32(b, data, count);
    } else {
        error = TRKReadBuffer_ui32(b, data, count);
    }

    if (gTRKExceptionStatus.exceptionDetected) {
        *registersLengthPtr = 0;
        error = DS_CWDSException;
    }

    gTRKExceptionStatus = tempExceptionStatus;
    return error;
}

DSError TRKTargetAccessFP(u32 firstRegister, u32 lastRegister, TRKBuffer* b,
                          size_t* registerStorageSize, BOOL read) {
    DSError err;
    u32 current;
    FloatType value;
    TRKExceptionStatus savedException;

    if (lastRegister > 33) {
        return DS_InvalidRegister;
    }

    savedException = gTRKExceptionStatus;
    gTRKExceptionStatus.exceptionDetected = 0;

    __TRK_set_MSR(__TRK_get_MSR() | 0x2000);

    current = firstRegister;
    *registerStorageSize = 0;
    err = DS_NoError;

    while (current <= lastRegister && err == DS_NoError) {
        if (read) {
            err = TRKPPCAccessFPRegister((void*)&value, current, read);
            err = TRKAppendBuffer1_ui64(b, value);
        } else {
            err = TRKReadBuffer1_ui64(b, &value);
            err = TRKPPCAccessFPRegister((void*)&value, current, read);
        }

        *registerStorageSize += sizeof(FloatType);
        current++;
    }

    if (gTRKExceptionStatus.exceptionDetected) {
        err = DS_CWDSException;
        *registerStorageSize = 0;
    }

    gTRKExceptionStatus = savedException;

    return err;
}

DSError TRKTargetAccessExtended1(u32 firstRegister, u32 lastRegister, TRKBuffer* b,
                                 size_t* registerStorageSize, BOOL read) {
    TRKExceptionStatus tempExceptionStatus;
    int error;
    u32* data;
    int count;

    if (lastRegister > 0x60) {
        return DS_InvalidRegister;
    }

    tempExceptionStatus = gTRKExceptionStatus;
    gTRKExceptionStatus.exceptionDetected = FALSE;

    *registerStorageSize = 0;

    if (firstRegister <= lastRegister) {
        data = (u32*)&gTRKCPUState.Extended1 + firstRegister;
        count = lastRegister - firstRegister + 1;
        *registerStorageSize += count * sizeof(u32);

        if (read) {
            error = TRKAppendBuffer_ui32(b, data, count);
        } else {
            if (data <= &gTRKCPUState.Extended1.TBU &&
                (data + count - 1) >= &gTRKCPUState.Extended1.TBL)
            {
                gTRKRestoreFlags.TBR = 1;
            }

            if (data <= &gTRKCPUState.Extended1.DEC &&
                (data + count - 1) >= &gTRKCPUState.Extended1.DEC)
            {
                gTRKRestoreFlags.DEC = 1;
            }
            error = TRKReadBuffer_ui32(b, data, count);
        }
    }
    if (gTRKExceptionStatus.exceptionDetected) {
        *registerStorageSize = 0;
        error = DS_CWDSException;
    }

    gTRKExceptionStatus = tempExceptionStatus;
    return error;
}

DSError TRKTargetAccessExtended2(u32 firstRegister, u32 lastRegister, TRKBuffer* b,
                                 size_t* registersLengthPtr, BOOL read) {
    u32 value_buf[2];
    TRKExceptionStatus savedException;
    u32 i;
    DSError err;
    u32 value_buf0[1];

    if (lastRegister > 31) {
        return DS_InvalidRegister;
    }

    savedException = gTRKExceptionStatus;
    gTRKExceptionStatus.exceptionDetected = FALSE;

    TRKPPCAccessSPR(value_buf0, SPR_HID2, TRUE);

    value_buf0[0] |= 0xA0000000;
    TRKPPCAccessSPR(value_buf0, SPR_HID2, FALSE);

    value_buf0[0] = 0;
    TRKPPCAccessSPR(value_buf0, SPR_GQR0, FALSE);

    *registersLengthPtr = 0;
    err = DS_NoError;

    for (i = firstRegister; (i <= lastRegister) && (err == DS_NoError); i++) {
        if (read) {
            err = TRKPPCAccessPairedSingleRegister((u64*)value_buf, i, read);
            err = TRKAppendBuffer1_ui64(b, *(u64*)value_buf);
        } else {
            err = TRKReadBuffer1_ui64(b, (u64*)value_buf);
            err = TRKPPCAccessPairedSingleRegister((u64*)value_buf, i, read);
        }

        *registersLengthPtr += sizeof(u64);
    }

    if (gTRKExceptionStatus.exceptionDetected) {
        *registersLengthPtr = 0;
        err = DS_CWDSException;
    }

    gTRKExceptionStatus = savedException;

    return err;
}

DSError TRKTargetVersions(DSVersions* version) {
    version->kernelMajor = 0;
    version->kernelMinor = 5;
    version->protocolMajor = 1;
    version->protocolMinor = 9;
    return DS_NoError;
}

DSError TRKTargetSupportMask(DSSupportMask* mask) {
    mask[0][0x00] = 0x7A;
    mask[0][0x01] = 0x00;
    mask[0][0x02] = 0x4F;
    mask[0][0x03] = 0x07;
    mask[0][0x04] = 0x00;
    mask[0][0x05] = 0x00;
    mask[0][0x06] = 0x00;
    mask[0][0x07] = 0x00;
    mask[0][0x08] = 0x00;
    mask[0][0x09] = 0x00;
    mask[0][0x0A] = 0x00;
    mask[0][0x0B] = 0x00;
    mask[0][0x0C] = 0x00;
    mask[0][0x0D] = 0x00;
    mask[0][0x0E] = 0x00;
    mask[0][0x0F] = 0x00;
    mask[0][0x10] = 0x01;
    mask[0][0x11] = 0x00;
    mask[0][0x12] = 0x03;
    mask[0][0x13] = 0x00;
    mask[0][0x14] = 0x00;
    mask[0][0x15] = 0x00;
    mask[0][0x16] = 0x00;
    mask[0][0x17] = 0x00;
    mask[0][0x18] = 0x00;
    mask[0][0x19] = 0x00;
    mask[0][0x1A] = 0x03;
    mask[0][0x1B] = 0x00;
    mask[0][0x1C] = 0x00;
    mask[0][0x1D] = 0x00;
    mask[0][0x1E] = 0x00;
    mask[0][0x1F] = 0x80;
    return DS_NoError;
}

DSError TRKTargetCPUType(DSCPUType* cpuType) {
    cpuType->cpuMajor = 0;
    cpuType->cpuMinor = TRKTargetCPUMinorType();
    cpuType->bigEndian = gTRKBigEndian;
    cpuType->defaultTypeSize = 4;
    cpuType->fpTypeSize = 8;
    cpuType->extended1TypeSize = 4;
    cpuType->extended2TypeSize = 8;
    return DS_NoError;
}

ASM void TRKInterruptHandler(register u16 val) {
#ifdef __MWERKS__ // clang-format off
    nofralloc
    mtsrr0 r2
    mtsrr1 r4
    mfsprg r4, 3
    mfcr r2
    mtsprg 3, r2
    lis r2, gTRKState@h
    ori r2, r2, gTRKState@l
    lwz r2, 0x8c(r2)
    ori r2, r2, 0x8002
    xori r2, r2, 0x8002
    sync
    mtmsr r2
    sync
    lis r2, TRK_saved_exceptionID@h
    ori r2, r2, TRK_saved_exceptionID@l
    sth r3, 0(r2)
    cmpwi r3, 0x500
    bne dispatchException
    lis r2, gTRKCPUState@h
    ori r2, r2, gTRKCPUState@l
    mflr r3
    stw r3, 0x42c(r2)
    bl TRKUARTInterruptHandler
    lis r2, gTRKCPUState@h
    ori r2, r2, gTRKCPUState@l
    lwz r3, 0x42c(r2)
    mtlr r3
    lis r2, gTRKState@h
    ori r2, r2, gTRKState@l
    lwz r2, 0xa0(r2)
    lbz r2, 0(r2)
    cmpwi r2, 0
    beq restoreAndReturn
    lis r2, gTRKExceptionStatus@h
    ori r2, r2, gTRKExceptionStatus@l
    lbz r2, 0xc(r2)
    cmpwi r2, 1
    beq restoreAndReturn
    lis r2, gTRKState@h
    ori r2, r2, gTRKState@l
    li r3, 1
    stb r3, 0x9c(r2)
    b dispatchException
restoreAndReturn:
    lis r2, gTRKSaveState@h
    ori r2, r2, gTRKSaveState@l
    lwz r3, 0x88(r2)
    mtcrf 0xff, r3
    lwz r3, 0xc(r2)
    lwz r2, 0x8(r2)
    rfi
dispatchException:
    lis r2, TRK_saved_exceptionID@h
    ori r2, r2, TRK_saved_exceptionID@l
    lhz r3, 0(r2)
    lis r2, gTRKExceptionStatus@h
    ori r2, r2, gTRKExceptionStatus@l
    lbz r2, 0xc(r2)
    cmpwi r2, 0
    bne TRKExceptionHandler
    lis r2, gTRKCPUState@h
    ori r2, r2, gTRKCPUState@l
    stw r0, 0x0(r2)
    stw r1, 0x4(r2)
    mfsprg r0, 1
    stw r0, 0x8(r2)
    sth r3, 0x2f8(r2)
    sth r3, 0x2fa(r2)
    mfsprg r0, 2
    stw r0, 0xc(r2)
    stmw r4, 0x10(r2)
    mfsrr0 r27
    mflr r28
    mfsprg r29, 3
    mfctr r30
    mfxer r31
    stmw r27, 0x80(r2)
    bl TRKSaveExtended1Block
    lis r2, gTRKExceptionStatus@h
    ori r2, r2, gTRKExceptionStatus@l
    li r3, 1
    stb r3, 0xc(r2)
    lis r2, gTRKState@h
    ori r2, r2, gTRKState@l
    lwz r0, 0x8c(r2)
    sync
    mtmsr r0
    sync
    lwz r0, 0x80(r2)
    mtlr r0
    lwz r0, 0x84(r2)
    mtctr r0
    lwz r0, 0x88(r2)
    mtxer r0
    lwz r0, 0x94(r2)
    mtspr 18, r0
    lwz r0, 0x90(r2)
    mtspr 19, r0
    lmw r3, 0xc(r2)
    lwz r0, 0x0(r2)
    lwz r1, 0x4(r2)
    lwz r2, 0x8(r2)
    b TRKPostInterruptEvent
#endif // clang-format on
}

ASM void TRKExceptionHandler(register u16 id) {
#ifdef __MWERKS__ // clang-format off
    nofralloc
    lis r2, gTRKExceptionStatus@h
    ori r2, r2, gTRKExceptionStatus@l
    sth r3, 0x8(r2)
    mfsrr0 r3
    stw r3, 0x0(r2)
    lhz r3, 0x8(r2)
    cmpwi r3, 0x200
    beq skipInstr
    cmpwi r3, 0x300
    beq skipInstr
    cmpwi r3, 0x400
    beq skipInstr
    cmpwi r3, 0x600
    beq skipInstr
    cmpwi r3, 0x700
    beq skipInstr
    cmpwi r3, 0x800
    beq skipInstr
    cmpwi r3, 0x1000
    beq skipInstr
    cmpwi r3, 0x1100
    beq skipInstr
    cmpwi r3, 0x1200
    beq skipInstr
    cmpwi r3, 0x1300
    beq skipInstr
    b setDetected
skipInstr:
    mfsrr0 r3
    addi r3, r3, 4
    mtsrr0 r3
setDetected:
    lis r2, gTRKExceptionStatus@h
    ori r2, r2, gTRKExceptionStatus@l
    li r3, 1
    stb r3, 0xd(r2)
    mfsprg r3, 3
    mtcrf 0xff, r3
    mfsprg r2, 1
    mfsprg r3, 2
    rfi
#endif // clang-format on
}

#define SUPPORT_TRAP 0x0FE00000

void TRKPostInterruptEvent(void) {
    NubEventType eventType;
    TRKEvent event;
    u32 inst;

    if (gTRKState.inputActivated) {
        gTRKState.inputActivated = FALSE;
        return;
    }

    switch ((u16)(gTRKCPUState.Extended1.exceptionID & 0xFFFF)) {
    case PPC_Program:
    case PPC_Trace:
        TRKTargetReadInstruction((void*)&inst, gTRKCPUState.Default.PC);

        if (inst == SUPPORT_TRAP) {
            eventType = NUBEVENT_Support;
        } else {
            eventType = NUBEVENT_Breakpoint;
        }
        break;
    default:
        eventType = NUBEVENT_Exception;
        break;
    }

    TRKConstructEvent(&event, eventType);
    TRKPostEvent(&event);
}

ASM void TRKSwapAndGo(void) {
#ifdef __MWERKS__ // clang-format off
    nofralloc
    lis r3, gTRKState@h
    ori r3, r3, gTRKState@l
    stmw r0, 0x0(r3)
    mfmsr r0
    stw r0, 0x8c(r3)
    mflr r0
    stw r0, 0x80(r3)
    mfctr r0
    stw r0, 0x84(r3)
    mfxer r0
    stw r0, 0x88(r3)
    mfspr r0, 18
    stw r0, 0x94(r3)
    mfspr r0, 19
    stw r0, 0x90(r3)
    addi r1, r0, 0x8002
    nor r1, r1, r1
    mfmsr r3
    and r3, r3, r1
    mtmsr r3
    lis r2, gTRKState@h
    ori r2, r2, gTRKState@l
    lwz r2, 0xa0(r2)
    lbz r2, 0(r2)
    cmpwi r2, 0
    beq noPendingInput
    lis r2, gTRKState@h
    ori r2, r2, gTRKState@l
    li r3, 1
    stb r3, 0x9c(r2)
    b TRKInterruptHandlerEnableInterrupts
noPendingInput:
    lis r2, gTRKExceptionStatus@h
    ori r2, r2, gTRKExceptionStatus@l
    li r3, 0
    stb r3, 0xc(r2)
    bl TRKRestoreExtended1Block
    lis r2, gTRKCPUState@h
    ori r2, r2, gTRKCPUState@l
    lmw r27, 0x80(r2)
    mtspr 26, r27
    mtlr r28
    mtcrf 0xff, r29
    mtctr r30
    mtxer r31
    lmw r3, 0xc(r2)
    lwz r0, 0x0(r2)
    lwz r1, 0x4(r2)
    lwz r2, 0x8(r2)
    rfi
#endif // clang-format on
}

ASM void TRKInterruptHandlerEnableInterrupts(void) {
#ifdef __MWERKS__ // clang-format off
    nofralloc
    lis r2, gTRKState@h
    ori r2, r2, gTRKState@l
    lwz r0, 0x8c(r2)
    sync
    mtmsr r0
    sync
    lwz r0, 0x80(r2)
    mtlr r0
    lwz r0, 0x84(r2)
    mtctr r0
    lwz r0, 0x88(r2)
    mtxer r0
    lwz r0, 0x94(r2)
    mtspr 18, r0
    lwz r0, 0x90(r2)
    mtspr 19, r0
    lmw r3, 0xc(r2)
    lwz r0, 0x0(r2)
    lwz r1, 0x4(r2)
    lwz r2, 0x8(r2)
    b TRKPostInterruptEvent
#endif // clang-format on
}

DSError TRKTargetInterrupt(TRKEvent* event) {
    DSError error = DS_NoError;

    switch (event->eventType) {
    case NUBEVENT_Breakpoint:
    case NUBEVENT_Exception:
        if (TRKTargetCheckStep() == FALSE) {
            TRKTargetSetStopped(TRUE);
            error = TRKDoNotifyStopped(DSMSG_NotifyStopped);
        }
        break;
    default:
        break;
    }

    return error;
}

DSError TRKTargetAddStopInfo(TRKBuffer* arg0) {
    DSError error;
    s32 data;

    error = TRKAppendBuffer1_ui32(arg0, gTRKCPUState.Default.PC);

    if (error == DS_NoError) {
        error = TRKTargetReadInstruction(&data, gTRKCPUState.Default.PC);
    }

    if (error == DS_NoError) {
        error = TRKAppendBuffer1_ui32(arg0, data);
    }

    if (error == DS_NoError) {
        error = TRKAppendBuffer1_ui16(arg0, gTRKCPUState.Extended1.exceptionID & 0xFFFF);
    }

    return error;
}

void TRKTargetAddExceptionInfo(TRKBuffer* b) {
    DSError error;
    s32 data;

    error = TRKAppendBuffer1_ui32(b, gTRKExceptionStatus.exceptionInfo.PC);

    if (error == DS_NoError) {
        error = TRKTargetReadInstruction(&data, gTRKExceptionStatus.exceptionInfo.PC);
    }

    if (error == DS_NoError) {
        error = TRKAppendBuffer1_ui32(b, data);
    }

    if (error == DS_NoError) {
        TRKAppendBuffer1_ui16(b, gTRKExceptionStatus.exceptionInfo.exceptionID);
    }
}

static DSError TRKTargetEnableTrace(BOOL enable) {
    if (enable) {
        gTRKCPUState.Extended1.MSR |= 0x400;
    } else {
        gTRKCPUState.Extended1.MSR &= ~0x400;
    }

    return DS_NoError;
}

BOOL TRKTargetStepDone(void) {
    BOOL result = TRUE;

    if (gTRKStepStatus.active &&
        ((u16)gTRKCPUState.Extended1.exceptionID) == PPC_Trace)
    {
        switch (gTRKStepStatus.type) {
        case DSSTEP_IntoCount:
            if (gTRKStepStatus.count > 0) {
                result = FALSE;
            }
            break;
        case DSSTEP_IntoRange:
            if (gTRKCPUState.Default.PC >= gTRKStepStatus.rangeStart &&
                gTRKCPUState.Default.PC <= gTRKStepStatus.rangeEnd)
            {
                result = FALSE;
            }
            break;
        default:
            break;
        }
    }

    return result;
}

DSError TRKTargetDoStep(void) {
    DSError err = DS_NoError;
    gTRKStepStatus.active = 1;
    TRKTargetEnableTrace(TRUE);

    if ((gTRKStepStatus.type == DSSTEP_IntoCount) ||
        (gTRKStepStatus.type == DSSTEP_OverCount))
    {
        gTRKStepStatus.count--;
    }

    TRKTargetSetStopped(FALSE);

    return err;
}

static BOOL TRKTargetCheckStep(void) {
    if (gTRKStepStatus.active) {
        TRKTargetEnableTrace(FALSE);

        if (TRKTargetStepDone()) {
            gTRKStepStatus.active = FALSE;
        } else {
            TRKTargetDoStep();
        }
    }

    return gTRKStepStatus.active;
}

DSError TRKTargetSingleStep(u32 count, BOOL stepOver) {
    DSError err = DS_NoError;

    if (stepOver) {
        err = DS_UnsupportedError;
    } else {
        gTRKStepStatus.type = DSSTEP_IntoCount;
        gTRKStepStatus.count = count;

        err = TRKTargetDoStep();
    }

    return err;
}

DSError TRKTargetStepOutOfRange(u32 rangeStart, u32 rangeEnd, BOOL stepOver) {
    DSError error = DS_NoError;

    if (stepOver) {
        error = DS_UnsupportedError;
    } else {
        gTRKStepStatus.type = DSSTEP_IntoRange;
        gTRKStepStatus.rangeStart = rangeStart;
        gTRKStepStatus.rangeEnd = rangeEnd;

        error = TRKTargetDoStep();
    }

    return error;
}

u32 TRKTargetGetPC(void) {
    return gTRKCPUState.Default.PC;
}

DSError TRKTargetSupportRequest(void) {
    DSError err = DS_NoError;
    size_t* length;
    TRKEvent event;
    u8 io_result;
    u8 command;

    command = (MessageCommandID)gTRKCPUState.Default.GPR[3];

    if ((command != DSMSG_ReadFile) && (command != DSMSG_WriteFile)) {
        TRKConstructEvent(&event, NUBEVENT_Exception);
        TRKPostEvent(&event);
        return err;
    }

    length = (size_t*)gTRKCPUState.Default.GPR[5];

    err = TRKSuppAccessFile((u8)gTRKCPUState.Default.GPR[4],
                            (u8*)gTRKCPUState.Default.GPR[6], length, &io_result, 1,
                            (command == DSMSG_ReadFile));

    if ((io_result == DS_IONoError) && (err != DS_NoError)) {
        io_result = DS_IOError;
    }

    gTRKCPUState.Default.GPR[3] = (DefaultType)io_result;

    if (command == DSMSG_ReadFile) {
        TRK_flush_cache((u32)gTRKCPUState.Default.GPR[6], *length);
    }

    gTRKCPUState.Default.PC += 4;
    return err;
}

DSError TRKTargetFlushCache(u8 arg0, u32 arg1, u32 arg2) {
    if (arg1 < arg2) {
        TRK_flush_cache(arg1, arg2 - arg1);
        return DS_NoError;
    }

    return DS_InvalidMemory;
}

BOOL TRKTargetStopped(void) {
    return gTRKState.isStopped;
}

void TRKTargetSetStopped(unsigned int val) {
    gTRKState.isStopped = val;
}

DSError TRKTargetStop(void) {
    TRKTargetSetStopped(TRUE);
    return DS_NoError;
}

DSError TRKPPCAccessSPR(void* srcDestPtr, u32 spr, BOOL read) {
    InstructionType instructionData[] = { INSTR_NOP, INSTR_NOP, INSTR_NOP,
                                          INSTR_NOP, INSTR_NOP };

    if (read) {
        instructionData[0] = INSTR_MFSPR(4, spr);
        instructionData[1] = INSTR_STW(4, 0, 3);
    } else {
        instructionData[0] = INSTR_LWZ(4, 0, 3);
        instructionData[1] = INSTR_MTSPR(spr, 4);
    }

    return TRKPPCAccessSpecialReg(srcDestPtr, instructionData, read);
}

DSError TRKPPCAccessPairedSingleRegister(void* srcDestPtr, u32 psr, BOOL read) {
    InstructionType instructionData[] = { INSTR_NOP, INSTR_NOP, INSTR_NOP,
                                          INSTR_NOP, INSTR_NOP };

    if (read) {
        instructionData[0] = INSTR_PSQ_ST(psr, 0, 3, 0, 0);
    } else {
        instructionData[0] = INSTR_PSQ_L(psr, 0, 3, 0, 0);
    }

    return TRKPPCAccessSpecialReg(srcDestPtr, instructionData, read);
}

#define FP_FPSCR_ACCESS 32
#define FP_FPECR_ACCESS 33

DSError TRKPPCAccessFPRegister(void* srcDestPtr, u32 fpr, BOOL read) {
    DSError error = DS_NoError;
    InstructionType instructionData1[] = { INSTR_NOP, INSTR_NOP, INSTR_NOP,
                                           INSTR_NOP, INSTR_NOP };

    if (fpr < FP_FPSCR_ACCESS) {
        if (read) {
            instructionData1[0] = INSTR_STFD(fpr, 0, 3);
        } else {
            instructionData1[0] = INSTR_LFD(fpr, 0, 3);
        }

        error = TRKPPCAccessSpecialReg(srcDestPtr, instructionData1, read);
    } else if (fpr == FP_FPSCR_ACCESS) {
        if (read) {
            instructionData1[0] = 0xD8240000;
            instructionData1[1] = 0xFC20048E;
            instructionData1[2] = 0xD8230000;
            instructionData1[3] = 0xC8240000;
        } else {
            instructionData1[0] = 0xD8240000;
            instructionData1[1] = 0xD8230000;
            instructionData1[2] = 0xFDFE0D8E;
            instructionData1[3] = 0xC8240000;
        }

        error = TRKPPCAccessSpecialReg(srcDestPtr, instructionData1, read);
        *(u64*)srcDestPtr &= 0xFFFFFFFF;
    } else if (fpr == FP_FPECR_ACCESS) {
        if (!read) {
            *(u32*)srcDestPtr = *(u32*)((u32)srcDestPtr + 4);
        }

        error = TRKPPCAccessSPR(srcDestPtr, SPR_FPECR, read);

        if (read) {
            DSFetch_u64(srcDestPtr) = DSFetch_u32(srcDestPtr) & 0xFFFFFFFFLL;
        }
    }

    return error;
}

DSError TRKPPCAccessSpecialReg(void* srcDestPtr, u32* instructionData, BOOL read) {
    instructionData[4] = INSTR_BLR;
    TRK_flush_cache((u32)instructionData, 0x14);
    ((RegAccessFunc)instructionData)(srcDestPtr, &TRKvalue128_temp);
    return DS_NoError;
}

void TRKTargetSetInputPendingPtr(void* ptr) {
    gTRKState.inputPendingPtr = ptr;
}
