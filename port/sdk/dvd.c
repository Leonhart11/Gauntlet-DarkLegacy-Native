/* PC version of the Nintendo SDK: DVD. The disc is the folder of its files (g_host.game_dir); reads are
 * plain file reads that finish at once, and an asynchronous read calls its callback before it returns. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "types.h"
#include <dolphin/dvd.h>
#include "../host/host.h"

/* The host file of an open DVDFileInfo stands in startAddr, a u32 the PC version doesn't otherwise need. The 64-bit
 * build keeps its number there: a FILE can be inside the C library, which nothing keeps below 4 GB. */
#ifdef _WIN64
static FILE* s_open[256];
static u32 file_keep(FILE* f) {
    u32 i;
    for (i = 0; i < 256; i++)
        if (InterlockedCompareExchangePointer((PVOID volatile*)&s_open[i], f, NULL) == NULL) return i + 1;
    return 0;
}
#define FILE_OF(info) ((info)->startAddr ? s_open[(info)->startAddr - 1] : NULL)
#define FILE_FORGET(info) (s_open[(info)->startAddr - 1] = NULL)
#else
#define file_keep(f) ((u32)(f))
#define FILE_OF(info) ((FILE*)(info)->startAddr)
#define FILE_FORGET(info) ((void)0)
#endif

static void host_path(const char* name, char* out, int n) {
    char* p;
    while (*name == '/') name++;
    snprintf(out, n, "%s\\%s", g_host.game_dir, name);
    for (p = out; *p; p++)
        if (*p == '/') *p = '\\';
}

s32 DVDConvertPathToEntrynum(const char* pathPtr) {
    char path[MAX_PATH];
    DWORD a;
    host_path(pathPtr, path, sizeof path);
    a = GetFileAttributesA(path);
    if (a == INVALID_FILE_ATTRIBUTES || (a & FILE_ATTRIBUTE_DIRECTORY)) return -1;
    return 1;   /* the game only checks for >= 0 */
}

BOOL DVDOpen(char* fileName, DVDFileInfo* fileInfo) {
    char path[MAX_PATH];
    FILE* f;
    host_path(fileName, path, sizeof path);
    memset(fileInfo, 0, sizeof *fileInfo);
    f = fopen(path, "rb");
    if (!f) {
        host_log("DVDOpen: no file %s\n", fileName);
        return FALSE;
    }
    fseek(f, 0, SEEK_END);
    fileInfo->length = (u32)ftell(f);
    fileInfo->startAddr = file_keep(f);
    if (!fileInfo->startAddr) {
        host_log("DVDOpen: too many open files (%s)\n", fileName);
        fclose(f);
        return FALSE;
    }
    return TRUE;
}

BOOL DVDClose(DVDFileInfo* fileInfo) {
    if (fileInfo->startAddr) {
        fclose(FILE_OF(fileInfo));
        FILE_FORGET(fileInfo);
    }
    fileInfo->startAddr = 0;
    return TRUE;
}

s32 DVDReadPrio(DVDFileInfo* fileInfo, void* addr, s32 length, s32 offset, s32 prio) {
    FILE* f = FILE_OF(fileInfo);
    size_t got;
    if (!f) return -1;
    fseek(f, offset, SEEK_SET);
    got = fread(addr, 1, (size_t)length, f);
    fileInfo->cb.state = DVD_STATE_END;
    fileInfo->cb.transferredSize = (u32)got;
    return (s32)got;
}

BOOL DVDReadAsyncPrio(DVDFileInfo* fileInfo, void* addr, s32 length, s32 offset, DVDCallback callback, s32 prio) {
    s32 got = DVDReadPrio(fileInfo, addr, length, offset, prio);
    if (got < 0) {
        fileInfo->cb.state = DVD_STATE_FATAL_ERROR;
        return FALSE;
    }
    fileInfo->callback = callback;
    if (callback) callback(got, fileInfo);
    return TRUE;
}

s32 DVDGetCommandBlockStatus(DVDCommandBlock* block) {
    return block->state == DVD_STATE_FATAL_ERROR ? DVD_STATE_FATAL_ERROR : DVD_STATE_END;
}

BOOL DVDCheckDisk(void) { return TRUE; }

DVDDiskID* DVDGetCurrentDiskID(void) {
    static DVDDiskID id = { { 'G', 'U', 'N', 'E' }, { '5', 'D' }, 0, 1 };
    return &id;
}
