/*
 * memcard.c - savegame layer over dolphin/card (Xbox: MEMCARD.OBJ).
 *
 * Matching: built with cflags_demo (exceptions on, -str reuse,readonly).
 */
#include "types.h"

/* ---- libc ------------------------------------------------------------- */
int sprintf(char* dst, const char* fmt, ...);
char* strcpy(char* dst, const char* src);
char* strncpy(char* dst, const char* src, u32 n);
int strcmp(const char* a, const char* b);
void* memcpy(void* dst, const void* src, u32 n);
void* memset(void* dst, int c, u32 n);

/* ---- PS2 file-shim (game/fakelib.c) ---------------------------------- */
int sceOpen(const char* path, int flags, ...);
int sceLseek(int fd, int offset, int whence);
int sceRead(int fd, void* buf, int len);
int sceClose(int fd);

/* ---- dolphin/os ------------------------------------------------------- */
void* OSAllocFromHeap(s32 heap, u32 size);
s32 OSSetCurrentHeap(s32 heap);
s32 OSCreateHeap(void* start, void* end);
void OSDestroyHeap(s32 heap);
u32 OSGetSoundMode(void);
void OSPanic(const char* file, int line, const char* fmt, ...);
void OSResetSystem(int reset, u32 resetCode, int forceMenu);
extern s32 __OSCurrHeap;

/* ---- dolphin/card ----------------------------------------------------- */
int CARDProbe(s32 chan);
s32 CARDProbeEx(s32 chan, s32* memSize, s32* sectorSize);
s32 CARDCheck(s32 chan);
s32 CARDGetStatus(s32 chan, s32 fileNo, void* stat);
s32 CARDDelete(s32 chan, const char* fileName);
s32 CARDGetSerialNo(s32 chan, u64* serialNo);
void VIWaitForRetrace(void);

/* ---- game/sys/cardutil.c (CARD command server) ----------------------- */
void cardInit(void);
void cardExit(void);
void cardStart(void* stack, u32 stackSize, s32 priority);
s32 cardWaitResult(void);
s32 cardGetResult(void);
void cardMount(s32 chan, void* workArea, void (*detachCb)(s32, s32));
void cardUnmount(s32 chan);
void cardLoadFile(s32 chan, void* buf);
void cardReadFile(s32 chan, s32 fileNo, void* data);
void cardWriteFile(s32 chan, void* stat, void* data);
void cardFormat(s32 chan);
s32 cardLock(void);
void cardUnlock(void);
s32 cardGetFreeBytes(void);
s32 cardGetTotalBytes(void);
s32 cardGetFreeFiles(void);
s32 cardGetUsedPercent(void);

/* ---- game/sys/sysservice.c ------------------------------------------- */
void sysHandleReset(void);
s32 sysTestFlags(s32 flag);
void sysClearFlags(s32 flag);
void sysSetFlags(s32 flag);
void sysResetService(void);
s32 padMenuStickY(s32 pad);
s32 padButtonPressed(s32 pad, u32 mask);
s32 padButtonReleased(s32 pad, u32 mask);

/* ---- audio ARAM helpers ----------------------------------------------- */
void dcsAramReadTop(void* dst, u32 len);
void dcsAramWriteTop(void* src, u32 len);
void dcsAramWrite(void* src, u32 dst, u32 len);
void dcsAramRead(u32 src, void* dst, u32 len);

/* ---- misc game services ---------------------------------------------- */
u8* GetHiMemCacheTop(void);
s32 FileSystemReading(void);
void bulletproof_printf(const char* fmt, ...);
void pbPulseTime(void);
void serve_busy(s32 flags);

/* ---- textures / UI ----------------------------------------------------- */
void msgUpdate(void);
void* MBNewBlit(void* tex, int a, int b);
void* MBNewTempQuad(void);
void MBEndFrame(void);
void MBRemoveBlit(void* blit);
int FixMLineText(const char* text, char* work, void* lineOut);
int DrawNormalText(const char* text, int color, f32 scale);
int FontHeight(int color, f32 scale);
int TextMLines(const char* text);
void mbBlitProject(void* blit, int w, int h);
void mbBlitCalcWidth(void* blit, int x, int y, f32 z);
void DrawTextSub(int x, int y, int color, f32 s1, int style, f32 s2, const char* text);
void vibrators_off(void);
void MBHideMarkedMessages(void);
void MBLockMessages(int a);
void MBUnlockMessages(int a);
void MBBlitSetColor(void* blit, int a);

/* ---- types ------------------------------------------------------------- */
#define SAVE_CACHE_SIZE 0x310000 /* bytes of ARAM/MEM2 save cache */

typedef struct GameOpts {
    s32 data[8]; /* 32-byte options block; [2] = stereo */
} GameOpts;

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
    GameOpts opts;
    SaveFileBlock files[8];
    u8 dir[128];
} SaveRecord;

/* one cardLock()-scanned directory entry; fileNo at +23104 within a 23360 stride */
typedef struct CardDirEntry {
    u8 unknown[23104];
    s32 fileNo;
    u8 unknown2[23360 - 23104 - 4];
} CardDirEntry;

/* the save file's CARDStat (dolphin/card) */
typedef struct SaveCardStat {
    /* 0x00 */ char name[0x20];   /* fileName */
    /* 0x20 */ u32 size;          /* length */
    /* 0x24 */ u8 pad24[0xA];     /* time, gameName, company */
    /* 0x2E */ u8 bannerFormat;
    /* 0x2F */ u8 pad2F;
    /* 0x30 */ s32 iconAddr;      /* offset of the banner/icon data in the file */
    /* 0x34 */ u16 iconFormat;    /* 2 bits per icon */
    /* 0x36 */ u16 iconSpeed;     /* 2 bits per icon */
    /* 0x38 */ s32 commentAddr;
    /* 0x3C */ u8 pad3C[0x30];    /* offsetBanner .. offsetData */
} SaveCardStat;

typedef struct ResItem {
    s32 unk0;
    s32 type;
    void* data;
} ResItem;

typedef struct ResEntry {
    ResItem* a;
    ResItem* b;
} ResEntry;

typedef struct ResList {
    s32 unk0;
    u32 count;
    ResEntry* entries;
} ResList;

ResEntry* TEXGet(ResList* bank, s32 index);
void TEXGetPalette(ResList** out, const char* name);
u8* buildSaveImage(char* name, u8* src, ResList* main, ResList* subs, s32 mode, s32 flags, char* desc);


extern void* gWinGlobals;
extern char gTextWorkBuf[0x800];
extern char gTextFormatBuf[0x404];
extern s32 gGameBusy;
extern s32 gModalRenderDepth;
extern u8 gDiskErrorShown;
extern u8 gMsgBoxShown;
extern s32 gMemCardMsgFont;
extern float gMemCardMsgScale;
extern u8 mbox_model_names[];
extern s32 gMemCardMsgScrollImg;
struct MBFont;
extern struct MBFont* mbfonts[35];

/* ---- data ------------------------------------------------------------- */
extern GameOpts optionsAudioAndPrefs30;

/* .bss 0x8025EE80..0x80274600: MWCC addresses these through one pool base
 * (the first object) once a function touches several of them */
static u8 sMemCardWork[0xB444]; /* GUESS: never referenced by name (pool base only); type/size from the layout */
static SaveCardStat sSaveHdr;
static SaveRecord sSaveRecord;
AllDirInfo gCardDirSlots[1];
extern char sPromptOkYesNo[];
extern char sPromptRetry[];
extern char sPromptContinueNoSave[];
extern struct PromptPool {
    char text[0x298];
    char *optsA[3];
    char *optsB[3];
} sPromptPool;
extern char sPromptFormat[];
extern char sSaveGameName[];

/* .sdata */
char* sPromptOptsOk[1] = {sPromptOkYesNo};
char* sPromptOptsRetry[2] = {sPromptRetry, sPromptContinueNoSave};
SaveRecord* gSaveRecordPtr = &sSaveRecord;
u32 gSaveCacheDirty[2] = {0xFFFFFFFF, 0};
extern u32 sSeconds;

/* .sbss, defined highest address first */
u64 gCardSerialNo[1][1];
s32 gCardState[1][1];
s32 gCardPresent[1][1];
s32 gCardSlotFileId[1][1];
s32 gMemCardHeap;
s32 gMemCardPrevHeap;
CardDirEntry* gCardDirBuf;
u8* gCardStartBuf;
u8* gCardWorkArea;
u8* gSaveWriteBuf;
s32 vmu_update_counter;
s32 gSaveFileSize;
u8* gSaveImageSrc;
ResList* gIconTexPal;
ResList* gBannerTexPal;
s32 iBackPollPort;
s32 iBackPollCountdown;
u8 bBackPollPending;
s32 iBackPollSlot;
s32 prefs_loaded;

static inline s32 makeHeap(u8 *start, u32 size) {
    return OSCreateHeap(start, start + size);
}

static inline void *heapAlloc(u32 size) {
    return OSAllocFromHeap(__OSCurrHeap, size);
}

static inline void initAudioBuffers(void) {
    u8 *buf;

    gCardStartBuf = heapAlloc(0x2000);
    gCardWorkArea = heapAlloc(0xA000);
    buf = gCardStartBuf + 0x2000;
    cardStart(buf, 0x2000, 0x12);
    cardWaitResult();
}

static inline void initHeapsSize2(void) {
    u8 *top;
    u32 size;

    size = 0x310000;
    sysSetFlags(0x40);
    top = GetHiMemCacheTop();
    dcsAramWriteTop(top - 0x310000, size);
    gMemCardHeap = makeHeap(top - 0x310000, size);
    gMemCardPrevHeap = OSSetCurrentHeap(gMemCardHeap);
    initAudioBuffers();
}


/* The original's .rodata string pool (0x801131C0), in pool order. */
static const char sFinishSaveCache[] = "Finish save cache transaction......\n";
static const char sBeginSaveCache[] = "Beginning save cache transaction......\n";
static const char sGameOptsName[] = "BASLUS-20047GameOpts";
static const char sDirInfoName[] = "BASLUS-20047DirInfo";
static const char sSaveNameFmt[] = "BASLUS-20047save%04d";
static const char sEnteredSaveMount[] = "Entered SAVEMOUNT PORT/SLOT %d,%d \n";
static const char sSaveMountRet1[] = "SAVEMOUNT RETURNING 1....\n";
static const char sSaveMountRetM1[] = "SAVEMOUNT RETURNING -1....\n";
static const char sDeviceDamaged[] = "The device in Slot A is damaged and cannot be used.\nIf you decide to continue without saving,\nyou will not be able to save your game at a later stage.\n";
static const char sAnotherDevice[] = "Another device in Slot A.\nPlease insert a Memory Card.\nIf you decide to continue without saving,\n you will not be able to save\nyour game at a later stage.\n";
static const char sFormatOk[] = "Format Successful.";
static const char sCardError[] = "The Memory Card in Slot A had an error.";
static const char sSrcName[] = "MEMCARD.C";
static const char sBannerMissing[] = "\"opening.bnr\" is not found in the root directory.\n";
static const char sBannerTpl[] = "/carddemo/banner.tpl";
static const char sIconTpl[] = "/carddemo/icon.tpl";
static const char sSaveDataTitle[] = "Gauntlet Save Data";
static const char sSaveCorrupt[] = "The Gauntlet Dark Legacy Save File\non the Memory Card in Slot A is corrupt\nand must be deleted.";
static const char sDeleteError[] = "An error occurred when deleting the file.\nGame Save will be disabled. ";
static const char sOpeningBnr[] = "/opening.bnr";
static const char sBadBannerFmt[] = "Unsupported banner texture formant.";
static const char sBadIconFmt[] = "Unsupported icon texture formant.";

/* ---- same TU ------------------------------------------------------------ */
void pageSaveCacheIn(void);
void pageSaveCacheOut(void);
s32 saveMenuPrompt(const char* msg, char** options, s32 count);
void getSaveFileName(char* dst, s32 fileNo);
u8 beginSaveCacheTransaction(void);
void restoreSaveCache(u32 size);
void beginSaveTransaction(void);
u8 loadGauntletSave(void);
u8 writeGauntletSave(void);
void* loadOpeningBanner(void);
void cardRemovedCallback(s32 chan, s32 result);
u8 vmu_exists(s32 chan, const char* name, s32* fileNoOut);
s32 saveMount(s32 port, s32 slot, s32 doFormat);
void drawMemCardMessage(const char* msg, char** options, s32 count1, s32 count2);

/* ===== auto/text_800685EC.c ===== */
#pragma push


static inline AllDirInfo *fn_800685EC_slot(s32 a, s32 b) {
    return &(&gCardDirSlots[a])[b];
}


static inline SavedFileInfo *fn_800685EC_entry(s32 a, s32 b, s32 c) {
    return fn_800685EC_slot(a, b)->entries + c;
}

static inline void fn_800685EC_set(SavedFileInfo *e, const char *name, s32 v0, s32 v4) {
    strncpy(e->name, name, 8);
    e->level = v0;
    e->type = v4;
}


static inline s32 fn_800685EC_check(void) {
    u8 result;
    s32 ret;

    result = beginSaveCacheTransaction();
    if (result == 1) {
        ret = 1;
    } else {
        ret = 0;
    }
    return ret;
}

static inline void fn_800685EC_reset(void) {
    cardExit();
    cardWaitResult();
    OSSetCurrentHeap(gMemCardPrevHeap);
    OSDestroyHeap(gMemCardHeap);
    restoreSaveCache(0x310000);
    sysClearFlags(0x40);
    bulletproof_printf(sFinishSaveCache);
    gSaveImageSrc = 0;
}

#pragma exceptions on
#pragma optimize_for_size on
s32 add_vmu_file(s32 a, s32 b, s32 c, const char *name, s32 v0, s32 v4) {
    s32 ret;
    s32 unused[2]; /* never used; accounts for 8 bytes of the original's stack frame */

    fn_800685EC_set(&(&gCardDirSlots[a])[b].entries[c], name, v0, v4);
    ret = fn_800685EC_check();
    if (ret) {
        memcpy(gSaveRecordPtr->dir, &(&gCardDirSlots[a])[b], 0x80);
        writeGauntletSave();
        gSaveCacheDirty[0] |= 0xFFFFFFFF;
        fn_800685EC_reset();
    } else {
        fn_800685EC_reset();
    }
    return ret;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80068728.c ===== */
#pragma push
static inline u8 fn_80068728_valid(s32 chan) {
    if (chan < 0 || chan > 1) {
        return 0;
    }
    return 1;
}

static inline s32 fn_80068728_inner(s32 chan, char *name) {
    s32 fileNo;
    char buf[0x40];

    fileNo = -1;
    if (saveMount(chan, 0, 0) <= 0) {
        return 0;
    }
    if (!fn_80068728_valid(chan)) {
        return 0;
    }
    getSaveFileName(buf, fileNo);
    return vmu_exists(chan, name, &fileNo);
}

#pragma optimize_for_size on
#pragma opt_propagation off
s32 saveExists(void) {
    union {
        char *ptr;
    } saveName;
    s32 x;
    s32 result;
    s32 *pPresent;
    char name[64];
    s32 fileNo;
    s32 r;

    saveName.ptr = sSaveGameName;
    result = 0;
    x = 0;
    pPresent = &gCardPresent[0][0];

    if (gCardState[0][0] == 3 && *pPresent == 1) {
        u8 ok;

        fileNo = -1;
        if (saveMount(0, 0, 0) <= 0) {
            r = 0;
            goto check;
        }
        if (x < 0 || x > 1) {
            ok = 0;
        } else {
            ok = 1;
        }
        if (!ok) {
            r = 0;
            goto check;
        }
        getSaveFileName(name, fileNo);
        r = vmu_exists(0, saveName.ptr, &fileNo);
    check:
        if (r != 0) {
            result = 1;
        }
    }
    return result;
}
#pragma opt_propagation reset
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800687FC.c ===== */
#pragma push
static inline AllDirInfo *fn_800687FC_slotq(AllDirInfo *slots, s32 a, s32 b) {
    return slots + a + b;
}

static inline void fn_800687FC_load(s32 a, s32 b) {
    memcpy(&((AllDirInfo (*)[1])gCardDirSlots)[a][b], gSaveRecordPtr->dir, 0x80);
}

static inline s32 fn_800687FC_restore(s32 a, s32 b) {
    s32 bit = a * 4 + b;
    s32 ok = 1;

    if (gSaveCacheDirty[0] & (1 << bit)) {
        if (beginSaveCacheTransaction() == 1) {
            ok = 1;
        } else {
            ok = 0;
        }
        if (ok) {
            fn_800687FC_load(a, b);
        }
        cardExit();
        cardWaitResult();
        OSSetCurrentHeap(gMemCardPrevHeap);
        OSDestroyHeap(gMemCardHeap);
        restoreSaveCache(0x310000);
        sysClearFlags(0x40);
        bulletproof_printf(sFinishSaveCache);
        gSaveImageSrc = 0;
        if (ok) {
            gSaveCacheDirty[0] &= ~(1 << bit);
        }
    } else {
        fn_800687FC_load(a, b);
    }
    return ok;
}

#pragma optimize_for_size on
s32 get_vmu_directory(s32 a, s32 b) {
    AllDirInfo *s;
    char *name;
    SavedFileInfo *e;
    s32 i;
    s32 unused[2]; /* never used; accounts for 8 bytes of the original's stack frame (as in add_vmu_file) */

    if (!fn_800687FC_restore(a, b)) {
        return -1;
    }
    s = fn_800687FC_slotq(gCardDirSlots, a, b);
    for (i = 0; i < 8; i++) {
        e = &s->entries[i];
        if (e->level == -1 || e->name[0] == 0) {
            strcpy(e->name, "Empty");
        } else {
            name = e->name;
            if (strcmp(name, "Empty") == 0 || strcmp(name, "_____") == 0) {
                strcpy(name, "NoName");
            }
        }
    }
    return i;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800689CC.c ===== */
#pragma push

s32 vmu_directory_exists(void) {
    s32 ret = 0;
    s32 *p = &gCardPresent[0][0];
    s32 state;

    if (gCardState[0][0] != -1) {
        state = *p;
        if (state == 1) {
            ret = (gCardState[0][0] == 3) ? 1 : -1;
        } else if (ret == 0) {
            if (state == 1) {
                ret = -2;
            } else {
                ret = -1;
            }
        }
    }
    return ret;
}

void serve_memcard(void) {
    vmu_update_counter += 1;
    if ((s32) vmu_update_counter > 0x3C) {
        vmu_update_counter = 0;
    }
}
#pragma pop

/* ===== auto/text_80068A4C.c ===== */
#pragma push

#pragma optimize_for_size on
u8 saveLoad(s32 arg0, s32 arg1, s32 slot, SaveFileBlock *dst) {
    u8 valid;
    s32 ret;
    char buf[0x4C];
    char name[0x54];
    u8 *top;
    u32 size;

    if (saveMount(arg0, arg1, 0) <= 0) {
        return 0;
    }
    if (arg0 < 0 || arg0 > 1) {
        valid = 0;
    } else {
        valid = 1;
    }
    if (!valid) {
        return 0;
    }
    if (slot == -2) {
        strcpy(buf, sGameOptsName);
    } else if (slot == -1) {
        strcpy(buf, sDirInfoName);
    } else {
        sprintf(buf, sSaveNameFmt, slot + 1);
    }
    gSaveImageSrc = 0;
    gSaveWriteBuf = 0;
    bulletproof_printf(sBeginSaveCache);
    while (FileSystemReading() != 0) {
        serve_busy(-1);
    }
    beginSaveTransaction();
    gCardDirBuf = OSAllocFromHeap(__OSCurrHeap, 0x2D44C0);
    if (loadGauntletSave()) {
        *dst = gSaveRecordPtr->files[slot];
        ret = 1;
    } else {
        ret = 0;
    }
    cardExit();
    cardWaitResult();
    OSSetCurrentHeap(gMemCardPrevHeap);
    OSDestroyHeap(gMemCardHeap);
    top = GetHiMemCacheTop();
    size = 0x310000;
    top -= 0x310000;
    dcsAramReadTop(top, size);
    sysClearFlags(0x40);
    bulletproof_printf(sFinishSaveCache);
    gSaveImageSrc = 0;
    return ret;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80068BEC.c ===== */
#pragma push
#pragma exceptions on
#pragma push
#pragma optimize_for_size on
s32 saveSave(s32 arg0, s32 arg1, s32 arg2, SaveFileBlock *arg3) {
    char buf[0x50];
    char name[0x10];
    u8 *top;
    u32 size;

    if (saveMount(arg0, arg1, 0) <= 0) {
        return 0;
    }
    if (arg2 == -2) {
        strcpy(buf, sGameOptsName);
    } else if (arg2 == -1) {
        strcpy(buf, sDirInfoName);
    } else {
        sprintf(buf, sSaveNameFmt, arg2 + 1);
    }
    gSaveImageSrc = 0;
    gSaveWriteBuf = 0;
    bulletproof_printf(sBeginSaveCache);
    while (FileSystemReading() != 0) {
        serve_busy(-1);
    }
    beginSaveTransaction();
    gCardDirBuf = OSAllocFromHeap(__OSCurrHeap, 0x2D44C0);
    loadGauntletSave();
    gSaveRecordPtr->opts = optionsAudioAndPrefs30;
    gSaveRecordPtr->files[arg2] = *arg3;
    memcpy(gSaveRecordPtr->dir, gCardDirSlots, 0x80);
    writeGauntletSave();
    gSaveCacheDirty[0] |= 0xFFFFFFFF;
    cardExit();
    cardWaitResult();
    OSSetCurrentHeap(gMemCardPrevHeap);
    OSDestroyHeap(gMemCardHeap);
    top = GetHiMemCacheTop();
    size = 0x310000;
    top -= 0x310000;
    dcsAramReadTop(top, size);
    sysClearFlags(0x40);
    bulletproof_printf(sFinishSaveCache);
    gSaveImageSrc = 0;
    return 1;
}
#pragma pop
#pragma pop

/* ===== auto/text_80068DA4.c ===== */
#pragma push

s32 saveFileSize(void) {
    return 0x1F510;
}
#pragma pop

/* ===== auto/text_80068DB0.c ===== */
#pragma push

static inline u8 IsValidIndex(s32 i) {
    u8 valid;

    if (i < 0 || i > 1) {
        valid = 0;
    } else {
        valid = 1;
    }
    return valid;
}

static inline s32* GetRow(s32 i) {
    return gCardSlotFileId[i];
}

static inline s32* GetSlot(s32 i, s32 j) {
    return &GetRow(i)[j];
}

static inline s32 LookupSlot(s32 i, s32 j) {
    s32 *p = GetSlot(i, j);

    if (*p >= 0) {
        return *p;
    }
    if (!IsValidIndex(i)) {
        return -1;
    }
    *p = cardGetFreeBytes();
    return *p;
}
s32 saveGetFreeBytes(s32 arg0, s32 arg1) {
    s32 *p = GetSlot(arg0, arg1);

    if (*p >= 0) {
        return *p;
    }
    if (!IsValidIndex(arg0)) {
        return -1;
    }
    *GetSlot(arg0, arg1) = cardGetFreeBytes();
    return *GetSlot(arg0, arg1);
}
#pragma pop

/* ===== auto/text_80068E34.c ===== */
#pragma push
#pragma exceptions on

static inline s32 fn_80068E34_check(void) {
    if (OSGetSoundMode() == NULL) {
        return 0;
    }
    return 1;
}

#pragma optimize_for_size on
void check_prefs_loaded(void) {
    GameOpts *p = &optionsAudioAndPrefs30;
    const char *msg = sFinishSaveCache;
    s32 i = 0;
    char name[0x10];

    if (saveMount(0, 0, 0) != 0 && prefs_loaded == 0) {
        prefs_loaded = 1;
        if (beginSaveCacheTransaction()) {
            *p = gSaveRecordPtr->opts;
        }
        cardExit();
        cardWaitResult();
        OSSetCurrentHeap(gMemCardPrevHeap);
        OSDestroyHeap(gMemCardHeap);
        restoreSaveCache(0x310000);
        sysClearFlags(0x40);
        bulletproof_printf(msg + i);
        gSaveImageSrc = 0;
        p->data[2] = fn_80068E34_check();
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80068F18.c ===== */
#pragma push

static inline AllDirInfo *GetSlot_80068F18(s32 a, s32 b) {
    return &(&gCardDirSlots[a])[b];
}

static inline SavedFileInfo *GetEntry(s32 a, s32 b, s32 c) {
    return GetSlot_80068F18(a, b)->entries + c;
}

static inline void ClearSlot(s32 a, s32 b) {
    s32 i;
    SavedFileInfo *e;

    for (i = 0; i < 8; i++) {
        e = GetEntry(a, b, i);
        e->level = -1;
        e->type = -1;
        strcpy(e->name, "Empty");
    }
}

#pragma exceptions on
#pragma optimize_for_size on

void init_all_dir_info(void) {
    char buf[0x20];
    s32 a;
    s32 b;

    for (a = 0; a < 1; a++) {
        for (b = 0; b < 1; b++) {
            ClearSlot(a, b);
            GetSlot_80068F18(a, b)->last_file = 0;
        }
    }
    gSaveFileSize = 0xFA88;
    cardInit();
    gCardSerialNo[0][0] = 0;
    gCardState[0][0] = -1;
    gCardPresent[0][0] = -1;
    gCardSlotFileId[0][0] = -1;
    iBackPollSlot = 0;
    iBackPollCountdown = 0;
    iBackPollPort = -1;
    bBackPollPending = 0;
}
#pragma pop

/* ===== auto/text_80068FBC.c ===== */
#pragma push


static inline AllDirInfo *fn_80068FBC_slot(s32 a, s32 b) {
    return gCardDirSlots + a + b;
}

static inline SavedFileInfo *fn_80068FBC_entry(s32 a, s32 b, s32 c) {
    return fn_80068FBC_slot(a, b)->entries + c;
}


static inline void fn_80068FBC_free(void) {
    u8 *top;
    s32 size;

    OSSetCurrentHeap(gMemCardPrevHeap);
    OSDestroyHeap(gMemCardHeap);
    top = GetHiMemCacheTop();
    size = 0x310000;
    dcsAramReadTop(top - 0x310000, size);
    sysClearFlags(0x40);
}


static inline void fn_80068FBC_clear(s32 a, s32 b) {
    s32 i;
    SavedFileInfo *e;

    for (i = 0; i < 8; i++) {
        e = fn_80068FBC_entry(a, b, i);
        e->level = -1;
        e->type = -1;
        strcpy(e->name, "Empty");
    }
}

#pragma exceptions on
#pragma optimize_for_size on
s32 MemCardCreateGaunt(s32 a, s32 b) {
    char buf[0x80];

    fn_80068FBC_clear(a, b);
    if (saveMount(a, b, 1) <= 0) {
        return 0;
    }
    gSaveImageSrc = 0;
    gSaveWriteBuf = 0;
    bulletproof_printf(sBeginSaveCache);
    while (FileSystemReading() != 0) {
        serve_busy(-1);
    }
    beginSaveTransaction();
    gCardDirBuf = OSAllocFromHeap(__OSCurrHeap, 0x2D44C0);
    loadGauntletSave();
    gSaveRecordPtr->opts = optionsAudioAndPrefs30;
    memcpy(gSaveRecordPtr->dir, gCardDirSlots, 0x80);
    memset(gSaveRecordPtr->files, 0, 0xA1A0);
    writeGauntletSave();
    gSaveCacheDirty[0] |= 0xFFFFFFFF;
    cardExit();
    cardWaitResult();
    fn_80068FBC_free();
    bulletproof_printf(sFinishSaveCache);
    gSaveImageSrc = 0;
    return 1;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80069164.c ===== */
#pragma push
#pragma optimize_for_size on
s32 saveMount(s32 arg0, s32 arg1, s32 arg2) {
    s32 *status;
    s32 *state;
    s32 slot;
    s32 memSize;
    s32 sectorSize;
    s32 pad[4];
    u32 size;
    u8 mounted = 0;
    u8 *top;
    s32 result;
    u8 retry;
    s32 chan;

    slot = chan = arg0 * 4 + arg1;
    bulletproof_printf(sEnteredSaveMount, arg0, arg1);
    if (chan > 1) {
        return 0;
    }
    state = &gCardState[arg0][arg1];
    status = &gCardPresent[arg0][arg1];
    do {
        retry = 0;
        switch (CARDProbeEx(slot, &memSize, &sectorSize)) {
        case -128:
        case -3:
            *state = -1;
            *status = -1;
            break;
        case -1:
            retry = 1;
            break;
        case -2:
            *state = 0;
            *status = 0;
        case 0:
            *state = 0;
            *status = 0;
            break;
        }
        if (retry) {
            VIWaitForRetrace();
        }
    } while (retry);
    initHeapsSize2();
    cardMount(slot, gCardWorkArea, cardRemovedCallback);
    result = cardWaitResult();
    gCardSlotFileId[arg0][arg1] = -1;
    if (result == 0) {
        *status = 1;
        mounted = 1;
        *state = 3;
    } else {
        switch (result) {
        case -1:
            break;
        case -6:
            *status = 0;
            mounted = 1;
            *state = 2;
            break;
        case -13:
            *status = 0;
            *state = 1;
            break;
        case -128:
            *status = 0;
            *state = 2;
            break;
        case -2:
            *status = 0;
            *state = 0;
            break;
        case -3:
            *state = -1;
            *status = -1;
            break;
        case -5:
            *status = 0;
            *state = 2;
            break;
        }
        if (arg2 != 0) {
            cardFormat(slot);
            if (cardWaitResult() == 0) {
                *state = 3;
                *status = 1;
            }
        }
    }
    if (mounted) {
        switch (CARDCheck(0)) {
        case -4:
            break;
        case -128:
        case -13:
        case -6:
        case -5:
        case -3:
        case -1:
            *status = 0;
            *state = 2;
            break;
        case 0:
            *status = 1;
            *state = 3;
            break;
        }
    }
    cardExit();
    cardWaitResult();
    OSSetCurrentHeap(gMemCardPrevHeap);
    OSDestroyHeap(gMemCardHeap);
    top = GetHiMemCacheTop();
    size = 0x310000;
    top -= 0x310000;
    dcsAramReadTop(top, size);
    sysClearFlags(0x40);
    gSaveCacheDirty[0] |= 0xFFFFFFFF;
    if (*state == 3 && *status == 1) {
        bulletproof_printf(sSaveMountRet1);
        return 1;
    }
    bulletproof_printf(sSaveMountRetM1);
    gCardSerialNo[arg0][arg1] = 0;
    return -1;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80069540.c ===== */
#pragma push


static inline void fn_80069540_free(void) {
    u8 *top;
    s32 size;

    OSSetCurrentHeap(gMemCardPrevHeap);
    OSDestroyHeap(gMemCardHeap);
    top = GetHiMemCacheTop();
    size = 0x310000;
    dcsAramReadTop(top - 0x310000, size);
    sysClearFlags(0x40);
}

static inline s32 fn_80069540_flag(void) {
    s32 v;

    gSaveImageSrc = 0;
    v = OSGetSoundMode() == NULL ? 0 : 1;
    return v;
}
#pragma optimize_for_size on
s32 InitPreferences(void) {
    s32 v;
    s32 ret = 0;
    char name[8];

    if (prefs_loaded == 0) {
        prefs_loaded = 1;
        gSaveImageSrc = 0;
        gSaveWriteBuf = 0;
        bulletproof_printf(sBeginSaveCache);
        while (FileSystemReading() != 0) {
            serve_busy(-1);
        }
        beginSaveTransaction();
        gCardDirBuf = OSAllocFromHeap(__OSCurrHeap, 0x2D44C0);
        if (loadGauntletSave()) {
            ret = 1;
            optionsAudioAndPrefs30 = gSaveRecordPtr->opts;
        } else {
            ret = 0;
        }
        cardExit();
        cardWaitResult();
        fn_80069540_free();
        bulletproof_printf(sFinishSaveCache);
        optionsAudioAndPrefs30.data[2] = fn_80069540_flag();
    }
    return ret;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80069678.c ===== */
#pragma push
void getSaveFileName(char *arg0, s32 arg1) {

    if (arg1 == -2) {
        strcpy(arg0, sGameOptsName);
    } else if (arg1 == -1) {
        strcpy(arg0, sDirInfoName);
    } else {
        sprintf(arg0, sSaveNameFmt, arg1 + 1);
    }
}
#pragma pop

/* ===== auto/text_800696D8.c ===== */
#pragma push

void set_directory_refresh_flags(s32 arg0) {
    gSaveCacheDirty[0] |= arg0;
}
#pragma pop

/* ===== auto/text_800696E8.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on
u8 beginSaveCacheTransaction(void) {
    s32 unused[4]; // never accessed; the original frame has these 16 extra bytes

    gSaveImageSrc = 0;
    gSaveWriteBuf = 0;
    bulletproof_printf(sBeginSaveCache);
    while (FileSystemReading() != 0) {
        serve_busy(-1);
    }
    initHeapsSize2();
    gCardDirBuf = heapAlloc(0x2D44C0);
    return loadGauntletSave();
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800697D0.c ===== */
#pragma push
#pragma exceptions on


static inline u32 fn_800697D0_sum(void *data, u32 size) {
    u8 *p = data;
    u32 sum = 0;
    while (size--) {
        sum += *p++;
    }
    return sum;
}

static inline u8 fn_800697D0_ask(char *msg) {
    switch (saveMenuPrompt(msg, sPromptOptsRetry, 2)) {
    case 0:
        return 1;
    case 1:
        gCardState[0][0] = -1;
        gCardPresent[0][0] = -1;
        gCardSerialNo[0][0] = 0;
        return 0;
    }
}

static inline s32 fn_800697D0_choose(char *msg, char **opts) {
    switch (saveMenuPrompt(msg, opts, 3)) {
    case 0:
        return 0;
    case 1:
        return 1;
    case 2:
        gCardState[0][0] = -1;
        gCardPresent[0][0] = -1;
        gCardSerialNo[0][0] = 0;
        return 2;
    }
}

static inline void fn_800697D0_draw(char *msg) {
    s32 i;

    for (i = 0; i < 2; i++) {
        pageSaveCacheOut();
        drawMemCardMessage(msg, 0, 0, 0);
        pageSaveCacheIn();
    }
}

#pragma optimize_for_size on
u8 loadGauntletSave(void) {
    char *msgs = sPromptOkYesNo;
    s32 fileNo;
    u8 found;
    u8 mounted;
    u8 needCheck;
    char *msg;
    u32 needBytes;
    u64 serial;
    s32 memSize;
    s32 sectorSize;
    char stat[0x70];
    u8 ok;
    u8 needFormat;
    s32 result;
    f32 start;
    s32 n;
    u32 needFiles;
    u32 sum;
    SaveRecord *src;

    msg = msgs + 0x308;

retry:
    found = 0;
    ok = 0;
    mounted = 0;
    needFormat = 0;
    needCheck = 0;
    fn_800697D0_draw(msgs + 0x6B0);
    pbPulseTime();
    start = sSeconds;
    do {
        result = CARDProbeEx(0, &memSize, &sectorSize);
        pbPulseTime();
        if ((f32)sSeconds - start > 5000.0f) {
            if (!fn_800697D0_ask(msgs + 0x41C)) {
                return 0;
            }
            goto retry;
        }
    } while (result == -1);
    switch (result) {
    case -3:
        if (!fn_800697D0_ask(msgs + 0x100)) {
            return 0;
        }
        goto retry;
    case -2:
    case -128:
        if (!fn_800697D0_ask(msgs + 0x41C)) {
            return 0;
        }
        goto retry;
    case 0:
        break;
    }
    if (sectorSize != 0x2000) {
        if (!fn_800697D0_ask(msgs + 0x2C)) {
            return 0;
        }
        goto retry;
    }
    cardMount(0, gCardWorkArea, cardRemovedCallback);
    cardWaitResult();
    switch (cardGetResult()) {
    case -13:
        msg = msgs + 0x338;
        needFormat = 1;
        break;
    case -6:
    case 0:
        msg = msgs + 0x3B4;
        needCheck = 1;
        mounted = 1;
        break;
    case -128:
    case -5:
        if (!fn_800697D0_ask((char *)sDeviceDamaged)) {
            return 0;
        }
        goto retry;
    case -2:
        if (!fn_800697D0_ask((char *)sAnotherDevice)) {
            return 0;
        }
        goto retry;
    case -3:
        if (!fn_800697D0_ask(msgs + 0x100)) {
            return 0;
        }
        goto retry;
    case -1:
        break;
    }
    if (needCheck) {
        switch (CARDCheck(0)) {
        case -6:
            needFormat = 1;
            break;
        case -3:
            if (!fn_800697D0_ask(msgs + 0x100)) {
                return 0;
            }
            goto retry;
        case -128:
            if (!fn_800697D0_ask(msgs + 0x41C)) {
                return 0;
            }
            goto retry;
        case 0:
            break;
        }
    }
    if (gCardSerialNo[0][0] != 0 && needFormat) {
        if (!fn_800697D0_ask(msgs + 0x5EC)) {
            return 0;
        }
        goto retry;
    }
    if (needFormat) {
        switch (fn_800697D0_choose(msg, (char **)(msgs + 0x758))) {
        case 0:
            fn_800697D0_draw(msgs + 0x704);
            cardFormat(0);
            switch (cardWaitResult()) {
            case -3:
                if (!fn_800697D0_ask(msgs + 0x100)) {
                    return 0;
                }
                goto retry;
            case 0:
                saveMenuPrompt(sFormatOk, 0, 0);
                gCardState[0][0] = 3;
                gCardPresent[0][0] = 1;
                break;
            default:
                if (!fn_800697D0_ask(msgs + 0x41C)) {
                    return 0;
                }
                goto retry;
            }
            break;
        case 1:
            goto retry;
        case 2:
            if (mounted) {
                cardUnmount(0);
                cardWaitResult();
            }
            gCardState[0][0] = -1;
            gCardPresent[0][0] = -1;
            gCardSerialNo[0][0] = 0;
            return 0;
        }
    }
    cardLoadFile(0, gCardDirBuf);
    switch (cardWaitResult()) {
    case 0:
        n = cardLock();
        while (n != 0) {
            n--;
            CARDGetStatus(0, gCardDirBuf[n].fileNo, stat);
            if (strcmp(stat, msgs + 0x770) == 0) {
                found = 1;
                fileNo = gCardDirBuf[n].fileNo;
                break;
            }
        }
        cardUnlock();
        if (cardWaitResult() != 0) {
            saveMenuPrompt(sCardError, sPromptOptsOk, 1);
            return 0;
        }
        if (!found) {
            ok = 0;
        } else {
            if (gSaveImageSrc == 0) {
                gSaveImageSrc = loadOpeningBanner();
                if (gSaveImageSrc == 0) {
                    OSPanic(sSrcName, 0x3FB, sBannerMissing);
                }
                gIconTexPal = 0;
                gBannerTexPal = 0;
                TEXGetPalette(&gBannerTexPal, sBannerTpl);
                TEXGetPalette(&gIconTexPal, sIconTpl);
            }
            src = (SaveRecord *)buildSaveImage(msgs + 0x770, gSaveImageSrc, gBannerTexPal, gIconTexPal, 2, 0, (char *)sSaveDataTitle);
            cardReadFile(0, fileNo, gSaveWriteBuf);
            result = cardWaitResult();
            *gSaveRecordPtr = *src;
            sum = gSaveRecordPtr->checksum;
            gSaveRecordPtr->checksum = 0;
            if (sum != fn_800697D0_sum(gSaveRecordPtr, sizeof(SaveRecord)) || gSaveRecordPtr->okay != 0x4F4B4159) {
                saveMenuPrompt(sSaveCorrupt, sPromptOptsOk, 1);
                switch (CARDDelete(0, msgs + 0x770)) {
                case 0:
                    goto retry;
                case -128:
                case -10:
                case -5:
                case -4:
                case -3:
                case -1:
                    break;
                default:
                    goto retry;
                }
                saveMenuPrompt(sDeleteError, sPromptOptsOk, 1);
                gCardState[0][0] = -1;
                gCardPresent[0][0] = -1;
                gCardSerialNo[0][0] = 0;
                return 0;
            }
            if (result != 0) {
                ok = 0;
            } else {
                gCardState[0][0] = 3;
                ok = 1;
                gCardPresent[0][0] = 1;
            }
        }
        break;
    }
    CARDGetSerialNo(0, &serial);
    cardUnmount(0);
    cardWaitResult();
    if (gCardSerialNo[0][0] != 0 && gCardSerialNo[0][0] != serial) {
        if (!fn_800697D0_ask(msgs + 0x5EC)) {
            return 0;
        }
        goto retry;
    }
    if (ok) {
        needFiles = 0;
        needBytes = 0;
        if (gCardSerialNo[0][0] != 0 && serial != gCardSerialNo[0][0]) {
            if (!fn_800697D0_ask(msgs + 0x194)) {
                return 0;
            }
            goto retry;
        }
    } else {
        needBytes = (cardGetTotalBytes() + 0xFA87) / cardGetTotalBytes();
        needFiles = 1;
    }
    if (cardGetUsedPercent() < needBytes || cardGetFreeFiles() < needFiles) {
        switch (fn_800697D0_choose(msgs + 0x258, (char **)(msgs + 0x764))) {
        case 0:
            goto retry;
        case 1:
            OSResetSystem(1, 0x80000000, 1);
            break;
        case 2:
            return 0;
        }
    } else {
        if (!ok) {
            saveMenuPrompt(msgs + 0x540, sPromptOptsOk, 1);
            gSaveRecordPtr->opts = optionsAudioAndPrefs30;
            memcpy(gSaveRecordPtr->dir, gCardDirSlots, 0x80);
            memset(gSaveRecordPtr->files, 0, 0xA1A0);
            if ((s32)(u8)writeGauntletSave() == 1) {
                saveMenuPrompt(msgs + 0x510, sPromptOptsOk, 1);
                ok = 1;
                gCardState[0][0] = 3;
                gCardPresent[0][0] = 1;
                gCardSerialNo[0][0] = serial;
            } else {
                saveMenuPrompt(msgs + 0x524, sPromptOptsOk, 1);
                goto retry;
            }
        } else {
            gCardState[0][0] = 3;
            gCardPresent[0][0] = 1;
            gCardSerialNo[0][0] = serial;
        }
    }
    return ok;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8006A534.c ===== */
#pragma push
#pragma exceptions on

static inline u32 fn_8006A534_sum(void *data, u32 size) {
    u32 sum = 0;
    u8 *p = data;
    while (size--) {
        sum += *p++;
    }
    return sum;
}

static inline u8 fn_8006A534_ask(char *msg) {
    switch (saveMenuPrompt(msg, sPromptOptsRetry, 2)) {
    case 0:
        return 1;
    case 1:
        gCardState[0][0] = -1;
        gCardPresent[0][0] = -1;
        gCardSerialNo[0][0] = 0;
        return 0;
    }
}

#pragma optimize_for_size on
u8 writeGauntletSave(void) {
    char *msgs = sPromptOkYesNo;
    char *strs = (char *)sFinishSaveCache;
    u64 id = 0;
    s32 i;
    SaveRecord *dst;

    if (gSaveImageSrc == 0) {
        gSaveImageSrc = loadOpeningBanner();
        if (gSaveImageSrc == 0) {
            OSPanic(strs + 0x260, 0x3FB, strs + 0x26C);
        }
        gIconTexPal = 0;
        gBannerTexPal = 0;
        TEXGetPalette(&gBannerTexPal, strs + 0x2A0);
        TEXGetPalette(&gIconTexPal, strs + 0x2B8);
    }
    while (1) {
        for (i = 0; i < 2; i++) {
            pageSaveCacheOut();
            drawMemCardMessage(msgs + 0x598, 0, 0, 0);
            pageSaveCacheIn();
        }
        cardMount(0, gCardWorkArea, cardRemovedCallback);
        switch (cardWaitResult()) {
        case 0:
            CARDGetSerialNo(0, &id);
            break;
        default:
            return 0;
        }
        if (gCardSerialNo[0][0] != 0 && id != gCardSerialNo[0][0]) {
            if (!fn_8006A534_ask(msgs + 0x5EC)) {
                return 0;
            }
            continue;
        }
        dst = (SaveRecord *)buildSaveImage(msgs + 0x770, gSaveImageSrc, gBannerTexPal, gIconTexPal, 2, 0, strs + 0x2CC);
        gSaveRecordPtr->okay = 0x4F4B4159;
        gSaveRecordPtr->checksum = 0;
        gSaveRecordPtr->checksum = fn_8006A534_sum(gSaveRecordPtr, sizeof(SaveRecord));
        *dst = *gSaveRecordPtr;
        for (i = 0; i < 2; i++) {
            pageSaveCacheOut();
            drawMemCardMessage(msgs + 0x6B0, 0, 0, 0);
            pageSaveCacheIn();
        }
        cardWriteFile(0, &sSaveHdr, gSaveWriteBuf);
        if (cardWaitResult() != 0) {
            if (!fn_8006A534_ask(msgs + 0x5EC)) {
                return 0;
            }
            continue;
        }
        gCardSerialNo[0][0] = id;
        cardLoadFile(0, gCardDirBuf);
        cardWaitResult();
        cardUnmount(0);
        cardWaitResult();
        return 1;
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8006A82C.c ===== */
#pragma push
#pragma exceptions on


#pragma optimize_for_size on


static inline void freeAudioBuffers(void) {
    cardUnmount(0);
    cardWaitResult();
    cardExit();
    cardWaitResult();
}

static inline void freeHeaps3(void) {
    u8 *top;
    s32 size;

    OSSetCurrentHeap(gMemCardPrevHeap);
    OSDestroyHeap(gMemCardHeap);
    top = GetHiMemCacheTop();
    size = 0x310000;
    dcsAramReadTop(top - 0x310000, size);
    sysClearFlags(0x40);
}
#pragma optimize_for_size reset

#pragma optimize_for_size on
u8 vmu_exists(s32 chan, const char *name, s32 *out) {
    s32 found;
    s32 allocSize;
    CardDirEntry *ents;
    s32 n;
    u8 unused[8];
    char stat[0x6C];
    u8 unused2[8];

    GetHiMemCacheTop();
    allocSize = 0x2D44C0;
    found = 0;
    initHeapsSize2();
    cardMount(0, gCardWorkArea, cardRemovedCallback);
    cardWaitResult();
    if (cardGetResult() != 0) {
        return 0;
    }
    ents = (CardDirEntry *)heapAlloc(allocSize);
    cardLoadFile(chan, ents);
    if (cardWaitResult() == 0) {
        n = cardLock();
        while (n != 0) {
            n--;
            CARDGetStatus(chan, ents[n].fileNo, stat);
            if (strcmp(stat, name) == 0) {
                found = 1;
                *out = ents[n].fileNo;
                break;
            }
        }
        cardUnlock();
        cardWaitResult();
    }
    freeAudioBuffers();
    freeHeaps3();
    return found;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8006A9DC.c ===== */
#pragma push
void cardRemovedCallback(s32 chan, s32 result) {
    if (chan == 0) {
        pageSaveCacheOut();
        while (CARDProbe(0) == 0) {
            drawMemCardMessage(sPromptPool.text, 0, 0, 0);
        }
        pageSaveCacheIn();
    }
}
#pragma pop

/* ===== auto/text_8006AA40.c ===== */
#pragma push

static inline s32 fn_8006AA40_round(s32 n) {
    n = (n + (s32)cardGetTotalBytes() - 1) / (s32)cardGetTotalBytes();
    return n * (s32)cardGetTotalBytes();
}


static inline u32 *fn_8006AA40_setSize(SaveCardStat *hdr, s32 n) {
    u32 *size;
    n = fn_8006AA40_round(n);
    size = &hdr->size;
    *size = n;
    return size;
}
static inline void fn_8006AA40_alloc(SaveCardStat *hdr, s32 n) {
    u32 *size;
    n = fn_8006AA40_round(n);
    size = &hdr->size;
    *size = n;
    if (gSaveWriteBuf == NULL) {
        gSaveWriteBuf = OSAllocFromHeap(__OSCurrHeap, *size);
    }
    memset(gSaveWriteBuf, 0, *size);
}
static inline void fn_8006AA40_setField(SaveCardStat *hdr, s32 off, s32 shift, s32 val) {
    u16 *bits = (u16 *)((u8 *)hdr + off);
    *bits = (*bits & ~(3 << shift)) | (val << shift);
}
#pragma optimize_for_size on
u8 *buildSaveImage(char *name, u8 *src, ResList *main, ResList *subs, s32 mode, s32 flags, char *desc) {
    u32 j;
    u32 i;
    s32 last;
    u8 *p;
    s32 f;
    s32 m;
    ResEntry *e;

    m = mode & 3;
    f = flags & 4;
    memset(&sSaveHdr, 0, sizeof(SaveCardStat));
    fn_8006AA40_alloc(&sSaveHdr, gSaveFileSize);
    strncpy(sSaveHdr.name, name, 0x20);
    p = gSaveWriteBuf;
    sSaveHdr.commentAddr = 0;
    strncpy((char *)p, (char *)src + 0x1820, 0x20);
    strncpy((char *)p + 0x20, desc, 0x20);
    sSaveHdr.iconAddr = (p + 0x40) - gSaveWriteBuf;
    if (main == NULL) {
        sSaveHdr.bannerFormat = 2;
        memcpy(p + 0x40, src + 0x20, 0x1800);
        p += 0x1840;
    } else {
        e = TEXGet(main, 0);
        switch (e->a->type) {
        case 5:
            sSaveHdr.bannerFormat = 2;
            break;
        case 9:
            sSaveHdr.bannerFormat = 1;
            break;
        default:
            OSPanic(sSrcName, 0x358, sBadBannerFmt);
            break;
        }
        if ((sSaveHdr.bannerFormat & 3) == 2) {
            memcpy(p + 0x40, e->a->data, 0x1800);
            p += 0x1840;
        } else {
            memcpy(p + 0x40, e->a->data, 0xC00);
            memcpy(p + 0xC40, e->b->data, 0x200);
            p += 0xE40;
        }
    }
    if (subs != NULL) {
        for (i = 0; i < subs->count && (s32)i < 8; i++) {
            switch (TEXGet(subs, i)->a->type) {
            case 5:
                fn_8006AA40_setField(&sSaveHdr, 0x34, i * 2, 2);
                break;
            case 9:
                fn_8006AA40_setField(&sSaveHdr, 0x34, i * 2, 1);
                break;
            default:
                OSPanic(sSrcName, 0x385, sBadIconFmt);
                break;
            }
            fn_8006AA40_setField(&sSaveHdr, 0x36, i * 2, m);
        }
        { u16 *bits = (u16 *)((u8 *)&sSaveHdr + 0x36);
        for (; (s32)i < 8; i++) {
            *bits &= ~(3 << (i * 2));
        } }
        last = -1;
        sSaveHdr.bannerFormat |= f;
        for (j = 0; j < subs->count && (s32)j < 8; j++) {
            e = TEXGet(subs, j);
            switch ((sSaveHdr.iconFormat >> (j * 2)) & 3) {
            case 2:
                memcpy(p, e->a->data, 0x800);
                p += 0x800;
                break;
            case 1:
                memcpy(p, e->a->data, 0x400);
                last = j;
                p += 0x400;
                break;
            }
        }
        if (last >= 0) {
            memcpy(p, TEXGet(subs, j)->b->data, 0x200);
            p += 0x200;
        }
    }
    return p;
}
#pragma pop

/* ===== auto/text_8006AE1C.c ===== */
#pragma push
#pragma push
#pragma optimize_for_size on
void *loadOpeningBanner(void) {
    s32 size;
    void *buf;
    s32 file;

    file = sceOpen(sOpeningBnr, 1);
    size = sceLseek(file, 0, 2);
    buf = OSAllocFromHeap(__OSCurrHeap, 0x1960);
    sceLseek(file, 0, 0);
    sceRead(file, buf, size);
    sceClose(file);
    return buf;
}
#pragma pop
#pragma pop

/* ===== auto/text_8006AEA8.c ===== */
#pragma push
#pragma exceptions on

#pragma push
#pragma optimize_for_size on
#pragma opt_propagation off
#pragma scheduling 750
void beginSaveTransaction(void) {
    u8 *top;
    u32 size = 0x310000;
    s32 range[2];

    sysSetFlags(0x40);
    top = GetHiMemCacheTop();
    dcsAramWriteTop(top - 0x310000, 0x310000);
    gMemCardHeap = makeHeap(top - 0x310000, size);
    gMemCardPrevHeap = OSSetCurrentHeap(gMemCardHeap);
    gCardStartBuf = OSAllocFromHeap(__OSCurrHeap, 0x2000);
    gCardWorkArea = OSAllocFromHeap(__OSCurrHeap, 0xA000);
    cardStart(gCardStartBuf + 0x2000, 0x2000, 0x12);
    cardWaitResult();
}
#pragma pop
#pragma pop

/* ===== auto/text_8006AF44.c ===== */
#pragma push
#pragma exceptions on



#pragma opt_propagation off
void restoreSaveCache(u32 arg0) {
    u8 *now = GetHiMemCacheTop();
    u32 start = arg0;
    dcsAramReadTop(now - start, start);
}
#pragma opt_propagation reset
#pragma pop

/* ===== auto/text_8006AF7C.c ===== */
#pragma push
#pragma exceptions on

s32 memCardErrorPrompt(const char *arg0) {
    s32 ret = saveMenuPrompt(arg0, sPromptOptsRetry, 2);

    switch (ret) {
    case 0:
        return 1;
    case 1:
        gCardState[0][0] = -1;
        gCardPresent[0][0] = -1;
        gCardSerialNo[0][0] = 0;
        return 0;
    }
    return ret;
}
#pragma pop

/* ===== auto/text_8006AFE0.c ===== */
#pragma push
#pragma exceptions on
s32 saveMenuPrompt(const char *arg0, char **arg1, s32 arg2) {
    s32 stick;
    s32 sel;
    s32 timer;
    u8 paused;

    sel = 0;
    timer = 30;
    dcsAramWrite(GetHiMemCacheTop() - 0x310000, 0x9E0000, 0x310000);
    dcsAramRead(0xCF0000, GetHiMemCacheTop() - 0x310000, 0x310000);
    paused = sysTestFlags(0x40);
    if (paused) {
        sysClearFlags(0x40);
    }
    do {
        drawMemCardMessage(arg0, arg1, arg2, sel);
        stick = padMenuStickY(-1);
        if (padButtonPressed(-1, 4) != 0 || stick > 0) {
            sel++;
            if (sel >= arg2) {
                sel = 0;
            }
        } else if (padButtonPressed(-1, 8) != 0 || stick < 0) {
            sel--;
            if (sel < 0) {
                sel = arg2 - 1;
            }
        }
        sysHandleReset();
        if (--timer <= 0) {
            timer = 30;
            dcsAramWrite(GetHiMemCacheTop() - 0x310000, 0xCF0000, 0x310000);
            dcsAramRead(0x9E0000, GetHiMemCacheTop() - 0x310000, 0x310000);
            serve_busy(-1);
            dcsAramWrite(GetHiMemCacheTop() - 0x310000, 0x9E0000, 0x310000);
            dcsAramRead(0xCF0000, GetHiMemCacheTop() - 0x310000, 0x310000);
        }
    } while (padButtonReleased(-1, 0x100) == 0);
    dcsAramWrite(GetHiMemCacheTop() - 0x310000, 0xCF0000, 0x310000);
    dcsAramRead(0x9E0000, GetHiMemCacheTop() - 0x310000, 0x310000);
    if (paused) {
        sysSetFlags(0x40);
    }
    return sel;
}
#pragma pop

/* ===== auto/text_8006B188.c ===== */
#pragma push
void pageSaveCacheIn(void) {
    dcsAramWrite(GetHiMemCacheTop() - 0x310000, 0xCF0000, 0x310000);
    dcsAramRead(0x9E0000, GetHiMemCacheTop() - 0x310000, 0x310000);
}
#pragma pop

/* ===== auto/text_8006B1CC.c ===== */
#pragma push
void pageSaveCacheOut(void) {
    dcsAramWrite(GetHiMemCacheTop() - 0x310000, 0x9E0000, 0x310000);
    dcsAramRead(0xCF0000, GetHiMemCacheTop() - 0x310000, 0x310000);
}
#pragma pop

/* .data prompt pool (0x8011CDE0..0x8011D568) */
char sPromptOkYesNo[0xC] =
    "Ok\0"
    "\0"
    "Yes\0"
    "No";
char sPromptRetry[0x8] =
    "Retry";
char sPromptContinueNoSave[0xD0] =
    "Continue Without Saving\0"
    "The Memory Card in Memory Card Slot A\nis not compatible with\nGauntlet Dark Legacy\nIf you decide to continue without saving,\n you will not be able to save\nyour game at a later stage.\n";
char sPromptFormat[0x3DC] =
    "Format\0"
    "\0"
    "Manage Memory Card\0"
    "\0"
    "There is no Memory Card in\nMemory Card Slot A.\nIf you decide to continue without saving,\n you will not be able to save\nyour game at a later stage.\n\0"
    "The Memory Card in Memory Card Slot A was switched.\nPlease re-insert the original Memory Card.\nIf you decide to continue without saving,\n you will not be able to save\nyour game at a later stage.\n\0"
    "No valid Memory Card with\nenough available space was detected\nin Memory Card Slot A.\nA Memory Card with at least\n1 file and 8 blocks available is required\nto save your game.\0"
    "\0"
    "\0"
    "The Memory Card in Slot A must be formatted.\n\0"
    "\0"
    "\0"
    "The Memory Card in Slot A is formatted\nfor another market and must be formatted.\nAll previous saved data will be deleted.\0"
    "\0"
    "\0"
    "The Memory Card in Slot A is corrupt\nand must be formatted.\nAll previous saved data will be deleted.\0"
    "\0"
    "\0"
    "\0"
    "The device in Memory Card Slot A\nis damaged and cannot be used.\nIf you decide to continue without saving,\nyou will not be able to save your game at a later stage.\n";
struct PromptPool sPromptPool = {
    "The Memory Card in Memory Card Slot A\nWas Removed.\nGame Save will be disabled.\0"
    "\0"
    "Save File Created!\0"
    "\0"
    "Save File Creation Failed!\0"
    "\0"
    "Gauntlet will now create a Save File.\nDo not touch the POWER Button\nor the Memory Card.\0"
    "Accessing Memory Card in Slot A.\nDo not touch the POWER Button\nor the Memory Card!\0"
    "\0"
    "Cannot recognize the Memory Card in Slot A\nPlease insert the original Memory Card\nin Slot A.\nIf you decide to continue without saving,\n you will not be able to save\nyour game at a later stage.\n\0"
    "\0"
    "\0"
    "Accessing Memory Card in Slot A.\nDo not touch the POWER Button\nor the Memory Card!\0"
    "\0"
    "Formatting Memory Card in Slot A.\nDo not touch the POWER Button\nor the Memory Card!",
    {sPromptFormat, sPromptRetry, sPromptContinueNoSave},
    {sPromptRetry, sPromptFormat + 8, sPromptContinueNoSave},
};
char sSaveGameName[0x18] =
    "Gauntlet - Dark Legacy";
