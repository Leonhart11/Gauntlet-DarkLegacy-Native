#ifndef GAME_SYS_CARDUTIL_H
#define GAME_SYS_CARDUTIL_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* dolphin/card CARDStat (0x6C) */
typedef struct CARDStat {
    char fileName[0x20];   /* 0x00 */
    u32 length;            /* 0x20 */
    u32 time;              /* 0x24 */
    u8 gameName[4];        /* 0x28 */
    u8 company[2];         /* 0x2c */
    u8 bannerFormat;       /* 0x2e */
    u8 __padding;          /* 0x2f alignment */
    u32 iconAddr;          /* 0x30 */
    u16 iconFormat;        /* 0x34 */
    u16 iconSpeed;         /* 0x36 */
    u32 commentAddr;       /* 0x38 */
    u32 offsetBanner;      /* 0x3c */
    u32 offsetBannerTlut;  /* 0x40 */
    u32 offsetIcon[8];     /* 0x44 */
    u32 offsetIconTlut;    /* 0x64 */
    u32 offsetData;        /* 0x68 */
} CARDStat;

/* One in-RAM savegame-directory entry (0x5B40 bytes). The dir table that
 * memcard.c hands to cardDoLoad is an array of these. The first 0x5A00 bytes
 * are the icon/banner/comment/save-data workspace; the metadata trailer keeps
 * the CARD fileNo, a copy of the CARDStat, and the icon animation timeline.
 * The target appends up to six reverse steps after the eight forward steps
 * when bannerFormat bit 2 requests bouncing: both arrays therefore hold 14
 * words. Their bases are 0x5AB4 and 0x5AEC (14 words apart), and the final
 * reverse stores reach 0x5AE8 and 0x5B20. The trailing 0x1C bytes are never
 * accessed. memcard.c allocates 127 of them (0x2D44C0, gCardDirBuf). */
typedef struct CardDirEntry {
    u8 data[0x5A00];      /* 0x0000 icon+banner+comment+save workspace */
    u8 comment[0x40];     /* 0x5A00 32x2 comment block */
    s32 fileNo;           /* 0x5A40 CARD file number */
    CARDStat stat;        /* 0x5A44 status snapshot (0x6C) */
    u32 dataOffset;       /* 0x5AB0 accumulated iconSpeed * 4, not a byte offset */
    u32 iconOffset[14];   /* 0x5AB4 cumulative animation time per step */
    u32 iconTlut[14];     /* 0x5AEC image index per step, not a TLUT offset */
    u8 _tail[0x1C];       /* 0x5B24 unresolved bytes to stride */
} CardDirEntry;           /* 0x5B40 */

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
