/* game/pb/pb_mem.c: 0x800C3680-0x800C3880.
 * Xbox PB_MEM.OBJ: the scratch push-buffer allocator (pb_spr_buf_sema_id,
 * pb_spr_buf_sema_param, spaddr_mem and the pbInitMem/pbResetMem/pbSPBufMalloc
 * family). Split out of pb_objects.c: the 4 zero bytes after spaddr_mem in
 * .sdata (0x80343F34) and after pb_spr_use_freelist in .sbss (0x8034502C) are the
 * 8-byte alignment of the next TU's section start. */
#include "common.h"

/* 0x800-byte object push-buffer node (free list). */
typedef struct Blk800 {
    struct Blk800 *next;
    u8 pad[0x7FC];
} Blk800;

typedef struct PBObjPool {
    s32 sema;
    Blk800 *head;
} PBObjPool;

typedef struct PBGlobal {
    u8 pad0[0x2C];
    PBObjPool *pool;
} PBGlobal;

extern PBGlobal *gWinGlobals;
extern Blk800 fake_spr_mem0[];
extern u8 fake_spr_mem1[];

/* .sdata */
static s32 pb_spr_buf_sema_id = -1;                               /* pb_spr_buf_sema_id */
void *spaddr_mem[2] = {fake_spr_mem0, fake_spr_mem1};       /* spaddr_mem: ping-pong buffers */
/* .data */
static s32 pb_spr_buf_sema_param[6] = {0, 8, 8, 0, 0, 0};            /* pb_spr_buf_sema_param */
/* .bss */
u8 pb_global_mem[0x18];
/* .sbss (reverse definition order) */
s32 pb_spr_use_freelist; /* alloc mode: 0 = ping-pong, else free list (also read by pb_window.c) */
s32 pb_spr_buf_toggle; /* ping-pong toggle */
s32 pb_mem_initialized; /* module open flag */

void WaitSema(s32);
void DIntr(void);
void EIntr(void *);
s32 CreateSema(void *);

void *pbSPBufMalloc(void) {
    PBGlobal *p;
    Blk800 **head;
    Blk800 *node;
    void *result;

    if (pb_spr_use_freelist == 0) {
        result = spaddr_mem[pb_spr_buf_toggle];
        pb_spr_buf_toggle ^= 1;
        return result;
    }
    p = gWinGlobals;
    WaitSema(p->pool->sema);
    DIntr();
    head = &p->pool->head;
    node = *head;
    *head = node->next;
    EIntr(head);
    return node;
}

#pragma push
#pragma exceptions on
#pragma optimize_for_size on
void pbSPFreeAll(void) {
    PBGlobal *p = gWinGlobals;
    s32 i;

    if (pb_spr_buf_sema_id == -1) {
        pb_spr_buf_sema_id = CreateSema(pb_spr_buf_sema_param);
    }
    p->pool->sema = pb_spr_buf_sema_id;
    p->pool->head = fake_spr_mem0;
    for (i = 0; i < 7; i++) {
        p->pool->head[i].next = &p->pool->head[i + 1];
    }
    p->pool->head[7].next = 0;
}
#pragma optimize_for_size reset
#pragma pop

void pbResetMem(void) {
    PBGlobal *p = gWinGlobals;
    if (p->pool == NULL) {
        p->pool = (PBObjPool *)pb_global_mem;
    }
    pb_mem_initialized = 1;
}

#pragma push
#pragma exceptions on
static inline void pbInitMemSet(PBObjPool *s) {
    PBGlobal *p;
    s32 i;

    gWinGlobals->pool = s;
    p = gWinGlobals;
    if (pb_spr_buf_sema_id == -1) {
        pb_spr_buf_sema_id = CreateSema(pb_spr_buf_sema_param);
    }
    p->pool->sema = pb_spr_buf_sema_id;
    p->pool->head = fake_spr_mem0;
    for (i = 0; i < 7; i++) {
        p->pool->head[i].next = &p->pool->head[i + 1];
    }
    p->pool->head[7].next = 0;
}

#pragma optimize_for_size on
void pbInitMem(void) {
    s32 pad[2];
    pbInitMemSet((PBObjPool *)pb_global_mem);
    pb_mem_initialized = 1;
}
#pragma optimize_for_size reset
#pragma pop
