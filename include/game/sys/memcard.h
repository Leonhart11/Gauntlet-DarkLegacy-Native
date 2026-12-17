#ifndef GAME_SYS_MEMCARD_H
#define GAME_SYS_MEMCARD_H

#include "types.h"
#include "game/sys/texPalette.h"
#include "game/ui/options.h" /* PREFS */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct SaveFileBlock {
    u32 w[1293]; /* one 5172-byte per-file save data block */
} SaveFileBlock;

/* one 16-byte directory entry (Xbox _saved_file_info) */
typedef struct SavedFileInfo {
    /* 0x00 */ s32 level;
    /* 0x04 */ s32 type;
    /* 0x08 */ char name[8];
} SavedFileInfo;

/* one dir-info table block: 8 entries + trailing word (stride 132) (Xbox _all_dir_info) */
typedef struct AllDirInfo {
    /* 0x00 */ SavedFileInfo entries[8];
    /* 0x80 */ s32 last_file;
} AllDirInfo;

/* the staged save record at gSaveRecordPtr */
typedef struct SaveRecord {
    u32 checksum;
    u32 okay; /* "OKAY" 0x4F4B4159 */
    PREFS opts;
    SaveFileBlock files[8];
    u8 dir[128];
} SaveRecord;

/* one cardLock()-scanned directory entry; fileNo at +23104 within a 23360 stride */
typedef struct CardDirEntry {
    u8 unknown[23104];
    s32 fileNo;
    u8 unknown2[23360 - 23104 - 4];
} CardDirEntry;

/* Prompt text and option lists for the card prompts (saveMenuPrompt). */
struct PromptPool {
    char text[0x298];
    char *optsA[3];
    char *optsB[3];
};

extern AllDirInfo gCardDirSlots[1];
extern char* sPromptOptsOk[1];
extern char* sPromptOptsRetry[2];
extern SaveRecord* gSaveRecordPtr;
extern u32 gSaveCacheDirty[2];
extern u64 gCardSerialNo[1][1];
extern s32 gCardState[1][1];
extern s32 gCardPresent[1][1];
extern s32 gCardSlotFileId[1][1];
extern s32 gMemCardHeap;
extern s32 gMemCardPrevHeap;
extern CardDirEntry* gCardDirBuf;
extern u8* gCardStartBuf;
extern u8* gCardWorkArea;
extern u8* gSaveWriteBuf;
extern s32 vmu_update_counter;
extern s32 gSaveFileSize;
extern u8* gSaveImageSrc;
extern TEXPalette* gIconTexPal;
extern TEXPalette* gBannerTexPal;
extern s32 iBackPollPort;
extern s32 iBackPollCountdown;
extern u8 bBackPollPending;
extern s32 iBackPollSlot;
extern s32 prefs_loaded;
extern char sPromptOkYesNo[];
extern char sPromptRetry[];
extern char sPromptContinueNoSave[];
extern char sPromptFormat[];
extern struct PromptPool sPromptPool;
extern char sSaveGameName[];

void pageSaveCacheIn(void);
void pageSaveCacheOut(void);
u8 beginSaveCacheTransaction(void);
void beginSaveTransaction(void);
u8 loadGauntletSave(void);
u8 writeGauntletSave(void);
void cardRemovedCallback(s32 chan, s32 result);
u8 vmu_exists(s32 chan, const char *name, s32 *out);
s32 add_vmu_file(s32 port, s32 slot, s32 file, const char *desc, s32 level, s32 type);
s32 saveExists(void);
s32 get_vmu_directory(s32 port, s32 slot);
s32 vmu_directory_exists(void);
void serve_memcard(void);
s32 saveLoad(s32 portnum, s32 slotnum, s32 filenum, SaveFileBlock *pbuf, s32 *psizebytes);
s32 saveSave(s32 portnum, s32 slotnum, s32 filenum, SaveFileBlock *pbuf, s32 sizebytes);
s32 saveFileSize(void);
s32 saveGetFreeBytes(s32 portnum, s32 slotnum);
void check_prefs_loaded(void);
void init_all_dir_info(void);
s32 MemCardCreateGaunt(s32 portnum, s32 slotnum);
s32 saveMount(s32 portnum, s32 slotnum, s32 formatok);
s32 InitPreferences(s32 chan, s32 slot);
void getSaveFileName(char *pfn, s32 filenum);
void set_directory_refresh_flags(s32 dirty_flag);
u8 *buildSaveImage(char *name, u8 *src, TEXPalette *main, TEXPalette *subs, s32 mode, s32 flags, char *desc);
void *loadOpeningBanner(void);
void restoreSaveCache(u32 size);
s32 memCardErrorPrompt(const char *msg);
s32 saveMenuPrompt(const char *msg, char **options, s32 count);

#ifdef __cplusplus
}
#endif

#endif
