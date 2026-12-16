/* game/sys/registry.c: 0x800FB700-0x800FB92C. Split from src/auto/text_800EAE2C.c by address (file boundaries from sabishii-bit's Gauntlet decomp). */
#include "common.h"
#include "dolphin/hw_regs.h"
#include "dolphin/hw_regs.h"
#include "game/sys/gutil.h"
#include "game/sys/registry.h"
REGLIST gFileCacheRegistry;
u8 gFileCacheEnabled;

REGNODE *regAdd(REGLIST *list, char *name, s32 value, void (*callback)(void *)) {
    REGNODE *node;

    node = NULL;
    if (regAllocNode(&node, name) == 0) {
        return NULL;
    }
    gstrcpy(node->name, name);
    node->value = value;
    node->callback = callback;
    node->refCount = 0;
    listInsert((GLIST *)&list->link, 0, node);
    return node;
}
u8 regAllocNode(REGNODE **node, char *name) {
    void *OSAllocFromHeap(s32, s32);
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
static inline REGNODE *FindNamedEntry(REGLIST *list, char *name) {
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
