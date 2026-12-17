/* game/pb/pb_mem.c: Xbox PB_MEM.OBJ, .text 0x800C3680-0x800C3880 (4
 * functions, all Xbox names): the scratch push-buffer allocator. The 4 zero
 * bytes after spaddr_mem in .sdata (0x80343F34) and after
 * pb_use_dma_scheduler_obj_safe in .sbss (0x8034502C) pad this unit's sections to the
 * next unit's 8-byte-aligned start. */
#include "common.h"
#include "game/pb/pb_mem.h"
#include "game/ps2/fakelib.h"
#include "game/pbwindow.h"

/* 0x800-byte push-buffer node; the free list is 8 of them laid over
 * fake_spr_mem0 and fake_spr_mem1 (0x2000 bytes each, adjacent). */
typedef struct Blk800 {
    struct Blk800 *next;
    u8 pad[0x7FC];
} Blk800;

typedef struct PBGLOBAL_MEM {
    s32 sema;
    Blk800 *head;
} PBGLOBAL_MEM;


/* .sdata */
static s32 pb_spr_buf_sema_id = -1;
void *spaddr_mem[2] = {fake_spr_mem0, fake_spr_mem1};       /* ping-pong buffers */
/* .data */
static s32 pb_spr_buf_sema_param[6] = {0, 8, 8, 0, 0, 0};
/* .bss */
u8 pb_global_mem[0x18];
/* .sbss (reverse definition order) */
s32 pb_use_dma_scheduler_obj_safe; /* alloc mode: 0 = ping-pong, else free list (also read by pb_window.c); PS2 defines it in pb_objects.c, pbSPBufMalloc tests it */
s32 sp_mem_idx; /* ping-pong index into spaddr_mem (PS2 pbSPNextBuf) */
s32 pb_mem_tracking_enabled; /* set by pbInitMem/pbResetMem, cleared by PS2 pbCloseMem */


void *pbSPBufMalloc(void) {
    PBGLOBAL *p;
    Blk800 **head;
    Blk800 *node;
    void *result;

    if (pb_use_dma_scheduler_obj_safe == 0) {
        result = spaddr_mem[sp_mem_idx];
        sp_mem_idx ^= 1;
        return result;
    }
    p = pbg;
    WaitSema(p->mem_p->sema);
    DIntr();
    head = &p->mem_p->head;
    node = *head;
    *head = node->next;
    EIntr();
    return node;
}

void pbSPFreeAll(void) {
    PBGLOBAL *p = pbg;
    s32 i;

    if (pb_spr_buf_sema_id == -1) {
        pb_spr_buf_sema_id = CreateSema(pb_spr_buf_sema_param);
    }
    p->mem_p->sema = pb_spr_buf_sema_id;
    p->mem_p->head = (Blk800 *)fake_spr_mem0;
    for (i = 0; i < 7; i++) {
        p->mem_p->head[i].next = &p->mem_p->head[i + 1];
    }
    p->mem_p->head[7].next = 0;
}

void pbResetMem(void) {
    PBGLOBAL *p = pbg;
    if (p->mem_p == NULL) {
        p->mem_p = (PBGLOBAL_MEM *)pb_global_mem;
    }
    pb_mem_tracking_enabled = 1;
}

void pbInitMem(void) {
    PBGLOBAL *p = pbg;

    p->mem_p = (PBGLOBAL_MEM *)pb_global_mem;
    pbSPFreeAll();
    pb_mem_tracking_enabled = 1;
}
