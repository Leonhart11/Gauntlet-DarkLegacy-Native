/* TRK_MINNOW_DOLPHIN/Portable/nubevent.c: 0x800DEA90-0x800DECEC. Split from src/auto/text_800DE928.c by address (file boundaries from sabishii-bit's Gauntlet decomp). */
#include "common.h"
typedef struct TRKEvent {
    /* 0x00 */ u8 eventType;
    /* 0x04 */ u32 eventID;
    /* 0x08 */ s32 msgBufID;
} TRKEvent;
typedef struct TRKEventQueue {
    /* 0x00 */ u8 unk_0x0[4];
    /* 0x04 */ s32 count;
    /* 0x08 */ s32 next;
    /* 0x0C */ TRKEvent events[2];
    /* 0x24 */ u32 eventID;
} TRKEventQueue;
s32 TRKPostEvent(TRKEvent *event);
TRKEventQueue gTRKEventQueue;
s32 TRKGetNextEvent(TRKEvent *event);
void TRKDestructEvent(TRKEvent *event);
s32 TRKInitializeMutex(void *mutex);
s32 TRKAcquireMutex(void *mutex);
s32 TRKReleaseMutex(void *mutex);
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
s32 TRKInitializeEventQueue(void) {
    TRKInitializeMutex(&gTRKEventQueue);
    TRKAcquireMutex(&gTRKEventQueue);
    gTRKEventQueue.count = 0;
    gTRKEventQueue.next = 0;
    gTRKEventQueue.eventID = 0x100;
    TRKReleaseMutex(&gTRKEventQueue);
    return 0;
}
#pragma pop
void *TRK_memcpy(void *dst, const void *src, u32 n);
void TRKReleaseBuffer(s32 bufID);
void TRKCopyEvent(TRKEvent *dstEvent, const TRKEvent *srcEvent);
void TRKCopyEvent(TRKEvent *dstEvent, const TRKEvent *srcEvent) {
    TRK_memcpy(dstEvent, srcEvent, sizeof(TRKEvent));
}
#pragma push
#pragma dont_inline on
s32 TRKGetNextEvent(TRKEvent *event) {
    s32 status = 0;

    TRKAcquireMutex(&gTRKEventQueue);
    if (gTRKEventQueue.count > 0) {
        TRKCopyEvent(event, &gTRKEventQueue.events[gTRKEventQueue.next]);
        gTRKEventQueue.count--;
        gTRKEventQueue.next++;
        if (gTRKEventQueue.next == 2) {
            gTRKEventQueue.next = 0;
        }
        status = 1;
    }
    TRKReleaseMutex(&gTRKEventQueue);
    return status;
}
#pragma pop
#pragma push
#pragma dont_inline on
s32 TRKPostEvent(TRKEvent *event) {
    s32 ret = 0;
    s32 nextEventID;

    TRKAcquireMutex(&gTRKEventQueue);
    if (gTRKEventQueue.count == 2) {
        ret = 0x100;
    } else {
        nextEventID = (gTRKEventQueue.next + gTRKEventQueue.count) % 2;
        TRKCopyEvent(&gTRKEventQueue.events[nextEventID], event);
        gTRKEventQueue.events[nextEventID].eventID = gTRKEventQueue.eventID;
        gTRKEventQueue.eventID++;
        if (gTRKEventQueue.eventID < 0x100) {
            gTRKEventQueue.eventID = 0x100;
        }
        gTRKEventQueue.count++;
    }
    TRKReleaseMutex(&gTRKEventQueue);
    return ret;
}
#pragma pop
void TRKConstructEvent(void *arg0, s8 arg1) {
    M2C_FIELD(arg0, s8 *, 0) = arg1;
    M2C_FIELD(arg0, s32 *, 4) = 0;
    M2C_FIELD(arg0, s32 *, 8) = -1;
}
#pragma push
#pragma scheduling 401
void TRKDestructEvent(TRKEvent *event) {
    TRKReleaseBuffer(event->msgBufID);
}
