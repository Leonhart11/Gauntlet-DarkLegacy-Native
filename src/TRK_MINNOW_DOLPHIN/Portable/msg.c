/* TRK_MINNOW_DOLPHIN/Portable/msg.c: 0x800DEE80-0x800DEEA8. Split from src/auto/text_800DE928.c by address (file boundaries from sabishii-bit's Gauntlet decomp). */
#include "common.h"
typedef struct TRKBuffer {
    /* 0x00 */ u32 mutex;
    /* 0x04 */ s32 isInUse;
    /* 0x08 */ u32 length;
    /* 0x0C */ u32 position;
    /* 0x10 */ u8 data[0x880];
} TRKBuffer;
s32 TRK_WriteUARTN(void *data, u32 length);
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
s32 TRKMessageSend(TRKBuffer *buf) {
    return TRK_WriteUARTN(buf->data, buf->length);
}
