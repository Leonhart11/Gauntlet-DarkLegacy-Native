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

s32 memblk_cmpaddr(const void* a, const void* b);
void list_verify(MemList* list);
void list_insert_size(MemList* list, MemListNode* node);
void list_insert_tail(MemList* list, MemListNode* node);
void list_remove(MemList* list, MemListNode* node);
u32 pool_available_largest(MemList* pool);
s32 pool_garbage_collect(MemPoolLists* pool,
                         s32 (*cb_move)(MemListNode*, u32));
void pool_touch(MemPoolLists* pool, MemListNode* claim);
MemListNode* pool_free(MemPoolLists* pool, MemListNode* claim);
s32 pool_alloc_at(MemPoolLists* pool, MemListNode* claim, s32 sizeReq,
                  u32 addr);
s32 pool_alloc(MemPoolLists* pool, MemListNode* claim, s32 sizeReq);
s32 pool_new(MemPoolLists* pool, u32 addr, u32 size,
                 s32 block);
u32 pool_init(u32 overhead);

#ifdef __cplusplus
}
#endif

#endif
