/* TRK_MINNOW_DOLPHIN/Portable/support.c: 0x800E0BC0-0x800E103C. Split from src/auto/text_800DE928.c by address (file boundaries from sabishii-bit's Gauntlet decomp). */
#include "common.h"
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
s32 TRKReadBuffer1_ui16(void *buffer, u16 *data);
s32 TRKRequestSend(TRKBuffer *buf, s32 *replyBufID, s32 arg2, s32 arg3, s32 arg4);
s32 TRKAppendBuffer1_ui32(void *buffer, u32 data);
s32 TRKReadBuffer1_ui8(void *buffer, u8 *data);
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
#pragma pop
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
s32 TRKAppendBuffer1_ui16(void *buffer, u16 data);
#pragma scheduling 750
s32 TRKAppendBuffer1_ui32(void *buffer, u32 data);
#pragma scheduling reset
#pragma scheduling 750
s32 TRKAppendBuffer_ui8(void *buffer, const u8 *data, s32 count);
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
#pragma pop
#pragma scheduling reset
#pragma push
#pragma scheduling 603
#pragma pop
s32 TRKReadBuffer_ui8(void *buffer, u8 *data, s32 count);
#pragma push
#pragma scheduling 603
#pragma pop
#pragma push
#pragma dont_inline on
#pragma scheduling 7400
s32 TRKTestForPacket(void);
void TRKProcessInput(s32 bufID);
s32 TRKSetBufferPosition(void *arg0, u32 arg1);
#pragma push
#pragma scheduling 603
#pragma push
#pragma scheduling 603
void TRKProcessInput(s32 bufID);
#pragma pop
#pragma dont_inline on
#pragma scheduling 603
#pragma push
#pragma scheduling 603
#pragma pop
#pragma scheduling reset
#pragma push
#pragma scheduling 401
#pragma pop
#pragma push
#pragma scheduling 603
#pragma pop
#pragma push
#pragma dont_inline off
#pragma scheduling 603
#pragma push
#pragma scheduling 603
#pragma pop
#pragma push
#pragma scheduling 603
#pragma pop
#pragma pop
#pragma dont_inline on
#pragma push
#pragma dont_inline on
#pragma push
#pragma dont_inline on
#pragma scheduling 603
#pragma pop
#pragma push
#pragma scheduling 750
#pragma pop
#pragma pop
#pragma dont_inline reset
#pragma dont_inline on
#pragma push
#pragma dont_inline off
#pragma optimize_for_size off
s32 TRKSuppAccessFile(u32 file_handle, u8 *data, u32 *count, u8 *io_result, BOOL need_reply, BOOL read) {
    TRKBuffer *replyBuffer;
    s32 replyBufferId;
    u32 length;
    TRKBuffer *buffer;
    s32 bufferId;
    s32 error;
    u32 i;
    u16 replyLength;
    u8 replyIOResult;
    BOOL exit;

    if (data == NULL || *count == 0) {
        return 2;
    }

    exit = FALSE;
    *io_result = 0;
    i = 0;
    error = 0;
    while (!exit && i < *count && error == 0 && *io_result == 0) {
        if (*count - i > 0x800) {
            length = 0x800;
        } else {
            length = *count - i;
        }

        error = TRKGetFreeBuffer(&bufferId, &buffer);

        if (error == 0) {
            error = TRKAppendBuffer1_ui8(buffer, read ? 0xD1 : 0xD0);
        }

        if (error == 0) {
            error = TRKAppendBuffer1_ui32(buffer, file_handle);
        }

        if (error == 0) {
            error = TRKAppendBuffer1_ui16(buffer, length);
        }

        if (!read && error == 0) {
            error = TRKAppendBuffer_ui8(buffer, data + i, length);
        }

        if (error == 0) {
            if (need_reply) {
                replyLength = 0;
                replyIOResult = 0;

                error = TRKRequestSend(buffer, &replyBufferId, read ? 5 : 5, 3,
                                        !(read && file_handle == 0));

                if (error == 0) {
                    replyBuffer = TRKGetBuffer(replyBufferId);
                    TRKSetBufferPosition(replyBuffer, 2);
                }

                if (error == 0) {
                    error = TRKReadBuffer1_ui8(replyBuffer, &replyIOResult);
                }

                if (error == 0) {
                    error = TRKReadBuffer1_ui16(replyBuffer, &replyLength);
                }

                if (read && error == 0) {
                    if (replyBuffer->length != replyLength + 5) {
                        replyLength = replyBuffer->length - 5;
                        if (replyIOResult == 0) {
                            replyIOResult = 1;
                        }
                    }

                    if (replyLength <= length) {
                        error = TRKReadBuffer_ui8(replyBuffer, data + i, replyLength);
                    }
                }

                if (replyLength != length) {
                    if ((!read || replyLength >= length) && replyIOResult == 0) {
                        replyIOResult = 1;
                    }
                    length = replyLength;
                    exit = TRUE;
                }

                *io_result = replyIOResult;
                TRKReleaseBuffer(replyBufferId);
            } else {
                error = TRKMessageSend(buffer);
            }
        }

        TRKReleaseBuffer(bufferId);
        i += length;
    }

    *count = i;
    return error;
}
#pragma pop
#pragma push
#pragma dont_inline on
#pragma optimize_for_size on
s32 TRKRequestSend(TRKBuffer *buf, s32 *replyBufID, s32 arg2, s32 arg3, s32 arg4) {
    s32 error = 0;
    TRKBuffer *buffer;
    u32 timer;
    s32 tries;
    u8 msg_error;
    u8 msg_command;
    BOOL badReply = TRUE;
    s32 id;

    *replyBufID = -1;

    for (tries = arg3 + 1; tries != 0 && *replyBufID == -1 && error == 0; tries--) {
        error = TRKMessageSend(buf);
        if (error == 0) {
            if (arg4) {
                timer = 0;
            }

            while (TRUE) {
                do {
                    *replyBufID = TRKTestForPacket();
                    id = *replyBufID;
                    if (id != -1) {
                        break;
                    }
                } while (!arg4 || ++timer < 79999980);

                if (id == -1) {
                    break;
                }

                badReply = FALSE;

                buffer = TRKGetBuffer(id);
                TRKSetBufferPosition(buffer, 0);
                if ((error = TRKReadBuffer1_ui8(buffer, &msg_command)) != 0) {
                    break;
                }

                if (msg_command >= 0x80) {
                    break;
                }

                TRKProcessInput(*replyBufID);
                *replyBufID = -1;
            }

            if (*replyBufID != -1) {
                if (buffer->length < arg2) {
                    badReply = TRUE;
                }
                if (error == 0 && !badReply) {
                    error = TRKReadBuffer1_ui8(buffer, &msg_error);
                }
                if (error == 0 && !badReply) {
                    if (msg_command != 0x80 || msg_error != 0) {
                        badReply = TRUE;
                    }
                }
                if (error != 0 || badReply) {
                    TRKReleaseBuffer(*replyBufID);
                    *replyBufID = -1;
                }
            }
        }
    }

    if (*replyBufID == -1) {
        error = 0x800;
    }

    return error;
}
