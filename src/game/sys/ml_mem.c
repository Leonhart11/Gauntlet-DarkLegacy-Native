#include "types.h"
#include "game/ps2/ml_error.h"
#include "game/ps2/fakelib.h"
#include "game/sys/main.h"
#include "game/pb/pb_error.h"
#include "game/crt/vsprintf.h"

/* game/sys/ml_mem.c: Xbox ML_MEM.OBJ, .text 0x800BE964-0x800BFC80 (26
 * functions). Midway library memory and async file system.
 *
 * Two layers in one TU:
 *   1. A bump/stack allocator carved out of one big OS heap block:
 *      - low allocations grow  mem_count  upward   (AllocMem/AllocMem32/AllocFile)
 *      - high allocations grow MEM_BYTES downward (AllocHiMem)
 *      - a lock stack lets callers pin/unwind the low watermark (LockMem/...)
 *   2. An async file reader with WAD-directory + zlib(uncompress) support,
 *      serviced a chunk at a time by serve_io()/do_threaded_io().
 *
 * All function names are Xbox ML_MEM.OBJ functions. */

/* ---- OS / heap / MSL ---- */
extern s32 DemoHeap;
extern void* OSAllocFromHeap(s32 heap, u32 size);
extern int OSCheckHeap(s32 heap);
extern void* memset(void* dst, int c, u32 n);

/* ---- MSL string ---- */
extern u32 strlen(const char* s);
extern char* strcpy(char* d, const char* s);
extern char* strncpy(char* d, const char* s, u32 n);
extern char* strcat(char* d, const char* s);
extern char* strncat(char* d, const char* s, u32 n);
extern char* strrchr(const char* s, int c);

/* ---- zlib ---- */
extern int uncompress(void* dest, int* destLen, void* src, int srcLen);

/* ================= allocator state (.sbss) ================= */
/* Emitted in reverse definition order: alloctot at 0x80344F18 up to
 * mem_pool at 0x80344F48, then 4 bytes of padding to 0x80344F50. Names are
 * the PS2 ml_mem.c globals, by use in the PS2 BytesFree (MEM_BYTES -
 * mem_count), GetMemBase (mem_reserved, mem_pool), LockMem (mem_lock_count),
 * AllocFile (last_allocfile_read_size) and serve_io (curr_finfo). */
u8* mem_pool;    /* base of the managed block */
int mem_count;    /* low watermark; lo-alloc increments it */
int MEM_BYTES;   /* high boundary; hi-alloc decrements it */
int mem_reserved; /* nonzero prohibits allocation */
int last_allocfile_read_size;
int curr_finfo;
/* 60 Hz tick count, written by pbPulseTime (pbutils.c), reset by
 * InitMemHandler */
u32 pbLoad;
/* These two fill the place of Xbox ML_MEM.OBJ io_res (8 bytes), but as one
 * array or struct do_threaded_io's code changes, so they stay two words. */
int mlmReadRes;
int mlmCloseRes;
/* Xbox ML_MEM.OBJ busy_loop: do_threaded_io's wait counter, in the same
 * place among the Xbox data (alloctot, alloclock, busy_err, busy_loop, io_res). */
int busy_loop;
int alloclock;
int mlmLockSave;   /* only copied to and from alloclock; on PS2 LockMem copies
                    * alloctot to alloclock and FreeUnlockedMem copies it back,
                    * here this word stands in for alloctot */
int alloctot;      /* bytes taken from the high pool */
extern int __OSCurrHeap;

/* ================= file-system state ================= */
#include "game/sys/ml_mem.h"

/* .bss: finfo_list and temp_finfo (Xbox ML_MEM.OBJ data names), one 0x12C
 * fileinfo each, then the 8 lock watermarks. */
static MLFILE finfo_list[1];
static MLFILE temp_finfo;
static int mem_lock_count[8];

/* empty root path; without the section attribute it goes to .sdata */
__declspec(section ".data") char mlmRootPath[8] = "";

/* ============================================================== *
 *  FreeHiMem (empty), then the file layer                         *
 * ============================================================== */

void FreeHiMem(int unused)
{
}

void serve_io(void)
{
    int i;
    int served;

    i = 0;
    served = 0;
    while (i++ < 1 && served == 0) {
        MLFILE* f = &finfo_list[curr_finfo];
        if (f->done != FINFO_FREE && f->done != FINFO_READY) {
            served = do_threaded_io(f);
        }
        if (++curr_finfo >= 1) {
            curr_finfo = 0;
        }
    }
}

static inline int* FindWadEntry(int* wad, int key)
{
    int offset;
    int* entry;
    u32 n;

    if (wad == NULL) {
        return NULL;
    }
    for (n = 0, offset = 0; n < wad[1]; n++, offset += 0x10) {
        entry = (int*)(wad[2] + offset);
        if ((u32)key == (u32)*entry) {
            return entry;
        }
    }
    return NULL;
}

/* WAD table lookup: {base, count@+4, entries@+8}, entry = {key,ofs,size,pad} */
void* MBGetFromWad(void* wad, u32 tag, s32* length)
{
    int* result;

    result = NULL;
    if (wad != NULL) {
        result = FindWadEntry((int*)wad, tag);
    }
    if (result == NULL) {
        if (length != NULL) {
            *length = 0;
        }
        return NULL;
    }
    if (length != NULL) {
        *length = result[2];
    }
    return (void*)result[1];
}

/* set up a WAD table for a loaded file at base: swap the TOC offset, count
 * and entries in place and relocate the entry offsets; 0 if already done */
typedef union MbSwapWord {
    u32 word;
    u8 byte[4];
} MbSwapWord;

typedef struct MbSwapPair {
    MbSwapWord src;
    MbSwapWord dst;
} MbSwapPair;

typedef struct MbSwapWorkspace {
    u8 unused[48];
    MbSwapPair pair[6];
} MbSwapWorkspace;

#define MB_SWAP32_AT(output, value, swap) do { \
    (swap).src.word = (value); \
    (swap).dst.byte[0] = (swap).src.byte[3]; \
    (swap).dst.byte[1] = (swap).src.byte[2]; \
    (swap).dst.byte[2] = (swap).src.byte[1]; \
    (swap).dst.byte[3] = (swap).src.byte[0]; \
    (output) = (swap).dst.word; \
} while (0)

u8 MBSetupWad(void* wad, char* base)
{
    int* words = (int*)wad;
    u32 i;
    u32 offset;
    MbSwapWorkspace work;

    if (words == NULL) {
        return 0;
    }
    *words = (int)base;
    MB_SWAP32_AT(words[2], *(u32*)*words, work.pair[5]);
    MB_SWAP32_AT(words[1], *(u32*)(*words + 4), work.pair[4]);
    if ((u32)words[2] >= (u32)mem_pool) {
        return 0;
    }
    words[2] += (int)base;
    MB_SWAP32_AT(*(u32*)*words, words[2], work.pair[3]);
    for (i = 0, offset = 0; i < (u32)words[1]; i++, offset += 0x10) {
        int* e = (int*)(words[2] + offset);
        MB_SWAP32_AT(e[0], e[0], work.pair[2]);
        MB_SWAP32_AT(e[1], e[1], work.pair[1]);
        MB_SWAP32_AT(e[2], e[2], work.pair[0]);
        e[1] += (int)base;
    }
    return 1;
}

/* open a file into the async handle slot */
MLFILE* StartFileRead(const char* dir, const char* name, int XXXstart, int destbufsize,
                      void* destbuf, void* complete)
{
    char fullpath[256];
    char path[256];
    int slot;
    MLFILE* f;
    int size;
    int fd;

    if (alloctot != 0) {
        bp_error_rgb = 0xff;
        FatalErrorf("Temporary high memory in use by somebody else when "
                    "StartFileRead called.  Check if another file is being "
                    "read!");
    }
    for (slot = 0; slot < 1; slot++) {
        f = &finfo_list[slot];
        if (f->done == FINFO_FREE) {
            break;
        }
    }
    if (slot == 1) {
        bp_error_rgb = 0xff;
        FatalErrorf("Too many open files: %d", slot);
        return NULL;
    }
    f = &finfo_list[slot];
    if (dir != NULL) {
        sprintf(path, "%s/%s", dir, name);
    } else {
        sprintf(path, "%s", name);
    }
    if ((name[0] != 'W' || name[1] != 'A' || name[2] != 'D') &&
        strrchr(path, '.') == NULL) {
        strcat(path, ".ps2");
    }
    strcpy(fullpath, mlmRootPath);
    if (path[0] != '/') {
        strcat(fullpath, "/gauntlet/");
    }
    strcat(fullpath, path);
    fd = sceOpen(fullpath, 1);
    if (fd < 0) {
        bp_error_rgb = 0xff;
        FatalErrorf("Can't open: %s.\n", fullpath);
        return NULL;
    }
    size = sceLseek(fd, 0, 2);
    if (size & 0xf) {
        size += 0x10 - (size & 0xf);
    }
    strncpy(f->filename, fullpath, 0x100);
    f->destbuf = destbuf;
    f->destbufsize = destbufsize;
    sceLseek(fd, 0, 0);
    f->complete = complete;
    f->file_len = size;
    f->bytes_read = 0;
    f->compressed = 0;
    sceClose(fd);
    fd = sceOpen(fullpath, 0x8001);
    if (fd < 0) {
        bp_error_rgb = 0xff;
        FatalErrorf("Can't open: %s.\n", fullpath);
        return NULL;
    }
    f->fd = fd;
    f->cmd = FILE_OPENING;
    f->done = FINFO_IN_USE;
    return f;
}

/* serve one chunk of an open file; decompress on completion */
int do_threaded_io(MLFILE* finfo)
{
    int dest_len[1];
    int initialStatus;
    int waitStatus;
    u8 unused[4];
    int status;
    u32 chunk;
    void* buf;

    mlmReadRes = sceSifLoadElfPart(finfo->fd, 1, (s32*)&initialStatus);
    status = initialStatus;
    if (status == 0) {
        if (finfo->bytes_read >= finfo->file_len) {
            if (finfo->compressed) {
                dest_len[0] = finfo->decomp_size;
                if (uncompress(finfo->destbuf, dest_len, finfo->comp_buff,
                               finfo->file_len) != 0) {
                    bp_error_rgb = 0x80;
                    FatalErrorf("Error decompressing file. Can not contine.");
                }
            }
            busy_loop = 0;
            while ((mlmReadRes = sceSifLoadElfPart(finfo->fd, 1, (s32*)&waitStatus),
                    waitStatus != 0)) {
                if (++busy_loop > 1500000000) {
                    bp_error_rgb = 0xa0;
                    FatalErrorf("Timeout serving file %s (1)", finfo->filename);
                }
            }
            mlmCloseRes = sceClose(finfo->fd);
            MEM_BYTES += alloctot;
            alloctot = 0;
            finfo->done = FINFO_READY;
        } else {
            chunk = finfo->file_len - finfo->bytes_read;
            if ((int)chunk > 0x8000) {
                chunk = 0x8000;
            }
            if (chunk & 0xf) {
                chunk += 0x10 - (chunk & 0xf);
            }
            buf = finfo->compressed ? finfo->comp_buff : finfo->destbuf;
            finfo->cmd = FILE_READING;
            if (sceRead(finfo->fd, (u8*)buf + finfo->bytes_read, chunk) >= 0) {
                finfo->bytes_read += chunk;
            }
        }
    }
    return !status;
}

/* ============================================================== *
 *  allocator                                                      *
 * ============================================================== */

static inline void InitMemHandlerClearLocks(void)
{
    int i;

    for (i = 0; i < 8; i++) {
        mem_lock_count[i] = 0;
    }
}

void InitMemHandler(void)
{
    MEM_BYTES = 0x1c00000;
    MEM_BYTES += 0x8000;
    MEM_BYTES += 0x80000;
    if (DemoMode != 0) {
        MEM_BYTES -= 0x100000;
    }
    MEM_BYTES = OSCheckHeap(DemoHeap);
    MEM_BYTES -= 0x1000;
    mem_pool = OSAllocFromHeap(__OSCurrHeap, MEM_BYTES);
    if (mem_pool == NULL) {
        while (mem_pool == NULL) {
            MEM_BYTES -= 0x4000;
            mem_pool = OSAllocFromHeap(__OSCurrHeap, MEM_BYTES);
        }
    }
    memset(mem_pool, 0, MEM_BYTES);
    bulletproof_printf("Available Memory = %d\n", MEM_BYTES);
    mem_count = 0;
    mem_pool = (u8*)(((u32)mem_pool + 0x3f) & 0xffffffc0);
    MEM_BYTES = (MEM_BYTES & 0xffffffc0) - 0x40;
    InitMemHandlerClearLocks();
    finfo_list[0].done = FINFO_FREE;
    pbLoad = 0;
}

int FileSystemReading(void)
{
    int reading = 0;

    if (finfo_list[0].done == FINFO_IN_USE)
        reading = 1;
    return reading;
}

int FileSystemBusy(void)
{
    int busy = 0;

    if (finfo_list[0].done != FINFO_FREE)
        busy = 1;
    return busy;
}

void LockMem(int level)
{
    if (level >= 8) {
        FatalErrorC("Too Many Mem locks", 0x800000);
    }
    mem_lock_count[level] = mem_count;
    alloclock = mlmLockSave;
}

void FreeUnlockedMem(int level)
{
    int i;

    mem_count = mem_lock_count[level];
    for (i = level + 1; i < 8; i++) {
        mem_lock_count[i] = 0;
    }
    mlmLockSave = alloclock;
}

int BytesFree(void)
{
    return MEM_BYTES - mem_count;
}

void* GetMemBase(void)
{
    if (mem_reserved != 0) {
        bp_error_rgb = 0xe0e000;
        FatalErrorf("GetMemBase() called while mem reserved");
    }
    return mem_pool + (mem_count / 4) * 4;
}

void* AllocMem(int amount)
{
    void* result;

    if (mem_reserved != 0) {
        bp_error_rgb = 0xa0a000;
        FatalErrorf("AllocMem() called while mem reserved");
    }
    if (amount & 0xf) {
        amount += 0x10 - (amount & 0xf);
    }
    result = mem_pool + (mem_count / 4) * 4;
    mem_count += amount;
    if (mem_count > MEM_BYTES) {
        bp_error_rgb = 0xc0c000;
        FatalErrorf("AllocMem failed: %d bytes, exceeds free by %d bytes",
                    amount, mem_count - MEM_BYTES);
    }
    return result;
}

void* AllocMem32(int amt)
{
    u32 aligned;
    int pad;
    void* result;

    aligned = (mem_count + 0x1f) & 0xffffffe0;
    pad = aligned - mem_count;
    amt += pad;
    if (MEM_BYTES - mem_count < amt) {
        return NULL;
    }
    result = AllocMem(amt);
    return (u8*)result + pad;
}

#ifdef __MWERKS__
#endif

void* AllocHiMem(u32 amount)
{
    u32 tmp;
    u32 result;

    if (mem_reserved != 0) {
        bp_error_rgb = 0x808000;
        FatalErrorf("AllocMem() called while mem reserved");
    }
    if (amount & 0xf) {
        amount += 0x10 - (amount & 0xf);
    }
    if ((int)(mem_count + amount) > MEM_BYTES) {
        bp_error_rgb = 0x909000;
        FatalErrorf("AllocHiMem failed: %d bytes, exceeds free by %d bytes",
                    amount, (mem_count + amount) - MEM_BYTES);
    }
    tmp = ((u32)mem_pool + MEM_BYTES) - amount;
    result = tmp & 0xffffff80;
    amount += tmp - result;
    MEM_BYTES -= amount;
    alloctot += amount;
    return (void*)result;
}

u8* GetHiMemCacheTop(void)
{
    return mem_pool + MEM_BYTES;
}

void ResetAllocTot(void)
{
    MEM_BYTES += alloctot;
    alloctot = 0;
}

/* ============================================================== *
 *  path + file helpers                                            *
 * ============================================================== */

static inline void get_path_inline(char* out, const char* wad, const char* name)
{
    char tmp[256];

    if (wad != NULL) {
        sprintf(tmp, "%s/%s", wad, name);
    } else {
        sprintf(tmp, "%s", name);
    }
    if (!(name[0] == 'W' && name[1] == 'A' && name[2] == 'D') &&
        strrchr(tmp, '.') == NULL) {
        strcat(tmp, ".ps2");
    }
    strcpy(out, mlmRootPath);
    if (tmp[0] != '/') {
        strcat(out, "/gauntlet/");
    }
    strcat(out, tmp);
}

int FileMap(const char* dir, const char* name, char* fsname, s32 fsname_z, u32* offset, s32* length)
{
    char full[260];
    s32 size;

    *offset = 0;
    get_path(full, dir, name);
    size = sceFileSize(full);
    if (size & 0xF) {
        size += 0x10 - (size & 0xF);
    }
    *length = size;
    if (*length > 0) {
        strncpy(fsname, dir, fsname_z);
        fsname_z = fsname_z - strlen(dir);
        if (fsname_z > 0) {
            strcat(fsname, "/");
            if (fsname_z - 1 > 0) {
                strncat(fsname, name, fsname_z - 1);
            }
        }
        return 1;
    }
    return 0;
}

int FileSize(const char* dir, const char* name)
{
    u8 unused[8];
    char fullpath[256];
    u32 size;

    get_path_inline(fullpath, dir, name);
    size = sceFileSize(fullpath);
    if (size & 0xf) {
        size += 0x10 - (size & 0xf);
    }
    return size;
}

int FileExists(const char* dir, const char* name)
{
    char fullpath[256];

    get_path_inline(fullpath, dir, name);
    return sceFileExists(fullpath) & 0xff;
}

/* MLMReadFile's body; AllocFile has it inlined (it calls xReadFileSection,
 * not MLMReadFile). */
static inline int MLMReadFileInline(const char* wad, const char* name, int maxLen, void* dest)
{
    int read;

    read = xReadFileSection(wad, name, maxLen, dest);
    if (maxLen > 0 && read > maxLen) {
        bp_error_rgb = 0x80;
        FatalErrorf("File read overflowed: %s size:%d max:%d",
                    temp_finfo.filename, read, maxLen);
    }
    return read;
}

void* AllocFile(const char* dir, const char* name)
{
    int avail;
    int read;
    void* dest;
    int used0;

    dest = GetMemBase();
    avail = BytesFree();
    read = MLMReadFileInline(dir, name, avail, dest);
    if (read < 0) {
        bp_error_rgb = 0xff;
        FatalErrorf("AllocFile: Read failed.");
    }
    used0 = mem_count;
    AllocMem(read);
    bulletproof_printf("==== ALLOC FILE=%s/%s, MEM:%06dk -> %06dk [%dk]\n",
                       dir, name, used0 >> 10, mem_count >> 10, read >> 10);
    last_allocfile_read_size = read;
    return dest;
}

int MLMReadFile(const char* dir, const char* name, int maxsize, void* dest)
{
    return MLMReadFileInline(dir, name, maxsize, dest);
}

int xReadFileSection(const char* dir, const char* name, int maxsize, void* dest)
{
    char fullpath[256];
    char tmp[256];
    int fd;
    int size;
    int read;

    if (dir != NULL) {
        sprintf(tmp, "%s/%s", dir, name);
    } else {
        sprintf(tmp, "%s", name);
    }
    if (!(name[0] == 'W' && name[1] == 'A' && name[2] == 'D') &&
        strrchr(tmp, '.') == NULL) {
        strcat(tmp, ".ps2");
    }
    strcpy(fullpath, mlmRootPath);
    if (tmp[0] != '/') {
        strcat(fullpath, "/gauntlet/");
    }
    strcat(fullpath, tmp);
    fd = sceOpen(fullpath, 1);
    if (fd < 0) {
        Errorf("Can't load: %s, failed on open.\n", fullpath);
        return -1;
    }
    size = sceLseek(fd, 0, 2);
    if (size < 0) {
        sceClose(fd);
        Errorf("Can't load: %s, failed on Lseek for size.\n", fullpath);
        return -1;
    }
    sceLseek(fd, 0, 0);
    if (size & 0xf) {
        size += 0x10 - (size & 0xf);
    }
    if (maxsize <= 0 || maxsize > size) {
        maxsize = size;
    }
    read = sceRead(fd, dest, maxsize);
    sceClose(fd);
    return read;
}

/* Xbox ML_MEM.OBJ InitFileSystem: the one Xbox ML_MEM function without a GC
 * counterpart, 0x15 bytes = two x86 `mov dword [abs],0` + ret, as here. */
void InitFileSystem(void)
{
    mlmLockSave = 0;
    alloclock = 0;
}

void get_path(char* dest, const char* dir, const char* name)
{
    char tmp[256];

    if (dir != NULL) {
        sprintf(tmp, "%s/%s", dir, name);
    } else {
        sprintf(tmp, "%s", name);
    }
    if (!(name[0] == 'W' && name[1] == 'A' && name[2] == 'D') &&
        strrchr(tmp, '.') == NULL) {
        strcat(tmp, ".ps2");
    }
    strcpy(dest, mlmRootPath);
    if (tmp[0] != '/') {
        strcat(dest, "/gauntlet/");
    }
    strcat(dest, tmp);
}
