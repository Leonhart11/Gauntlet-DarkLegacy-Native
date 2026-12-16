#ifndef GAME_AUDIO_DCS_H
#define GAME_AUDIO_DCS_H

#include "types.h"
#include "game/audio/mempool.h"
#include "game/audio/buffile.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct DcsSample {
    MemListNode memSPU; /* 0x00 ARAM allocation */
    MemListNode memEE;  /* 0x10 staging RAM allocation */
    u32 rate;           /* 0x20 nonzero = slot in use */
    u32 length;         /* 0x24 */
    u16 coef[8][2];     /* 0x28 */
    u16 predScale;      /* 0x48 */
    u16 pad4A;
} DcsSample;

typedef struct BankHeader {
    u32 id;
    s32 size;
    u32 type;
    s32 count;
    s32 extra;
} BankHeader;

typedef struct VagHeader { /* PS2 VAG file header ("VAGp") */
    /* 0x00 */ u32 id;
    /* 0x04 */ u32 type;       /* version */
    /* 0x08 */ u32 reserved;
    /* 0x0C */ u32 dataSize;
    /* 0x10 */ u32 sampleRate;
} VagHeader;

extern u32 dcsSecretCode[16];
extern s32 DUCK_SCALE;
extern u32 dcsVoiceActiveMask;
extern u32 dcsCodeRepeat;
extern u32 dcsCodePos;
extern u32 dcsCodeLastInput;
extern s32 dcsLastBankInstr;
extern s32 dcsNextVoice;
extern volatile u8 dcsAramBusy;
extern volatile u8 dcsSampleBusy;
extern s32 dcsFreeSampleHint;
extern s32 dcsPitchShift;
extern s32 dcsResetPending;
extern s32 dcsDuckTotal;
extern s32 dcsBankUnloadClear;
extern s32 dcsNumCallInstr;
extern s32 dcsNumCalls;
extern s32 dcsNumSamples;
extern s32 dcsNumBanks;

s32 dcsSampleUpload(MemListNode* arg0, s32 arg1);
s32 dcsSampleAllocUpload(DcsSample* arg0, s32 unused);
s32 BankParseHeader(BankHeader* arg0, s32* arg1, s32* arg2);
void dcsSampleCallback(void);
void dcsAramCallback(void);
s32 update_chinfo(s32 arg0);
s32 dcsChannelSetVolPan(s32 arg0, s16 arg1);
/* dcsAllocReset(s32 *) is left out: dcsdrv.c calls it with three pointers
 * and keeps its own declaration (adding the parameters grows the frame). */
s32 dcsBankQuery(s32 arg0, s32* arg1, s32* arg2);
s32 dcsVoiceStart(s32 arg0, s32 arg1, s32 arg2);
s32 AudioStillLoading(void);
void dcsQuePoll(void);
s32 AudioQueUpdate(s32 arg0);
/* dcsBankLoad(FILEBUF_OPEN *) is left out: dcsdrv.c passes a second
 * argument and keeps its own declaration (adding it grows the frame). */
void dcsRequestReset(void);
s32 dcsBankUnload(u32* arg0);
s32 dcsReadVags(FileBuf* file, BankHeader* hdr);
s32 dcsReadCalls(FileBuf* file, BankHeader* hdr);
s32 dcsBankCheckSamples(s32 arg0, s32 arg1);
void dcsServiceQueue(void);
s32 dcsVoicePlay(s32 arg0);
s32 dcsVoiceSetupAdpcm(s32 arg0);
s32 dcsSampleStream(void* arg0, s32 arg1);
void dcsAramReadTop(void* dst, u32 len);
void dcsAramWriteTop(void* src, u32 len);
void dcsAramWrite(void* src, u32 dst, u32 len);
void dcsAramRead(u32 src, void* dst, u32 len);
s32 dcsVoiceStartAx(s32 arg0);
void dcsVoiceSetMaster(s32 arg0, u32 arg1, u32 arg2);
void dcsVoiceUpdate(s32 arg0);
BOOL dcsVoiceInUse(s32 arg0);
s32 VagParseHeader(FileBuf* file, VagHeader* hdr, DcsSample* info);
void dcsSetStreamFlag(void* arg0, s32 arg1);
/* MISSING: BankReadHeader dcsChannelPlay dcsChannelSetVolPan2 */

#ifdef __cplusplus
}
#endif

#endif
