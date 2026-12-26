/*
 * memcard.c - savegame layer over dolphin/card (Xbox: MEMCARD.OBJ).
 *
 * Built with cflags_demo plus -inline noauto (configure.py).
 */
#include "types.h"
#include "code/mb/ml_error.h"
#include "code/fakeps2/fakelib.h"
#include "gc/texPalette.h"
#include "code/mb/ml_mem.h"
#include "gc/cardutil.h"
#include "gc/sysservice.h"
#include "code/game/memcard.h"
#include "code/game/main.h"
#include "code/mb/mb_main.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_font.h"
#include "code/mb/mb_blit.h"
#include "code/mb/pb_utils.h"
#include "code/iop/bank.h"
#include "code/game/clock.h"
#include "code/game/controls.h"
#include "code/game/btext.h"
#include "code/game/tutorial.h"
#include "code/game/message.h"
#include "code/game/options.h"
#include "code/mb/vsprintf.h"
#ifdef PLATFORM_PC
#include "code/game/player.h"
#endif

/* ---- libc ------------------------------------------------------------- */
#include "game/libc.h"

/* ---- dolphin ---------------------------------------------------------- */
#include "dolphin/os.h"
#include "dolphin/card.h"
#include "dolphin/vi/vifuncs.h"

/* ---- types (CARDStat, CardDirEntry: gc/cardutil.h) ---------------- */

struct MBFont;

/* ---- data ------------------------------------------------------------- */

/* .bss 0x8025EE80..0x80274600. Functions that touch several of these reach
 * them from the address of the first object (MWCC's pooled .bss base). */
/* 0xB444 bytes that no code reads or writes; only its address appears, as
 * that pool base. Type and whether it is one object or several are unknown;
 * GC-only (Xbox MEMCARD.OBJ, an XSave rewrite, has no such data in the PDB). */
static u8 sMemCardUnused[0xB444];
static CARDStat sSaveHdr;
static SaveRecord sSaveRecord;
AllDirInfo gCardDirSlots[1];

/* .sdata */
char* sPromptOptsOk[1] = {sPromptOkYesNo};
char* sPromptOptsRetry[2] = {sPromptRetry, sPromptContinueNoSave};
SaveRecord* gSaveRecordPtr = &sSaveRecord;
u32 gSaveCacheDirty[2] = {0xFFFFFFFF, 0};

/* .sbss, defined highest address first (gCardSerialNo 0x80344A20 .. prefs_loaded 0x803449D0) */
u64 gCardSerialNo[1][1];
s32 gCardState[1][1];
s32 gCardPresent[1][1];
s32 gCardSlotFileId[1][1];
OSHeapHandle gMemCardHeap;
OSHeapHandle gMemCardPrevHeap;
CardDirEntry* gCardDirBuf;
u8* gCardStartBuf;
u8* gCardWorkArea;
u8* gSaveWriteBuf;
s32 vmu_update_counter;
s32 gSaveFileSize;
u8* gSaveImageSrc;
TEXPalette* gIconTexPal;
TEXPalette* gBannerTexPal;
s32 iBackPollPort;
s32 iBackPollCountdown;
u8 bBackPollPending;
s32 iBackPollSlot;
s32 prefs_loaded;

static inline OSHeapHandle makeHeap(u8 *start, u32 size) {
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

/* initHeapsSize2 with the heap size as a parameter (makeHeap only; the ARAM save always copies
 * 0x310000 bytes). Used by beginSaveTransaction. */
static inline void initHeapsSized(u32 size) {
    u8 *top;

    sysSetFlags(0x40);
    top = GetHiMemCacheTop();
    dcsAramWriteTop(top - 0x310000, 0x310000);
    gMemCardHeap = makeHeap(top - 0x310000, size);
    gMemCardPrevHeap = OSSetCurrentHeap(gMemCardHeap);
    initAudioBuffers();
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

/* ---- forward declarations ---------------------------------------------- */
void pageSaveCacheIn(void);
void pageSaveCacheOut(void);
s32 saveMenuPrompt(const char* msg, char** options, s32 count);
void getSaveFileName(char* pfn, s32 filenum);
u8 beginSaveCacheTransaction(void);
void restoreSaveCache(u32 size);
void beginSaveTransaction(void);
u8 loadGauntletSave(void);
u8 writeGauntletSave(void);
void* loadOpeningBanner(void);
void cardRemovedCallback(s32 chan, s32 result);
u8 findCardFile(s32 chan, const char* name, s32* fileNoOut);
s32 saveMount(s32 portnum, s32 slotnum, s32 formatok);


static inline s32 beginSaveCacheOk(void) {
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

static inline void endSaveCacheTransaction(void) {
    cardExit();
    cardWaitResult();
    OSSetCurrentHeap(gMemCardPrevHeap);
    OSDestroyHeap(gMemCardHeap);
    restoreSaveCache(0x310000);
    sysClearFlags(0x40);
    LogfilePrintf(sFinishSaveCache);
    gSaveImageSrc = 0;
}

#ifdef PLATFORM_PC
/* PC: heroes are not kept in the Memory Card's one Gauntlet file (8 heroes; the whole file is read, staged and
   written again on each save) but each in its own small file (port/sdk/card.c pc_hero_*), as many as wanted; the
   list stays in memory. The options go with each hero save to their own file too. The heroes already on the card
   are copied out once, at the same numbers; the card file is left as it was. */
typedef struct PcHeroFile {
    char magic[4];          /* "GDLH" */
    u32 version;            /* 1, or 2: in one of the colours of players 5 to 8 (pc_hero_version) */
    SavedFileInfo info;
    SaveFileBlock block;
} PcHeroFile;
typedef struct PcOptsFile {
    char magic[4];          /* "GDLO" */
    u32 size;               /* sizeof(PREFS) */
    PREFS opts;
} PcOptsFile;
int pc_heroes_copied(void);
int pc_heroes_set_copied(void);
int pc_hero_exists(int num);
int pc_hero_read(int num, void *buf, int size);
int pc_hero_write(int num, const void *buf, int size);
int pc_hero_remove(int num);
int pc_hero_scan(int *nums, int max);
int pc_opts_read(void *buf, int size);
int pc_opts_write(const void *buf, int size);
void host_log(const char *fmt, ...);
static PcHeroFile pc_hero_buf;

/* The four-player releases (1.0.0-beta1) have no room for the colours of players 5 to 8 and read past their tables with
   one. They take only version 1 and list anything else as "Damaged", so a hero in such a colour is saved as version 2;
   the others stay readable there. */
static u32 pc_hero_version(const SaveFileBlock *b) {
    s32 color = ((const s8 *)b)[0x0A];   /* PlayerSave.last_color */
    return color >= 4 && color < NUM_COLORS ? 2 : 1;
}
static s32 pc_hero_ok(const PcHeroFile *h) {
    return memcmp(h->magic, "GDLH", 4) == 0 && (h->version == 1 || h->version == 2);
}
static SavedFileInfo *pc_dir;           /* entry n = hero file n; level -1 = free */
static s32 pc_dir_cap, pc_dir_last = -1, pc_dir_ready;

void *low_alloc(size_t size);   /* port/host/lowmem.c: the game reaches this list through a 4-byte pointer */
void low_free(void *p);

static void pc_dir_fit(s32 n) {
    s32 cap = pc_dir_cap ? pc_dir_cap : 64;
    SavedFileInfo *more;
    s32 i;
    if (n <= pc_dir_cap) {
        return;
    }
    while (cap < n) {
        cap *= 2;
    }
    more = (SavedFileInfo *)low_alloc(cap * sizeof(SavedFileInfo));
    if (pc_dir_cap) {
        memcpy(more, pc_dir, pc_dir_cap * sizeof(SavedFileInfo));
        low_free(pc_dir);
    }
    pc_dir = more;
    for (i = pc_dir_cap; i < cap; i++) {
        memset(&pc_dir[i], 0, sizeof(SavedFileInfo));
        pc_dir[i].level = -1;
        strcpy(pc_dir[i].name, "Empty");
    }
    pc_dir_cap = cap;
}

static void pc_dir_name_fix(SavedFileInfo *e) {
    if (e->level == -1 || e->name[0] == 0) {
        memset(e->name, 0, sizeof(e->name));
        strcpy(e->name, "Empty");
    } else if (strncmp(e->name, "Empty", 8) == 0 || strncmp(e->name, "_____", 8) == 0) {
        memset(e->name, 0, sizeof(e->name));
        strcpy(e->name, "NoName");
    }
}

static void pc_heroes_copy_from_card(void) {
    SavedFileInfo *e;
    s32 i, to;
    s32 n = 0;
    s32 ok = 0;
    static PcHeroFile old;

    if (pc_heroes_copied()) {
        return;
    }
    if (beginSaveCacheOk()) {
        ok = 1;
        for (i = 0; i < 8; i++) {
            e = &((AllDirInfo *)gSaveRecordPtr->dir)->entries[i];
            if (e->level == -1 || e->name[0] == 0) {
                continue;
            }
            memcpy(pc_hero_buf.magic, "GDLH", 4);
            pc_hero_buf.version = pc_hero_version(&gSaveRecordPtr->files[i]);
            pc_hero_buf.info = *e;
            pc_hero_buf.block = gSaveRecordPtr->files[i];
            to = i;
            if (pc_hero_exists(i)) {   /* an earlier copy did not finish: never write over a hero saved since */
                if (pc_hero_read(i, &old, sizeof(old)) && memcmp(&old, &pc_hero_buf, sizeof(old)) == 0) {
                    continue;
                }
                for (to = 8; pc_hero_exists(to); to++) {
                }
            }
            if (pc_hero_write(to, &pc_hero_buf, sizeof(pc_hero_buf))) {
                n++;
            } else {
                ok = 0;
            }
        }
    }
    endSaveCacheTransaction();
    if (ok) {
        pc_heroes_set_copied();
    }
    host_log("saves: %d heroes copied from the Memory Card file to save\\heroes%s\n", (int)n,
             ok ? "" : " (not finished: tried again at the next start)");
}

static void pc_dir_load(void) {
    s32 *nums;
    s32 n, i, k;

    if (pc_dir_ready) {
        return;
    }
    pc_dir_ready = 1;
    pc_heroes_copy_from_card();
    pc_dir_fit(2);
    n = pc_hero_scan(NULL, 0);
    nums = (s32 *)malloc((n + 1) * sizeof(s32));
    k = pc_hero_scan((int *)nums, n);
    if (k < n) {
        n = k;
    }
    for (i = 0; i < n; i++) {
        if (!pc_hero_read(nums[i], &pc_hero_buf, sizeof(pc_hero_buf)) || !pc_hero_ok(&pc_hero_buf)) {
            /* listed as taken, so no new hero is saved over it (a save there by hand asks first) */
            host_log("saves: hero file %d can't be read as a hero, left alone\n", (int)nums[i]);
            memset(&pc_hero_buf, 0, sizeof(pc_hero_buf));
            strcpy(pc_hero_buf.info.name, "Damaged");
        }
        if (pc_hero_buf.info.level == -1 || pc_hero_buf.info.name[0] == 0) {
            continue;
        }
        pc_dir_fit(nums[i] + 2);
        pc_dir[nums[i]] = pc_hero_buf.info;
        pc_dir_name_fix(&pc_dir[nums[i]]);
        if (nums[i] > pc_dir_last) {
            pc_dir_last = nums[i];
        }
    }
    free(nums);
    host_log("saves: %d hero files\n", (int)n);
}

/* how many entries the Load/Save lists have: every hero file number up to the last one, then one free */
s32 pc_dir_count(void) {
    pc_dir_load();
    pc_dir_fit(pc_dir_last + 2);
    return pc_dir_last + 2;
}

/* may a hero of this name be saved to file i without asking? Yes if the file holds that hero or is not there; the disk is
   asked, not the list: another copy of the game may have saved a hero there since */
s32 pc_hero_file_free_for(s32 i, const char *name) {
    if (!pc_hero_exists(i)) {
        return 1;
    }
    return name != NULL && (!pc_hero_read(i, &pc_hero_buf, sizeof(pc_hero_buf)) || !pc_hero_ok(&pc_hero_buf) ||
                            strncmp(((const PlayerSave *)&pc_hero_buf.block)->name, name, 8) == 0);
}

SavedFileInfo *pc_dir_entry(s32 i) {
    static SavedFileInfo none = { -1, 0, "Empty" };
    pc_dir_load();
    if (i < 0 || i >= pc_dir_cap) {
        return &none;
    }
    return &pc_dir[i];
}

/* the class hero i was last played as, and that class's level; 0: the file can't be read as a hero */
s32 pc_dir_about(s32 i, s32 *cls, s32 *level) {
    const PlayerSave *hero = (const PlayerSave *)&pc_hero_buf.block;
    if (!pc_hero_read(i, &pc_hero_buf, sizeof(pc_hero_buf)) || !pc_hero_ok(&pc_hero_buf) || hero->last_alttype < 0 ||
        hero->last_alttype >= 16) {
        return 0;
    }
    *cls = hero->last_alttype;
    *level = ExpToLevel(hero->atts[hero->last_alttype].exp);
    return 1;
}

/* the hero saved last, as pc_dir_about tells it, and its colour; 0: there is none. The list is left alone: this is for the
   launcher's small window, which changes nothing */
s32 pc_dir_newest(s32 *cls, s32 *level, s32 *color) {
    int pc_hero_newest(void);
    s32 i = pc_hero_newest();
    if (i < 0 || !pc_dir_about(i, cls, level)) {
        return 0;
    }
    *color = ((const PlayerSave *)&pc_hero_buf.block)->last_color;
    return 1;
}

/* deletes hero i (select.c asks first); its number is free again. 0: the file could not be moved away, nothing changed */
s32 pc_dir_delete(s32 i) {
    pc_dir_load();
    if (i < 0 || i >= pc_dir_cap || !pc_hero_remove(i)) {
        return 0;
    }
    host_log("saves: hero file %d deleted (%.8s)\n", (int)i, pc_dir[i].name);
    pc_dir[i].level = -1;
    pc_dir_name_fix(&pc_dir[i]);
    while (pc_dir_last >= 0 && pc_dir[pc_dir_last].level < 0) {
        pc_dir_last--;
    }
    return 1;
}

void pc_prefs_apply(PREFS *p);

static void pc_opts_apply(PREFS *p) {
    static PcOptsFile o;
    if (pc_opts_read(&o, sizeof(o)) && memcmp(o.magic, "GDLO", 4) == 0 && o.size == sizeof(PREFS)) {
        *p = o.opts;
    }
}
#endif

/* Xbox/PS2 MEMCARD static save_vmu_directory(port, slot) (PDB parameters);
 * PS2 add_vmu_file calls it and keeps its result in a local, as here; that
 * local holds the frame slot an unused pad array stood in for. */
static inline s32 save_vmu_directory(s32 port, s32 slot) {
    s32 ret;

    ret = beginSaveCacheOk();
    if (ret) {
        memcpy(gSaveRecordPtr->dir, &(&gCardDirSlots[port])[slot], 0x80);
        writeGauntletSave();
        gSaveCacheDirty[0] |= 0xFFFFFFFF;
        endSaveCacheTransaction();
    } else {
        endSaveCacheTransaction();
    }
    return ret;
}

s32 add_vmu_file(s32 port, s32 slot, s32 file, const char *desc, s32 level, s32 type) {
    s32 ret;

#ifdef PLATFORM_PC
    if (file >= 0) {   /* the hero's own file: its list entry */
        SavedFileInfo *e;
        pc_dir_load();
        pc_dir_fit(file + 2);
        e = &pc_dir[file];
        memset(e->name, 0, sizeof(e->name));
        strncpy(e->name, desc, 8);
        e->level = level;
        e->type = type;
        if (level >= 0 && file > pc_dir_last) {
            pc_dir_last = file;
        }
        if (!pc_hero_read(file, &pc_hero_buf, sizeof(pc_hero_buf)) || memcmp(pc_hero_buf.magic, "GDLH", 4) != 0) {
            pc_dir_name_fix(e);
            return 0;
        }
        pc_hero_buf.info = *e;
        ret = pc_hero_write(file, &pc_hero_buf, sizeof(pc_hero_buf));
        pc_dir_name_fix(e);
        return ret;
    }
#endif
    strncpy((&gCardDirSlots[port])[slot].entries[file].name, desc, 8);
    (&gCardDirSlots[port])[slot].entries[file].level = level;
    (&gCardDirSlots[port])[slot].entries[file].type = type;
    ret = save_vmu_directory(port, slot);
    return ret;
}

/* PS2/Xbox vmu_directory_exists: PS2 calls the static saveExists(port, slot,
 * -1) for each ready card; here that body is open code for port 0 / slot 0
 * (saveMount, the translatePortAndSlot range test, getSaveFileName with
 * filenum -1 in fileNo, then the card lookup). PS2 do_player_select calls
 * vmu_exists and vmu_directory_exists, as select.c does. GC emits memcard's
 * functions in reverse PS2 order: add_vmu_file, vmu_directory_exists,
 * get_vmu_directory, vmu_exists. */
s32 vmu_directory_exists(void) {
    union {
        char *ptr;
    } saveName;
    s32 x;
    s32 result;
    s32 *pPresent;
    char fn[64];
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
        } else {
            if (x < 0 || x > 1) {
                ok = 0;
            } else {
                ok = 1;
            }
            if (!ok) {
                r = 0;
            } else {
                getSaveFileName(fn, fileNo);
                r = findCardFile(0, saveName.ptr, &fileNo);
            }
        }
        if (r != 0) {
            result = 1;
        }
    }
    return result;
}

static inline AllDirInfo *dirSlotAt(AllDirInfo *slots, s32 a, s32 b) {
    return slots + a + b;
}

static inline void copySaveDirToSlot(s32 a, s32 b) {
    memcpy(&((AllDirInfo (*)[1])gCardDirSlots)[a][b], gSaveRecordPtr->dir, 0x80);
}

/* Xbox/PS2 MEMCARD load_vmu_directory(port, slot) (PDB parameters); PS2
 * get_vmu_directory calls it and keeps its result in a local, as here. */
static inline s32 load_vmu_directory(s32 port, s32 slot) {
    s32 bit = port * 4 + slot;
    s32 ok = 1;

    if (gSaveCacheDirty[0] & (1 << bit)) {
        ok = beginSaveCacheOk();
        if (ok) {
            copySaveDirToSlot(port, slot);
        }
        endSaveCacheTransaction();
        if (ok) {
            gSaveCacheDirty[0] &= ~(1 << bit);
        }
    } else {
        copySaveDirToSlot(port, slot);
    }
    return ok;
}

s32 get_vmu_directory(s32 port, s32 slot) {
    AllDirInfo *s;
    char *name;
    SavedFileInfo *e;
    s32 i;
    s32 ret;

#ifdef PLATFORM_PC
    return pc_dir_count();
#endif
    ret = load_vmu_directory(port, slot);
    if (!ret) {
        return -1;
    }
    s = dirSlotAt(gCardDirSlots, port, slot);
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


/* PS2/Xbox vmu_exists: no calls; per card, 1 or more when ready, -1/-2
 * otherwise, as the PS2 body (which loops over 2 ports x 4 slots); here
 * port 0 / slot 0 only. */
s32 vmu_exists(void) {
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


s32 saveLoad(s32 portnum, s32 slotnum, s32 filenum, SaveFileBlock *pbuf, s32 *psizebytes) {
    u8 valid;
    s32 result;
    char fn[0x4C];
    char name[0x50];
    u8 *top;
    u32 size;

#ifdef PLATFORM_PC
    if (filenum >= 0) {   /* the hero's own file */
        pc_dir_load();
        if (pc_hero_read(filenum, &pc_hero_buf, sizeof(pc_hero_buf)) && pc_hero_ok(&pc_hero_buf)) {
            *pbuf = pc_hero_buf.block;
            return 1;
        }
        host_log("saves: hero file %d can't be read\n", (int)filenum);
        return 0;
    }
#endif
    if (saveMount(portnum, slotnum, 0) <= 0) {
        return 0;
    }
    if (portnum < 0 || portnum > 1) {
        valid = 0;
    } else {
        valid = 1;
    }
    if (!valid) {
        return 0;
    }
    if (filenum == -2) {
        strcpy(fn, sGameOptsName);
    } else if (filenum == -1) {
        strcpy(fn, sDirInfoName);
    } else {
        sprintf(fn, sSaveNameFmt, filenum + 1);
    }
    gSaveImageSrc = 0;
    gSaveWriteBuf = 0;
    LogfilePrintf(sBeginSaveCache);
    while (FileSystemReading() != 0) {
        serve_busy(-1);
    }
    beginSaveTransaction();
    gCardDirBuf = OSAllocFromHeap(__OSCurrHeap, 0x2D44C0);
    if (loadGauntletSave()) {
        *pbuf = gSaveRecordPtr->files[filenum];
        result = 1;
    } else {
        result = 0;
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
    LogfilePrintf(sFinishSaveCache);
    gSaveImageSrc = 0;
    return (u8)result;
}

s32 saveSave(s32 portnum, s32 slotnum, s32 filenum, SaveFileBlock *pbuf, s32 sizebytes) {
    char fn[0x50];
    char name[0xc];
    u8 *top;
    u32 size;

#ifdef PLATFORM_PC
    if (filenum >= 0) {   /* the hero's own file with its list entry, then the options */
        static PcOptsFile o;
        const PlayerSave *hero = (const PlayerSave *)pbuf;
        pc_dir_load();
        pc_dir_fit(filenum + 2);
        memcpy(pc_hero_buf.magic, "GDLH", 4);
        pc_hero_buf.version = pc_hero_version(pbuf);
        memset(&pc_hero_buf.info, 0, sizeof(pc_hero_buf.info));
        strncpy(pc_hero_buf.info.name, hero->name, 8);
        pc_hero_buf.info.level = hero->leveltot;
        pc_hero_buf.info.type = hero->last_alttype;
        pc_hero_buf.block = *pbuf;
        if (!pc_hero_write(filenum, &pc_hero_buf, sizeof(pc_hero_buf))) {
            return 0;
        }
        pc_dir[filenum] = pc_hero_buf.info;
        pc_dir_name_fix(&pc_dir[filenum]);
        if (filenum > pc_dir_last) {
            pc_dir_last = filenum;
        }
        memcpy(o.magic, "GDLO", 4);
        o.size = sizeof(PREFS);
        o.opts = GamePrefs;
        pc_opts_write(&o, sizeof(o));
        return 1;
    }
#endif
    if (saveMount(portnum, slotnum, 0) <= 0) {
        return 0;
    }
    if (filenum == -2) {
        strcpy(fn, sGameOptsName);
    } else if (filenum == -1) {
        strcpy(fn, sDirInfoName);
    } else {
        sprintf(fn, sSaveNameFmt, filenum + 1);
    }
    gSaveImageSrc = 0;
    gSaveWriteBuf = 0;
    LogfilePrintf(sBeginSaveCache);
    while (FileSystemReading() != 0) {
        serve_busy(-1);
    }
    beginSaveTransaction();
    gCardDirBuf = OSAllocFromHeap(__OSCurrHeap, 0x2D44C0);
    loadGauntletSave();
    gSaveRecordPtr->opts = GamePrefs;
    gSaveRecordPtr->files[filenum] = *pbuf;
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
    LogfilePrintf(sFinishSaveCache);
    gSaveImageSrc = 0;
    return 1;
}


s32 saveFileSize(void) {
    return 0x1F510;
}


/* The range test of PS2/Xbox translatePortAndSlot(int *pport, int *pslot);
 * written with pointer parameters it grows saveGetFreeBytes' frame by 40. */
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

s32 saveGetFreeBytes(s32 portnum, s32 slotnum) {
    s32 *p = GetSlot(portnum, slotnum);

    if (*p >= 0) {
        return *p;
    }
    if (!IsValidIndex(portnum)) {
        return -1;
    }
    *GetSlot(portnum, slotnum) = cardGetFreeBytes();
    return *GetSlot(portnum, slotnum);
}


static inline s32 soundModeIsStereo(void) {
    if (OSGetSoundMode() == NULL) {
        return 0;
    }
    return 1;
}

/* Xbox InitPreferences (void(), PDB); gamemain.c calls it once from the
 * attract loop under Xbox game_main's static prefs_initted. Not in the PS2
 * build. */
void InitPreferences(void) {
    PREFS *p = &GamePrefs;
    const char *msg = sFinishSaveCache;
    s32 i = 0;
    char name[0x10];

    if (saveMount(0, 0, 0) != 0 && prefs_loaded == 0) {
        prefs_loaded = 1;
        if (beginSaveCacheTransaction()) {
            *p = gSaveRecordPtr->opts;
        }
#ifdef PLATFORM_PC
        pc_opts_apply(p);
#endif
        cardExit();
        cardWaitResult();
        OSSetCurrentHeap(gMemCardPrevHeap);
        OSDestroyHeap(gMemCardHeap);
        restoreSaveCache(0x310000);
        sysClearFlags(0x40);
        LogfilePrintf(msg + i);
        gSaveImageSrc = 0;
        p->mono_stereo = soundModeIsStereo();
#ifdef PLATFORM_PC
        pc_prefs_apply(p);   /* options.c: game.ini has the last word */
#endif
    }
}


static inline AllDirInfo *GetDirSlot(s32 a, s32 b) {
    return &(&gCardDirSlots[a])[b];
}

static inline SavedFileInfo *GetEntry(s32 a, s32 b, s32 c) {
    return GetDirSlot(a, b)->entries + c;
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


/* PS2 InitMemCard: PS2 InitControls calls it (as controls.c here); its body
 * resets the directory entries (PS2 init_all_dir_info -> init_files, inlined
 * here), initialises the card layer (sceMcInit there, cardInit here) and the
 * back-poll state. */
void InitMemCard(void) {
    char buf[0x20];
    s32 a;
    s32 b;

    for (a = 0; a < 1; a++) {
        for (b = 0; b < 1; b++) {
            ClearSlot(a, b);
            GetDirSlot(a, b)->last_file = 0;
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


static inline AllDirInfo *createDirSlot(s32 a, s32 b) {
    return gCardDirSlots + a + b;
}

static inline SavedFileInfo *createDirEntry(s32 a, s32 b, s32 c) {
    return createDirSlot(a, b)->entries + c;
}


static inline void freeCardHeapAndCache(void) {
    u8 *top;
    s32 size;

    OSSetCurrentHeap(gMemCardPrevHeap);
    OSDestroyHeap(gMemCardHeap);
    top = GetHiMemCacheTop();
    size = 0x310000;
    dcsAramReadTop(top - 0x310000, size);
    sysClearFlags(0x40);
}


static inline void clearDirSlotEntries(s32 a, s32 b) {
    s32 i;
    SavedFileInfo *e;

    for (i = 0; i < 8; i++) {
        e = createDirEntry(a, b, i);
        e->level = -1;
        e->type = -1;
        strcpy(e->name, "Empty");
    }
}

s32 MemCardCreateGaunt(s32 portnum, s32 slotnum) {
    char buf[0x80];

    clearDirSlotEntries(portnum, slotnum);
    if (saveMount(portnum, slotnum, 1) <= 0) {
        return 0;
    }
    gSaveImageSrc = 0;
    gSaveWriteBuf = 0;
    LogfilePrintf(sBeginSaveCache);
    while (FileSystemReading() != 0) {
        serve_busy(-1);
    }
    beginSaveTransaction();
    gCardDirBuf = OSAllocFromHeap(__OSCurrHeap, 0x2D44C0);
    loadGauntletSave();
    gSaveRecordPtr->opts = GamePrefs;
    memcpy(gSaveRecordPtr->dir, gCardDirSlots, 0x80);
    memset(gSaveRecordPtr->files, 0, 0xA1A0);
    writeGauntletSave();
    gSaveCacheDirty[0] |= 0xFFFFFFFF;
    cardExit();
    cardWaitResult();
    freeCardHeapAndCache();
    LogfilePrintf(sFinishSaveCache);
    gSaveImageSrc = 0;
    return 1;
}

s32 saveMount(s32 portnum, s32 slotnum, s32 formatok) {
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

    slot = chan = portnum * 4 + slotnum;
    LogfilePrintf(sEnteredSaveMount, portnum, slotnum);
    if (chan > 1) {
        return 0;
    }
    state = &gCardState[portnum][slotnum];
    status = &gCardPresent[portnum][slotnum];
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
    gCardSlotFileId[portnum][slotnum] = -1;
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
        if (formatok != 0) {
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
        LogfilePrintf(sSaveMountRet1);
        return 1;
    }
    LogfilePrintf(sSaveMountRetM1);
    gCardSerialNo[portnum][slotnum] = 0;
    return -1;
}


static inline void restoreCardHeapAndCache(void) {
    u8 *top;
    s32 size;

    OSSetCurrentHeap(gMemCardPrevHeap);
    OSDestroyHeap(gMemCardHeap);
    top = GetHiMemCacheTop();
    size = 0x310000;
    dcsAramReadTop(top - 0x310000, size);
    sysClearFlags(0x40);
}

static inline s32 resetImageSrcIsStereo(void) {
    s32 v;

    gSaveImageSrc = 0;
    v = OSGetSoundMode() == NULL ? 0 : 1;
    return v;
}
/* PS2/Xbox check_prefs_loaded(port, slot) (int(int, int), PDB): loads the
 * options once (PS2 saveLoad with filenum -2) and returns 1, else 0; PS2
 * PlayerLoadSaveFile calls it before OptionsSetup, as player.c does. */
s32 check_prefs_loaded(s32 port, s32 slot) {
    s32 ret = 0;

    if (prefs_loaded == 0) {
        prefs_loaded = 1;
        gSaveImageSrc = 0;
        gSaveWriteBuf = 0;
        LogfilePrintf(sBeginSaveCache);
        while (FileSystemReading() != 0) {
            serve_busy(-1);
        }
        beginSaveTransaction();
        gCardDirBuf = OSAllocFromHeap(__OSCurrHeap, 0x2D44C0);
        if (loadGauntletSave()) {
            ret = 1;
            GamePrefs = gSaveRecordPtr->opts;
        } else {
            ret = 0;
        }
#ifdef PLATFORM_PC
        pc_opts_apply(&GamePrefs);
#endif
        cardExit();
        cardWaitResult();
        restoreCardHeapAndCache();
        LogfilePrintf(sFinishSaveCache);
        GamePrefs.mono_stereo = resetImageSrcIsStereo();
#ifdef PLATFORM_PC
        pc_prefs_apply(&GamePrefs);   /* options.c: game.ini has the last word */
#endif
    }
    return ret;
}

void getSaveFileName(char *pfn, s32 filenum) {

    if (filenum == -2) {
        strcpy(pfn, sGameOptsName);
    } else if (filenum == -1) {
        strcpy(pfn, sDirInfoName);
    } else {
        sprintf(pfn, sSaveNameFmt, filenum + 1);
    }
}


void set_directory_refresh_flags(s32 dirty_flag) {
    gSaveCacheDirty[0] |= dirty_flag;
}


u8 beginSaveCacheTransaction(void) {
    s32 unused[4]; // never accessed; without it the frame shrinks from 40 to 24 bytes

    gSaveImageSrc = 0;
    gSaveWriteBuf = 0;
    LogfilePrintf(sBeginSaveCache);
    while (FileSystemReading() != 0) {
        serve_busy(-1);
    }
    initHeapsSize2();
    gCardDirBuf = heapAlloc(0x2D44C0);
    return loadGauntletSave();
}


static inline u32 checksumForLoad(void *data, u32 size) {
    u8 *p = data;
    u32 sum = 0;
    while (size--) {
        sum += *p++;
    }
    return sum;
}

#ifdef PLATFORM_PC
/* PC: the "Memory Card" is the save folder. Nothing is shown while it works; what can really go wrong is told in these
   words, whatever the card's own message would be. */
static char sPcCantSave[] =
    "The game can't use its save folder.\nThe disk may be full,\nor the folder may be write-protected.\n"
    "If you decide to continue without saving,\nyour heroes will not be kept.\n";
static const char sPcSaveDamaged[] =
    "The game's save file is damaged\nand must be replaced.\nHeroes saved in their own files\nare not affected.";
static const char sPcSaveStays[] = "The damaged save file can't be replaced.\nSaving is turned off.";
#endif

static inline u8 askRetryOnLoad(char *msg) {
#ifdef PLATFORM_PC
    msg = sPcCantSave;
#endif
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

static inline s32 askThreeWayOnLoad(char *msg, char **opts) {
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

static inline void drawCardMessageBothBuffers(char *msg) {
    s32 i;

#ifdef PLATFORM_PC
    return;   /* "Accessing Memory Card..." */
#endif
    for (i = 0; i < 2; i++) {
        pageSaveCacheOut();
        EmergencyDialogBox(msg, 0, 0, 0);
        pageSaveCacheIn();
    }
}

/* behind the texts, off from sPromptOkYesNo */
#ifdef PC_PTR8
#define sPromptPool_optsA(msgs) sPromptPool.optsA
#define sPromptPool_optsB(msgs) sPromptPool.optsB
#define SAVE_GAME_NAME(msgs) sSaveGameName
#else
#define sPromptPool_optsA(msgs) ((char **)((msgs) + 0x758))
#define sPromptPool_optsB(msgs) ((char **)((msgs) + 0x764))
#define SAVE_GAME_NAME(msgs) ((msgs) + 0x770)
#endif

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
    char stat[0x70]; /* a CARDStat (0x6C) here moves the locals 4 bytes */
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
    drawCardMessageBothBuffers(msgs + 0x6B0);
    pbPulseTime();
    start = sSeconds;
    do {
        result = CARDProbeEx(0, &memSize, &sectorSize);
        pbPulseTime();
        if ((f32)sSeconds - start > 5000.0f) {
            if (!askRetryOnLoad(msgs + 0x41C)) {
                return 0;
            }
            goto retry;
        }
    } while (result == -1);
    switch (result) {
    case -3:
        if (!askRetryOnLoad(msgs + 0x100)) {
            return 0;
        }
        goto retry;
    case -2:
    case -128:
        if (!askRetryOnLoad(msgs + 0x41C)) {
            return 0;
        }
        goto retry;
    case 0:
        break;
    }
    if (sectorSize != 0x2000) {
        if (!askRetryOnLoad(msgs + 0x2C)) {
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
        if (!askRetryOnLoad((char *)sDeviceDamaged)) {
            return 0;
        }
        goto retry;
    case -2:
        if (!askRetryOnLoad((char *)sAnotherDevice)) {
            return 0;
        }
        goto retry;
    case -3:
        if (!askRetryOnLoad(msgs + 0x100)) {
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
            if (!askRetryOnLoad(msgs + 0x100)) {
                return 0;
            }
            goto retry;
        case -128:
            if (!askRetryOnLoad(msgs + 0x41C)) {
                return 0;
            }
            goto retry;
        case 0:
            break;
        }
    }
    if (gCardSerialNo[0][0] != 0 && needFormat) {
        if (!askRetryOnLoad(msgs + 0x5EC)) {
            return 0;
        }
        goto retry;
    }
    if (needFormat) {
        switch (askThreeWayOnLoad(msg, sPromptPool_optsA(msgs))) {
        case 0:
            drawCardMessageBothBuffers(msgs + 0x704);
            cardFormat(0);
            switch (cardWaitResult()) {
            case -3:
                if (!askRetryOnLoad(msgs + 0x100)) {
                    return 0;
                }
                goto retry;
            case 0:
                saveMenuPrompt(sFormatOk, 0, 0);
                gCardState[0][0] = 3;
                gCardPresent[0][0] = 1;
                break;
            default:
                if (!askRetryOnLoad(msgs + 0x41C)) {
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
            CARDGetStatus(0, gCardDirBuf[n].fileNo, (CARDStat *)stat);
            if (strcmp(stat, SAVE_GAME_NAME(msgs)) == 0) {
                found = 1;
                fileNo = gCardDirBuf[n].fileNo;
                break;
            }
        }
        cardUnlock();
        if (cardWaitResult() != 0) {
#ifdef PLATFORM_PC
            saveMenuPrompt(sPcCantSave, sPromptOptsOk, 1);
            return 0;
#endif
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
            src = (SaveRecord *)buildSaveImage(SAVE_GAME_NAME(msgs), gSaveImageSrc, gBannerTexPal, gIconTexPal, 2, 0, (char *)sSaveDataTitle);
            cardReadFile(0, fileNo, gSaveWriteBuf);
            result = cardWaitResult();
            *gSaveRecordPtr = *src;
            sum = gSaveRecordPtr->checksum;
            gSaveRecordPtr->checksum = 0;
            if (sum != checksumForLoad(gSaveRecordPtr, sizeof(SaveRecord)) || gSaveRecordPtr->okay != 0x4F4B4159) {
#ifdef PLATFORM_PC
                saveMenuPrompt(sPcSaveDamaged, sPromptOptsOk, 1);
#else
                saveMenuPrompt(sSaveCorrupt, sPromptOptsOk, 1);
#endif
                switch (CARDDelete(0, SAVE_GAME_NAME(msgs))) {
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
#ifdef PLATFORM_PC
                saveMenuPrompt(sPcSaveStays, sPromptOptsOk, 1);
#else
                saveMenuPrompt(sDeleteError, sPromptOptsOk, 1);
#endif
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
        if (!askRetryOnLoad(msgs + 0x5EC)) {
            return 0;
        }
        goto retry;
    }
    if (ok) {
        needFiles = 0;
        needBytes = 0;
        if (gCardSerialNo[0][0] != 0 && serial != gCardSerialNo[0][0]) {
            if (!askRetryOnLoad(msgs + 0x194)) {
                return 0;
            }
            goto retry;
        }
    } else {
        needBytes = (cardGetTotalBytes() + 0xFA87) / cardGetTotalBytes();
        needFiles = 1;
    }
    if (cardGetUsedPercent() < needBytes || cardGetFreeFiles() < needFiles) {
#ifdef PLATFORM_PC
        if (!askRetryOnLoad(NULL)) {
            return 0;
        }
        goto retry;
#endif
        switch (askThreeWayOnLoad(msgs + 0x258, sPromptPool_optsB(msgs))) {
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
#ifndef PLATFORM_PC   /* PC: the file is made without a word */
            saveMenuPrompt(msgs + 0x540, sPromptOptsOk, 1);
#endif
            gSaveRecordPtr->opts = GamePrefs;
            memcpy(gSaveRecordPtr->dir, gCardDirSlots, 0x80);
            memset(gSaveRecordPtr->files, 0, 0xA1A0);
            if ((s32)(u8)writeGauntletSave() == 1) {
#ifndef PLATFORM_PC
                saveMenuPrompt(msgs + 0x510, sPromptOptsOk, 1);
#endif
                ok = 1;
                gCardState[0][0] = 3;
                gCardPresent[0][0] = 1;
                gCardSerialNo[0][0] = serial;
            } else {
#ifdef PLATFORM_PC
                if (gCardState[0][0] == -1) {
                    return 0;   /* "Continue Without Saving" was the answer: don't ask again and again */
                }
#endif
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


static inline u32 checksumForWrite(void *data, u32 size) {
    u32 sum = 0;
    u8 *p = data;
    while (size--) {
        sum += *p++;
    }
    return sum;
}

static inline u8 askRetryOnWrite(char *msg) {
#ifdef PLATFORM_PC
    msg = sPcCantSave;
#endif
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

/* writeGauntletSave reaches its .rodata strings as offsets from sFinishSaveCache; the PC build names them */
#ifdef PLATFORM_PC
#define MC_STR(off, name) ((char *)(name))
#else
#define MC_STR(off, name) (strs + (off))
#endif
u8 writeGauntletSave(void) {
    char *msgs = sPromptOkYesNo;
    char *strs = (char *)sFinishSaveCache;
    u64 id = 0;
    s32 i;
    SaveRecord *dst;

    if (gSaveImageSrc == 0) {
        gSaveImageSrc = loadOpeningBanner();
        if (gSaveImageSrc == 0) {
            OSPanic(MC_STR(0x260, sSrcName), 0x3FB, MC_STR(0x26C, sBannerMissing));
        }
        gIconTexPal = 0;
        gBannerTexPal = 0;
        TEXGetPalette(&gBannerTexPal, MC_STR(0x2A0, sBannerTpl));
        TEXGetPalette(&gIconTexPal, MC_STR(0x2B8, sIconTpl));
    }
    while (1) {
#ifndef PLATFORM_PC   /* PC: no "Do not touch the POWER Button" */
        for (i = 0; i < 2; i++) {
            pageSaveCacheOut();
            EmergencyDialogBox(msgs + 0x598, 0, 0, 0);
            pageSaveCacheIn();
        }
#endif
        cardMount(0, gCardWorkArea, cardRemovedCallback);
        switch (cardWaitResult()) {
        case 0:
            CARDGetSerialNo(0, &id);
            break;
        default:
            return 0;
        }
        if (gCardSerialNo[0][0] != 0 && id != gCardSerialNo[0][0]) {
            if (!askRetryOnWrite(msgs + 0x5EC)) {
                return 0;
            }
            continue;
        }
        dst = (SaveRecord *)buildSaveImage(SAVE_GAME_NAME(msgs), gSaveImageSrc, gBannerTexPal, gIconTexPal, 2, 0, MC_STR(0x2CC, sSaveDataTitle));
        gSaveRecordPtr->okay = 0x4F4B4159;
        gSaveRecordPtr->checksum = 0;
        gSaveRecordPtr->checksum = checksumForWrite(gSaveRecordPtr, sizeof(SaveRecord));
        *dst = *gSaveRecordPtr;
#ifndef PLATFORM_PC
        for (i = 0; i < 2; i++) {
            pageSaveCacheOut();
            EmergencyDialogBox(msgs + 0x6B0, 0, 0, 0);
            pageSaveCacheIn();
        }
#endif
        cardWriteFile(0, &sSaveHdr, gSaveWriteBuf);
        if (cardWaitResult() != 0) {
            if (!askRetryOnWrite(msgs + 0x5EC)) {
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

/* GC-only: looks a file up by name on the card and returns its file number in
 * *out (stands in for PS2 saveExists' sceMcGetDir); name descriptive. */
u8 findCardFile(s32 chan, const char *name, s32 *out) {
    s32 found;
    s32 allocSize;
    CardDirEntry *ents;
    s32 n;
    u8 unused[8];
    CARDStat stat;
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
            CARDGetStatus(chan, ents[n].fileNo, &stat);
            if (strcmp(stat.fileName, name) == 0) {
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

void cardRemovedCallback(s32 chan, s32 result) {
    if (chan == 0) {
        pageSaveCacheOut();
        while (CARDProbe(0) == 0) {
            EmergencyDialogBox(sPromptPool.text, 0, 0, 0);
        }
        pageSaveCacheIn();
    }
}


static inline s32 roundUpToCardUnit(s32 n) {
    n = (n + (s32)cardGetTotalBytes() - 1) / (s32)cardGetTotalBytes();
    return n * (s32)cardGetTotalBytes();
}


static inline void allocSaveWriteBuf(CARDStat *hdr, s32 n) {
    u32 *size;
    n = roundUpToCardUnit(n);
    size = &hdr->length;
    *size = n;
    if (gSaveWriteBuf == NULL) {
        gSaveWriteBuf = OSAllocFromHeap(__OSCurrHeap, *size);
    }
    memset(gSaveWriteBuf, 0, *size);
}
static inline void setSaveHdrIconBits(CARDStat *hdr, s32 off, s32 shift, s32 val) {
    u16 *bits = (u16 *)((u8 *)hdr + off);
    *bits = (*bits & ~(3 << shift)) | (val << shift);
}
u8 *buildSaveImage(char *name, u8 *src, TEXPalette *main, TEXPalette *subs, s32 mode, s32 flags, char *desc) {
    u32 j;
    u32 i;
    s32 last;
    u8 *p;
    s32 f;
    s32 m;
    TEXDescriptor *e;

    m = mode & 3;
    f = flags & 4;
    memset(&sSaveHdr, 0, sizeof(CARDStat));
    allocSaveWriteBuf(&sSaveHdr, gSaveFileSize);
    strncpy(sSaveHdr.fileName, name, 0x20);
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
        switch (e->textureHeader->format) {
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
            memcpy(p + 0x40, e->textureHeader->data, 0x1800);
            p += 0x1840;
        } else {
            memcpy(p + 0x40, e->textureHeader->data, 0xC00);
            memcpy(p + 0xC40, e->CLUTHeader->data, 0x200);
            p += 0xE40;
        }
    }
    if (subs != NULL) {
        for (i = 0; i < subs->numDescriptors && (s32)i < 8; i++) {
            switch (TEXGet(subs, i)->textureHeader->format) {
            case 5:
                setSaveHdrIconBits(&sSaveHdr, 0x34, i * 2, 2);
                break;
            case 9:
                setSaveHdrIconBits(&sSaveHdr, 0x34, i * 2, 1);
                break;
            default:
                OSPanic(sSrcName, 0x385, sBadIconFmt);
                break;
            }
            setSaveHdrIconBits(&sSaveHdr, 0x36, i * 2, m);
        }
        { u16 *bits = (u16 *)((u8 *)&sSaveHdr + 0x36);
        for (; (s32)i < 8; i++) {
            *bits &= ~(3 << (i * 2));
        } }
        last = -1;
        sSaveHdr.bannerFormat |= f;
        for (j = 0; j < subs->numDescriptors && (s32)j < 8; j++) {
            e = TEXGet(subs, j);
            switch ((sSaveHdr.iconFormat >> (j * 2)) & 3) {
            case 2:
                memcpy(p, e->textureHeader->data, 0x800);
                p += 0x800;
                break;
            case 1:
                memcpy(p, e->textureHeader->data, 0x400);
                last = j;
                p += 0x400;
                break;
            }
        }
        if (last >= 0) {
            memcpy(p, TEXGet(subs, j)->CLUTHeader->data, 0x200);
            p += 0x200;
        }
    }
    return p;
}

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

/* needs scheduling 750: without it beginSaveTransaction computes top - 0x310000 (addis r3) before lis r4,0x31 for the dcsAramWriteTop call instead of after ; no pragma-free source found */
#pragma push
#pragma scheduling 750
void beginSaveTransaction(void) {
    u32 size = 0x310000;

    initHeapsSized(size);
}
#pragma pop


void restoreSaveCache(u32 size) {
    u8 *now = GetHiMemCacheTop();
    u32 start = size;
    dcsAramReadTop(now - start, start);
}


s32 memCardErrorPrompt(const char *msg) {
    s32 ret = saveMenuPrompt(msg, sPromptOptsRetry, 2);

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

#ifdef PLATFORM_PC
#include "../../../port/host/menu_pc.h"
#endif
s32 saveMenuPrompt(const char *msg, char **options, s32 count) {
    s32 stick;
    s32 sel;
    s32 timer;
    u8 paused;

#ifdef PLATFORM_PC
    host_log("message: %s\n", msg);
#endif
    sel = 0;
    timer = 30;
    dcsAramWrite(GetHiMemCacheTop() - 0x310000, 0x9E0000, 0x310000);
    dcsAramRead(0xCF0000, GetHiMemCacheTop() - 0x310000, 0x310000);
    paused = sysTestFlags(0x40);
    if (paused) {
        sysClearFlags(0x40);
    }
    do {
        EmergencyDialogBox(msg, options, count, sel);
#ifdef PLATFORM_PC
        pc_menu_owns_mouse();   /* Enter accepts, as in the other menus */
        if (count == 1 && pc_mouse()->lclick) {
            break;              /* a click closes a notice with only OK */
        }
#endif
        stick = padMenuStickY(-1);
        if (padButtonPressed(-1, 4) != 0 || stick > 0) {
            sel++;
            if (sel >= count) {
                sel = 0;
            }
        } else if (padButtonPressed(-1, 8) != 0 || stick < 0) {
            sel--;
            if (sel < 0) {
                sel = count - 1;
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

void pageSaveCacheIn(void) {
    dcsAramWrite(GetHiMemCacheTop() - 0x310000, 0xCF0000, 0x310000);
    dcsAramRead(0x9E0000, GetHiMemCacheTop() - 0x310000, 0x310000);
}

void pageSaveCacheOut(void) {
    dcsAramWrite(GetHiMemCacheTop() - 0x310000, 0x9E0000, 0x310000);
    dcsAramRead(0xCF0000, GetHiMemCacheTop() - 0x310000, 0x310000);
}

/* The module's .data (0x8011CDE0..0x8011D568): prompt strings, option lists, save name */
/* (loadGauntletSave and writeGauntletSave reach all six as offsets from sPromptOkYesNo: GC_ORDERED_DATA keeps the order on the PC) */
char sPromptOkYesNo[0xC] GC_ORDERED_DATA(gdlmc, 01) =
    "Ok\0"
    "\0"
    "Yes\0"
    "No";
char sPromptRetry[0x8] GC_ORDERED_DATA(gdlmc, 02) =
    "Retry";
char sPromptContinueNoSave[0xD0] GC_ORDERED_DATA(gdlmc, 03) =
    "Continue Without Saving\0"
    "The Memory Card in Memory Card Slot A\nis not compatible with\nGauntlet Dark Legacy\nIf you decide to continue without saving,\n you will not be able to save\nyour game at a later stage.\n";
char sPromptFormat[0x3DC] GC_ORDERED_DATA(gdlmc, 04) =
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
struct PromptPool sPromptPool GC_ORDERED_DATA(gdlmc, 05) = {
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
char sSaveGameName[0x18] GC_ORDERED_DATA(gdlmc, 06) =
    "Gauntlet - Dark Legacy";
#ifdef PLATFORM_PC
void OSPanic(const char* file, int line, const char* msg, ...);
__attribute__((constructor)) static void pc_check_memcard_block(void) {
    if (!GC_AT_OFFSET(sPromptOkYesNo, 0x14, sPromptContinueNoSave) || !GC_AT_OFFSET(sPromptOkYesNo, 0xE4, sPromptFormat) ||
        !GC_AT_OFFSET(sPromptOkYesNo, 0x4C0, &sPromptPool) || !GC_AT_OFFSET(sPromptOkYesNo, 0x4C0 + sizeof(struct PromptPool), sSaveGameName))
        OSPanic("memcard.c", 0, "prompt block layout differs from the GameCube");
}
#endif
