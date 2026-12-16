/* game/sys/registry.c: 0x800FB700-0x800FB92C. Split from src/auto/text_800EAE2C.c by address (file boundaries from sabishii-bit's Gauntlet decomp). */
#include "common.h"
#include "dolphin/hw_regs.h"
#pragma push
#pragma dont_inline on
#pragma scheduling 603
#pragma pop
#pragma peephole on
#pragma opt_propagation off
#pragma opt_propagation reset
#pragma dont_inline on
#pragma push
#pragma peephole on
#pragma scheduling 603
#pragma pop
#pragma dont_inline reset
#pragma scheduling 750
#pragma scheduling reset
#pragma push
#pragma scheduling 603
#pragma peephole reset
#pragma scheduling 401
#pragma push
#pragma scheduling 750
#pragma pop
#pragma scheduling 750
#pragma scheduling off
#pragma scheduling on
#pragma scheduling off
#pragma scheduling reset
#pragma push
#pragma scheduling 603
#pragma pop
#pragma push
#pragma dont_inline on
#pragma scheduling 750
#pragma pop
#pragma push
#pragma dont_inline on
#pragma pop
#pragma push
#pragma scheduling 801
#pragma pop
#pragma opt_propagation off
#pragma scheduling 603
#pragma scheduling on
#pragma opt_propagation reset
#pragma pool_data off
#pragma pool_data reset
#pragma push
#pragma dont_inline on
#pragma pop
#pragma push
#pragma scheduling 750
#pragma scheduling 603
#pragma scheduling reset
#pragma scheduling reset
#pragma scheduling 750
#pragma push
#pragma scheduling 603
#pragma scheduling reset
#pragma pop
#pragma scheduling reset
#pragma scheduling reset
#pragma scheduling 750
#pragma scheduling reset
#pragma scheduling 750
#pragma scheduling reset
#pragma push
#pragma scheduling 603
#pragma pop
#pragma scheduling on
#pragma peephole on
#pragma push
#pragma scheduling 801
#pragma scheduling 603
#pragma push
#pragma scheduling 801
#pragma pop
#pragma scheduling on
#pragma peephole on
#pragma pop
#pragma scheduling on
#pragma push
#pragma scheduling 603
#pragma pop
#pragma scheduling on
#pragma peephole on
#pragma scheduling off
#pragma scheduling on
#pragma scheduling off
#pragma scheduling 603
#pragma peephole on
#pragma push
#pragma scheduling 401
#pragma pop
#pragma push
#pragma scheduling 401
#pragma peephole on
#pragma dont_inline on
#pragma dont_inline reset
#pragma scheduling on
#pragma peephole on
#pragma push
#pragma scheduling off
#pragma peephole on
#pragma pop
#pragma scheduling on
#pragma peephole on
#pragma pop
#pragma scheduling on
#pragma peephole on
#pragma push
#pragma scheduling 401
#pragma pop
#pragma scheduling 750
#pragma scheduling reset
#pragma push
#pragma scheduling on
#pragma peephole on
#pragma pop
#pragma push
#pragma scheduling off
#pragma peephole on
#pragma pop
#pragma push
#pragma scheduling 603
#pragma peephole on
#pragma pop
#pragma push
#pragma scheduling off
#pragma pop
#pragma push
#pragma scheduling on
#pragma peephole on
#pragma pop
#pragma push
#pragma scheduling 603
#pragma pop
#pragma push
#pragma scheduling 750
#pragma pop
#pragma push
#pragma scheduling on
#pragma peephole on
#pragma pop
#pragma push
#pragma scheduling 603
#pragma pop
#pragma pop
#pragma push
#pragma scheduling on
#pragma peephole on
#pragma pop
#pragma push
#pragma scheduling on
#pragma peephole on
#pragma pop
#pragma dont_inline on
#pragma dont_inline on
#pragma scheduling on
#pragma peephole on
#pragma dont_inline off
#pragma push
#pragma dont_inline on
#pragma scheduling on
#pragma peephole on
#pragma pop
#pragma pop
#pragma push
#pragma scheduling on
#pragma peephole on
#pragma pop
#pragma dont_inline on
#pragma scheduling on
#pragma peephole on
#pragma scheduling reset
#pragma dont_inline off
#pragma dont_inline on
#pragma scheduling on
#pragma peephole on
#pragma scheduling reset
#pragma dont_inline off
#pragma push
#pragma dont_inline on
#pragma scheduling 7400
#pragma pop
#pragma push
#pragma scheduling off
#pragma pop
#include "dolphin/hw_regs.h"
#pragma push
#pragma scheduling 801
#pragma pop
#pragma dont_inline on
#pragma push
#pragma scheduling 750
#pragma dont_inline on
#pragma pop
#pragma push
#pragma scheduling on
#pragma pop
#pragma scheduling 801
#pragma dont_inline reset
#pragma dont_inline reset
#pragma push
#pragma scheduling on
#pragma peephole on
#pragma pop
#pragma push
#pragma scheduling on
#pragma peephole on
#pragma pop
#pragma scheduling on
#pragma peephole on
#pragma push
#pragma scheduling on
#pragma peephole on
#pragma pop
#pragma push
#pragma scheduling on
#pragma peephole on
#pragma pop
#pragma push
#pragma push
#pragma scheduling 603
#pragma peephole on
#pragma push
#pragma scheduling 603
#pragma peephole on
#pragma pop
#pragma push
#pragma peephole on
#pragma pop
#pragma push
#pragma scheduling 801
#pragma pop
#pragma scheduling 750
#pragma scheduling reset
#pragma scheduling off
#pragma scheduling reset
#pragma push
#pragma scheduling off
#pragma scheduling on
#pragma pop
#pragma push
#pragma scheduling 603
#pragma peephole on
#pragma dont_inline off
#pragma pop
#pragma push
#pragma scheduling 603
#pragma peephole on
#pragma dont_inline off
#pragma pop
#pragma dont_inline on
#pragma peephole on
#pragma dont_inline off
#pragma push
#pragma scheduling 603
#pragma peephole on
#pragma dont_inline off
#pragma pop
#pragma push
#pragma dont_inline on
#pragma pop
#pragma push
#pragma dont_inline on
#pragma dont_inline on
#pragma dont_inline off
#pragma push
#pragma scheduling 603
#pragma pop
#pragma push
#pragma scheduling 801
#pragma pop
#pragma scheduling off
#pragma scheduling reset
#pragma push
#pragma scheduling 604
#pragma pop
#pragma push
#pragma scheduling 603
#pragma push
#pragma scheduling 750
#pragma pop
#pragma push
#pragma scheduling 603
#pragma pop
#pragma push
#pragma scheduling 750
#pragma pop
#pragma dont_inline on
#pragma scheduling 603
#pragma peephole on
#pragma dont_inline off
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

REGLIST gFileCacheRegistry;
u8 gFileCacheEnabled;

REGNODE *regAdd(REGLIST *list, char *name, s32 value, void (*callback)(void *)) {
    u8 regAllocNode(REGNODE **);
    void listInsert(void *, void *, void *);
    void gstrcpy(char *, char *);
    REGNODE *node;

    node = NULL;
    if (regAllocNode(&node) == 0) {
        return NULL;
    }
    gstrcpy(node->name, name);
    node->value = value;
    node->callback = callback;
    node->refCount = 0;
    listInsert(&list->link, 0, node);
    return node;
}
#pragma push
#pragma scheduling 750
u8 regAllocNode(REGNODE **node, char *name) {
    void regFreeNode(REGNODE **);
    void *OSAllocFromHeap(s32, s32);
    s32 gstrlen(char *);
    extern s32 __OSCurrHeap;
    char *nameArg;

    nameArg = name;
    if (*node != NULL) {
        regFreeNode(node);
    }
    *node = OSAllocFromHeap(__OSCurrHeap, 0x18);
    if (*node == NULL) {
        return 0;
    }
    (*node)->name = OSAllocFromHeap(__OSCurrHeap, gstrlen(nameArg) + 1);
    if ((*node)->name == NULL) {
        return 0;
    }
    return 1;
}
#pragma pop
#pragma scheduling off
static inline REGNODE *FindNamedEntry(REGLIST *list, char *name) {
    s8 gstrcmp(char *, char *);
    REGNODE *entry;

    entry = list->head;
    if (name != NULL) {
        for (; entry != NULL; entry = entry->next) {
            if (gstrcmp(name, entry->name) == 0) {
                return entry;
            }
        }
    }
    return NULL;
}
s32 regFind(REGLIST *list, char *name) {
    REGNODE *entry;

    entry = FindNamedEntry(list, name);
    if (entry != NULL) {
        entry->refCount++;
        return entry->value;
    }
    return 0;
}
#pragma scheduling reset
void regFreeNode(REGNODE **node) {
    void OSFreeToHeap(s32, void *);
    extern s32 __OSCurrHeap;

    if (*node != NULL) {
        if ((*node)->callback != NULL) {
            (*node)->callback(&(*node)->value);
        }
        OSFreeToHeap(__OSCurrHeap, (*node)->name);
        OSFreeToHeap(__OSCurrHeap, *node);
        *node = NULL;
    }
}
#pragma pop
#pragma pop
#pragma pop
#pragma pop
