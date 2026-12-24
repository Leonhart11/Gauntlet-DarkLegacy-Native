/*
 * buffile.c - DCS buffered file reader (Xbox BUFFILE.OBJ), GameCube port.
 *
 * .text 0x800D4308-0x800D4960. One handle (gFileBuf) with a 0x20000-byte
 * buffer over the PS2 file API (sceOpen/sceRead/sceLseek/sceClose, shimmed
 * by code/fakeps2/fakelib.c). Used by bank.c (bank and VAG data), dcs.c and
 * adstream.c. Debug: "OPEN FILE %s", "FileBuf read %d wanted %d",
 * "No more FILEBUF handles".
 */
#include "types.h"
#include "code/iop/buffile.h"
#include "code/fakeps2/fakelib.h"
#include "game/libc.h"

/* .bss: Xbox BUFFILE.OBJ gFileBuf (one handle). */
FileBuf gFileBuf[FILE_BUFS];


/* 0x800D42E4  Xbox BUFFILE.OBJ */
void FileBufAsync(FileBuf* file, s32 async) {
    s32 flag;

    if (file != NULL) {
        if (async != 0) {
            flag = 0;
        } else {
            flag = 1;
        }
        file->async = flag;
    }
}

/* 0x800D4308  close handle, sceClose */
s32 FileBufClose(FileBuf* file)
{
    s32 result;

    result = 0;
    if (file != 0) {
        if (file->fd >= 0) {
            sceClose(file->fd);
        }
        file->fd = -1;
        result = 1;
        file->cursor = 0;
        file->available = 0;
        file->remaining = 0;
        file->size = 0;
        file->bufferSize = 0;
    }
    return result;
}

/* 0x800D436C  seek (sceLseek) and empty the buffer */
s32 FileBufSeek(FileBuf* file, s32 pos, s32 seek)
{
    s32 result;
    s32 seekMode;
    s32 SeekLoc;

    result = 0;
    if (file == 0) {
        printf("DCSERROR: ");
        printf("Invalid FileBuf\n");
    } else if (file->bufferSize == 0) {
        printf("DCSERROR: ");
        printf("FileBufStart was never called!\n");
    } else {
        switch (seek) {
        case 0:
            pos += file->start;
            break;
        case 2:
            seek = 0;
            pos += file->start + file->size;
            break;
        case 1:
            seek = 0;
            pos += file->start + file->size - file->remaining;
            break;
        }

        switch (seek) {
        case 0:
            seekMode = 0;
            break;
        case 1:
            seekMode = 1;
            break;
        case 2:
            seekMode = 2;
            break;
        }

        SeekLoc = sceLseek(file->fd, pos, seekMode);
        file->cursor = file->buffer;
        result = 1;
        file->available = 0;
        file->remaining = file->size - (SeekLoc - file->start);
    }
    return result;
}

/* 0x800D44BC  copy N bytes out, refilling the buffer via sceRead */
s32 FileBufGet(FileBuf* file, void* dst0, s32 size)
{
    s32 readSize;
    char* strings;
    s32 readResult;
    u8* dst;
    u8* outputStart;
    s32 available;

    outputStart = dst0;
    dst = outputStart;
    strings = "DCSERROR: ";

    if (file == 0 || file->fd < 0 || file->cursor == 0) {
        printf(strings);
        printf("Invalid FileBuf\n");
    } else if (file->bufferSize == 0) {
        printf(strings);
        printf("FileBufStart was never called!\n");
    } else {
        while (size > (available = file->available) && file->remaining > 0) {
            if (available > 0) {
                memcpy(dst, file->cursor, available);
                dst += file->available;
                size -= file->available;
                file->available = 0;
            }

            file->cursor = file->buffer;
            readSize = file->remaining < file->bufferSize
                           ? file->remaining
                           : file->bufferSize;
            readResult = sceRead(file->fd, file->cursor, (readSize + 15) & ~15);
            if (readResult != ((readSize + 15) & ~15)) {
                if (readSize != file->remaining ||
                    ((readResult + 15) & ~15) != ((readSize + 15) & ~15)) {
                    printf(strings);
                    printf("FileBuf read %d wanted %d (nfile %d)\n",
                           readResult, readSize, file->remaining);
                }
            }
            if (readResult < 0) {
                break;
            }
            if (file->available < 0) {
                file->cursor -= file->available;
            }
            file->remaining -= readResult;
            file->available += readResult;
            if (file->remaining < 0) {
                file->available += file->remaining;
                file->remaining = 0;
            }
            if (readResult == 0) {
                break;
            }
        }

        if (size > file->available) {
            printf(strings);
            printf("FileBuf underrun by %d bytes\n", size - file->available);
            size = file->available;
        }
        if (size > 0) {
            memcpy(dst, file->cursor, size);
            dst += size;
            file->cursor += size;
            file->available -= size;
        }
    }
    return dst - outputStart;
}

/* 0x800D46E8  after opening: find the size (sceLseek to end) if unknown, set
 * the buffer size and seek to 0; close the file if it is empty */
s32 FileBufReopen(FileBuf* file)
{
    s32 result;

    result = 0;
    if (file->bufferSize == 0) {
        if (file->size <= 0) {
            file->size = sceLseek(file->fd, 0, 2);
            file->size -= file->start;
        }
        if (file->size <= 0) {
            sceClose(file->fd);
            file->fd = -1;
            result = -1;
        } else {
            file->bufferSize = 0x20000;
            FileBufSeek(file, 0, 0);
            result = 1;
        }
    }
    return result;
}

/* Xbox BUFFILE.OBJ _fbOpen(FileBuf *, FILEBUF_OPEN *), 0x53 bytes (PDB); no
 * GC symbol, inlined into FileBufOpen. Opens the file (sceOpen). */
static inline s32 _fbOpen(FileBuf* file, FILEBUF_OPEN* fo)
{
    s32 result;

    result = -1;
    file->fd = sceOpen(fo->pathname, 1);
    if (file->fd < 0) {
        printf("DCSERROR: ");
        printf("OPEN FILE %s\n", fo->pathname);
    } else {
        result = 1;
        file->start = fo->start;
        file->size = fo->length;
    }
    return result;
}

/* 0x800D4790  reset the handle and open a file */
s32 FileBufOpen(FileBuf* file, FILEBUF_OPEN* fo)
{
    s32 result;

    FileBufClose(file);
    result = _fbOpen(file, fo);
    return result;
}

/* 0x800D4854  take the free gFileBuf handle (cursor == 0) and open (sceOpen);
 * a NULL pathname returns gFileBuf without opening */
FileBuf* FileBufStart(FILEBUF_OPEN* desc)
{
    s32 result;
    FileBuf* file;
    s32 i;

    file = 0;
    if (desc->pathname == 0) {
        return gFileBuf;
    }

    for (i = 0; i < FILE_BUFS; i++) {
        if (gFileBuf[i].cursor == 0) {
            file = &gFileBuf[i];
            break;
        }
    }
    if (i >= FILE_BUFS) {
        printf("DCSERROR: ");
        printf("No more FILEBUF handles\n");
    } else {
        result = -1;
        file->fd = sceOpen(desc->pathname, 1);
        if (file->fd < 0) {
            printf("DCSERROR: ");
            printf("OPEN FILE %s\n", desc->pathname);
        } else {
            result = 1;
            file->start = desc->start;
            file->size = desc->length;
        }
        if (result >= 0) {
            return file;
        }
    }
    return 0;
}
