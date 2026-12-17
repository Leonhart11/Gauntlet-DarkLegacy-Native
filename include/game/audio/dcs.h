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
    u32 rate;           /* 0x20 pitch step (sampleRate << 12) / 48000; nonzero = slot in use */
    u32 length;         /* 0x24 */
    u16 coef[8][2];     /* 0x28 DSP-ADPCM coefficients */
    u16 predScale;      /* 0x48 predictor/scale; 1 for type 0x29 */
    u16 pad4A;
} DcsSample;

typedef struct BankHeader {
    u32 id;
    s32 size;
    u32 type;
    s32 count;
    s32 extra;
} BankHeader;

typedef struct VagHeader { /* PS2 VAG file header ("VAGp", or "pGAV" byte-swapped) */
    /* 0x00 */ u32 id;
    /* 0x04 */ u32 type;       /* version in Sony's format; 0x28 = a DSP-ADPCM header follows */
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

s32 dcsSampleUpload(MemListNode* node, s32 addr);
s32 dcsSampleAllocUpload(DcsSample* sample, s32 unused);
s32 BankParseHeader(BankHeader* hdr, s32* isVbnk, s32* type);
void dcsSampleCallback(void);
void dcsAramCallback(void);
s32 update_chinfo(s32 mask);
s32 dcsChannelSetVolPan(s32 chmask, s16 target);
/* dcsdrv.c passes three words of its reply (output + 5, + 4, + 3); only the
 * first is written. */
void dcsAllocReset(s32* high, s32* current, s32* low);
s32 dcsBankQuery(s32 bank, s32* first, s32* count);
s32 dcsVoiceStart(s32 call, s32 volpan, s32 priority);
s32 AudioStillLoading(void);
void dcsQuePoll(void);
s32 AudioQueUpdate(s32 bank);
/* dcsBankLoad(FILEBUF_OPEN *) is left out: dcsdrv.c passes a second
 * argument and keeps its own declaration (adding the parameter to the
 * definition grows dcsBankLoad's frame by 8 bytes). */
void dcsRequestReset(void);
s32 dcsBankUnload(u32* params);
s32 dcsReadVags(FileBuf* file, BankHeader* hdr);
s32 dcsReadCalls(FileBuf* file, BankHeader* hdr);
s32 dcsBankCheckSamples(s32 first, s32 shift);
void dcsServiceQueue(void);
s32 dcsVoicePlay(s32 priority);
s32 dcsVoiceSetupAdpcm(s32 voice);
s32 dcsSampleStream(void* sample, s32 addr);
void dcsAramReadTop(void* dst, u32 len);
void dcsAramWriteTop(void* src, u32 len);
void dcsAramWrite(void* src, u32 dst, u32 len);
void dcsAramRead(u32 src, void* dst, u32 len);
s32 dcsVoiceStartAx(s32 voice);
void dcsVoiceSetMaster(s32 voice, u32 level, u32 unused);
void dcsVoiceUpdate(s32 idx);
BOOL dcsVoiceInUse(s32 voice);
s32 VagParseHeader(FileBuf* file, VagHeader* hdr, DcsSample* info);
void dcsSetStreamFlag(void* file, s32 on);
void dcsChannelPlay(u32 input);
s32 dcsChannelSetVolPan2(s32 mask, s32 target);
s32 BankReadHeader(FileBuf* file, BankHeader* hdr);

#ifdef __cplusplus
}
#endif

#endif
