/* TRK_MINNOW_DOLPHIN/Portable/serpoll.c: 0x800DF6F0-0x800DF8B8. Split from src/auto/text_800DE928.c by address (file boundaries from sabishii-bit's Gauntlet decomp). */
#include "common.h"
typedef struct TRKEvent {
    /* 0x00 */ u8 eventType;
    /* 0x04 */ u32 eventID;
    /* 0x08 */ s32 msgBufID;
} TRKEvent;
typedef struct TRKFramingState {
    /* 0x00 */ s32 msgBufID;
    /* 0x04 */ void *buffer;
    /* 0x08 */ u8 receiveState;
    /* 0x0C */ s32 isEscape;
    /* 0x10 */ u8 fcsType;
} TRKFramingState;
typedef struct TRKBuffer {
    /* 0x00 */ u32 mutex;
    /* 0x04 */ s32 isInUse;
    /* 0x08 */ u32 length;
    /* 0x0C */ u32 position;
    /* 0x10 */ u8 data[0x880];
} TRKBuffer;
void* gTRKInputPendingPtr;
TRKFramingState gTRKFramingState;
s32 TRKReadBuffer1_ui8(void *buffer, u8 *data);
s32 TRKPostEvent(TRKEvent *event);
void TRKGetInput(void);
void *TRKGetBuffer(s32 bufID);
#pragma scheduling off
#pragma scheduling reset
#pragma push
#pragma scheduling off
#pragma pop
#pragma push
#pragma dont_inline on
#pragma pop
#pragma push
#pragma scheduling 603
#pragma pop
void TRKReleaseBuffer(s32 bufID);
#pragma push
#pragma dont_inline on
#pragma pop
#pragma push
#pragma dont_inline on
s32 TRKPostEvent(TRKEvent *event);
#pragma pop
void TRKConstructEvent(void *arg0, s8 arg1);
#pragma push
#pragma scheduling 401
#pragma pop
s32 TRKInitializeSerialHandler(void);
#pragma scheduling reset
s32 TRKTerminateSerialHandler(void);
#pragma scheduling 401
#pragma scheduling reset
#pragma push
#pragma scheduling 750
#pragma pop
#pragma push
#pragma dont_inline on
#pragma pop
#pragma push
#pragma dont_inline on
#pragma scheduling 603
#pragma pop
#pragma push
#pragma scheduling 603
s32 TRKGetFreeBuffer(s32 *bufID, TRKBuffer **outBuf);
#pragma scheduling reset
#pragma pop
void *TRKGetBuffer(s32 bufID);
void TRKReleaseBuffer(s32 bufID);
#pragma scheduling 750
#pragma scheduling reset
s32 TRKSetBufferPosition(void *arg0, u32 arg1);
#pragma push
#pragma dont_inline on
#pragma pop
#pragma push
#pragma exceptions on
#pragma scheduling 750
#pragma pop
#pragma scheduling 750
#pragma scheduling reset
#pragma scheduling 750
#pragma push
#pragma scheduling 603
#pragma pop
#pragma push
#pragma scheduling 603
s32 TRKReadBuffer1_ui8(void *buffer, u8 *data);
#pragma push
#pragma scheduling 750
#pragma pop
#pragma pop
#pragma scheduling reset
#pragma push
#pragma scheduling 603
#pragma pop
#pragma push
#pragma scheduling 603
#pragma pop
s32 TRKPollUART(void);
s32 TRK_ReadUARTN();
s32 TRKStandardACK(void *buffer, s32 command, s32 error);
#pragma push
#pragma dont_inline on
#pragma scheduling 7400
s32 TRKTestForPacket(void) {
    s32 bytes;
    s32 batch;
    TRKBuffer *buf;
    s32 bufID;

    bytes = TRKPollUART();
    if (bytes > 0) {
        TRKGetFreeBuffer(&bufID, &buf);
        if (bytes > 0x880) {
            for (; bytes > 0; bytes -= batch) {
                batch = bytes > 0x880 ? 0x880 : bytes;
                TRK_ReadUARTN(buf->data, batch);
            }
            TRKStandardACK(buf, 0xFF, 6);
        } else if (TRK_ReadUARTN(buf->data, bytes) == 0) {
            buf->length = bytes;
            return bufID;
        }
    }
    if (bufID != -1) {
        TRKReleaseBuffer(bufID);
    }
    return -1;
}
void TRKProcessInput(s32 bufID);
s32 TRKSetBufferPosition(void *arg0, u32 arg1);
#pragma push
#pragma scheduling 603
void TRKGetInput(void) {
    TRKBuffer *msgbuffer;
    s32 bufID;
    u8 command;

    bufID = TRKTestForPacket();

    if (bufID != -1) {
        msgbuffer = TRKGetBuffer(bufID);
        TRKSetBufferPosition(msgbuffer, 0);
        TRKReadBuffer1_ui8(msgbuffer, &command);
        if (command < 0x80) {
            TRKProcessInput(bufID);
        } else {
            TRKReleaseBuffer(bufID);
        }
    }
}
#pragma push
#pragma scheduling 603
void TRKProcessInput(s32 bufID) {
    TRKEvent event;

    TRKConstructEvent(&event, 2);
    event.msgBufID = bufID;
    gTRKFramingState.msgBufID = -1;
    TRKPostEvent(&event);
}
#pragma pop
s32 TRKInitializeSerialHandler(void) {
    gTRKFramingState.msgBufID = -1;
    gTRKFramingState.receiveState = 0;
    gTRKFramingState.isEscape = 0;
    return 0;
}
s32 TRKTerminateSerialHandler(void) {
    return 0;
}
