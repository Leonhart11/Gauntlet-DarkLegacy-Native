#ifndef GAME_SYS_CARDUTIL_H
#define GAME_SYS_CARDUTIL_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Memory-card commands, posted to the worker thread started by cardStart. */
s32 cardInit(void);
void cardExit(void);
void cardStart(void* stack, u32 stackSize, s32 priority);
s32 cardWaitResult(void);
s32 cardWriteFile(s32 chan, void* stat, void* data); /* stat: the CARDStat to create */
s32 cardReadFile(s32 chan, s32 fileNo, void* data);
s32 cardFormat(s32 chan);
s32 cardLoadFile(s32 chan, void* data);
s32 cardUnmount(s32 chan);
s32 cardMount(s32 chan, void* workArea, void (*detachCb)(s32, s32));
s32 cardGetResult(void);
s32 cardGetTotalBytes(void);
s32 cardGetFreeFiles(void);
s32 cardGetUsedPercent(void);
s32 cardGetFreeBytes(void);
void cardUnlock(void);
s32 cardLock(void);

#ifdef __cplusplus
}
#endif

#endif
