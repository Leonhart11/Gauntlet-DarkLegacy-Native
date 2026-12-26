#ifndef CODE_MB_ML_MEM_H
#define CODE_MB_ML_MEM_H

#include "types.h"
#include "game/fileinfo.h"

#ifdef __cplusplus
extern "C" {
#endif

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
extern int alloctot;     /* only copied to and from alloclock */
extern int himem_alloced; /* bytes taken from the high pool */
extern char mlmRootPath[8];

/* Memory */
void InitMemHandler(void);
void LockMem(int level);
void FreeUnlockedMem(int level);
void ResetAllocTot(void);
int BytesFree(void);
void* GetMemBase(void);
void* AllocMem(int amount);
void* AllocMem32(int amt);
void* AllocHiMem(u32 amount);
void wait_vb(int cnt);
u8* GetHiMemCacheTop(void);
void FreeHiMem(void);

/* WAD chunk tables: {file, number of entries, entries} */
typedef sptr MBWAD[3];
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
