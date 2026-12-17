/*
 * mempool.c - Xbox ERR.OBJ, INTQ.OBJ and MEMPOOL.OBJ code: the DCS block-pool
 * allocator and its intrusive lists, preceded by the PS2 SPU interrupt/key-off
 * shims and an empty error stop.
 *
 * .text 0x800D5260-0x800D6234. The pool manages ARAM address ranges for dcs.c:
 * a free list (primary, sorted by size) and a used list (secondary), both
 * circular doubly-linked lists of MemListNode taken from a node table that
 * pool_init allocates with AllocMem. pool_garbage_collect compacts the used
 * blocks (qsort by address, then a move callback). The pool ops lock through
 * the PS2 shim (GetThreadId/WaitSema/SignalSema) and print "MEMLOCK is saving
 * your skin!" when another thread holds the lock (Xbox LOCK/UNLOCK, inlined).
 *
 * Names: Xbox lists ERR.OBJ, INTQ.OBJ and MEMPOOL.OBJ consecutively, right
 * after DCS.OBJ (GC dcsdrv.c, which ends at 0x800D5260). Every function here
 * is in the reverse of the Xbox order, which gives each one its name:
 *   ERR     ErrorDie (one of ErrorDie/Assert, see below)
 *   INTQ    spuIntRemoveMany spuIntRemoveOne spuIntAdd spuIntEnable spuSetKOFF
 *           (spuSetKON is absent)
 *   MEMPOOL pool_available_largest pool_garbage_collect pool_touch pool_free
 *           pool_alloc_at pool_alloc pool_new pool_init list_insert_size
 *           list_insert_tail list_remove list_verify memblk_cmpaddr
 *           (no separate function on GC, inlined or unused: memblk_discard,
 *           memblk_obtain, LOCK, UNLOCK, list_insert_head, bite_free,
 *           collapse, pool_available_total, disposer,
 *           pool_alloc_keep_largest_free, pool_dispose, pool_dispose_and_alloc)
 * The printed messages agree: pool_free prints "pool_free ran out of FREE
 * blocks!", pool_alloc and pool_alloc_at "pool_alloc ...", pool_new "WARNING:
 * pool_new rounding ...", memblk_obtain "No more free MemBlk's". The string
 * "pool_dispose_and_alloc IGNORING ..." is in the pool but unused on GC.
 */
#include "types.h"
#include "game/audio/mempool.h"
#include "game/ps2/fakelib.h"
#include "game/sys/ml_mem.h"
#include "game/audio/dcsdrv.h"
#include "game/g3d/g3dMath3D.h"

struct MemListNode;
/* File-local pool state: node table/count, semaphore, owner and lock depth.
 * Five four-byte .sbss objects at 0x80345250..0x80345264, with the names and
 * order of Xbox MEMPOOL.OBJ's gBlk/gBlk_z/sPoolSem/gLockThid/gnLock. */
static struct MemListNode* gBlk;
static s32 gBlk_z;
static volatile s32 sPoolSem;
static volatile s32 gLockThid;
static s32 gnLock;

#define MEMPOOL_STRINGS                                                       \
    "MEMLOCK is saving your skin!\n\0\0\0"                                  \
    "DCSERROR: \0\0"                                                        \
    "No more free MemBlk's\n\0\0"                                           \
    "pool_free ran out of FREE blocks! increase pool_init() value\n\0\0\0"     \
    "pool_dispose_and_alloc IGNORING already-allocated block 0x%08x\n\0"     \
    "pool_alloc IGNORING already-allocated block 0x%08x\n\0"                 \
    "pool_alloc IGNORING 0-byte request\n\0"                                  \
    "pool_alloc failed %d bytes (%d biggest, %d total)\n\0\0"                \
    "WARNING: pool_new rounding block up to next power of 2: 0x%08x\n\0"     \
    "DISPOSE code %d unknown\n\0\0\0\0"                                     \
    "DCSFATAL: \0\0"                                                        \
    "LIST Null link\n\0"                                                     \
    "LIST Bad node 0x%08x <- 0x%08x\n\0"                                    \
    "LIST Bad node 0x%08x -> 0x%08x\n"

void* memset(void* dst, s32 value, u32 size);
int printf(const char* format, ...);
void qsort(void* base, u32 count, u32 width,
           s32 (*compare)(const void*, const void*));
s32 memblk_cmpaddr(const void* lhs, const void* rhs);

/* Xbox MEMPOOL.OBJ's gcSort spans 0x2000 bytes (up to sPoolSem): 2048
 * pointers. GC pool_garbage_collect uses four-byte entries at 0x8031EB00; the
 * 0x2000-byte range ends immediately before adstream's gADS. */
static MemListNode* gcSort[2048];

void list_verify(MemList* list);
void list_insert_size(MemList* list, MemListNode* node);
void list_insert_tail(MemList* list, MemListNode* node);
void list_remove(MemList* list, MemListNode* node);

/* 0x800D5260  empty error stop, called after every "DCSFATAL: " message
 * (list_verify, dcs.c). Xbox ERR.OBJ has two empty functions, ErrorDie and
 * Assert (1 byte each); GC keeps one. GUESS: ErrorDie rather than Assert,
 * because it ends fatal messages and takes no condition; both would sit here
 * (GC reverses Xbox function order inside INTQ and MEMPOOL). */
void ErrorDie(void) {
}

/* 0x800D5264  Xbox INTQ spuIntRemoveMany: stub, returns 1. Called with a
 * voice bit mask (update_chinfo). */
s32 spuIntRemoveMany(s32 bits) {
    return 1;
}

/* 0x800D526C  Xbox INTQ spuIntRemoveOne: stub, returns 1. Called with one
 * voice index (dcs.c). */
s32 spuIntRemoveOne(s32 voice) {
    return 1;
}

/* 0x800D5274  Xbox INTQ spuIntAdd: stub, returns 1. adstream.c registers an
 * SPU address interrupt for a voice with a callback. */
s32 spuIntAdd(u32 address, s32 voice, void* callback, s32 arg) {
    return 1;
}

/* 0x800D527C  Xbox INTQ spuIntEnable: returns sIntEnable and ignores both
 * arguments. adstream.c calls it as r = spuIntEnable(0, 0) ...
 * spuIntEnable(0, r), the save/restore pattern of an interrupt enable. */
s32 spuIntEnable(s32 core, s32 enable) {
    return sIntEnable;
}

/* 0x800D5284  Xbox INTQ spuSetKOFF: OR the voice bits into ap.koff[core],
 * then call the empty g3dMath3D stub mathStub1 with core | 0x1600 (the PS2
 * libsd SD_S_KOFF switch, as in sceSdSetSwitch(core | SD_S_KOFF, bits)). */
void spuSetKOFF(s32 core, u32 bits) {
    ap.koff[core] |= bits;
    mathStub1__Fv(core | 0x1600);
}

/* 0x800D52C4  size of the largest free block (free list sorted by size:
 * head->prev), 0 if none. */
u32 pool_available_largest(MemList* list) {
    s32 owner;
    u32 result;
    MemListNode* node;

    result = 0;
    owner = GetThreadId();
    if (owner != gLockThid) {
        if (gLockThid != 0) {
            printf("DCS: ");
            printf(MEMPOOL_STRINGS);
        }
        WaitSema(sPoolSem);
        gLockThid = owner;
    }

    gnLock++;
    if (list->head != NULL) {
        node = list->head->prev;
    } else {
        node = NULL;
    }
    if (node != NULL) {
        result = node->size;
    }

    if (--gnLock <= 0) {
        SignalSema(sPoolSem);
        gLockThid = 0;
        gnLock = 0;
    }
    return result;
}

/* 0x800D5390  compact: sort the used blocks by address (gcSort, memblk_cmpaddr) and
 * call gapCallback(block, newAddress) for each one above the packed end; returns
 * 0 if a callback returns nonzero, else 1 */
s32 pool_garbage_collect(MemPoolLists* pool,
                         s32 (*gapCallback)(MemListNode*, u32)) {
    s32 result;
    s32 count;
    MemListNode* node;
    s32 i;
    u32 currentEnd;

    result = 1;
    count = 0;
    node = pool->secondary.head;
    if (node != NULL) {
        do {
            gcSort[count++] = node;
            node = node->next;
        } while (node != pool->secondary.head);
    }

    qsort(gcSort, count, sizeof(MemListNode*), memblk_cmpaddr);

    currentEnd = gcSort[0]->address;
    node = pool->primary.head;
    if (node != NULL) {
        do {
            if (currentEnd > node->address) {
                currentEnd = node->address;
            }
            node = node->next;
        } while (node != pool->primary.head);
    }

    for (i = 0; i < count; i++) {
        if (gcSort[i]->address > currentEnd &&
            gapCallback(gcSort[i], currentEnd) != 0) {
            result = 0;
            break;
        }
        currentEnd += gcSort[i]->size;
    }
    return result;
}

/* 0x800D54A4  move a used node to the head of the used list (unlink, insert at
 * the tail, head = node). */
void pool_touch(MemPoolLists* pool, MemListNode* node) {
    s32 owner;

    owner = GetThreadId();
    if (owner != gLockThid) {
        if (gLockThid != 0) {
            printf("DCS: ");
            printf(MEMPOOL_STRINGS);
        }
        WaitSema(sPoolSem);
        gLockThid = owner;
    }

    gnLock++;
    list_verify(&pool->secondary);
    if (node == node->next) {
        pool->secondary.head = NULL;
    } else {
        if (pool->secondary.head == node) {
            pool->secondary.head = node->next;
        }
        node->next->prev = node->prev;
        node->prev->next = node->next;
    }
    list_verify(&pool->secondary);
    list_insert_tail(&pool->secondary, node);
    pool->secondary.head = node;

    if (--gnLock <= 0) {
        SignalSema(sPoolSem);
        gLockThid = 0;
        gnLock = 0;
    }
}

/* Xbox memblk_obtain (by its "No more free MemBlk's" message): find an unused
 * node in gBlk. Inlined by pool_free, pool_alloc_at and pool_new. */
static inline MemListNode* memblk_obtain(void)
{
    MemListNode* node;
    s32 i;

    node = NULL;
    for (i = 0; i < gBlk_z; i++) {
        MemListNode* candidate = &gBlk[i];

        if (candidate->address == 0) {
            node = candidate;
            break;
        }
    }
    if (node == NULL) {
        printf(MEMPOOL_STRINGS + 32);
        printf(MEMPOOL_STRINGS + 44);
    }
    return node;
}

/* The (void*) casts set the operand order of pool_free's two cmplw
 * (cmplw r0,r6 / r0,r5); plain u32 compares swap them (tested). They do not
 * make ARAM addresses CPU pointers. */
static inline s32 pool_merge_adjacent(MemPoolLists* pool,
                                      MemListNode* candidate,
                                      MemListNode* node)
{
    s32 merged = 0;

    if ((void*)(candidate->address + candidate->size) == (void*)node->address) {
        node->address = candidate->address;
        node->size += candidate->size;
        list_remove(&pool->primary, candidate);
        merged = 1;
    } else {
        if ((void*)(node->address + node->size) == (void*)candidate->address) {
            node->size += candidate->size;
            list_remove(&pool->primary, candidate);
            merged = 1;
        }
    }

    return merged;
}

/* 0x800D55A8  return a used node's block to the free list, merging it with up to
 * two adjacent free blocks */
MemListNode* pool_free(MemPoolLists* pool, MemListNode* node) {
    MemListNode* result;
    MemListNode* candidate;
    MemListNode* scan;
    s32 merged;
    s32 owner;
    s32 remaining;

    result = NULL;
    if (node->address == 0) {
        return NULL;
    }

    owner = GetThreadId();
    if (owner != gLockThid) {
        if (gLockThid != 0) {
            printf("DCS: ");
            printf(MEMPOOL_STRINGS);
        }
        WaitSema(sPoolSem);
        gLockThid = owner;
    }
    gnLock++;

    scan = pool->primary.head != NULL ? pool->primary.head->prev : NULL;
    remaining = 2;
    if (scan != NULL) {
        do {
            candidate = scan;
            if (scan != pool->primary.head) {
                scan = scan->prev;
            }
            merged = pool_merge_adjacent(pool, candidate, node);

            if (merged != 0) {
                if (result == NULL) {
                    result = candidate;
                } else {
                    candidate->address = 0;
                }
                remaining--;
            }
        } while (remaining != 0 && candidate != scan);
    }

    if (result == NULL) {
        result = memblk_obtain();
    }

    if (result != NULL) {
        result->address = node->address;
        result->size = node->size;
        list_insert_size(&pool->primary, result);
        node->address = 0;
        node->size = 0;
        list_verify(&pool->secondary);
        if (node == node->next) {
            pool->secondary.head = NULL;
        } else {
            if (pool->secondary.head == node) {
                pool->secondary.head = node->next;
            }
            node->next->prev = node->prev;
            node->prev->next = node->next;
        }
        list_verify(&pool->secondary);
    } else {
        printf(MEMPOOL_STRINGS + 32);
        printf(MEMPOOL_STRINGS + 68);
    }

    if (--gnLock <= 0) {
        SignalSema(sPoolSem);
        gLockThid = 0;
        gnLock = 0;
    }
    return result;
}

/* 0x800D5848  allocate `size` (aligned) at a fixed address */
s32 pool_alloc_at(MemPoolLists* pool, MemListNode* node, s32 size,
                  u32 address) {
    u32 endAddress;
    s32 result;
    u32 alignedSize;
    u32 totalSize;
    u32 lastSize;
    MemListNode* freeNode;
    MemListNode* head;
    u32 alignmentMask;
    MemListNode* remainderNode;
    s32 remainderSize;
    u32 blockSize;
    s32 owner;

    result = 0;
    totalSize = 0;
    lastSize = 0;
    if (node->address != 0) {
        printf(MEMPOOL_STRINGS + 32);
        printf(MEMPOOL_STRINGS + 196, node->address);
        return 0;
    }
    if (size == 0) {
        printf(MEMPOOL_STRINGS + 32);
        printf(MEMPOOL_STRINGS + 248);
        return 0;
    }

    owner = GetThreadId();
    if (owner != gLockThid) {
        if (gLockThid != 0) {
            printf("DCS: ");
            printf(MEMPOOL_STRINGS);
        }
        WaitSema(sPoolSem);
        gLockThid = owner;
    }
    gnLock++;

    alignmentMask = (1 << pool->alignmentShift) - 1;
    alignedSize = (size + alignmentMask) & ~alignmentMask;
    head = pool->primary.head;
    freeNode = head;
    if (head != NULL) {
        endAddress = address + alignedSize;
        do {
            if (freeNode->address <= address &&
                freeNode->address + freeNode->size > endAddress) {
                u32 blockSize;

                node->size = alignedSize;
                node->address = address;
                list_insert_tail(&pool->secondary, node);
                pool->secondary.head = node;

                list_verify(&pool->primary);
                if (freeNode == freeNode->next) {
                    pool->primary.head = NULL;
                } else {
                    if (pool->primary.head == freeNode) {
                        pool->primary.head = freeNode->next;
                    }
                    freeNode->next->prev = freeNode->prev;
                    freeNode->prev->next = freeNode->next;
                }
                list_verify(&pool->primary);

                blockSize = freeNode->size;
                if (blockSize == alignedSize) {
                    freeNode->address = 0;
                } else if (freeNode->address == address) {
                    freeNode->address += alignedSize;
                    freeNode->size -= alignedSize;
                    list_insert_size(&pool->primary, freeNode);
                } else {
                    freeNode->size = address - freeNode->address;
                    remainderSize = blockSize - alignedSize;
                    remainderSize -= freeNode->size;
                    list_insert_size(&pool->primary, freeNode);
                    if (remainderSize != 0) {
                        remainderNode = memblk_obtain();
                        if (remainderNode == NULL) {
                            break;
                        }
                        remainderNode->address = endAddress;
                        remainderNode->size = remainderSize;
                    }
                }
                result = alignedSize;
                break;
            }
            blockSize = freeNode->size;
            freeNode = freeNode->next;
            lastSize = blockSize;
            totalSize += blockSize;
        } while (freeNode != head);
    }

    if (result == 0) {
        printf(MEMPOOL_STRINGS + 32);
        printf(MEMPOOL_STRINGS + 284, alignedSize, lastSize, totalSize);
    }

    if (--gnLock <= 0) {
        SignalSema(sPoolSem);
        gLockThid = 0;
        gnLock = 0;
    }
    return result;
}

/* 0x800D5B38  first-fit allocate `size` (aligned) */
s32 pool_alloc(MemPoolLists* pool, MemListNode* node, s32 size) {
    s32 owner;
    MemListNode* head;
    u32 alignmentMask;
    u32 alignedSize;
    u32 blockSize;
    s32 result;
    u32 totalSize;
    u32 lastSize;
    MemListNode* freeNode;

    result = 0;
    totalSize = 0;
    lastSize = 0;
    if (node->address != 0) {
        printf(MEMPOOL_STRINGS + 32);
        printf(MEMPOOL_STRINGS + 196, node->address);
        return 0;
    }
    if (size == 0) {
        printf(MEMPOOL_STRINGS + 32);
        printf(MEMPOOL_STRINGS + 248);
        return 0;
    }

    owner = GetThreadId();
    if (owner != gLockThid) {
        if (gLockThid != 0) {
            printf("DCS: ");
            printf(MEMPOOL_STRINGS);
        }
        WaitSema(sPoolSem);
        gLockThid = owner;
    }
    gnLock++;

    alignmentMask = (1 << pool->alignmentShift) - 1;
    alignedSize = (size + alignmentMask) & ~alignmentMask;
    head = pool->primary.head;
    freeNode = head;
    if (head != NULL) {
        do {
            blockSize = freeNode->size;
            if (blockSize >= alignedSize) {
                node->size = alignedSize;
                node->address = freeNode->address;
                list_remove(&pool->primary, freeNode);
                if (freeNode->size > alignedSize) {
                    freeNode->address += alignedSize;
                    freeNode->size -= alignedSize;
                    list_insert_size(&pool->primary, freeNode);
                } else {
                    freeNode->address = 0;
                }
                list_insert_tail(&pool->secondary, node);
                pool->secondary.head = node;
                result = alignedSize;
                break;
            }
            freeNode = freeNode->next;
            lastSize = blockSize;
            totalSize += blockSize;
        } while (freeNode != head);
    }

    if (result == 0) {
        printf(MEMPOOL_STRINGS + 32);
        printf(MEMPOOL_STRINGS + 284, alignedSize, lastSize, totalSize);
    }

    if (--gnLock <= 0) {
        SignalSema(sPoolSem);
        gLockThid = 0;
        gnLock = 0;
    }
    return result;
}

/* 0x800D5D2C  reset the pool: drop all used and free nodes, then one free block
 * [address, address + size) with power-of-two alignment */
s32 pool_new(MemPoolLists* pool, u32 address, u32 size,
                 s32 alignment) {
    MemListNode* node;
    MemListNode* next;
    s32 owner;
    s32 result;
    MemListNode* freeNode;

    result = 0;
    owner = GetThreadId();
    if (owner != gLockThid) {
        if (gLockThid != 0) {
            printf("DCS: ");
            printf(MEMPOOL_STRINGS);
        }
        WaitSema(sPoolSem);
        gLockThid = owner;
    }
    gnLock++;

    node = pool->secondary.head;
    if (node != NULL) {
        do {
            next = node->next;
            node->next = NULL;
            node->prev = NULL;
            node->address = 0;
            node = next;
            if (node == NULL) {
                break;
            }
        } while (next != pool->secondary.head);
    }
    freeNode = NULL;
    pool->secondary.head = freeNode;

    node = pool->primary.head;
    if (node != NULL) {
        next = node->next;
        while (next != NULL && next != pool->primary.head) {
            node->address = 0;
            node = next;
            next = next->next;
        }
    } else {
        freeNode = memblk_obtain();
        node = freeNode;
    }

    if (node == NULL) {
        pool->primary.head = NULL;
    } else {
        node->address = address;
        node->size = size;
        node->next = node;
        node->prev = node;
        pool->primary.head = node;
        pool->alignmentShift = 1;
        while ((1 << pool->alignmentShift) < alignment) {
            pool->alignmentShift++;
        }
        if ((1 << pool->alignmentShift) > alignment) {
            printf("DCS: ");
            printf(MEMPOOL_STRINGS + 336, 1 << pool->alignmentShift);
        }
        result = 1;
    }

    if (--gnLock <= 0) {
        SignalSema(sPoolSem);
        gLockThid = 0;
        gnLock = 0;
    }
    return result;
}

/* 0x800D5F38  allocate (AllocMem) and clear the node table: size / 16 nodes */
u32 pool_init(u32 size) {
    u32 alignedSize;

    alignedSize = size - (size & 0xF);
    gBlk = AllocMem(alignedSize);
    memset(gBlk, 0, alignedSize);
    gBlk_z = alignedSize >> 4;
    sPoolSem = 0;
    return alignedSize;
}

/* 0x800D5F94  insert a node, keeping the list sorted by ascending size (verified) */
/* needs #pragma opt_common_subs off: without it list_insert_size swaps registers, keeping list head in r4 and the scan node in r5 instead of r5/r4 ; no pragma-free source found */
#pragma opt_common_subs off
void list_insert_size(MemList* list, MemListNode* node) {
    MemListNode** link;

    link = &list->head;
    list_verify(list);
    {
        MemListNode* current;
        MemListNode* head;

        head = list->head;
        if (head == NULL) {
            node->prev = node;
            node->next = node;
            list->head = node;
        } else {
            while (node->size > (current = *link)->size) {
                link = &current->next;
                if (*link == head) {
                    break;
                }
            }
            node->next = *link;
            node->prev = (*link)->prev;
            node->next->prev = node;
            node->prev->next = node;
            *link = node;
        }
    }
    list_verify(list);
}
#pragma opt_common_subs reset

/* 0x800D603C  insert a node at the tail (verified) */
void list_insert_tail(MemList* list, MemListNode* node) {
    list_verify(list);
    if (list->head != NULL) {
        node->next = list->head;
        node->prev = list->head->prev;
        node->next->prev = node;
        node->prev->next = node;
        list_verify(list);
    } else {
        node->prev = node;
        node->next = node;
        list->head = node;
        list_verify(list);
    }
}

/* 0x800D60B8  unlink a node (verified) */
void list_remove(MemList* list, MemListNode* node) {
    list_verify(list);
    if (node == node->next) {
        list->head = NULL;
    } else {
        if (list->head == node) {
            list->head = node->next;
        }
        node->next->prev = node->prev;
        node->prev->next = node->next;
    }
    list_verify(list);
}

/* 0x800D6130  validate every link of a list ("LIST Null link", "LIST Bad node") */
void list_verify(MemList* list) {
    char* strings;
    MemListNode* node;

    strings = MEMPOOL_STRINGS;
    node = list->head;
    if (node != NULL) {
        do {
            if (node->next == NULL || node->prev == NULL) {
                printf(strings + 428);
                printf(strings + 440);
                ErrorDie();
            }
            if (node != node->prev->next) {
                printf(strings + 428);
                printf(strings + 456, node, node->prev);
                ErrorDie();
            }
            if (node != node->next->prev) {
                printf(strings + 428);
                printf(strings + 488, node, node->next);
                ErrorDie();
            }
            node = node->next;
        } while (node != list->head);
    }
}

/* 0x800D621C  qsort comparator for pool_garbage_collect: order block
 * entries by numeric start address. Last function of this TU. */
s32 memblk_cmpaddr(const void* lhs, const void* rhs) {
    return (s32)((*(MemListNode**)lhs)->address - (*(MemListNode**)rhs)->address);
}
