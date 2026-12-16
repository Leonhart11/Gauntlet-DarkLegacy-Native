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

/* Xbox fileinfo field names and types, checked against StartFileRead's
 * stores and do_threaded_io's loads. The callback at +0 is only stored on
 * GC; keep the existing opaque callback API pending shared declaration
 * recovery, rather than claiming the Xbox function-pointer signature here. */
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
extern u8* mlmMemBase;      /* base of the managed block */
extern int mlmMemUsed;      /* low watermark; lo-alloc increments it */
extern int mlmMemLimit;     /* high boundary; hi-alloc decrements it */
extern int mlmMemReserved;  /* nonzero prohibits allocation */
extern int mlmLastFileSize;
extern int mlmCurFileSlot;
extern u32 pbLoad;          /* produced by pbPulseTime */
extern int mlmReadRes;
extern int mlmCloseRes;
extern int mlmServeTimeout;
extern int mlmLockSaveTop;
extern int mlmLockSave;     /* saved low watermark */
extern int alloctot;        /* bytes taken from the high pool */
extern char mlmRootPath[8];

/* Memory */
void InitMemHandler(void);
void LockMem(int slot);
void FreeUnlockedMem(int slot);
void ClearMemLocks(void);
int BytesFree(void);
void* GetMemBase(void);
void* AllocMem(int size);
void* AllocMem32(int size);
void* AllocHiMem(u32 size);
void FreeHiMem(int unused);
u8* GetHiMemCacheTop(void);
void ResetAllocTot(void);

/* WAD chunk tables */
void* MBGetFromWad(void* wad, u32 key, s32* sizeOut);
u8 MBSetupWad(void* wad, char* base);

/* Files */
void serve_io(void);
MLFILE* StartFileRead(const char* wad, const char* name, int mode, int sizeHint,
                      void* dest, void* callback);
int do_threaded_io(MLFILE* f);
int FileSystemReading(void);
int FileSystemBusy(void);
void get_path(char* out, const char* wad, const char* name);
int FileMap(const char* wad, const char* name, char* dst, s32 n, u32* handle, s32* sizeOut);
int FileSize(const char* wad, const char* name);
int FileExists(const char* wad, const char* name);
void* AllocFile(const char* wad, const char* name);
int MLMReadFile(const char* wad, const char* name, int maxLen, void* dest);
int xReadFileSection(const char* wad, const char* name, int maxLen, void* dest);

#ifdef __cplusplus
}
#endif

#endif
