/* gc/registry.c: 0x800FB700-0x800FB92C. */
#include "common.h"
#include "dolphin/hw_regs.h"
#include "gc/gutil.h"
#include "gc/registry.h"
#include "dolphin/os.h"

REGLIST gFileCacheRegistry;
u8 gFileCacheEnabled;

REGNODE *regAdd(REGLIST *list, char *name, sptr value, void (*callback)(void *)) {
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
    char *nameArg;

    nameArg = name;
    if (*node != NULL) {
        regFreeNode(node);
    }
    *node = OSAllocFromHeap(__OSCurrHeap, sizeof(REGNODE));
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
sptr regFind(REGLIST *list, char *name) {
    REGNODE *entry;

    entry = FindNamedEntry(list, name);
    if (entry != NULL) {
        entry->refCount++;
        return entry->value;
    }
    return 0;
}
void regFreeNode(REGNODE **node) {
    if (*node != NULL) {
        if ((*node)->callback != NULL) {
            (*node)->callback(&(*node)->value);
        }
        OSFreeToHeap(__OSCurrHeap, (*node)->name);
        OSFreeToHeap(__OSCurrHeap, *node);
        *node = NULL;
    }
}
