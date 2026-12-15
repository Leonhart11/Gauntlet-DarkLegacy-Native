/* TRK_MINNOW_DOLPHIN/Portable/notify.c: 0x800E1054-0x800E112C. Split from src/auto/text_800DE928.c by address (file boundaries from sabishii-bit's Gauntlet decomp). */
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
s32 TRKRequestSend(TRKBuffer *buf, s32 *replyBufID, s32 arg2, s32 arg3, s32 arg4);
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
void TRKReleaseBuffer(s32 bufID);
#pragma scheduling 750
#pragma scheduling reset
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
#pragma push
#pragma dont_inline on
#pragma scheduling 7400
#pragma push
#pragma scheduling 603
#pragma push
#pragma scheduling 603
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
#pragma pop
#pragma push
#pragma dont_inline on
#pragma optimize_for_size on
s32 TRKRequestSend(TRKBuffer *buf, s32 *replyBufID, s32 arg2, s32 arg3, s32 arg4);
#pragma pop
s32 TRKRequestSend(TRKBuffer *buf, s32 *replyBufID, s32 arg2, s32 arg3, s32 arg4);
s32 TRKTargetAddStopInfo(void *buffer);
s32 TRKTargetAddExceptionInfo(void *buffer);
#pragma push
#pragma dont_inline off
s32 TRKDoNotifyStopped(s32 cmd) {
    s32 result;
    s32 sp8;
    TRKBuffer *buffer;
    s32 spC;

    result = TRKGetFreeBuffer(&spC, &buffer);

    if (result == 0) {
        result = TRKAppendBuffer1_ui8(buffer, cmd);

        if (result == 0) {
            if ((u8)cmd == 0x90) {
                TRKTargetAddStopInfo(buffer);
            } else {
                TRKTargetAddExceptionInfo(buffer);
            }
        }

        result = TRKRequestSend(buffer, &sp8, 2, 3, 1);

        if (result == 0) {
            TRKReleaseBuffer(sp8);
        }

        TRKReleaseBuffer(spC);
    }

    return result;
}
