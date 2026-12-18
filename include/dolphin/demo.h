#ifndef _DOLPHIN_DEMO_H_
#define _DOLPHIN_DEMO_H_

#include <dolphin/types.h>
#include <dolphin/gx/GXStruct.h>
#include <dolphin/os/OSAlloc.h>

#ifdef __cplusplus
extern "C" {
#endif

/* DEMOInit.c (the game's modified copy keeps its heap in DemoHeap) */
extern OSHeapHandle DemoHeap;
extern void* DemoFrameBuffer1;
extern void* DemoFrameBuffer2;
extern void* DemoCurrentBuffer;

void DEMOInit(GXRenderModeObj* mode);
void DEMOReInit(GXRenderModeObj* mode);
void DEMODoneRender(void);
void DEMOSwapBuffers(void);
void DEMOEnableBypassWorkaround(u32 timeoutFrames);

#ifdef __cplusplus
}
#endif

#endif
