#ifndef GAME_SYS_ML_MEM_H
#define GAME_SYS_ML_MEM_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

enum FinfoState {
    FINFO_FREE = -1,
    FINFO_IN_USE = 0,
    FINFO_READY = 1,
    FINFO_USER = 2
};

enum FileCmds {
    FILE_OPENING = 0,
    FILE_READING = 1
};

/* Xbox fileinfo (misc.h, 0x12C), the enums above with their Xbox values.
 * Xbox types `complete` as void (*)(struct fileinfo *); GC only stores it
 * (StartFileRead) and never calls it. */
typedef struct fileinfo {
    /* 0x000 */ void* complete;
    /* 0x004 */ char* destbuf;
    /* 0x008 */ int destbufsize;
    /* 0x00C */ int bytes_read;
    /* 0x010 */ enum FinfoState done;
    /* 0x014 */ enum FileCmds cmd;
    /* 0x018 */ int file_len;
    /* 0x01C */ int fd;
    /* 0x020 */ char filename[256];
    /* 0x120 */ int compressed;
    /* 0x124 */ char* comp_buff;
    /* 0x128 */ int decomp_size;
} MLFILE; /* 0x12C */

/* Allocator state. */
extern u8* mem_pool;      /* base of the managed block */
extern int mem_count;      /* low watermark; lo-alloc increments it */
extern int MEM_BYTES;     /* high boundary; hi-alloc decrements it */
extern int mem_reserved;  /* nonzero prohibits allocation */
extern int last_allocfile_read_size;
extern int curr_finfo;
extern u32 pbLoad;          /* 60 Hz ticks, written by pbPulseTime */
extern int mlmReadRes;
extern int mlmCloseRes;
extern int busy_loop;
extern int alloclock;
extern int mlmLockSave;     /* only copied to and from alloclock */
extern int alloctot;        /* bytes taken from the high pool */
extern char mlmRootPath[8];

/* Memory */
void InitMemHandler(void);
void LockMem(int level);
void FreeUnlockedMem(int level);
void InitFileSystem(void);
int BytesFree(void);
void* GetMemBase(void);
void* AllocMem(int amount);
void* AllocMem32(int amt);
void* AllocHiMem(u32 amount);
void FreeHiMem(int unused);
u8* GetHiMemCacheTop(void);
void ResetAllocTot(void);

/* WAD chunk tables */
void* MBGetFromWad(void* wad, u32 tag, s32* length);
u8 MBSetupWad(void* wad, char* base);

/* Files */
void serve_io(void);
MLFILE* StartFileRead(const char* dir, const char* name, int XXXstart, int destbufsize,
                      void* destbuf, void* complete);
int do_threaded_io(MLFILE* finfo);
int FileSystemReading(void);
int FileSystemBusy(void);
void get_path(char* dest, const char* dir, const char* name);
int FileMap(const char* dir, const char* name, char* fsname, s32 fsname_z, u32* offset, s32* length);
int FileSize(const char* dir, const char* name);
int FileExists(const char* dir, const char* name);
void* AllocFile(const char* dir, const char* name);
int MLMReadFile(const char* dir, const char* name, int maxsize, void* dest);
int xReadFileSection(const char* dir, const char* name, int maxsize, void* dest);

#ifdef __cplusplus
}
#endif

#endif
