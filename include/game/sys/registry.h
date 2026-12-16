#ifndef GAME_SYS_REGISTRY_H
#define GAME_SYS_REGISTRY_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct REGNODE {
    /* 0x00 */ struct REGNODE *prev;
    /* 0x04 */ struct REGNODE *next;
    /* 0x08 */ void (*callback)(void *);
    /* 0x0C */ char *name;
    /* 0x10 */ s32 value;
    /* 0x14 */ u16 refCount;
} REGNODE;

typedef struct REGLIST {
    /* 0x00 */ s32 unk00;
    /* 0x04 */ s32 link;
    /* 0x08 */ REGNODE *head;
    /* 0x0C */ REGNODE *tail;
} REGLIST;

extern REGLIST gFileCacheRegistry;
extern u8 gFileCacheEnabled;

REGNODE *regAdd(REGLIST *list, char *name, s32 value, void (*callback)(void *));
u8 regAllocNode(REGNODE **node, char *name);
s32 regFind(REGLIST *list, char *name);
void regFreeNode(REGNODE **node);

#ifdef __cplusplus
}
#endif

#endif
