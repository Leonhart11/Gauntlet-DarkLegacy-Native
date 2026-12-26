/* code/mb/pb_mem.c: Xbox PB_MEM.OBJ, .text 0x800C3680-0x800C3880 (4
 * functions, all Xbox names): the scratch push-buffer allocator. The 4 zero
 * bytes after spaddr_mem in .sdata (0x80343F34) pad the section to the next
 * unit's 8-byte-aligned start. */
#include "common.h"
#include "code/mb/pb_mem.h"
#include "code/mb/pb_objects.h"
#include "code/fakeps2/fakelib.h"
#include "game/pbwindow.h"

/* Xbox PBSPRBUF: 0x800-byte push-buffer node; the free list is 8 of them laid
 * over fake_spr_mem0 and fake_spr_mem1 (0x2000 bytes each, adjacent). */
typedef struct PBSPRBUF {
    struct PBSPRBUF *next;
    u8 buf[0x7FC];
} PBSPRBUF;

/* Xbox PBGLOBAL_MEM (0x14) starts with these two; the GC block
 * (pb_global_mem) is 0x18 bytes and nothing reads past them. */
typedef struct PBGLOBAL_MEM {
    s32 spr_buf_sema_id;
    PBSPRBUF *spr_free_head;
} PBGLOBAL_MEM;


/* .sdata */
static s32 pb_spr_buf_sema_id = -1;
void *spaddr_mem[2] = {fake_spr_mem0, fake_spr_mem1};       /* ping-pong buffers */
/* .data */
static s32 pb_spr_buf_sema_param[6] = {0, 8, 8, 0, 0, 0};
/* .bss */
u8 pb_global_mem[0x18];
/* .sbss (reverse definition order) */
s32 sp_mem_idx; /* ping-pong index into spaddr_mem (PS2 pbSPNextBuf) */
s32 pb_mem_tracking_enabled; /* set by pbInitMem/pbResetMem, cleared by PS2 pbCloseMem */
#ifdef PLATFORM_PC
/* The free list's own nodes. fake_spr_mem1 does not follow fake_spr_mem0 here, so the list
 * ran past it every frame, into the sound's track table (looping sounds could not be stopped). */
static PBSPRBUF pc_spr_bufs[8];
#endif


void *pbSPBufMalloc(void) {
    PBGLOBAL *p;
    PBSPRBUF **head;
    PBSPRBUF *node;
    void *result;

    if (pb_use_dma_scheduler_obj_safe == 0) {
        result = spaddr_mem[sp_mem_idx];
        sp_mem_idx ^= 1;
        return result;
    }
    p = pbg;
    WaitSema(p->mem_p->spr_buf_sema_id);
    DIntr();
    head = &p->mem_p->spr_free_head;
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
    p->mem_p->spr_buf_sema_id = pb_spr_buf_sema_id;
#ifdef PLATFORM_PC
    p->mem_p->spr_free_head = pc_spr_bufs;
#else
    p->mem_p->spr_free_head = (PBSPRBUF *)fake_spr_mem0;
#endif
    for (i = 0; i < 7; i++) {
        p->mem_p->spr_free_head[i].next = &p->mem_p->spr_free_head[i + 1];
    }
    p->mem_p->spr_free_head[7].next = 0;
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
