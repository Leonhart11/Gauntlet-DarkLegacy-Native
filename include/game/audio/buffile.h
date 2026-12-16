#ifndef GAME_AUDIO_BUFFILE_H
#define GAME_AUDIO_BUFFILE_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct FileBuf {
    s32 fd;
    s32 start;
    s32 size;
    s32 remaining;
    s32 bufferSize;
    s32 available;
    u8* cursor;
    u8 reserved[0x24];
    u8 buffer[0x20000];
} FileBuf;

/* Xbox FILEBUF_OPEN (misc, 12 bytes) */
typedef struct FILEBUF_OPEN {
    char* pathname;
    u32 start;
    u32 length;
} FILEBUF_OPEN;

extern FileBuf gFileBuf[1];

s32 FileBufClose(FileBuf* file);
s32 FileBufSeek(FileBuf* file, s32 offset, s32 whence);
s32 FileBufGet(FileBuf* file, void* destination, s32 length);
s32 FileBufReopen(FileBuf* file);
/* FileBufOpen(FileBuf *, FILEBUF_OPEN *) is left out: adstream.c calls it
 * with only the file and keeps its own one-argument declaration. */
FileBuf* FileBufStart(FILEBUF_OPEN* desc);

#ifdef __cplusplus
}
#endif

#endif
