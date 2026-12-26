/* PC version of the Nintendo SDK: video (VI) and the demo library's frame calls. DEMOInit opens the window
 * (port/host/gfx_gl.c); each finished frame is shown there, then goes to the host (host_frame). */
#include <windows.h>
#include "types.h"
#include <dolphin/vi.h>
#include <dolphin/demo.h>
#include "../host/host.h"
#include "../host/gfx.h"
#include "../host/tryout.h"
#include "../host/perf.h"

void gx_pc_end_frame(void);
void gx_pc_clear_color(u8 out[4], u32* z);
void ax_pc_frame(void);

void DEMOInit(GXRenderModeObj* mode) {
    DemoHeap = 0;
    __OSCurrHeap = 0;
    gfx_init(g_host.headless);
}
void DEMODoneRender(void) {}
void DEMOSwapBuffers(void) {
    u8 clear[4];
    u32 z;
    int was = perf_in(PERF_GL);
    gx_pc_end_frame();
    gx_pc_clear_color(clear, &z);
    gfx_present(clear, z, host_frame_number() + 1);
    perf_in(was);
    if (g_host.headless && g_host.pace && (!pc_tryout() || pc_tryout_loading())) { /* keep to the game's own frame time (the try-out: gfx_frame_wait) */
        static double last;
        double wait = (pc_tryout_loading() ? 0.016 : gfx_game_fps() == 30 ? 0.034 : gfx_game_fps() > 0 ? 1.0 / gfx_game_fps() : 0.0) - (host_seconds() - last);
        if (wait > 0) Sleep((DWORD)(wait * 1000));
        last = host_seconds();
    }
    ax_pc_frame();
    host_frame();
    perf_frame(host_frame_number());
}

u32 VIGetTvFormat(void) { return VI_NTSC; }
void VISetBlack(BOOL black) {}
void VIFlush(void) {}
void VIWaitForRetrace(void) { gfx_pump(); }
