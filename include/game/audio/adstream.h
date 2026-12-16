#ifndef GAME_AUDIO_ADSTREAM_H
#define GAME_AUDIO_ADSTREAM_H

#include "types.h"
#include "game/audio/buffile.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct AdsHeader {
    u32 id;
    u32 size;
    u32 format;
    u32 rate;
    u32 channels;
    u32 sizeBlock;
    s32 loopStart;
    s32 loopEnd;
} AdsHeader;

typedef struct AdsBody {
    u32 id;
    u32 size;
} AdsBody;

typedef struct NGCADPCMHeader {
    u32 Samples;
    u32 Nibbles;
    u32 SampleRate;
    u16 LoopFlag;
    u16 Format;
    u32 StartAddr;
    u32 EndAddr;
    u32 CurAddr;
    u16 Coefficients[16];
    u16 Gain;
    u16 Pred_Scale;
    u16 YMinus1;
    u16 YMinus2;
    u16 LoopPred_Scale;
    u16 LoopYMinus1;
    u16 LoopYMinus2;
    u8 UnknownBlock[22];
} NGCADPCMHeader;

typedef struct ADSTREAM {
    /* 0x00 */ u32 mode;
    /* 0x04 */ void *file;
    /* 0x08 */ u8 *buffer;
    /* 0x0C */ u8 *cookedPtr;
    /* 0x10 */ s32 ringSize;
    /* 0x14 */ s32 ringUsed;
    /* 0x18 */ u32 spuReadBase;
    /* 0x1C */ u8 *loopMarker;
    /* 0x20 */ s32 fileRemaining;
    /* 0x24 */ u8 *ringPtr;
    /* 0x28 */ s32 ringRead;
    /* 0x2C */ s32 ringWrite;
    /* 0x30 */ s32 refillState;
    /* 0x34 */ s32 voice[2];
    /* 0x3C */ u32 vol;
    /* 0x40 */ s32 volDirty;
    /* 0x44 */ s32 keyCount;
    /* 0x48 */ s32 loopCount;
    /* 0x4C */ s32 endCount;
    /* 0x50 */ s32 status;
    /* 0x54 */ AdsHeader hd;
    /* 0x74 */ AdsBody bd;
    /* 0x7C */ NGCADPCMHeader ADPCMInfo[2];
} ADSTREAM;

/* gAdsArqRequest is typed with adstream.c's local ARQRequest view and stays out. */
extern void * gAdsArqCallback;
extern s32 sShortenedHalfVoiceLoop;
extern s32 sShortenedSizeVoiceLoop;
extern u32 flagGOD;
extern u32 halfVoiceLoop;
extern u32 sizeVoiceLoop;
extern s32 gAddrSpuTop;
extern s32 gAddrSpuNext;
extern s32 gAdsVoiceId;
extern s32 gBuf_z;
extern void * gBuf;
extern volatile u8 gAdsArqDone;
extern ADSTREAM gADS[1];

s32 _AdsThread(void);
void adsArqDone(void);
void AdsSetVolumeDirect(ADSTREAM *s, u32 vol);
s32 adsMoveCookedToSpu(ADSTREAM *s);
s32 adsMoveRawToCooked(ADSTREAM *p);
s32 adsMoveFileToRaw(ADSTREAM *s);
s32 AdsParseHeader(ADSTREAM *s, AdsHeader *hdr, AdsBody *body);
void adsPoll(void);
s32 adsFeed(ADSTREAM *s);
u32 AdsGetStatus(ADSTREAM *s);
u32 AdsGetMode(ADSTREAM *s);
void AdsSetMode(ADSTREAM *s, u32 mode);
void AdsSetVolume(ADSTREAM *s, u32 vol);
void adsInitFromHeader(ADSTREAM *s);
s32 AdsKeyVoices(ADSTREAM *s);
s32 adsUpdateStream(ADSTREAM *s);
/* AdsPutBuffer(ADSTREAM *, u8 *, u32) is left out: dcsdrv.c passes a
 * fourth argument and keeps its own declaration (adding it grows the frame). */
s32 AdsStart(ADSTREAM *s);
void AdsClose(ADSTREAM *s);
s32 AdsOpen(ADSTREAM *s, FILEBUF_OPEN *open);
s32 AdsDelete(ADSTREAM *s);
ADSTREAM *AdsNew(s32 size);
void AdsAllocBuffer(void);
void AdsQuit(void);
s32 AdsInit(s32 arg0, s32 arg1, s32 arg2);
s32 adsLockCallback(s32 arg0);

#ifdef __cplusplus
}
#endif

#endif
