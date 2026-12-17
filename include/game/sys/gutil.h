#ifndef GAME_SYS_GUTIL_H
#define GAME_SYS_GUTIL_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Intrusive links are located at offset bytes within each list node. */
typedef struct GLIST {
    /* 0x0 */ s32 offset;
    /* 0x4 */ void* head;
    /* 0x8 */ void* tail;
} GLIST;

void listInsert(GLIST* list, void* before, void* node);
void gstrcpy(char* dest, const char* src);
/* Returns 1 if a sorts first, -1 if b does, 0 once either string ends.
 * Declared char: as int, regFind's test of it becomes cmpwi instead of extsb. */
char gstrcmp(const char* a, const char* b);
int gstrlen(const char* s);

#ifdef __cplusplus
}
#endif

#endif
