/* PC version of the Nintendo SDK: the memory card (CARD).
 * Slot A is a virtual Memory Card 251 kept as files in a "save" folder beside the program: one file per
 * card file, save\slot_NNN.gdlcard (NNN = the card's file number), a small header (name, game code,
 * icon/banner/comment layout, time) then the file's bytes. Slot B is always empty.
 * Calls finish at once; each change is written to disk straight away (to a .tmp file, then swapped in). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <windows.h>
#include <io.h>
#include "types.h"
#include <dolphin/card.h>
#include <dolphin/dvd.h>
#include "../host/tryout.h"
#include "../host/host.h"

#define CARD_FILES 127
#define CARD_SECTOR 0x2000
#define CARD_MBITS 16                                           /* Memory Card 251 */
#define CARD_USER_BLOCKS (CARD_MBITS * 1024 * 1024 / 8 / CARD_SECTOR - 5)

typedef struct PcCardMeta {
    char magic[4];          /* "GDLC" */
    u32 version;            /* 1 */
    char fileName[CARD_FILENAME_MAX];
    u8 gameName[4];
    u8 company[2];
    u8 bannerFormat;
    u8 pad;
    u32 time;
    u32 iconAddr;
    u16 iconFormat;
    u16 iconSpeed;
    u32 commentAddr;
    u32 length;
} PcCardMeta;

typedef struct PcCardFile {
    int used;
    PcCardMeta m;
    u8* data;
} PcCardFile;

static PcCardFile s_files[CARD_FILES];
static int s_mounted;
static long s_xferred;
static CRITICAL_SECTION s_lock;
static int s_lock_init;

static void lock(void) {
    if (!s_lock_init) { InitializeCriticalSection(&s_lock); s_lock_init = 1; }
    EnterCriticalSection(&s_lock);
}
static void unlock(void) { LeaveCriticalSection(&s_lock); }

static void save_dir(char* out, int n) {
    host_exe_dir(out, n);
    strncat(out, "save", n - strlen(out) - 1);
}
static void slot_path(char* out, int n, int fileNo) {
    char dir[MAX_PATH];
    save_dir(dir, sizeof dir);
    snprintf(out, n, "%s\\slot_%03d.gdlcard", dir, fileNo);
}

static int flush_file(int fileNo) {
    char path[MAX_PATH], tmp[MAX_PATH + 8], dir[MAX_PATH];
    FILE* f;
    PcCardFile* c = &s_files[fileNo];
    int ok;
    if (pc_tryout()) return CARD_RESULT_READY;   /* nothing is kept */
    slot_path(path, sizeof path, fileNo);
    if (!c->used) {
        DeleteFileA(path);
        return CARD_RESULT_READY;
    }
    save_dir(dir, sizeof dir);
    CreateDirectoryA(dir, NULL);
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    f = fopen(tmp, "wb");
    if (!f) {
        host_log("CARD: can't write %s\n", tmp);
        return CARD_RESULT_IOERROR;
    }
    ok = fwrite(&c->m, sizeof c->m, 1, f) == 1 && fwrite(c->data, 1, c->m.length, f) == c->m.length;
    ok = (fclose(f) == 0) && ok;
    if (!ok || !MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        host_log("CARD: can't save %s\n", path);
        DeleteFileA(tmp);
        return CARD_RESULT_IOERROR;
    }
    host_log("CARD: saved slot %d \"%.32s\" (%u bytes)\n", fileNo, c->m.fileName, c->m.length);
    return CARD_RESULT_READY;
}

static void load_all(void) {
    int i;
    for (i = 0; i < CARD_FILES; i++) {
        char path[MAX_PATH];
        FILE* f;
        PcCardFile* c = &s_files[i];
        free(c->data);
        memset(c, 0, sizeof *c);
        slot_path(path, sizeof path, i);
        f = fopen(path, "rb");
        if (!f) continue;
        if (fread(&c->m, sizeof c->m, 1, f) == 1 && !memcmp(c->m.magic, "GDLC", 4) && c->m.version == 1 &&
            c->m.length && c->m.length <= CARD_USER_BLOCKS * CARD_SECTOR) {
            c->data = (u8*)calloc(1, c->m.length);
            if (c->data && fread(c->data, 1, c->m.length, f) == c->m.length) {
                c->used = 1;
            } else {
                host_log("CARD: %s is cut short, ignored\n", path);
                free(c->data);
                memset(c, 0, sizeof *c);
            }
        } else {
            host_log("CARD: %s is not a card file, ignored\n", path);
            memset(c, 0, sizeof *c);
        }
        fclose(f);
    }
}

static int used_blocks(void) {
    int i, n = 0;
    for (i = 0; i < CARD_FILES; i++)
        if (s_files[i].used) n += (s_files[i].m.length + CARD_SECTOR - 1) / CARD_SECTOR;
    return n;
}

static int ours(PcCardFile* c) {
    DVDDiskID* id = DVDGetCurrentDiskID();
    return c->used && !memcmp(c->m.gameName, id->gameName, 4) && !memcmp(c->m.company, id->company, 2);
}

static int find_name(const char* name) {
    int i;
    for (i = 0; i < CARD_FILES; i++)
        if (ours(&s_files[i]) && !strncmp(s_files[i].m.fileName, name, CARD_FILENAME_MAX)) return i;
    return -1;
}

static s32 check_chan(s32 chan) {
    if (chan != 0) return CARD_RESULT_NOCARD;
    if (!s_mounted) return CARD_RESULT_NOCARD;
    return CARD_RESULT_READY;
}

static u32 now_card_time(void) { return (u32)(time(NULL) - 946684800); /* seconds since 2000-01-01 */ }

/* ---- probing, mounting ---- */
void CARDInit(void) {}
int CARDProbe(long chan) { return chan == 0; }
s32 CARDProbeEx(s32 chan, s32* memSize, s32* sectorSize) {
    if (chan != 0) return CARD_RESULT_NOCARD;
    if (memSize) *memSize = CARD_MBITS;
    if (sectorSize) *sectorSize = CARD_SECTOR;
    return CARD_RESULT_READY;
}
s32 CARDMount(s32 chan, void* workArea, CARDCallback detachCallback) {
    if (chan != 0) return CARD_RESULT_NOCARD;
    lock();
    load_all();
    s_mounted = 1;
    host_log("CARD: mounted, %d of %d blocks used\n", used_blocks(), CARD_USER_BLOCKS);
    unlock();
    return CARD_RESULT_READY;
}
s32 CARDUnmount(s32 chan) {
    if (chan != 0) return CARD_RESULT_NOCARD;
    s_mounted = 0;
    return CARD_RESULT_READY;
}
long CARDCheck(long chan) { return check_chan(chan); }
s32 CARDGetSectorSize(s32 chan, u32* size) {
    if (chan != 0) return CARD_RESULT_NOCARD;
    *size = CARD_SECTOR;
    return CARD_RESULT_READY;
}
s32 CARDGetSerialNo(s32 chan, u64* serialNo) {
    if (chan != 0) return CARD_RESULT_NOCARD;
    *serialNo = 0x47444C5043415244ULL; /* fixed: the same "card" every time */
    return CARD_RESULT_READY;
}
long CARDGetXferredBytes(long chan) { return s_xferred; }
s32 CARDFreeBlocks(s32 chan, s32* byteNotUsed, s32* filesNotUsed) {
    int i, files = 0;
    s32 r = check_chan(chan);
    if (r < 0) return r;
    lock();
    for (i = 0; i < CARD_FILES; i++) files += s_files[i].used;
    if (byteNotUsed) *byteNotUsed = (CARD_USER_BLOCKS - used_blocks()) * CARD_SECTOR;
    if (filesNotUsed) *filesNotUsed = CARD_FILES - files;
    unlock();
    return CARD_RESULT_READY;
}
long CARDFormat(long chan) {
    int i;
    if (chan != 0) return CARD_RESULT_NOCARD;
    lock();
    for (i = 0; i < CARD_FILES; i++) {
        if (s_files[i].used) {
            free(s_files[i].data);
            memset(&s_files[i], 0, sizeof s_files[i]);
            flush_file(i);
        }
    }
    s_mounted = 1;
    unlock();
    return CARD_RESULT_READY;
}

/* ---- files ---- */
long CARDCreate(long chan, char* fileName, unsigned long size, struct CARDFileInfo* fileInfo) {
    int i, slot = -1, blocks;
    s32 r = check_chan(chan);
    DVDDiskID* id = DVDGetCurrentDiskID();
    PcCardFile* c;
    if (r < 0) return r;
    if (strlen(fileName) > CARD_FILENAME_MAX) return CARD_RESULT_NAMETOOLONG;
    if (size == 0 || size % CARD_SECTOR) return CARD_RESULT_FATAL_ERROR;
    lock();
    if (find_name(fileName) >= 0) { unlock(); return CARD_RESULT_EXIST; }
    for (i = 0; i < CARD_FILES; i++)
        if (!s_files[i].used) { slot = i; break; }
    blocks = size / CARD_SECTOR;
    if (slot < 0) { unlock(); return CARD_RESULT_NOENT; }
    if (used_blocks() + blocks > CARD_USER_BLOCKS) { unlock(); return CARD_RESULT_INSSPACE; }
    c = &s_files[slot];
    memset(c, 0, sizeof *c);
    c->data = (u8*)calloc(1, size);
    if (!c->data) { unlock(); return CARD_RESULT_FATAL_ERROR; }
    memcpy(c->m.magic, "GDLC", 4);
    c->m.version = 1;
    strncpy(c->m.fileName, fileName, CARD_FILENAME_MAX);
    memcpy(c->m.gameName, id->gameName, 4);
    memcpy(c->m.company, id->company, 2);
    c->m.time = now_card_time();
    c->m.iconAddr = 0xFFFFFFFF;
    c->m.commentAddr = 0xFFFFFFFF;
    c->m.length = size;
    c->used = 1;
    r = flush_file(slot);
    unlock();
    if (r < 0) return r;
    fileInfo->chan = chan;
    fileInfo->fileNo = slot;
    fileInfo->offset = 0;
    fileInfo->length = size;
    fileInfo->iBlock = 0;
    return CARD_RESULT_READY;
}

s32 CARDOpen(s32 chan, char* fileName, CARDFileInfo* fileInfo) {
    int n;
    s32 r = check_chan(chan);
    if (r < 0) return r;
    lock();
    n = find_name(fileName);
    unlock();
    if (n < 0) return CARD_RESULT_NOFILE;
    fileInfo->chan = chan;
    fileInfo->fileNo = n;
    fileInfo->offset = 0;
    fileInfo->length = s_files[n].m.length;
    fileInfo->iBlock = 0;
    return CARD_RESULT_READY;
}

s32 CARDFastOpen(s32 chan, s32 fileNo, CARDFileInfo* fileInfo) {
    s32 r = check_chan(chan);
    if (r < 0) return r;
    if (fileNo < 0 || fileNo >= CARD_FILES) return CARD_RESULT_FATAL_ERROR;
    if (!s_files[fileNo].used) return CARD_RESULT_NOFILE;
    if (!ours(&s_files[fileNo])) return CARD_RESULT_NOPERM;
    fileInfo->chan = chan;
    fileInfo->fileNo = fileNo;
    fileInfo->offset = 0;
    fileInfo->length = s_files[fileNo].m.length;
    fileInfo->iBlock = 0;
    return CARD_RESULT_READY;
}

s32 CARDClose(CARDFileInfo* fileInfo) {
    fileInfo->chan = -1;
    return CARD_RESULT_READY;
}

static PcCardFile* open_file(CARDFileInfo* fi, long length, long offset) {
    PcCardFile* c;
    if (fi->chan != 0 || !s_mounted || fi->fileNo < 0 || fi->fileNo >= CARD_FILES) return NULL;
    c = &s_files[fi->fileNo];
    if (!c->used || offset < 0 || length < 0 || (u32)offset + (u32)length > c->m.length) return NULL;
    return c;
}

long CARDRead(struct CARDFileInfo* fileInfo, void* buf, long length, long offset) {
    PcCardFile* c;
    lock();
    c = open_file(fileInfo, length, offset);
    if (!c) { unlock(); return CARD_RESULT_LIMIT; }
    memcpy(buf, c->data + offset, length);
    s_xferred += length;
    unlock();
    return CARD_RESULT_READY;
}

long CARDWrite(struct CARDFileInfo* fileInfo, void* buf, long length, long offset) {
    PcCardFile* c;
    s32 r;
    lock();
    c = open_file(fileInfo, length, offset);
    if (!c) { unlock(); return CARD_RESULT_LIMIT; }
    memcpy(c->data + offset, buf, length);
    c->m.time = now_card_time();
    s_xferred += length;
    r = flush_file(fileInfo->fileNo);
    unlock();
    return r;
}

long CARDFastDelete(long chan, long fileNo) {
    s32 r = check_chan(chan);
    if (r < 0) return r;
    if (fileNo < 0 || fileNo >= CARD_FILES) return CARD_RESULT_FATAL_ERROR;
    lock();
    if (!s_files[fileNo].used) { unlock(); return CARD_RESULT_NOFILE; }
    if (!ours(&s_files[fileNo])) { unlock(); return CARD_RESULT_NOPERM; }
    free(s_files[fileNo].data);
    memset(&s_files[fileNo], 0, sizeof s_files[fileNo]);
    r = flush_file(fileNo);
    unlock();
    return r;
}

s32 CARDDelete(s32 chan, char* fileName) {
    int n;
    s32 r = check_chan(chan);
    if (r < 0) return r;
    lock();
    n = find_name(fileName);
    unlock();
    if (n < 0) return CARD_RESULT_NOFILE;
    return CARDFastDelete(chan, n);
}

s32 CARDRename(s32 chan, char* oldName, char* newName) {
    int n;
    s32 r = check_chan(chan);
    if (r < 0) return r;
    if (strlen(newName) > CARD_FILENAME_MAX) return CARD_RESULT_NAMETOOLONG;
    lock();
    n = find_name(oldName);
    if (n < 0) { unlock(); return CARD_RESULT_NOFILE; }
    if (find_name(newName) >= 0) { unlock(); return CARD_RESULT_EXIST; }
    memset(s_files[n].m.fileName, 0, CARD_FILENAME_MAX);
    strncpy(s_files[n].m.fileName, newName, CARD_FILENAME_MAX);
    r = flush_file(n);
    unlock();
    return r;
}

/* ---- status: as the SDK's CARDGetStatus / CARDSetStatus, with the icon offsets worked out the same way ---- */
static void icon_offsets(const PcCardMeta* m, CARDStat* stat) {
    u32 offset = m->iconAddr;
    BOOL iconTlut = FALSE;
    int i;
    if (offset == 0xFFFFFFFF) {
        stat->bannerFormat = 0;
        stat->iconFormat = 0;
        stat->iconSpeed = 0;
        offset = 0;
    }
    switch (stat->bannerFormat & CARD_STAT_BANNER_MASK) {
    case CARD_STAT_BANNER_C8:
        stat->offsetBanner = offset;
        offset += CARD_BANNER_WIDTH * CARD_BANNER_HEIGHT;
        stat->offsetBannerTlut = offset;
        offset += 2 * 256;
        break;
    case CARD_STAT_BANNER_RGB5A3:
        stat->offsetBanner = offset;
        offset += 2 * CARD_BANNER_WIDTH * CARD_BANNER_HEIGHT;
        stat->offsetBannerTlut = 0xFFFFFFFF;
        break;
    default:
        stat->offsetBanner = 0xFFFFFFFF;
        stat->offsetBannerTlut = 0xFFFFFFFF;
        break;
    }
    for (i = 0; i < CARD_ICON_MAX; i++) {
        switch ((stat->iconFormat >> (2 * i)) & CARD_STAT_ICON_MASK) {
        case CARD_STAT_ICON_C8:
            stat->offsetIcon[i] = offset;
            offset += CARD_ICON_WIDTH * CARD_ICON_HEIGHT;
            iconTlut = TRUE;
            break;
        case CARD_STAT_ICON_RGB5A3:
            stat->offsetIcon[i] = offset;
            offset += 2 * CARD_ICON_WIDTH * CARD_ICON_HEIGHT;
            break;
        default:
            stat->offsetIcon[i] = 0xFFFFFFFF;
            break;
        }
    }
    if (iconTlut) {
        stat->offsetIconTlut = offset;
        offset += 2 * 256;
    } else {
        stat->offsetIconTlut = 0xFFFFFFFF;
    }
    stat->offsetData = offset;
}

s32 CARDGetStatus(s32 chan, s32 fileNo, CARDStat* stat) {
    PcCardMeta m;
    s32 r = check_chan(chan);
    if (r < 0) return r;
    if (fileNo < 0 || fileNo >= CARD_FILES) return CARD_RESULT_FATAL_ERROR;
    lock();
    if (!s_files[fileNo].used) { unlock(); return CARD_RESULT_NOFILE; }
    m = s_files[fileNo].m;
    unlock();
    memcpy(stat->fileName, m.fileName, CARD_FILENAME_MAX);
    stat->length = m.length;
    stat->time = m.time;
    memcpy(stat->gameName, m.gameName, 4);
    memcpy(stat->company, m.company, 2);
    stat->bannerFormat = m.bannerFormat;
    stat->iconAddr = m.iconAddr;
    stat->iconFormat = m.iconFormat;
    stat->iconSpeed = m.iconSpeed;
    stat->commentAddr = m.commentAddr;
    icon_offsets(&m, stat);
    return CARD_RESULT_READY;
}

long CARDSetStatus(long chan, long fileNo, struct CARDStat* stat) {
    PcCardFile* c;
    s32 r = check_chan(chan);
    if (r < 0) return r;
    if (fileNo < 0 || fileNo >= CARD_FILES) return CARD_RESULT_FATAL_ERROR;
    if ((stat->iconAddr != 0xFFFFFFFF && stat->iconAddr >= 512) ||
        (stat->commentAddr != 0xFFFFFFFF && stat->commentAddr % CARD_SECTOR > CARD_SECTOR - 64))
        return CARD_RESULT_FATAL_ERROR;
    lock();
    c = &s_files[fileNo];
    if (!c->used) { unlock(); return CARD_RESULT_NOFILE; }
    if (!ours(c)) { unlock(); return CARD_RESULT_NOPERM; }
    c->m.bannerFormat = stat->bannerFormat;
    c->m.iconAddr = stat->iconAddr;
    c->m.iconFormat = stat->iconFormat;
    c->m.iconSpeed = stat->iconSpeed;
    c->m.commentAddr = stat->commentAddr;
    c->m.time = now_card_time();
    r = flush_file(fileNo);
    unlock();
    icon_offsets(&c->m, stat);
    return r;
}

/* ---- PC hero store (memcard.c): save\heroes\hero_NNNN.gdlhero, one small file per hero, any number of them ---- */
static void heroes_dir(char* out, int n) {
    save_dir(out, n);
    strncat(out, "\\heroes", n - strlen(out) - 1);
}
static void store_path(char* out, int n, const char* name) {
    char dir[MAX_PATH];
    heroes_dir(dir, sizeof dir);
    snprintf(out, n, "%s\\%s", dir, name);
}

int pc_hero_store_exists(void) {
    char dir[MAX_PATH];
    DWORD a;
    heroes_dir(dir, sizeof dir);
    a = GetFileAttributesA(dir);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

int pc_hero_store_make(void) {
    char dir[MAX_PATH];
    save_dir(dir, sizeof dir);
    CreateDirectoryA(dir, NULL);
    heroes_dir(dir, sizeof dir);
    CreateDirectoryA(dir, NULL);
    return pc_hero_store_exists();
}

/* 1 if the file holds exactly size bytes */
static int store_read(const char* name, void* buf, int size) {
    char path[MAX_PATH];
    FILE* f;
    int ok;
    store_path(path, sizeof path, name);
    f = fopen(path, "rb");
    if (!f) return 0;
    ok = fread(buf, 1, size, f) == (size_t)size && fgetc(f) == EOF;
    fclose(f);
    return ok;
}

/* does the file hold exactly these bytes? */
static int same_file(const char* path, const void* buf, int size) {
    FILE* f = fopen(path, "rb");
    char* b = f ? (char*)malloc(size + 1) : NULL;
    int same = b != NULL && fread(b, 1, size + 1, f) == (size_t)size && memcmp(b, buf, size) == 0;
    free(b);
    if (f) fclose(f);
    return same;
}

/* written to a .tmp file, onto the disk itself, read back, and only then swapped in: a crash, a full disk or a power cut
   leaves the old file. One that would not change is not written again. */
static int store_write(const char* name, const void* buf, int size) {
    char path[MAX_PATH], tmp[MAX_PATH + 8];
    FILE* f;
    int ok;
    if (pc_tryout()) return 1;   /* nothing is kept */
    if (!pc_hero_store_exists() && !pc_hero_store_make()) {
        host_log("CARD: can't make the heroes folder\n");
        return 0;
    }
    store_path(path, sizeof path, name);
    if (same_file(path, buf, size)) return 1;
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    f = fopen(tmp, "wb");
    if (!f) {
        host_log("CARD: can't write %s\n", tmp);
        return 0;
    }
    ok = fwrite(buf, 1, size, f) == (size_t)size && fflush(f) == 0 && _commit(_fileno(f)) == 0;
    ok = (fclose(f) == 0) && ok && same_file(tmp, buf, size);
    if (!ok || !MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        host_log("CARD: can't save %s\n", path);
        DeleteFileA(tmp);
        return 0;
    }
    return 1;
}

int pc_hero_read(int num, void* buf, int size) {
    char name[32];
    snprintf(name, sizeof name, "hero_%04d.gdlhero", num);
    return store_read(name, buf, size);
}
int pc_hero_write(int num, const void* buf, int size) {
    char name[32];
    snprintf(name, sizeof name, "hero_%04d.gdlhero", num);
    return store_write(name, buf, size);
}
int pc_hero_exists(int num) {
    char name[32], path[MAX_PATH];
    snprintf(name, sizeof name, "hero_%04d.gdlhero", num);
    store_path(path, sizeof path, name);
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
}
/* a small file there tells that all the Memory Card's heroes were copied out: until then each start tries again */
int pc_heroes_copied(void) {
    char mark[4];
    return store_read("card_copied.txt", mark, 4);
}
int pc_heroes_set_copied(void) { return store_write("card_copied.txt", "done", 4); }

/* a hero's own button mapping (pad.c), beside its file */
int pc_hero_binds_read(int num, void* buf, int size) {
    char name[32];
    snprintf(name, sizeof name, "hero_%04d.gdlbinds", num);
    return store_read(name, buf, size);
}
int pc_hero_binds_write(int num, const void* buf, int size) {
    char name[32];
    snprintf(name, sizeof name, "hero_%04d.gdlbinds", num);
    return store_write(name, buf, size);
}

/* the game options, saved with each hero as the card file did */
int pc_opts_read(void* buf, int size) { return store_read("options.gdlopts", buf, size); }
int pc_opts_write(const void* buf, int size) { return store_write("options.gdlopts", buf, size); }

/* a hero deleted in the game: both files are moved to a folder of their own in save\backups, "<date> <time> deleted", which the
   launcher's Save files page lists and can bring back. Returns 1 when the hero is gone from save\heroes */
int pc_hero_remove(int num) {
    static const char* const ext[2] = {"gdlhero", "gdlbinds"};
    char dir[MAX_PATH], to[MAX_PATH + 32], from[MAX_PATH], name[32];
    size_t len;
    time_t t = time(NULL);
    struct tm* now = localtime(&t);
    int i, k = 1;
    if (pc_tryout() || !pc_hero_exists(num)) return 1;
    save_dir(dir, sizeof dir);
    strncat(dir, "\\backups", sizeof dir - strlen(dir) - 1);
    CreateDirectoryA(dir, NULL);
    len = strlen(dir);
    len += strftime(dir + len, sizeof dir - len, "\\%Y-%m-%d %H.%M.%S deleted", now);
    while (GetFileAttributesA(dir) != INVALID_FILE_ATTRIBUTES && ++k < 100) snprintf(dir + len, sizeof dir - len, " (%d)", k);
    if (!CreateDirectoryA(dir, NULL)) {
        host_log("CARD: can't make %s, hero file %d stays\n", dir, num);
        return 0;
    }
    for (i = 0; i < 2; i++) {
        snprintf(name, sizeof name, "hero_%04d.%s", num, ext[i]);
        store_path(from, sizeof from, name);
        snprintf(to, sizeof to, "%s\\%s", dir, name);
        if (!MoveFileExA(from, to, MOVEFILE_WRITE_THROUGH) && i == 0) {
            host_log("CARD: can't move %s\n", from);
            return 0;
        }
    }
    return 1;
}

/* the number of the hero file written last, -1: there is none */
int pc_hero_newest(void) {
    char pat[MAX_PATH];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    int num, best = -1;
    FILETIME last = {0, 0};
    char tail[16];
    heroes_dir(pat, sizeof pat);
    strncat(pat, "\\hero_*.gdlhero", sizeof pat - strlen(pat) - 1);
    h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return -1;
    do {
        if (sscanf(fd.cFileName, "hero_%d%15s", &num, tail) == 2 && num >= 0 && !strcmp(tail, ".gdlhero") &&
            (best < 0 || fd.ftLastWriteTime.dwHighDateTime > last.dwHighDateTime ||
             (fd.ftLastWriteTime.dwHighDateTime == last.dwHighDateTime && fd.ftLastWriteTime.dwLowDateTime > last.dwLowDateTime))) {
            best = num;
            last = fd.ftLastWriteTime;
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return best;
}

/* the numbers of the hero files there (up to max kept in nums); returns how many there are */
int pc_hero_scan(int* nums, int max) {
    char pat[MAX_PATH];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    int n = 0, num;
    char tail[16];
    heroes_dir(pat, sizeof pat);
    strncat(pat, "\\hero_*.gdlhero", sizeof pat - strlen(pat) - 1);
    h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (sscanf(fd.cFileName, "hero_%d%15s", &num, tail) == 2 && num >= 0 && !strcmp(tail, ".gdlhero")) {
            if (n < max) nums[n] = num;
            n++;
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return n;
}
