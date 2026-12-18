#ifndef GAME_FILEINFO_H
#define GAME_FILEINFO_H

#include "types.h"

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

/* Xbox fileinfo (misc.h, 0x12C), the enums above with their Xbox values: one
 * file read of code/mb/ml_mem.c (finfo_list). Xbox types `complete` as
 * void (*)(struct fileinfo *); GC only stores it (StartFileRead) and never
 * calls it. Its own header so critter.c, which cannot include
 * code/mb/ml_mem.h, shares it. */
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

#endif /* GAME_FILEINFO_H */
