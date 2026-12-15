/* TRK_MINNOW_DOLPHIN/Portable/msghndlr.c: 0x800DF954-0x800E0BC0. Split from src/auto/text_800DE928.c by address (file boundaries from sabishii-bit's Gauntlet decomp). */
#include "common.h"
typedef struct TRKEvent {
    /* 0x00 */ u8 eventType;
    /* 0x04 */ u32 eventID;
    /* 0x08 */ s32 msgBufID;
} TRKEvent;
typedef struct TRKBuffer {
    /* 0x00 */ u32 mutex;
    /* 0x04 */ s32 isInUse;
    /* 0x08 */ u32 length;
    /* 0x0C */ u32 position;
    /* 0x10 */ u8 data[0x880];
} TRKBuffer;
static inline s32 TRKAppendBuffer1_ui8(TRKBuffer *buf, const u8 data) {
    if (buf->position >= 0x880) {
        return 0x301;
    }
    buf->data[buf->position++] = data;
    buf->length++;
    return 0;
}
s32 TRKResetBuffer(void *buffer, s32 arg1);
s32 TRKReadBuffer1_ui16(void *buffer, u16 *data);
s32 TRKReadBuffer(void *buffer, void *data, u32 length);
s32 TRKReadBuffer1_ui8(void *buffer, u8 *data);
s32 TRKReadBuffer1_ui32(void *buffer, u32 *data);
s32 TRKTargetFlushCache(u8 options, u32 start, u32 end);
s32 TRKPostEvent(TRKEvent *event);
s32 TRKTargetStopped(void);
s32 TRKTargetContinue(void);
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
#pragma scheduling reset
#pragma scheduling 401
#pragma scheduling reset
#pragma push
#pragma scheduling 750
#pragma pop
s32 TRKMessageSend(TRKBuffer *buf);
#pragma push
#pragma dont_inline on
#pragma pop
#pragma push
#pragma dont_inline on
#pragma scheduling 603
#pragma pop
#pragma push
#pragma scheduling 603
#pragma scheduling reset
#pragma pop
#pragma scheduling 750
s32 TRKResetBuffer(void *buffer, s32 arg1);
#pragma scheduling reset
s32 TRKSetBufferPosition(void *arg0, u32 arg1);
#pragma push
#pragma dont_inline on
s32 TRKAppendBuffer(TRKBuffer *buf, const void *data, u32 length);
#pragma pop
#pragma push
#pragma exceptions on
#pragma scheduling 750
s32 TRKReadBuffer(void *buffer, void *data, u32 length);
#pragma pop
s32 TRKAppendBuffer1_ui16(void *buffer, u16 data);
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
s32 TRKReadBuffer1_ui16(void *buf, u16 *out);
#pragma pop
s32 TRKReadBuffer1_ui32(void *buffer, u32 *data);
#pragma pop
#pragma scheduling reset
#pragma push
#pragma scheduling 603
#pragma pop
#pragma push
#pragma scheduling 603
#pragma pop
s32 TRKStandardACK(void *buffer, s32 command, s32 error);
#pragma push
#pragma dont_inline on
#pragma scheduling 7400
s32 TRKSetBufferPosition(void *arg0, u32 arg1);
#pragma push
#pragma scheduling 603
#pragma push
#pragma scheduling 603
#pragma pop
#pragma dont_inline on
#pragma scheduling 603
#pragma push
#pragma scheduling 603
void TRKMessageIntoReply(TRKBuffer *b, u8 commandId, u8 replyError) {
    TRKResetBuffer(b, 1);

    if (b->position < 0x880) {
        b->data[b->position++] = commandId;
        b->length++;
    }

    if (b->position < 0x880) {
        b->data[b->position++] = replyError;
        b->length++;
    }
}
#pragma pop
s32 TRKSendACK(TRKBuffer *buffer) {
    s32 n = 3;
    s32 r;

    do {
        r = TRKMessageSend(buffer);
        n--;
    } while (r != 0 && n > 0);
    return r;
}
#pragma scheduling reset
s32 TRKStandardACK(void *buffer, s32 command, s32 error) {
    void TRKMessageIntoReply(void *, s32, s32);
    s32 TRKSendACK(void *);

    TRKMessageIntoReply(buffer, command, error);
    return TRKSendACK(buffer);
}
#pragma push
#pragma scheduling 401
s32 TRKDoUnsupported(void *buffer) {
    return TRKStandardACK(buffer, 0x80, 0x10);
}
#pragma pop
s32 TRKDoConnect(void *buffer) {
    return TRKStandardACK(buffer, 0x80, 0);
}
#pragma push
#pragma scheduling 603
s32 TRKDoDisconnect(void *buffer) {
    s32 error = TRKStandardACK(buffer, 0x80, 0);

    if (error == 0) {
        TRKEvent event;

        TRKConstructEvent(&event, 1);
        TRKPostEvent(&event);
    }
    return error;
}
s32 TRKDoReset(void *p) {
    TRKStandardACK(p, 0x80, 0);
    __TRK_reset();
    return 0;
}
#pragma pop
#pragma push
#pragma dont_inline off
#pragma scheduling 603
s32 TRKTargetVersions(void *arg0);
#pragma push
#pragma scheduling 603
s32 TRKDoVersions(TRKBuffer *buf) {
    typedef struct DSVersionsRef {
        u8 kernelMajor;
        u8 kernelMinor;
        u8 protocolMajor;
        u8 protocolMinor;
    } DSVersionsRef;
    DSVersionsRef version;
    s32 error;

    if (buf->length != 1) {
        return TRKStandardACK(buf, 0x80, 2);
    }

    TRKMessageIntoReply(buf, 0x80, 0);
    error = TRKTargetVersions(&version);

    if (error == 0) {
        error = TRKAppendBuffer1_ui8(buf, version.kernelMajor);
    }

    if (error == 0) {
        error = TRKAppendBuffer1_ui8(buf, version.kernelMinor);
    }

    if (error == 0) {
        error = TRKAppendBuffer1_ui8(buf, version.protocolMajor);
    }

    if (error == 0) {
        error = TRKAppendBuffer1_ui8(buf, version.protocolMinor);
    }

    if (error != 0) {
        return TRKStandardACK(buf, 0x80, 3);
    }

    return TRKSendACK(buf);
}
#pragma pop
s32 TRKTargetSupportMask(u8 *mask);
s32 TRKDoSupportMask(TRKBuffer *buffer) {
    u8 mask[32];
    s32 error;

    if (buffer->length != 1) {
        return TRKStandardACK(buffer, 0x80, 2);
    }
    TRKMessageIntoReply(buffer, 0x80, 0);
    error = TRKTargetSupportMask(mask);
    if (error == 0) {
        error = TRKAppendBuffer(buffer, mask, 0x20);
    }
    if (error == 0) {
        if (buffer->position >= 0x880) {
            error = 0x301;
        } else {
            buffer->data[buffer->position++] = 2;
            error = 0;
            buffer->length++;
        }
    }
    if (error != 0) {
        return TRKStandardACK(buffer, 0x80, 3);
    }
    return TRKSendACK(buffer);
}
#pragma push
#pragma scheduling 603
s32 TRKDoCPUType(TRKBuffer *buf) {
    typedef struct DSCPUTypeRef {
        u8 cpuMajor;
        u8 cpuMinor;
        u8 bigEndian;
        u8 defaultTypeSize;
        u8 fpTypeSize;
        u8 extended1TypeSize;
        u8 extended2TypeSize;
    } DSCPUTypeRef;
    s32 TRKTargetCPUType(u8 *version);
    s32 error;
    DSCPUTypeRef type;

    if (buf->length != 1) {
        return TRKStandardACK(buf, 0x80, 2);
    }

    TRKMessageIntoReply(buf, 0x80, 0);
    error = TRKTargetCPUType((u8 *)&type);

    if (error == 0) {
        error = TRKAppendBuffer1_ui8(buf, type.cpuMajor);
    }

    if (error == 0) {
        error = TRKAppendBuffer1_ui8(buf, type.cpuMinor);
    }

    if (error == 0) {
        error = TRKAppendBuffer1_ui8(buf, type.bigEndian);
    }

    if (error == 0) {
        error = TRKAppendBuffer1_ui8(buf, type.defaultTypeSize);
    }

    if (error == 0) {
        error = TRKAppendBuffer1_ui8(buf, type.fpTypeSize);
    }

    if (error == 0) {
        error = TRKAppendBuffer1_ui8(buf, type.extended1TypeSize);
    }

    if (error == 0) {
        error = TRKAppendBuffer1_ui8(buf, type.extended2TypeSize);
    }

    if (error != 0) {
        return TRKStandardACK(buf, 0x80, 3);
    }

    return TRKSendACK(buf);
}
#pragma pop
s32 TRKDoReadMemory(TRKBuffer *b) {
    s32 TRKReadBuffer1_ui16(void *buffer, u16 *data);
    s32 TRKMessageIntoReply(void *buffer, s32 command, s32 error);
    s32 TRKSendACK(void *buffer);
    s32 TRKTargetAccessMemory(void *data, u32 start, u32 *length, s32 accessType, s32 read);
    s32 TRKAppendBuffer1_ui16(void *buffer, u16 data);
    s32 error;
    s32 replyError;
    u8 tempBuf[0x800];
    u32 length;
    u32 msg_start;
    u16 msg_length;
    u8 msg_options;
    u8 msg_command;

    if (b->length != 8) {
        return TRKStandardACK(b, 0x80, 2);
    }

    TRKSetBufferPosition(b, 0);
    error = TRKReadBuffer1_ui8(b, &msg_command);
    if (error == 0) {
        error = TRKReadBuffer1_ui8(b, &msg_options);
    }
    if (error == 0) {
        error = TRKReadBuffer1_ui16(b, &msg_length);
    }
    if (error == 0) {
        error = TRKReadBuffer1_ui32(b, &msg_start);
    }

    if (msg_options & 2) {
        return TRKStandardACK(b, 0x80, 0x12);
    }

    if (msg_length > 0x800) {
        return TRKStandardACK(b, 0x80, 0x11);
    }

    TRKMessageIntoReply(b, 0x80, 0);
    if (error == 0) {
        length = (u32)msg_length;
        error = TRKTargetAccessMemory(tempBuf, msg_start, &length, (msg_options & 8) ? 0 : 1, 1);
        msg_length = (u16)length;
        if (error == 0) {
            error = TRKAppendBuffer1_ui16(b, msg_length);
        }
        if (error == 0) {
            error = TRKAppendBuffer(b, tempBuf, length);
        }
    }

    if (error != 0) {
        switch (error) {
        case 0x702:
            replyError = 0x15;
            break;
        case 0x700:
            replyError = 0x13;
            break;
        case 0x701:
        default:
            replyError = 3;
            break;
        }
        return TRKStandardACK(b, 0x80, replyError);
    }
    return TRKSendACK(b);
}
#pragma pop
#pragma dont_inline on
#pragma push
#pragma dont_inline on
void TRKDoWriteMemory(TRKBuffer *b) {
    s32 TRKReadBuffer1_ui16(void *buffer, u16 *data);
    s32 TRKMessageIntoReply(void *buffer, s32 command, s32 error);
    s32 TRKSendACK(void *buffer);
    s32 TRKTargetAccessMemory(void *data, u32 start, u32 *length, s32 accessType, s32 read);
    s32 TRKAppendBuffer1_ui16(void *buffer, u16 data);
    s32 error;
    s32 replyError;
    u8 tempBuf[0x800];
    u32 length;
    u32 msg_start;
    u16 msg_length;
    u8 msg_options;
    u8 msg_command;

    if (b->length <= 8) {
        TRKStandardACK(b, 0x80, 2);
        return;
    }

    TRKSetBufferPosition(b, 0);
    error = TRKReadBuffer1_ui8(b, &msg_command);
    if (error == 0) {
        error = TRKReadBuffer1_ui8(b, &msg_options);
    }
    if (error == 0) {
        error = TRKReadBuffer1_ui16(b, &msg_length);
    }
    if (error == 0) {
        error = TRKReadBuffer1_ui32(b, &msg_start);
    }

    if (msg_options & 2) {
        TRKStandardACK(b, 0x80, 0x12);
        return;
    }

    if (b->length != msg_length + 8 || msg_length > 0x800) {
        TRKStandardACK(b, 0x80, 0x11);
        return;
    }

    if (error == 0) {
        length = (u32)msg_length;
        error = TRKReadBuffer(b, tempBuf, length);
        if (error == 0) {
            error = TRKTargetAccessMemory(tempBuf, msg_start, &length, (msg_options & 8) ? 0 : 1, 0);
        }
        msg_length = (u16)length;
    }

    if (error == 0) {
        TRKMessageIntoReply(b, 0x80, 0);
    }
    if (error == 0) {
        error = TRKAppendBuffer1_ui16(b, msg_length);
    }

    if (error != 0) {
        switch (error) {
        case 0x702:
            replyError = 0x15;
            break;
        case 0x700:
            replyError = 0x13;
            break;
        case 0x701:
        default:
            replyError = 3;
            break;
        }
        TRKStandardACK(b, 0x80, replyError);
    } else {
        TRKSendACK(b);
    }
}
#pragma push
#pragma dont_inline on
#pragma scheduling 603
void TRKDoReadRegisters(TRKBuffer *b) {
    s32 TRKReadBuffer1_ui16(void *buffer, u16 *data);
    s32 TRKMessageIntoReply(void *buffer, s32 command, s32 error);
    s32 TRKSendACK(void *buffer);
    s32 TRKTargetAccessDefault();
    s32 TRKTargetAccessFP();
    s32 TRKTargetAccessExtended1();
    s32 TRKTargetAccessExtended2();
    s32 TRKTargetStopped(void);
    s32 error;
    s32 replyError;
    u32 registersLength;
    u16 msg_lastRegister;
    u16 msg_firstRegister;
    u8 msg_options;
    u8 msg_command;

    if (b->length != 6) {
        TRKStandardACK(b, 0x80, 2);
        return;
    }

    TRKSetBufferPosition(b, 0);
    error = TRKReadBuffer1_ui8(b, &msg_command);
    if (error == 0) {
        error = TRKReadBuffer1_ui8(b, &msg_options);
    }
    if (error == 0) {
        error = TRKReadBuffer1_ui16(b, &msg_firstRegister);
    }
    if (error == 0) {
        error = TRKReadBuffer1_ui16(b, &msg_lastRegister);
    }

    if (TRKTargetStopped() == 0) {
        TRKStandardACK(b, 0x80, 0x16);
        return;
    }

    if (msg_firstRegister > msg_lastRegister) {
        TRKStandardACK(b, 0x80, 0x14);
        return;
    }

    if (error == 0) {
        TRKMessageIntoReply(b, 0x80, 0);
    }

    switch (msg_options & 7) {
    case 0:
        error = TRKTargetAccessDefault(msg_firstRegister, msg_lastRegister, b, &registersLength, 1);
        break;
    case 1:
        error = TRKTargetAccessFP(msg_firstRegister, msg_lastRegister, b, &registersLength, 1);
        break;
    case 2:
        error = TRKTargetAccessExtended1(msg_firstRegister, msg_lastRegister, b, &registersLength, 1);
        break;
    case 3:
        error = TRKTargetAccessExtended2(msg_firstRegister, msg_lastRegister, b, &registersLength, 1);
        break;
    default:
        error = 0x703;
        break;
    }

    if (error != 0) {
        switch (error) {
        case 0x703:
            replyError = 0x12;
            break;
        case 0x701:
            replyError = 0x14;
            break;
        case 0x702:
            replyError = 0x15;
            break;
        default:
            replyError = 3;
            break;
        }
        TRKStandardACK(b, 0x80, replyError);
    } else {
        TRKSendACK(b);
    }
}
#pragma pop
void TRKDoWriteRegisters(void *b) {
    s32 TRKTargetAccessDefault(u32 firstRegister, u32 lastRegister, void *b, u32 *registersLengthPtr, s32 read);
    s32 TRKTargetAccessFP(u32 firstRegister, u32 lastRegister, void *b, u32 *registersLengthPtr, s32 read);
    s32 TRKTargetAccessExtended1(u32 firstRegister, u32 lastRegister, void *b, u32 *registersLengthPtr, s32 read);
    s32 TRKTargetAccessExtended2(u32 firstRegister, u32 lastRegister, void *b, u32 *registersLengthPtr, s32 read);
    s32 TRKTargetStopped(void);
    s32 error;
    s32 replyError;
    u32 registersLength;
    u16 msg_lastRegister;
    u16 msg_firstRegister;
    u8 msg_options;
    u8 msg_command;

    if (*(u32 *)((u8 *)b + 8) <= 6) {
        TRKStandardACK(b, 0x80, 2);
        return;
    }

    TRKSetBufferPosition(b, 0);
    error = TRKReadBuffer1_ui8(b, &msg_command);
    if (error == 0) {
        error = TRKReadBuffer1_ui8(b, &msg_options);
    }
    if (error == 0) {
        error = TRKReadBuffer1_ui16(b, &msg_firstRegister);
    }
    if (error == 0) {
        error = TRKReadBuffer1_ui16(b, &msg_lastRegister);
    }

    if (TRKTargetStopped() == 0) {
        TRKStandardACK(b, 0x80, 0x16);
        return;
    }

    if (msg_firstRegister > msg_lastRegister) {
        TRKStandardACK(b, 0x80, 0x14);
        return;
    }

    switch (msg_options) {
    case 0:
        error = TRKTargetAccessDefault(msg_firstRegister, msg_lastRegister, b, &registersLength, 0);
        break;
    case 1:
        error = TRKTargetAccessFP(msg_firstRegister, msg_lastRegister, b, &registersLength, 0);
        break;
    case 2:
        error = TRKTargetAccessExtended1(msg_firstRegister, msg_lastRegister, b, &registersLength, 0);
        break;
    case 3:
        error = TRKTargetAccessExtended2(msg_firstRegister, msg_lastRegister, b, &registersLength, 0);
        break;
    default:
        error = 0x703;
        break;
    }

    if (error == 0) {
        TRKMessageIntoReply(b, 0x80, 0);
    }

    if (error != 0) {
        switch (error) {
        case 0x703:
            replyError = 0x12;
            break;
        case 0x701:
            replyError = 0x14;
            break;
        case 0x302:
            replyError = 2;
            break;
        case 0x702:
            replyError = 0x15;
            break;
        default:
            replyError = 3;
            break;
        }
        TRKStandardACK(b, 0x80, replyError);
    } else {
        TRKSendACK(b);
    }
}
#pragma push
#pragma scheduling 750
s32 TRKDoFlushCache(TRKBuffer *buffer) {
    u32 end;
    u32 start;
    u8 options;
    u8 command;
    s32 error;

    if (buffer->length != 10) {
        return TRKStandardACK(buffer, 0x80, 2);
    }

    TRKSetBufferPosition(buffer, 0);
    error = TRKReadBuffer1_ui8(buffer, &command);
    if (error == 0) {
        error = TRKReadBuffer1_ui8(buffer, &options);
    }
    if (error == 0) {
        error = TRKReadBuffer1_ui32(buffer, &start);
    }
    if (error == 0) {
        error = TRKReadBuffer1_ui32(buffer, &end);
    }

    if (TRKTargetStopped() == 0) {
        return TRKStandardACK(buffer, 0x80, 0x16);
    }
    if (start > end) {
        return TRKStandardACK(buffer, 0x80, 0x13);
    }

    if (error == 0) {
        error = TRKTargetFlushCache(options, start, end);
    }
    if (error == 0) {
        TRKMessageIntoReply(buffer, 0x80, 0);
    }

    if (error != 0) {
        s32 reply;
        switch (error) {
        case 0x703:
            reply = 0x12;
            break;
        default:
            reply = 3;
            break;
        }
        return TRKStandardACK(buffer, 0x80, reply);
    }
    return TRKSendACK(buffer);
}
#pragma pop
#pragma pop
#pragma dont_inline reset
s32 TRKDoContinue(void* buffer) {
    s32 TRKStandardACK(void*, s32, s32);
    s32 TRKTargetStopped(void);
    s32 TRKTargetContinue(void);
    s32 error;

    if (TRKTargetStopped() == 0) {
        error = TRKStandardACK(buffer, 0x80, 0x16);
    } else {
        error = TRKStandardACK(buffer, 0x80, 0);
        if (error == 0) {
            error = TRKTargetContinue();
        }
    }
    return error;
}
s32 TRKTargetSingleStep(u32 count, s32 stepOut);
s32 TRKTargetStepOutOfRange(u32 rangeStart, u32 rangeEnd, s32 stepOut);
s32 TRKTargetGetPC(void);
#pragma dont_inline on
s32 TRKDoStep(TRKBuffer *b) {
    struct {
        u8 cmd;
        u8 options;
        u8 count;
        u32 rangeStart;
        u32 rangeEnd;
    } m;
    s32 error;

    if (b->length < 3) {
        return TRKStandardACK(b, 0x80, 2);
    }

    TRKSetBufferPosition(b, 0);
    error = TRKReadBuffer1_ui8(b, &m.cmd);
    if (error == 0) {
        error = TRKReadBuffer1_ui8(b, &m.options);
    }

    if (!TRKTargetStopped()) {
        return TRKStandardACK(b, 0x80, 0x16);
    }

    switch (m.options) {
    case 0:
    case 0x10:
        if (error == 0) {
            error = TRKReadBuffer1_ui8(b, &m.count);
        }
        if (m.count >= 1) {
            break;
        }
        return TRKStandardACK(b, 0x80, 0x11);
    case 1:
    case 0x11:
        if (b->length != 10) {
            return TRKStandardACK(b, 0x80, 2);
        }
        if (error == 0) {
            error = TRKReadBuffer1_ui32(b, &m.rangeStart);
        }
        if (error == 0) {
            error = TRKReadBuffer1_ui32(b, &m.rangeEnd);
        }
        {
            u32 pc = TRKTargetGetPC();
            if (pc >= m.rangeStart && pc <= m.rangeEnd) {
                break;
            }
        }
        return TRKStandardACK(b, 0x80, 0x11);
    default:
        return TRKStandardACK(b, 0x80, 0x12);
    }

    error = TRKStandardACK(b, 0x80, 0);
    if (error == 0) {
        switch (m.options) {
        case 0:
        case 0x10:
            error = TRKTargetSingleStep(m.count, m.options == 0x10);
            break;
        case 1:
        case 0x11:
            error = TRKTargetStepOutOfRange(m.rangeStart, m.rangeEnd, m.options == 0x11);
            break;
        }
    }
    return error;
}
s32 TRKDoStop(void* buffer) {
    s32 TRKStandardACK(void*, s32, s32);
    s32 TRKTargetStop(void);
    s32 error;

    if (TRKTargetStop() == 0) {
        error = TRKStandardACK(buffer, 0x80, 0);
    } else {
        error = TRKStandardACK(buffer, 0x80, 1);
    }
    return error;
}
