#ifndef GAME_AUDIO_BANK_H
#define GAME_AUDIO_BANK_H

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
    u16 pad4A;          /* alignment: Xbox struct Sample is 0x4C with Pred_Scale last */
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
    /* 0x08 */ u32 ssa;        /* Xbox VagHeader name; not read */
    /* 0x0C */ u32 dataSize;
    /* 0x10 */ u32 sampleRate;
} VagHeader;

extern u32 dcsSecretCode[16];
extern s32 gVolDuckScale;
extern u32 VoiceMask;
extern u32 dcsCodeRepeat;
extern u32 dcsCodePos;
extern u32 dcsCodeLastInput;
extern s32 iFixup;
extern s32 dcsNextVoice;
extern volatile u8 dcsAramBusy;
extern volatile u8 dcsSampleBusy;
extern s32 iSampleFree;
extern s32 pitchSkew;
extern s32 gCancelLoad;
extern s32 gVolDuck;
extern s32 gPadPools;
extern s32 sNumChainLinks;
extern s32 sNumChains;
extern s32 sample_z;
extern s32 bank_z;

s32 sampleEEToSpu(MemListNode* blkEE, s32 data);
s32 sampleSpuToEE(DcsSample* blkSPU, s32 data);
s32 BankParseHeader(BankHeader* bank, s32* swap, s32* version);
void dcsSampleCallback(u32 request);
void dcsAramCallback(u32 request);
s32 VoiceStop(s32 voice_mask);
s32 VoicePan(s32 voice_mask, s16 pan);
/* dcs.c passes three words of its reply (output + 5, + 4, + 3); only the
 * first is written. */
void BankQueryMem(s32* spu, s32* iop, s32* ee);
s32 BankInfo(s32 bank, s32* first, s32* n);
s32 BankPlay(s32 n, s32 volpan, s32 pri);
s32 BankUnloadAll(void);
void BankUnloadTop(void);
s32 BankUnload(s32 bank);
/* BankLoad(FILEBUF_OPEN *) is left out: dcs.c passes a second
 * argument and keeps its own declaration (adding the parameter to the
 * definition grows BankLoad's frame by 8 bytes). */
void BankCancelLoad(void);
s32 BankInit(u32* info);
s32 readVags(FileBuf* file, BankHeader* vbk);
s32 readCalls(FileBuf* file, BankHeader* hdr);
s32 callFixup(s32 iBase, s32 delta);
void bankPoll(void);
s32 voiceFind(s32 pri);
s32 voicePlayNextSample(s32 voice);
s32 sampleSpuToSpu(void* blkSPU, s32 addr);
void dcsAramReadTop(void* dst, u32 len);
void dcsAramWriteTop(void* src, u32 len);
void dcsAramWrite(void* src, u32 dst, u32 len);
void dcsAramRead(u32 src, void* dst, u32 len);
s32 samplePlayOnVoice(s32 voice);
void SetChannelVolume(s32 voice, u32 VolL, u32 VolR);
void voiceSetVolPan(s32 idx);
BOOL voiceInUse(s32 voice);
s32 VagParseHeader(FileBuf* file, VagHeader* vag, DcsSample* sample);
void FileBufAsync(void* file, s32 async);
void skew_correct(u32 arg);
s32 VoiceVolume(s32 voice_mask, s32 vol);
s32 BankReadHeader(FileBuf* file, BankHeader* bank);

#ifdef __cplusplus
}
#endif

#endif
