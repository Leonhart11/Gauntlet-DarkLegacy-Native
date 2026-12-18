#ifndef CODE_GAME_AUDIO_H
#define CODE_GAME_AUDIO_H

#include "types.h"
#include "code/game/dcs_ps2.h"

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
                          * AudioLoadBank opens "<+0x00>.vbk" */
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

/* One deferred-request slot (audioQue[mode][slot]). */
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

extern s32 volSFX;
extern s32 volMusic;
extern s32 lbl_8034430C;
extern s32 mono_flag;
extern SndMode * CurMode;
extern s32 AudioLoading;
extern s32 audQueMod;
extern s32 oldstreampart;
extern s32 streampart;
extern s32 streamloopcnt;
extern s32 audQueLine;
extern s32 audQuePos[2];
extern f32 audQueEndtime[2];
extern u16 sAudioVoiceSeq;
extern s32 sAudioResetClear;
extern s32 AudioBusy;
extern s32 AudioTimeout;
extern s32 AudioLoadError;
extern s32 AudioResets;
extern s32 AudioErr;
extern s32 AudioPlayError;
extern s32 AudioPlayTimeout;
extern s32 AudioLoadTimeout;
extern SndHeader * AudioData;
extern s32 attract_audio_flag;
extern s32 WDOG;
extern s32 NO_STREAM;
extern s32 NO_AUDIO;
extern audiotrackdata audioTrackData[12];
extern temptrackdata tempTrackData[32];
extern dcsloaddata DcsLoadData[4];
extern char streambuf[0x80];
extern AudioQueEntry audioQue[2][16];
extern CH_INFO ch_info[12];
extern DcsResp streamresp;

s32 AudioAng(f32 *pos);
s32 AudioQueUpdate(void);
void AudioTrackSet(DcsResp *dcsresp);
void AudioTrackInit(void);
void AudioStreamStop(void);
void AudioLoadComplete(DcsResp *dcsresp);
void AudioUnloadPart(const char *pname);
void PlayStreamDone(void);
void PlayStreamComplete(void);
s32 AudioSetMode(const char *s);
/* AudioSetListenerPos(mbnode *, s32, f32 *) is left out: atree.c stores a
 * result the definition does not return, and keeps its own declaration. */
s32 AudioEnabled(void);
void update_chinfo(s32 channel, s32 idx, s32 vol, s32 pan, s32 pri);
s32 AudioFindSound(char *name, s32 len, s32 warn);
f32 AudioSoundLength(s32 snd);
void AudioGameVolume(void);
void AudioAttractVolume(void);
s32 AudioSetVolMusic(s32 music_vol);
s32 AudioSetVolSfx(s32 sfx_vol);
s32 AudioSetStereo(s32 stereo);
void audio_init(void);
void AudioPoll(s32 dtime);
void AudioReset(s32 force);
s32 AudioStillLoading(s32 dtime);
void AudioUnloadAll(void);
s32 AudioStreamPlay(u16 volume, s32 loop, s32 mode);
void AudioStreamSetVolume(s32 slot, f32 vol);
s32 AudioLoadBank(s32 pidx, s32 bidx, s32 play, s32 attempt);
s32 AudioLoadBankDesc(const char *pname, const char *bname, s32 play);
s32 AudioReplaceBank(char *pname, char *bname, s32 play);
void LoadAudioData(void);
s32 AudioTrackKill(u32 trackmask);
void AudioClearTracks(s32 bidx);
s32 AudioSoundKill(s32 idx);
s32 AudioPriKill(s32 pri);
s32 AudioFindTID(s32 tid);
s32 AudioPriExists(s32 pri);
s32 AudioSoundPlaying(s32 idx);
s32 AudioSoundExists(s32 idx);
s32 AudioFindSoundTracks(s32 idx);
s32 AudioTrackVol(u32 trackmask, s32 vol);
s32 AudioTrackMusicVol(u32 trackmask, s32 vol);
/* AudioTrackPan(u32, u16) is left out: code/game/sounds.c passes the pan
 * as s32 (no zero-extension at its calls) and keeps its own declaration. */
u16 AudioTrack4(s32 track, s32 idx, s32 vol, f32 *pos, s32 pan, s32 pri);
u16 AudioSFX2(s32 idx, s32 pan, s32 svol, s32 pri);
u16 AudioFX(s32 idx, s32 svol, s32 pri);
/* AudioSFX and AudioSFX3 return u16 but are left out: their only
 * caller, code/game/sounds.c, was compiled against s32 returns (no
 * zero-extension at the calls) and keeps its own declarations. */
u16 AudioLOOP(s32 idx, f32 *pos, s32 svol, s32 pri);
void audio_stop_all(void);
s32 AudioStillPlaying(s32 dtime);
void AudioQueEmpty(void);
f32 AudioAnyQueAdd4(s32 que, s32 idx, s32 vol, s32 pan, s32 pri, f32 len, f32 maxdt);
void AudioQueAdd4(s32 idx, s32 vol, s32 pan, s32 pri, f32 len, f32 maxdt);

#ifdef __cplusplus
}
#endif

#endif
