#ifndef ___DVD_H_
#define ___DVD_H_

/* DVD library: symbols shared between the dvd sources (and the OS reboot code). */

#include <dolphin/dvd.h>
#include <dolphin/os/OSThread.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DVD_COMMAND_READ 1
#define DVD_COMMAND_SEEK 2
#define DVD_COMMAND_CHANGE_DISK 3
#define DVD_COMMAND_BSREAD 4
#define DVD_COMMAND_READID 5
#define DVD_COMMAND_INITSTREAM 6
#define DVD_COMMAND_CANCELSTREAM 7
#define DVD_COMMAND_STOP_STREAM_AT_END 8
#define DVD_COMMAND_REQUEST_AUDIO_ERROR 9
#define DVD_COMMAND_REQUEST_PLAY_ADDR 10
#define DVD_COMMAND_REQUEST_START_ADDR 11
#define DVD_COMMAND_REQUEST_LENGTH 12
#define DVD_COMMAND_AUDIO_BUFFER_CONFIG 13
#define DVD_COMMAND_INQUIRY 14
#define DVD_COMMAND_BS_CHANGE_DISK 15

/* dvd.c */
extern void (*LastState)(DVDCommandBlock*);
void __DVDPrepareResetAsync(DVDCBCallback callback);

/* dvderror.c */
void __DVDStoreErrorCode(u32 error);

/* dvdfs.c */
extern OSThreadQueue __DVDThreadQueue;
extern u32 __DVDLongFileNameFlag;

/* dvdqueue.c */
void __DVDClearWaitingQueue(void);
BOOL __DVDPushWaitingQueue(s32 prio, DVDCommandBlock* block);
DVDCommandBlock* __DVDPopWaitingQueue(void);
BOOL __DVDCheckWaitingQueue(void);
BOOL __DVDDequeueWaitingQueue(DVDCommandBlock* block);

/* fstload.c */
void __fstLoad(void);

#ifdef __cplusplus
}
#endif

#endif /* ___DVD_H_ */
