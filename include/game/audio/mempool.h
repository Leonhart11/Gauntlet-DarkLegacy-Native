#ifndef GAME_AUDIO_MEMPOOL_H
#define GAME_AUDIO_MEMPOOL_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* GC uses these numeric byte addresses for ARAM, including ARQ destinations.
 * Xbox _memblk names the corresponding fields addr/size, but its pointer type
 * does not establish a CPU-accessible pointer for this device-address pool. */
typedef struct MemListNode {
    u32 address;
    u32 size;
    struct MemListNode* prev;
    struct MemListNode* next;
} MemListNode;

typedef struct MemList {
    MemListNode* head;
} MemList;

typedef struct MemPoolLists {
    MemList primary;
    MemList secondary;
    s32 alignmentShift;
} MemPoolLists;

s32 pool_query(const void* lhs, const void* rhs);
void list_verify(MemList* list);
void list_insert_size(MemList* list, MemListNode* node);
void list_insert_tail(MemList* list, MemListNode* node);
void list_remove(MemList* list, MemListNode* node);
void listVerifyHook(void);
s32 dcsMemLock(s32 bits);
s32 dcsMemUnlock(s32 bits);
s32 dcsMemTryLock(u32 address, s32 voice, void* callback, s32 arg);
s32 dcsMemLockOwner(s32 arg0, s32 arg1);
void dcsMemLockTag(s32 slot, u32 tag);
u32 pool_new(MemList* list);
s32 pool_garbage_collect(MemPoolLists* pool,
                         s32 (*gapCallback)(MemListNode*, u32));
void pool_free(MemPoolLists* pool, MemListNode* node);
MemListNode* pool_alloc(MemPoolLists* pool, MemListNode* node);
s32 pool_alloc_at(MemPoolLists* pool, MemListNode* node, s32 size,
                  u32 address);
s32 pool_dispose_and_alloc(MemPoolLists* pool, MemListNode* node, s32 size);
s32 pool_dispose(MemPoolLists* pool, u32 address, u32 size,
                 s32 alignment);
u32 pool_init(u32 size);

#ifdef __cplusplus
}
#endif

#endif
