/* code/mb/pb_dma.c: .text 0x800C1004-0x800C1174 (Xbox PB_DMA.OBJ, PS2
 * pb_dma.c): texture page flipping at the end of a render page, and the
 * PS2 DMA/path-sync calls (stubs or Deci2Call on GC). */

#include "types.h"
#include "code/mb/pb_dma.h"
#include "code/fakeps2/fakelib.h"
#include "code/mb/mb_blit.h"
#include "code/mb/mb_model.h"
#include "code/mb/pb_texture.h"
#include "code/mb/pb_objregs.h"
#include "game/pbwindow.h"

/* Flip tex_load_page between 0 and 1 and clear its bit in every loaded model's
 * texbits bytes (eight at a time, as u64). */
void pbNextTexPage(void)
{
    PBGLOBAL* pbg_p = pbg;
    s32 t;
    s32 i;

    t = tex_load_page + 1;
    tex_draw_page = tex_load_page;
    tex_load_page = t;
    if (t >= 2) {
        tex_load_page = 0;
    }
    if (tex_load_page >= 0) {
        u32 b = 1 << tex_load_page;
        u32 m;
        u32 mm[2];
        u64 mk;

        m = ~(((b & 0xFF) << 24) | ((b & 0xFF) << 16) |
              ((b & 0xFF) << 8) | (b & 0xFF));
        mm[0] = m;
        mm[1] = mm[0];
        mk = *(u64*)mm;
        for (i = 0; i < pbg_p->model_p->count; i++) {
            PBMODELINFO* ref = &pbg_p->model_p->info[i];
            if (pbg_p->model_p->info[i].unready == 0) {
                MODELHEADER* bank = ref->header;
                if (bank->romtex_cnt != 0) {
                    u64* stamps = (u64*)bank->texbits;
                    s32 nwords = (bank->romtex_cnt + 7) >> 3;
                    s32 k;
                    for (k = 0; k < nwords; k++) {
                        stamps[k] &= mk;
                    }
                }
            }
        }
    }
    tex_page_addr[tex_load_page] = tex_page_start[tex_load_page];
}

/* End of a render page (pb_objects.c): reset the DO registers, flip the tex page. */
void pbPageEnd(s32 framedone)
{
    pbBlitNewPage();
    pbResetDORegs();
    pbNextTexPage();
}

s32 pbGsSyncPath(s32 no_block, s32 timeout, const char *from)
{
    return Deci2Call(no_block, (u16)timeout, (void *)from);
}

void pbPathWait(s32 units, const char *from)
{
}

void pbDmaSchedule(s32 mode, void *addr, s32 qwc)
{
}
