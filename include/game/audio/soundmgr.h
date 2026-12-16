#ifndef GAME_AUDIO_SOUNDMGR_H
#define GAME_AUDIO_SOUNDMGR_H

#include "types.h"
#include "game/g3d/sndvoice.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct DcsResp { /* Xbox misc.h DcsResp (0x18) */
    /* 0x00 */ s32 handle;
    /* 0x04 */ volatile s32 status; /* written by the asynchronous side */
    /* 0x08 */ u32 response;
    /* 0x0C */ void (*complete)();
    /* 0x10 */ void *user;
    /* 0x14 */ s32 user2;
} DcsResp;

extern AXVPB* sVoice[14];
extern s32 sReset;
extern s32 sPending;
extern s32 sConfig;
extern s32 sFramePend;
extern s32 sInSync;
extern s32 sCount2;
extern s32 sCount1;
extern DcsResp* sFrameCb;
extern DcsResp* sHeldNode;
extern s32 sMode;
extern s32 sBankLock;
extern u8 sSndActive;

s32 sndSysFlush(void);
void sndSysClear(void);
void sndSysSync(void);
void sndTestAXCallback(void);
s32 sndSysFrameCallback(void);
void sndSysSetBit1(s32 v);
void sndSysSetBit0(s32 v);
s32 sndCmd17(u8* a, s32 b);
s32 sndCmd16(s32 a);
/* sndDeferSlot(s32) and sndCmd3(s32) are left out: sndfx.c calls each
 * without its argument and keeps its own declarations. */
s32 sndCmdB(void);
s32 sndCmdA(s32 a, s32 b, s32 c, DcsResp* cb);
s32 sndCmd8(char* name, s32 b, s32 c);
s32 sndCmdC(void);
s32 sndCmdD(void);
s32 sndRegisterPair(s32* items, s32 count, DcsResp* tag);
s32 sndRegisterList(u32* items, s32 count);
s32 sndCmd4(char* name, s32 b, s32 c, DcsResp* outp, s32 mode);
s32 sndCmd7(s32 a, u16* w1, u16* w2);
s32 sndCmd6(void);
s32 sndCmd18(s32 a);
s32 sndCmd1(void);
s32 sndSysUpdate(f32 time);
void sndTestStartAll(void);
void sndTestStopAll(void);
s32 sndTestAcquire(s32 arg);

#ifdef __cplusplus
}
#endif

#endif
