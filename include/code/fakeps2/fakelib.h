#ifndef CODE_FAKEPS2_FAKELIB_H
#define CODE_FAKEPS2_FAKELIB_H

/* PS2 SDK shims: the PS2 code's sce* and kernel calls kept with stub or
 * DVD/pad-backed bodies. Parameter lists follow the callers; most stubs
 * ignore them. */

#include "types.h"
#include "dolphin/dvd.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ButtonMap {
    s32 mask;
} ButtonMap;

/* Data (.data, .rodata, .bss, .sbss) */
extern ButtonMap sce_button_bits[16];
extern ButtonMap sce_pressure_ids[12];
extern const char sStopWatchNames[11][16];
extern u8 sDvdBusy;
extern u8 fake_spr_mem1[0x2000];
extern u8 fake_spr_mem0[0x2000];
extern u32 fake_reg_dummy[4];
extern u8 fake_scratch[0x268];
/* PS2 hardware registers; all point at fake_reg_dummy. */
extern u32* fake_T0_MODE;
extern u32* fake_D2_CHCR;
extern u32* fake_D2_QWC;
extern u32* fake_D2_TADR;
extern u32* fake_D_STAT;
extern u32* fake_GS_SMODE2;
extern u32* fake_GS_DISPFB1;
extern u32* fake_GS_DISPLAY1;
extern u32* fake_GS_DISPFB2;
extern u32* fake_GS_DISPLAY2;

/* SIF / IOP */
void sceSifInitRpc(s32 mode);
s32 sceSifSyncIop(void);
s32 sceSifRebootIop(const char* img);
s32 sceSifLoadFileReset(void);
s32 sceSifLoadModule(const char* filename, s32 args, void* argp);
s32 sceSifInitIopHeap(void);
s32 sceSifLoadElfPart(s32 name, s32 secname, s32* data);

/* Files (DVD-backed) */
s32 sceFsReset(void);
u8 sceFileExists(const char* FileName);
s32 sceFileSize(char* FileName);
s32 sDvdReadSync(DVDFileInfo* fileInfo, void* addr, s32 length, s32 offset);
s32 sceOpen(char* path, u32 flags, ...);
s32 sceLseek(s32 fd, s32 offset, s32 whence);
s32 sceRead(s32 fd, u8* buf, s32 nbyte);
s32 sceWrite(s32 fd, const void* buf, s32 nbyte);
s32 sceIoctl(s32 fd, s32 req, void* p);
s32 sceClose(s32 fd);

/* Kernel */
s32 WaitSema(s32 n);
s32 SignalSema(s32 n);
s32 CreateSema(void* p);
s32 GetThreadId(void);
void FlushCache(s32 n);
s32 DIntr(void);
s32 EIntr(void);
s32 Deci2Call(s32 call, u16 flags, void* data);

/* VU0 */
void sceVu0ITOF0Vector(f32* vOut, s32* vIn);

/* Pads (G3D-backed) */
s32 scePadEnterPressMode(s32 port, s32 slot);
s32 scePadInfoPressMode(s32 port, s32 slot);
s32 scePadSetMainMode(s32 port, s32 slot, s32 offs, s32 lock);
s32 scePadGetReqState(s32 port, s32 slot);
s32 scePadGetState(s32 port, s32* slot);
s32 scePadSetActAlign(s32 port, s32 slot, u8* data);
s32 scePadSetActDirect(s32 port, s32 slot, u8* data);
s32 scePadInfoMode(s32 port, s32 slot, s32 term, s32 offs);
s32 scePadInfoAct(s32 port, s32 slot, s32 actno, s32 term);
s32 scePadRead(s32 port, s32* slot, u8* rdata);
BOOL scePadPortOpen(s32 port, s32 slot, void* addr);
s32 scePadPortClose(s32 port);
BOOL sceMtapPortOpen(s32 port);
BOOL sceMtapGetConnection(s32 port);
s32 sceMtapInit(void);

/* GS */
void sceGsSyncPath(s32 mode);
s32 sceGsExecLoadImage(void* lp, void* srcaddr);
s32 sceGsSetDefLoadImage(void* lp, s16 dbp, s16 dbw, s16 dpsm, s16 x, s16 y, s16 w, s16 h);
s32 sceGsSyncV(s32 mode);
void sceGsSwapDBuff(void* db);
void sceGsSetDefDBuff(void* dp, s32 psm, s16 w, s16 h, s32 ztest, s32 zpsm);
/* Xbox fakelib.obj: a 1-byte stub, like this 4-byte one (Xbox sceMtapPortClose is
 * 0x1A bytes); pb_frame.c calls it with the PS2 argument list. */
void sceGsSetDefDBuffDc(void* db, s16 psm, s16 w, s16 h, s32 ztest, s16 zpsm, s32 clear);
void sceGsResetPath(void);
void sceGsResetGraph(s32 mode, s16 inter, s16 omode, s16 ffmode);

#ifdef __cplusplus
}
#endif

#endif
