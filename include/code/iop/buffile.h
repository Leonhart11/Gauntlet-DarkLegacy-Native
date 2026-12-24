#ifndef CODE_IOP_BUFFILE_H
#define CODE_IOP_BUFFILE_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Xbox FileBuf (0x20040; Xbox names fd, iFile, zFile, nFile, sizeBuf, nBuf,
 * posBuf, async, unused_align_pad, hBuf). */
typedef struct FileBuf {
    /* 0x00 */ s32 fd;
    /* 0x04 */ s32 start;
    /* 0x08 */ s32 size;
    /* 0x0C */ s32 remaining;
    /* 0x10 */ s32 bufferSize;
    /* 0x14 */ s32 available;
    /* 0x18 */ u8* cursor;
    /* 0x1C */ s32 async;   /* only FileBufAsync writes it: 0 if async, else 1 */
    /* 0x20 */ void* unused_align_pad[8];
    /* 0x40 */ u8 buffer[0x20000];
} FileBuf;

/* Xbox FILEBUF_OPEN (misc, 12 bytes) */
typedef struct FILEBUF_OPEN {
    char* pathname;
    u32 start;
    u32 length;
} FILEBUF_OPEN;

#ifdef PLATFORM_PC
#define FILE_BUFS 2   /* a bank can be read while the music streams (sounds.c pc_hero_banks) */
#else
#define FILE_BUFS 1
#endif
extern FileBuf gFileBuf[FILE_BUFS];

s32 FileBufClose(FileBuf* file);
s32 FileBufSeek(FileBuf* file, s32 pos, s32 seek);
s32 FileBufGet(FileBuf* file, void* dst0, s32 size);
s32 FileBufReopen(FileBuf* file);
s32 FileBufOpen(FileBuf* file, FILEBUF_OPEN* fo);
void FileBufAsync(FileBuf* file, s32 async);
FileBuf* FileBufStart(FILEBUF_OPEN* desc);

#ifdef __cplusplus
}
#endif

#endif
