#ifndef GAME_AUDIO_SNDFX_H
#define GAME_AUDIO_SNDFX_H

#include "types.h"
#include "game/audio/soundmgr.h"

struct mbnode;

#ifdef __cplusplus
extern "C" {
#endif

/* audio/audatps2.rom: SndHeader (Xbox s_auddata) with tables of modes
 * (s_audmode), banks (s_audbank) and sounds (s_audsound). */
typedef struct SndPart { /* Xbox s_audpart */
    /* 0x000 */ char name[0x10];
    /* 0x010 */ u32 size;
    /* 0x014 */ u32 maxsounds;
    /* 0x018 */ s32 count;
    /* 0x01C */ s32 ids[64];
    /* 0x11C */ s32 cur;
    /* 0x120 */ s32 handle;
} SndPart;

typedef struct SndMode { /* Xbox s_audmode */
    /* 0x00 */ char name[0x10];
    /* 0x10 */ s32 count;
    /* 0x14 */ SndPart parts[32];
} SndMode;

typedef struct SndBank { /* Xbox s_audbank, which names +0x00 fname and +0x10 name:
                          * AudioLoadPart opens "<+0x00>.vbk" */
    /* 0x00 */ char name[0x10];
    /* 0x10 */ char file[0x10];
    /* 0x20 */ u32 size;
    /* 0x24 */ s16 numsounds;
    /* 0x26 */ s16 index;     /* first sound in SndHeader.sounds */
    /* 0x28 */ s16 bankidx;   /* DCS bank; -1 while loading, -2 load failed,
                             * 0 after unload */
    /* 0x2A */ u16 handle;
} SndBank;

typedef struct SndSound { /* Xbox s_audsound */
    /* 0x00 */ char name[0x10];
    /* 0x10 */ u32 idx;
    /* 0x14 */ f32 len;       /* seconds */
    /* 0x18 */ f32 time;      /* pbLoad tick it was last played / is queued for */
} SndSound;

typedef struct SndHeader { /* Xbox s_auddata: numEntries/entries = numbanks/banks */
    /* 0x00 */ s32 numModes;
    /* 0x04 */ s32 numEntries;
    /* 0x08 */ s32 numSounds;
    /* 0x0C */ SndMode *modes;
    /* 0x10 */ SndBank *entries;
    /* 0x14 */ SndSound *sounds;
} SndHeader;

/* One deferred-request slot (sQue[mode][slot]; Xbox audioQue). */
typedef struct AudioQueEntry {
    /* 0x00 */ s32 idx;      /* sound id, < 0 = silence */
    /* 0x04 */ s32 vol;
    /* 0x08 */ s32 pan;
    /* 0x0C */ s32 pri;
    /* 0x10 */ f32 duration; /* ticks until the next entry starts (60 * len) */
} AudioQueEntry;

typedef struct CH_INFO { /* Xbox CH_INFO (ch_info[]) */
    /* 0x00 */ s32 index;
    /* 0x04 */ s32 lastidx;
    /* 0x08 */ s32 num;
    /* 0x0C */ s32 frame;
    /* 0x10 */ s32 vol;
    /* 0x14 */ s32 pan;
    /* 0x18 */ s32 pri;
    /* 0x1C */ s32 endframe;
} CH_INFO;

typedef struct TempTrack { /* first 0x18 bytes of Xbox temptrackdata */
    /* 0x00 */ s32 idx;
    /* 0x04 */ s32 pri;      /* 0 = slot free */
    /* 0x08 */ s32 vol;
    /* 0x0C */ s32 pos;      /* f32* */
    /* 0x10 */ s32 pan;
    /* 0x14 */ s32 tid;
} TempTrack;

typedef struct temptrackdata { /* Xbox temptrackdata */
    TempTrack req;
    DcsResp dcsresp;
} temptrackdata;

typedef struct audiotrackdata { /* Xbox audiotrackdata */
    /* 0x00 */ s32 idx;
    /* 0x04 */ s32 pri;
    /* 0x08 */ f32 endtime;
    /* 0x0C */ s32 pos;      /* f32* */
    /* 0x10 */ s32 tid;
} audiotrackdata;

/* Streamed bank-part load request / slot (Xbox dcsloaddata). */
typedef struct DcsLoadReq {
    /* 0x00 */ s32 pidx;     /* part index, -1 = slot free */
    /* 0x04 */ s32 bidx;     /* bank index */
    /* 0x08 */ s32 attempt;
} DcsLoadReq;

typedef struct dcsloaddata {
    DcsLoadReq req;
    DcsResp dcsresp;
} dcsloaddata;

extern s32 sAudioVolSfx;
extern s32 sAudioVolMusic;
extern s32 lbl_8034430C;
extern s32 sAudioInitFlag;
extern SndMode * gAudioBankTbl;
extern s32 sAudioMute;
extern s32 sAudioQueBusy;
extern s32 sMusicLastStreamPart;
extern s32 sMusicStreamPart;
extern s32 sMusicRepeat;
extern s32 audQuePos;
extern s32 sAudioQueCount[2];
extern f32 sAudioQueFade[2];
extern u16 sAudioVoiceSeq;
extern s32 sAudioResetClear;
extern s32 sAudioReady;
extern s32 sAudioResetErrs;
extern s32 sAudioLoadFails;
extern s32 sAudioResetCount;
extern s32 sAudioErrFlags;
extern s32 sAudioTimeoutErrs;
extern s32 sAudioTimeoutAcc;
extern s32 sAudioMuteFrames;
extern SndHeader * sAudioBankTable;
extern s32 sAudioOverride;
extern s32 WDOG;
extern s32 sAudioDisabled;
extern s32 sAudioSuspend;
extern audiotrackdata sUpd[12];
extern temptrackdata sFxVoice[32];
extern dcsloaddata sStrm[4];
extern char sStreamNameBuf[0x80];
extern AudioQueEntry sQue[2][16];
extern CH_INFO sChan[12];
extern DcsResp sStrmMsg;

s32 AudioAng(f32 *pos);
s32 sndFxQueUpdate(void);
void sndFxVoiceUpdateCb(DcsResp *msg);
void sndFxInitVoices(void);
void AudioStreamStop(void);
void AudioLoadComplete(DcsResp *msg);
void AudioUnloadPart(const char *name);
void AudioStreamEndCbLoop(void);
void AudioStreamEndCbOnce(void);
s32 AudioSetMode(const char *name);
/* AudioSetListenerPos(mbnode *, s32, f32 *) is left out: atree.c stores a
 * result the definition does not return, and keeps its own declaration. */
s32 AudioIsActive(void);
void AudioTrackRegister(s32 chan, s32 num, s32 vol, s32 pan, s32 pri);
s32 AudioFindSound(char *name, s32 len, s32 warn);
f32 AudioGetSoundVol(s32 id);
void AudioEmptyCb2(void);
void AudioEmptyCb1(void);
s32 AudioSetVolMusic(s32 vol);
s32 AudioSetVolSfx(s32 vol);
s32 AudioSetEnabled(s32 enable);
void audio_init(void);
void AudioSysSync(s32 time);
void AudioReset(s32 force);
s32 AudioSysUpdate(s32 time);
void AudioClearTracks(void);
s32 AudioStreamPlay(u16 vol, s32 loop, s32 track);
void AudioDeferSlot(s32 slot, f32 volume);
s32 AudioLoadPart(s32 part, s32 bank, s32 mode, s32 attempt);
s32 AudioBankQueueName(const char *part, const char *bank, s32 mode);
s32 AudioBankLoadName(char *part, char *bank, s32 mode);
void AudioLoadRom(void);
s32 AudioKillMask(u32 mask);
void AudioKillByBank(s32 bank);
s32 AudioKillBySound(s32 sound);
s32 AudioKillByEvent(s32 event);
s32 AudioMaskByInstance(s32 instance);
s32 AudioMaskByEvent(s32 event);
s32 AudioSoundPlaying(s32 sound);
s32 AudioSoundExists(s32 sound);
s32 AudioMaskBySound(s32 sound);
s32 AudioSetTrackVolSfx(u32 mask, s32 volume);
s32 AudioSetTrackVolMusic(u32 mask, s32 volume);
/* AudioSetTrackPan(u32, u16) is left out: sound/sounds.c passes the pan
 * as s32 (no zero-extension at its calls) and keeps its own declaration. */
u16 sndFxStartVoice(s32 track, s32 id, s32 vol, f32 *pos, s32 pan, s32 pri);
u16 sndFxPlayEx(s32 id, s32 pan, s32 vol, s32 pri);
u16 sndFxPlayHandle(s32 id, s32 vol, s32 pri);
/* sndFxPlay3D and sndFxPlay3DAtten return u16 but are left out: their only
 * caller, sound/sounds.c, was compiled against s32 returns (no
 * zero-extension at the calls) and keeps its own declarations. */
u16 sndFxPlay3DTracked(s32 id, f32 *pos, s32 vol, s32 pri);
void sndFxResetVoices(void);
s32 sndFxUpdate(s32 ticks);
void sndFxQueEmpty(void);
f32 sndFxQueAddEx(s32 queue, s32 id, s32 vol, s32 pan, s32 pri, f32 duration, f32 maxDelay);
void sndFxQueAdd(s32 id, s32 vol, s32 pan, s32 pri, f32 duration, f32 maxDelay);

#ifdef __cplusplus
}
#endif

#endif
