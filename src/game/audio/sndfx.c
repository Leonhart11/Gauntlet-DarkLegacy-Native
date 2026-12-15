/* game/audio/sndfx.c: audio engine, sound-effect/voice front end and bank/stream loader
 * (0x8001516c-0x800183fc, one translation unit; the Xbox PDB calls the module AUDIO.OBJ).
 *
 * Built with deferred code generation (-inline deferred): functions are emitted in the
 * reverse of their order in this file (the Xbox build has them in this file's order), and
 * uninitialised globals are laid out in reverse definition order. */
#include "common.h"
#include "game/camera.h"


/* Sound bank file: header with three tables (modes, entries, per-sound info). */
typedef struct SndPart {
    /* 0x000 */ char name[0x10];
    /* 0x010 */ u32 size;
    /* 0x014 */ u32 maxsounds;
    /* 0x018 */ s32 count;
    /* 0x01C */ s32 ids[64];
    /* 0x11C */ s32 cur;
    /* 0x120 */ s32 handle;
} SndPart;

typedef struct SndMode {
    /* 0x00 */ char name[0x10];
    /* 0x10 */ s32 count;
    /* 0x14 */ SndPart parts[32];
} SndMode;

typedef struct SndBank { /* Xbox s_audbank */
    /* 0x00 */ char name[0x10];
    /* 0x10 */ char file[0x10];
    /* 0x20 */ u32 size;
    /* 0x24 */ s16 numsounds;
    /* 0x26 */ s16 index;     /* first sound in SndHeader.sounds */
    /* 0x28 */ s16 bankidx;   /* DCS bank, -1 = not loaded, -2 = load failed */
    /* 0x2A */ u16 handle;
} SndBank;

typedef struct SndSound { /* Xbox s_audsound */
    /* 0x00 */ char name[0x10];
    /* 0x10 */ u32 idx;
    /* 0x14 */ f32 len;       /* seconds */
    /* 0x18 */ f32 time;      /* frame it was last queued/played */
} SndSound;

typedef struct SndHeader {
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
    /* 0x10 */ f32 duration; /* frames until the next entry starts */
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

typedef struct DcsResp { /* Xbox DcsResp */
    /* 0x00 */ s32 handle;
    /* 0x04 */ volatile s32 status; /* written by the asynchronous side */
    /* 0x08 */ u32 response;
    /* 0x0C */ void (*complete)();
    /* 0x10 */ void *user;
    /* 0x14 */ s32 user2;
} DcsResp;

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

extern u64 gControllerButtons;
extern volatile u32 pbLoad;
extern s32 gGameMode;
extern s32 audio_suspend_seen;
extern volatile f32 gGameTime;

/* .sdata */
s32 sAudioVolSfx = 0x80;
s32 sAudioVolMusic = 100;

/* .sbss (uninitialized globals are laid out in reverse definition order) */
s32 lbl_8034430C;
s32 sAudioInitFlag;
SndMode *gAudioBankTbl;
s32 sAudioMute;
s32 sAudioQueBusy;
s32 sMusicLastStreamPart;
s32 sMusicStreamPart;
s32 sMusicRepeat;
s32 audQuePos;
s32 sAudioQueCount[2];
f32 sAudioQueFade[2];
u16 sAudioVoiceSeq;
s32 sAudioResetClear;
s32 sAudioReady;
s32 sAudioResetErrs;
s32 sAudioLoadFails;
s32 sAudioResetCount;
s32 sAudioErrFlags;
s32 sAudioTimeoutErrs;
s32 sAudioTimeoutAcc;
s32 sAudioMuteFrames;
SndHeader *sAudioBankTable;
s32 sAudioOverride;
s32 WDOG;
s32 sAudioDisabled;
s32 sAudioSuspend;

/* .bss 0x8023D200-0x8023DE18: audio-core state block (reverse definition order, so
 * sStrmMsg is first at 0x8023D200 and sUpd last at 0x8023DD28). sStreamNameBuf is also
 * written by the stream-name builders in other files. */
audiotrackdata sUpd[12];
temptrackdata sFxVoice[32];
dcsloaddata sStrm[4];
char sStreamNameBuf[0x80];
AudioQueEntry sQue[2][16];
CH_INFO sChan[12];
DcsResp sStrmMsg;

extern void bulletproof_printf(const char *, ...);
extern void ErrorPrintf(const char *, ...);
extern void FatalErrorf(const char *, ...);
extern void FatalError(const char *, s32);
extern s32 sndSysUpdate(f32);
extern f32 NormalVector(f32 *);
extern f64 DistanceToClosestPlayer(f32 *);
extern s32 AudioAng(f32 *pos);
extern s32 AudioKillMask(u32);
extern void AudioTrackRegister(s32, s32, s32, s32, s32);
extern s32 sndRegisterPair(s32 *arg0, s32 arg1, DcsResp *msg);
extern void sndRegisterList(u32 *, s32);
extern void sndCmdD(void);

f32 sndFxQueAddEx(s32, s32, s32, s32, s32, f32, f32);
s32 sndFxQueUpdate(void);
u16 sndFxStartVoice(s32, s32, s32, f32 *, s32, s32);
void sndFxVoiceUpdateCb(DcsResp *msg);
void sndFxInitVoices(void);

s32 AudioLoadPart(s32, s32, s32, s32);
void AudioStreamStop(void);
void AudioLoadComplete(DcsResp *msg);
void AudioUnloadPart(const char *name);
void AudioKillByBank(s32);
void AudioStreamEndCbLoop(void);
void AudioStreamEndCbOnce(void);
s32 AudioSetMode(const char *name);
void *AllocFile(char *dir, char *name);
s32 FileMap(const char *, char *, char *, s32, s32 *, s32 *);
int sprintf(char *buf, const char *fmt, ...);
int strncmp(const char *, const char *, s32);
void FreeHiMem(s32);
void sndTestAcquire(s32);
void sndDeferSlot(void);
void sndSysSetBit0(s32);
void sndSysSetBit1(s32);
s32 sndSysFrameCallback(void);
void serve_busy(s32);
s32 sndCmd4(char *path, s32 size, s32 data, DcsResp *msg, s32 mode);
s32 sndCmd7(s32, u16 *, u16 *);
s32 sndCmd8(const char *, s32, s32);
s32 sndCmdA(s32, s32, s32, void *);
s32 sndCmdB(void);
s32 sndCmdC(void);
s32 sndCmd6(void);
void sndCmd18(s16);
void sndCmd1();
void sndCmd3();
void MBNewWorldPsys(s32, void *, s32, s32, s32, f32 *);

/* Every function of this file, in file order. */
void AudioSetListenerPos(u8 *arg0, s32 arg1, f32 *arg2);
s32 AudioIsActive(void);
void AudioTrackRegister(s32 arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4);
static void DispChannelInfo(void);
s32 AudioFindSound(u8 *arg0, s32 arg1, s32 arg2);
f32 AudioGetSoundVol(s32 arg0);
void AudioEmptyCb2(void);
void AudioEmptyCb1(void);
s32 AudioSetVolMusic(s32 arg0);
s32 AudioSetVolSfx(s32 arg0);
s32 AudioSetEnabled(s32 arg0);
void audio_init(void);
void AudioSysSync(s32 arg0);
void AudioReset(s32 arg0);
s32 AudioSysUpdate(s32 arg0);
void AudioUnloadPart(const char *name);
void AudioClearTracks(void);
void AudioLoadComplete(DcsResp *msg);
void AudioStreamStop(void);
void AudioStreamEndCbOnce(void);
void AudioStreamEndCbLoop(void);
s32 AudioStreamPlay(u16 arg0, s32 arg1, s32 arg2);
void AudioDeferSlot(void);
s32 AudioLoadPart(s32 arg0, s32 arg1, s32 arg2, s32 arg3);
s32 AudioBankQueueName(const char *arg0, const char *arg1, s32 arg2);
s32 AudioBankLoadName(char *arg0, char *arg1, s32 arg2);
void AudioLoadRom(void);
s32 AudioSetMode(const char *name);
s32 AudioAng(f32 *pos);
s32 AudioKillMask(u32 arg0);
void AudioKillByBank(s32 arg0);
s32 AudioKillBySound(s32 arg0);
s32 AudioKillByEvent(s32 arg0);
s32 AudioMaskByInstance(s32 arg0);
s32 AudioMaskByEvent(s32 arg0);
s32 AudioSoundPlaying(s32 arg0);
s32 AudioSoundExists(s32 arg0);
s32 AudioMaskBySound(s32 arg0);
s32 AudioSetTrackVolSfx(u32 arg0, s32 arg1);
s32 AudioSetTrackVolMusic(u32 arg0, s32 arg1);
s32 AudioSetTrackPan(u32 arg0, u16 arg1);
void sndFxVoiceUpdateCb(DcsResp *msg);
u16 sndFxStartVoice(s32 arg0, s32 id, s32 vol, f32 *pos, s32 pan, s32 arg5);
void sndFxInitVoices(void);
u16 sndFxPlay3D(s32 arg0, f32 *pos, s32 arg2, s32 arg3);
u16 sndFxPlayEx(s32 arg0, s32 arg1, s32 arg2, s32 arg3);
u16 sndFxPlay3DAtten(s32 arg0, f32 *pos, s32 arg2, s32 arg3);
void sndFxPlayHandle(s32 arg0, s32 arg1, s32 arg2);
u16 sndFxPlay3DTracked(s32 arg0, f32 *pos, s32 arg2, s32 arg3);
void sndFxResetVoices(void);
s32 sndFxQueUpdate(void);
s32 sndFxUpdate(s32 arg0);
void sndFxQueEmpty(void);
f32 sndFxQueAddEx(s32 arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4, f32 farg0, f32 farg1);
void sndFxQueAdd(s32 arg0, s32 arg1, s32 arg2, s32 arg3, f32 arg4, f32 arg5);

/* inlined copy of AudioAng (sound pan from camera-relative position) */
static inline s32 calcPan(f32 *pos) {
    f32 v[3];
    f32 dist;
    f32 dot;
    s32 pan;

    if (sAudioInitFlag != 0 || pos == NULL) {
        return 0x7F;
    }
    v[0] = pos[0] - gCameras[0].attn[0];
    v[1] = pos[1] - gCameras[0].attn[1];
    v[2] = pos[2] - gCameras[0].attn[2];
    v[1] = 0.0f;
    dist = NormalVector(v);
    dot = v[0] * gCameras[0].mat[0][0] + v[1] * gCameras[0].mat[0][1] + v[2] * gCameras[0].mat[0][2];
    pan = 127.5 * dot * (1.0 < dist / 20.0f ? 1.0 : dist / 20.0f) + 127.5;
    if (gCameras[0].mat[0][2] * v[0] > gCameras[0].mat[0][0] * v[2]) {
        pan = -pan;
    }
    return pan < -0x100 ? -0x100 : (pan > 0xFF ? 0xFF : pan);
}

static inline f32 calcVolume(f32 *pos) {
    f32 v;
    f32 vol;
    f64 d;

    if (pos == NULL) {
        vol = 1.0f;
    } else {
        d = DistanceToClosestPlayer(pos);
        v = 1.4 - d / 50.0;
        vol = v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v);
    }
    return vol;
}

static inline s32 findFreeSlot(void) {
    s32 i;

    for (i = 0; i < 32; i++) {
        if (sFxVoice[i].req.pri == 0) {
            return i;
        }
    }
    return -1;
}

/* ---- audio.c part (0x800160F0-0x800183FC) ---- */

static inline u16 GetPanVolume(u16 v) {
    u16 ret = v;

    if (sAudioInitFlag != 0) {
        ret = 0x7F;
    }
    return ret;
}

static inline s32 ClampVolume(s32 v) {
    s32 ret;

    if (v < 0) {
        ret = 0;
    } else if (v > 0xFF) {
        ret = 0xFF;
    } else {
        ret = v;
    }
    return ret;
}

static inline u32 swap32(u32 value) {
    u32 result;
    u8 *src = (u8 *)&value;
    u8 *dst = (u8 *)&result;

    dst[0] = src[3];
    dst[1] = src[2];
    dst[2] = src[1];
    dst[3] = src[0];
    return result;
}

static inline f32 swapF32(f32 value) {
    u32 result = swap32(*(u32 *)&value);

    return *(f32 *)&result;
}

static inline u16 swap16(u16 value) {
    u8 *src = (u8 *)&value;

    return src[0] | (src[1] << 8);
}

static inline s32 AudioPoll(void) {
    s32 i;

    if (sAudioSuspend != 0) {
        return 0;
    }
    WDOG = 0;
    sndSysUpdate(1.0f);
    if (sAudioMute != 0) {
        sAudioMuteFrames++;
        for (i = 0; i < 10000; i++) {
        }
    } else {
        sAudioMuteFrames = 0;
    }
    return sAudioMute;
}

static inline s32 FindPart(const char *name) {
    s32 i;
    SndPart *e;
    for (i = 0; i < gAudioBankTbl->count; i++) {
        e = &gAudioBankTbl->parts[i];
        if (strncmp(e->name, name, 0x10) == 0) {
            break;
        }
    }
    if (i == gAudioBankTbl->count) {
        sAudioSuspend = 1;
        i = -1;
    }
    return i;
}

static inline int FindItem(SndPart *entry, const char *name) {
    int j;
    SndBank *item;
    for (j = 0; j < entry->count; j++) {
        item = &sAudioBankTable->entries[entry->ids[j]];
        if (strncmp(item->file, name, 0x10) == 0) {
            break;
        }
    }
    if (j == entry->count) {
        sAudioSuspend = 1;
        return -1;
    }
    return j;
}

static inline s32 findFreeStrmSlot(void) {
    s32 i;

    for (i = 0; i < 4; i++) {
        if (sStrm[i].req.pidx < 0) {
            return i;
        }
    }
    return -1;
}

static inline void ResetQueue(f32 *fade, s32 *count) {
    count[0] = 0;
    sAudioQueBusy = 1;
    count[1] = 0;
    fade[0] = 0.0f;
    fade[1] = 0.0f;
    audQuePos = 0;
}

static inline void ResetQueueRestore(void) {
    s32 old = sAudioQueBusy;
    sAudioQueCount[0] = 0;
    sAudioQueBusy = 1;
    sAudioQueCount[1] = 0;
    sAudioQueFade[0] = 0.0f;
    sAudioQueFade[1] = 0.0f;
    audQuePos = 0;
    if (old == 0) {
        sAudioQueBusy = 0;
    }
}

static inline SndBank *GetEntry(s32 idx) {
    return &sAudioBankTable->entries[idx];
}

static inline s32 TrackBase(s32 id) {
    return (id & 0xFFF) + sAudioBankTable->entries[id >> 16].index;
}

static inline f32 TrackLen(s32 n) {
    return sAudioBankTable->sounds[n].len;
}

static inline void TrackSetSearch(CH_INFO *p, s32 arg1, s32 arg2, s32 arg3, s32 arg4) {
    f32 f;
    p->index = TrackBase(arg1);
    p->lastidx = p->index;
    p->num = arg1;
    p->frame = pbLoad;
    p->vol = arg2;
    p->pan = arg3;
    p->pri = arg4;
    f = TrackLen(p->index);
    if (f > 0.0f) {
        p->endframe = 60.0f * f + p->frame;
    } else {
        p->endframe = -1;
    }
}

static inline void TrackSetIndex(s32 idx, s32 arg1, s32 arg2, s32 arg3, s32 arg4) {
    CH_INFO *p = &sChan[idx];
    f32 f;
    p->index = TrackBase(arg1);
    p->lastidx = p->index;
    p->num = arg1;
    p->frame = pbLoad;
    p->vol = arg2;
    p->pan = arg3;
    p->pri = arg4;
    f = TrackLen(p->index);
    if (f > 0.0f) {
        p->endframe = (f32)p->frame + 60.0f * f;
    } else {
        p->endframe = -1;
    }
}

void AudioSetListenerPos(u8 *arg0, s32 arg1, f32 *arg2) {
    f32 v[3];
    s32 i;

    for (i = 0; i < 3; i++) {
        v[i] = swapF32(arg2[i]);
    }
    MBNewWorldPsys(0, arg0, arg1, 1, 0, v);
    *(s32 *)(arg0 + 0x60) |= 1;
}

s32 AudioIsActive(void) {
    if (sAudioSuspend != 0) {
        return 0;
    }
    return 1;
}

void AudioTrackRegister(s32 arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4) {
    s32 i;
    if (arg0 >= 0) {
        TrackSetIndex(arg0, arg1, arg2, arg3, arg4);
        return;
    }
    for (i = 12; i < 12; i++) {
        CH_INFO *p = &sChan[i];
        if (p->index < 0) {
            TrackSetSearch(p, arg1, arg2, arg3, arg4);
            return;
        }
    }
}

/* Channel table dump (debug view); never called in this build, only its strings survive. */
static void DispChannelInfo(void) {
    s32 i;
    char buf[0x40];

    bulletproof_printf("C NAME               PRI VOL PAN FRAME  END   ");
    bulletproof_printf("- ------------------ --- --- --- ------ ------");
    for (i = 0; i < 12; i++) {
        if (sUpd[i].pri != 0) {
            sprintf(buf, "%d %-18s  %02X %3d %3d %6d %6d", i, sChan[i].num, sChan[i].pan, sChan[i].vol, sChan[i].pri, sChan[i].frame, sChan[i].endframe);
        } else {
            sprintf(buf, "%d                                             ", i);
        }
        bulletproof_printf(buf);
    }
}

s32 AudioFindSound(u8 *arg0, s32 arg1, s32 arg2) {
    s32 off, i, j;
    u8 *grp;
    SndSound *ent;
    if (*(s8 *)arg0 == 0) {
        return -1;
    }
    if (arg1 <= 0) {
        arg1 = 0xF;
    }
    i = 0;
    off = 0;
    for (; i < sAudioBankTable->numEntries; i++, off += 0x2c) {
        grp = (u8 *)sAudioBankTable->entries + off;
        for (j = 0; j < *(s16 *)(grp + 0x24); j++) {
            ent = (SndSound *)((u8 *)sAudioBankTable->sounds + (*(s16 *)(grp + 0x26) + j) * 0x1c);
            if (strncmp((char *)ent, (char *)arg0, arg1) == 0) {
                return ent->idx;
            }
        }
    }
    if (arg2 != 0 && (gControllerButtons & 0x10) == 0) {
        ErrorPrintf("UNABLE TO FIND SOUND: %s\n", arg0);
    }
    return -1;
}

f32 AudioGetSoundVol(s32 arg0) {
    SndBank *entry = GetEntry(arg0 >> 16);
    return sAudioBankTable->sounds[(arg0 & 0xFFF) + entry->index].len;
}

void AudioEmptyCb2(void) {
}

void AudioEmptyCb1(void) {
}

s32 AudioSetVolMusic(s32 arg0) {
    sAudioVolMusic = arg0;
    if (arg0 < 0) {
        ErrorPrintf("AUDIO music volume can't be less than 0  (%d)\n", arg0);
        sAudioVolMusic = 0;
    } else if (arg0 > 0xFF) {
        ErrorPrintf("AUDIO music volume can't be greater than %d  (%d)\n", 0xFF, arg0);
        sAudioVolMusic = 0xFF;
    }
    return 1;
}

s32 AudioSetVolSfx(s32 arg0) {
    sAudioVolSfx = arg0;
    if (arg0 < 0) {
        ErrorPrintf("AUDIO sfx volume can't be less than 0  (%d)\n", arg0);
        sAudioVolSfx = 0;
    } else if (arg0 > 0xFF) {
        ErrorPrintf("AUDIO sfx volume can't be greater than %d  (%d)\n", 0xFF, arg0);
        sAudioVolSfx = 0xFF;
    }
    return 1;
}

s32 AudioSetEnabled(s32 arg0) {
    if (sAudioSuspend != 0) {
        return 1;
    }
    sAudioInitFlag = !arg0;
    sndCmd3();
    return 1;
}

void audio_init(void) {
    s32 v;

    sAudioQueBusy = 1;
    if (gControllerButtons & 0x20) {
        sAudioSuspend = 1;
        sAudioDisabled = 1;
        audio_suspend_seen = 1;
    }
    if (sAudioSuspend == 0) {
        sndTestAcquire(0);
    }
    sAudioMute = 0;
    sndFxInitVoices();
    ResetQueueRestore();
    AudioSetMode("ALL");
    sAudioErrFlags = 0;
    sAudioLoadFails = 0;
    sAudioResetErrs = 0;
    sAudioReady = 0;
    sAudioResetClear = 0;
    if (sAudioSuspend == 0) {
        sndSysSetBit0(0);
        sndSysSetBit1(0);
        sStrmMsg.status = 0;
        v = sAudioInitFlag != 0 ? 0 : 1;
        sndCmd3(v);
    }
    sAudioQueBusy = 0;
}

void AudioSysSync(s32 arg0) {
    if (sAudioSuspend == 0) {
        sAudioReady = sndSysUpdate(arg0);
        if (sAudioReady == -2) {
            sAudioErrFlags |= 1;
            FatalErrorf("Audio Busy = -2");
        }
    }
}

void AudioReset(s32 arg0) {
    s32 i;
    s32 tries = 0;

    if (sAudioSuspend == 0 && (arg0 != 0 || sAudioErrFlags != 0 || sAudioResetErrs != 0 || sAudioLoadFails != 0)) {
        if (arg0 == 0) {
            sAudioResetCount++;
        }
        sAudioErrFlags = 0;
        sAudioResetErrs = 0;
        sAudioTimeoutAcc = 0;
        sAudioLoadFails = 0;
        sAudioTimeoutErrs = 0;
        sAudioQueBusy = 1;
        sndCmd1();
        AudioClearTracks();
        for (;;) {
            if (sndSysUpdate(0.0f) == 1) {
                break;
            }
            tries++;
            if (tries > 400000000.0) {
                ErrorPrintf("Audio Reset Error\n", sAudioResetErrs++);
                return;
            }
            for (i = 0; i < 10000; i++) {
            }
        }
        sAudioMute = 0;
        sndFxInitVoices();
        ResetQueue(sAudioQueFade, sAudioQueCount);
        sAudioResetClear = 0;
        sAudioQueBusy = 0;
        sndSysSetBit0(0);
        sndSysSetBit1(0);
        sStrmMsg.status = 0;
        sMusicRepeat = -1;
        for (i = 0; i < gAudioBankTbl->count; i++) {
            if (AudioLoadPart(i, gAudioBankTbl->parts[i].cur, 0, 0) == 0) {
                sAudioLoadFails++;
            }
        }
    }
}

s32 AudioSysUpdate(s32 arg0) {
    s32 i;

    if (sAudioSuspend != 0) {
        return 0;
    }
    WDOG = 0;
    sndSysUpdate(arg0);
    if (sAudioMute != 0) {
        sAudioMuteFrames += arg0;
        for (i = 0; i < 10000; i++) {
        }
    } else {
        sAudioMuteFrames = 0;
    }
    return sAudioMute;
}

void AudioUnloadPart(const char *name) {
    s32 i;
    SndBank *entry;
    SndPart *p;
    s32 j;
    s32 bank;

    if (sAudioSuspend == 0) {
        i = FindPart(name);
        p = &gAudioBankTbl->parts[i];
        if (p->cur >= 0) {
            bank = p->ids[p->cur];
            entry = &sAudioBankTable->entries[bank];
            if ((entry->handle != 0) && (entry->handle != 0xFFFF)) {
                for (j = gAudioBankTbl->count - 1; j >= 0; j--) {
                    if (j != i) {
                        p = &gAudioBankTbl->parts[j];
                        if (bank == p->ids[p->cur]) {
                            bulletproof_printf("AudioUnloadPart skipped bank, still in use\n");
                            break;
                        }
                    }
                }
                if (j < 0) {
                    AudioKillByBank(bank);
                    sndCmd18(entry->bankidx);
                    entry->bankidx = 0;
                    entry->handle = 0;
                }
                /* A comparison on the bank id whose result is unused. It emits no code, but
                 * the original keeps `bank` alive up to here (past the handle reset), which
                 * only a discarded comparison reproduces; its exact spelling is unknown
                 * (most likely a release-build assert). AudioLoadPart has the same thing. */
                (void)(bank == 0);
            }
            p = &gAudioBankTbl->parts[i];
            p->cur = -1;
            p->handle = -1;
        }
    }
}

void AudioClearTracks(void) {
    s32 i;

    if (sAudioSuspend == 0) {
        for (i = 0; i < gAudioBankTbl->count; i++) {
            *(s32 *)((u8 *)gAudioBankTbl + i * sizeof(SndPart) + 0x130) = -1;
            *(s32 *)((u8 *)gAudioBankTbl + i * sizeof(SndPart) + 0x134) = -1;
        }
        for (i = 0; i < sAudioBankTable->numEntries; i++) {
            *(s16 *)((u8 *)sAudioBankTable->entries + i * sizeof(SndBank) + 0x28) = 0;
            *(s16 *)((u8 *)sAudioBankTable->entries + i * sizeof(SndBank) + 0x2A) = 0;
        }
        sndCmd6();
    }
}

void AudioLoadComplete(DcsResp *msg) {
    DcsLoadReq *req = msg->user;
    SndPart *p;
    SndBank *entry;
    s32 snd;
    u16 size;
    u16 extra;
    s32 id;

    p = &gAudioBankTbl->parts[req->pidx];
    snd = req->bidx;
    id = p->ids[snd];
    entry = &sAudioBankTable->entries[id];
    if (msg->status) {
        ErrorPrintf("DCS Audio Bank load failed:%s (%d): %d", entry->file, req->attempt, msg->status);
        sAudioLoadFails++;
        entry->bankidx = -2;
        sAudioMuteFrames = 0;
        sAudioMute--;
        if (req->attempt < 5) {
            AudioLoadPart(req->pidx, req->bidx, 2, req->attempt + 1);
        } else {
            sAudioSuspend = 1;
            sAudioDisabled = 1;
            return;
        }
    } else {
        p->cur = snd;
        entry->bankidx = msg->response;
        sndCmd7(entry->bankidx, &size, &extra);
        entry->handle = size;
        p->handle = entry->handle;
        sAudioMuteFrames = 0;
        sAudioMute--;
    }
    req->pidx = -1;
}

void AudioStreamStop(void) {
    u32 start;
    s32 result;
    s32 i;

    start = pbLoad;
    if (sAudioSuspend != 0) {
        return;
    }
    if (sAudioDisabled != 0) {
        sndSysSetBit0(0);
        return;
    }
    result = sndCmdC();
    if (result == -2) {
        return;
    }
    if (result < 0) {
        sndSysSetBit0(0);
        if (result != -2) {
            ErrorPrintf("aud_stream_stop failed: %d", result);
        }
    }
    while (sndSysFrameCallback() != 0) {
        serve_busy(-1);
        if ((pbLoad - start) * 2 > 900) {
            ErrorPrintf("AudioStreamStop: Timeout");
            sndSysSetBit0(0);
        } else {
            for (i = 0; i < 10000; i++) {
            }
        }
        WDOG = 0;
    }
}

void AudioStreamEndCbOnce(void) {
    sMusicStreamPart++;
    sndSysSetBit0(0);
    sndSysSetBit1(0);
}

void AudioStreamEndCbLoop(void) {
    sndSysSetBit0(0);
    sndSysSetBit1(1);
}

s32 AudioStreamPlay(u16 arg0, s32 arg1, s32 arg2) {
    s32 ret = -1;
    char buf[0x100];
    s32 size;
    s32 data;
    s32 result;

    if (sAudioSuspend != 0) {
        return 0;
    }
    if (sAudioDisabled != 0) {
        return 0;
    }
    if (FileMap("streams", sStreamNameBuf, buf, 0x100, &size, &data) == 0) {
        ErrorPrintf("Audio Stream bad file: %s", sStreamNameBuf);
    } else {
        result = sndCmd8(buf, size, data);
        if (result == -4) {
            ErrorPrintf("Audio Stream no buffer memory: %s", sStreamNameBuf);
        } else if (result < 0) {
            ErrorPrintf("Audio Stream bad file: %s", sStreamNameBuf);
        } else {
            sndCmdB();
            sStrmMsg.complete = arg1 ? AudioStreamEndCbLoop : AudioStreamEndCbOnce;
            if (arg1 < 2) {
                arg1 = 0;
            }
            if (sndCmdA(arg0, arg1 ? 1 : 0, arg2, &sStrmMsg) >= -1) {
                sndSysSetBit0(1);
                ret = 1;
            } else {
                ErrorPrintf("Audio Stream Err: %s", sStreamNameBuf);
            }
        }
    }
    sndSysSetBit1(0);
    return ret;
}

void AudioDeferSlot(void) {
    if (sAudioSuspend == 0) {
        switch (sAudioDisabled) {
        case 0:
            sndDeferSlot();
            break;
        }
    }
}

s32 AudioLoadPart(s32 arg0, s32 arg1, s32 arg2, s32 arg3) {
    char name[0x40];
    char path[0x100];
    s32 size;
    s32 i;
    SndBank *entry;
    s32 data;
    s32 prev;
    s32 ret;
    SndPart *p;
    s32 tries;
    s32 serial;
    s32 r;
    s32 off;

    if (sAudioSuspend != 0) {
        return 0;
    }
    if (!sAudioDisabled) {
        AudioStreamStop();
    }
    i = findFreeStrmSlot();
    if (0 > i) {
        return 0;
    }
    ret = 1;
    if (0 > arg1) {
        arg1 = 0;
    }
    p = &gAudioBankTbl->parts[arg0];
    off = arg1 * 4;
    entry = &sAudioBankTable->entries[p->ids[arg1]];
    if (entry->handle != 0 && entry->handle != 0xFFFF) {
        p->cur = arg1;
        p->handle = entry->handle;
        return 1;
    }
    entry->bankidx = -1;
    entry->handle = 0;
    prev = sAudioQueBusy;
    sAudioQueBusy = 1;
    sprintf(name, "%s.vbk", entry);
    if (FileMap("audio", name, path, 0x100, &size, &data) == 0) {
        ErrorPrintf("Audio Bank bad file: %s", name);
    } else {
        sStrm[i].req.attempt = arg3;
        sStrm[i].req.pidx = arg0;
        sStrm[i].req.bidx = arg1;
        tries = 0;
        sStrm[i].dcsresp.complete = AudioLoadComplete;
        sStrm[i].dcsresp.user = &sStrm[i].req;
        serial = ++sAudioMute;
        for (;;) {
            r = sndCmd4(path, size, data, &sStrm[i].dcsresp, arg2);
            if (0 <= r) {
                break;
            }
            if (r < 0) {
                ErrorPrintf("aud_load_bank failed: %d", r);
            }
            if (++tries > 10000) {
                FatalError("aud_load_bank failed", 0x8000);
            }
        }
        /* Discarded comparison, as in AudioUnloadPart: no code, but the original keeps
         * the id-table offset alive across the retry loop. */
        (void)(off == 0);
        if (2 > arg2) {
            while (serial == AudioPoll()) {
                WDOG = 0;
                FreeHiMem(1);
            }
            if (entry->bankidx < 0) {
                ret = 0;
            }
        }
    }
    sAudioQueBusy = prev;
    return ret;
}

s32 AudioBankQueueName(const char *arg0, const char *arg1, s32 arg2) {
    s32 i;
    s32 j;
    SndPart *e;
    if (sAudioSuspend != 0) {
        return 1;
    }
    i = FindPart(arg0);
    e = &gAudioBankTbl->parts[i];
    j = FindItem(e, arg1);
    return AudioLoadPart(i, j, arg2, 0);
}

s32 AudioBankLoadName(char *arg0, char *arg1, s32 arg2) {
    s32 target;
    s32 j;
    s32 i;
    SndPart *entry;
    SndBank *item;

    if (sAudioSuspend != 0) {
        return 1;
    }
    i = FindPart(arg0);
    entry = &gAudioBankTbl->parts[i];
    for (j = 0; j < entry->count; j++) {
        item = &sAudioBankTable->entries[entry->ids[j]];
        if (strncmp(item->file, arg1, 0x10) == 0) {
            break;
        }
    }
    if (j == entry->count) {
        sAudioSuspend = 1;
        j = -1;
    }
    target = j;
    if (entry->cur == target) {
        return 2;
    }
    while (AudioPoll()) {
        WDOG = 0;
        FreeHiMem(1);
    }
    if (entry->cur == j) {
        return 2;
    }
    AudioUnloadPart(arg0);
    return AudioLoadPart(i, target, arg2, 0);
}

void AudioLoadRom(void) {
    s32 i;
    s32 j;
    s32 k;
    SndMode *mode;
    SndPart *part;
    SndBank *b;
    SndSound *c;

    sAudioBankTable = AllocFile("audio", "audatps2.rom");

    sAudioBankTable->numModes = swap32(sAudioBankTable->numModes);
    sAudioBankTable->numEntries = swap32(sAudioBankTable->numEntries);
    sAudioBankTable->numSounds = swap32(sAudioBankTable->numSounds);
    sAudioBankTable->modes = (SndMode *)swap32((u32)sAudioBankTable->modes);
    sAudioBankTable->entries = (SndBank *)swap32((u32)sAudioBankTable->entries);
    sAudioBankTable->sounds = (SndSound *)swap32((u32)sAudioBankTable->sounds);

    sAudioBankTable->modes = (SndMode *)((u8 *)sAudioBankTable + (u32)sAudioBankTable->modes);
    sAudioBankTable->entries = (SndBank *)((u8 *)sAudioBankTable + (u32)sAudioBankTable->entries);
    sAudioBankTable->sounds = (SndSound *)((u8 *)sAudioBankTable + (u32)sAudioBankTable->sounds);

    for (i = 0; i < sAudioBankTable->numModes; i++) {
        mode = &sAudioBankTable->modes[i];
        mode->count = swap32(mode->count);
        for (j = 0; j < mode->count; j++) {
            part = &mode->parts[j];
            part->size = swap32(part->size);
            part->maxsounds = swap32(part->maxsounds);
            part->count = swap32(part->count);
            part->cur = swap32(part->cur);
            part->handle = swap32(part->handle);
            for (k = 0; k < 64; k++) {
                part->ids[k] = swap32(part->ids[k]);
            }
        }
    }

    for (i = 0; i < sAudioBankTable->numEntries; i++) {
        b = &sAudioBankTable->entries[i];
        b->size = swap32(b->size);
        b->numsounds = swap16(b->numsounds);
        b->index = swap16(b->index);
        b->bankidx = swap16(b->bankidx);
        b->handle = swap16(b->handle);
    }

    for (i = 0; i < sAudioBankTable->numSounds; i++) {
        c = &sAudioBankTable->sounds[i];
        c->idx = swap32(c->idx);
        c->len = swapF32(c->len);
        c->time = swapF32(c->time);
    }
}

s32 AudioSetMode(const char *name) {
    s32 result;
    s32 attempt;
    s32 i;

    gAudioBankTbl = 0;
    for (attempt = 0; attempt < 2; attempt++) {
        for (i = 0; i < sAudioBankTable->numModes; i++) {
            if (strncmp(sAudioBankTable->modes[i].name, name, 16) == 0) {
                gAudioBankTbl = &sAudioBankTable->modes[i];
                break;
            }
        }
        if (gAudioBankTbl == 0) {
            FatalErrorf("AUDIO: UNABLE TO FIND MODE %s", name);
        }
        result = 0;
        i = 0;
        while (i < gAudioBankTbl->count) {
            result = AudioLoadPart(i, 0, 0, 0);
            if (result != 0) {
                i++;
            }
            if (result == 0) {
                break;
            }
        }
        if (result != 0) {
            break;
        }
        ErrorPrintf("RESETTING AUDIO AND TRYING AGAIN");
        sndTestAcquire(0);
    }
    return result;
}

s32 AudioAng(f32 *pos) {
    f32 dist;
    f32 v[3];
    f32 dot;
    s32 pan;

    if (sAudioInitFlag != 0 || pos == NULL) {
        return 0x7F;
    }
    v[0] = pos[0] - gCameras[0].attn[0];
    v[1] = pos[1] - gCameras[0].attn[1];
    v[2] = pos[2] - gCameras[0].attn[2];
    v[1] = 0.0f;
    dist = NormalVector(v);
    dot = v[0] * gCameras[0].mat[0][0] + v[1] * gCameras[0].mat[0][1] + v[2] * gCameras[0].mat[0][2];
    pan = 127.5 * dot * (1.0 < dist / 20.0f ? 1.0 : dist / 20.0f) + 127.5;
    if (gCameras[0].mat[0][2] * v[0] > gCameras[0].mat[0][0] * v[2]) {
        pan = -pan;
    }
    return pan < -0x100 ? -0x100 : (pan > 0xFF ? 0xFF : pan);
}

s32 AudioKillMask(u32 arg0) {
    s32 prev = sAudioQueBusy;
    u32 cmd[2];
    s32 i;

    if (sAudioMute == 0) {
        if (!(arg0 & 0x1FFF)) {
            return 0;
        }
        cmd[0] = 0x55AE;
        cmd[1] = arg0 << 16;
        sAudioQueBusy = 1;
        if (sAudioSuspend == 0) {
            sndRegisterList(cmd, 2);
        }
        for (i = 0; i < 12; i++) {
            if (arg0 & (1 << i)) {
                sUpd[i].pri = 0;
            }
        }
        if (prev == 0) {
            sAudioQueBusy = 0;
        }
    }
    return 0;
}

void AudioKillByBank(s32 arg0) {
    s32 i;
    s32 mask = 0;

    for (i = 0; i < 12; i++) {
        if (arg0 == sUpd[i].idx >> 16) {
            mask |= 1 << i;
        }
    }
    if (mask != 0) {
        AudioKillMask(mask);
    }
    for (i = 0; i < 32; i++) {
        if (arg0 == sFxVoice[i].req.idx >> 16) {
            sFxVoice[i].req.tid = 0;
        }
    }
}

s32 AudioKillBySound(s32 arg0) {
    s32 i;
    s32 mask = 0;

    for (i = 0; i < 12; i++) {
        if (arg0 == sUpd[i].idx && sUpd[i].pri != 0) {
            mask |= 1 << i;
        }
    }
    if (mask != 0) {
        AudioKillMask(mask);
    }
    for (i = 0; i < 32; i++) {
        if (arg0 == sFxVoice[i].req.idx && sFxVoice[i].req.pri != 0) {
            sFxVoice[i].req.tid = 0;
        }
    }
    return mask;
}

s32 AudioKillByEvent(s32 arg0) {
    s32 i;
    s32 mask = 0;

    for (i = 0; i < 12; i++) {
        if (arg0 == sUpd[i].pri) {
            mask |= 1 << i;
        }
    }
    if (mask != 0) {
        AudioKillMask(mask);
    }
    for (i = 0; i < 32; i++) {
        if (arg0 == sFxVoice[i].req.pri) {
            sFxVoice[i].req.tid = 0;
        }
    }
    return mask;
}

s32 AudioMaskBySound(s32 arg0) {
    s32 i;
    s32 mask = 0;

    for (i = 0; i < 12; i++) {
        if (arg0 == sUpd[i].idx && sUpd[i].pri != 0) {
            mask |= 1 << i;
        }
    }
    return mask;
}

s32 AudioSoundExists(s32 arg0) {
    s32 i;

    for (i = 0; i < 12; i++) {
        if (arg0 == sUpd[i].idx && sUpd[i].pri != 0) {
            return sUpd[i].tid;
        }
    }
    for (i = 0; i < 32; i++) {
        if (arg0 == sFxVoice[i].req.idx && sFxVoice[i].req.pri != 0) {
            return sFxVoice[i].req.tid;
        }
    }
    return 0;
}

s32 AudioSoundPlaying(s32 arg0) {
    s32 i;

    for (i = 0; i < 12; i++) {
        if (arg0 == sUpd[i].idx && (f32)pbLoad < sUpd[i].endtime) {
            return 1;
        }
    }
    return 0;
}

s32 AudioMaskByEvent(s32 arg0) {
    s32 i;
    s32 mask = 0;

    for (i = 0; i < 12; i++) {
        if (arg0 == sUpd[i].pri) {
            mask |= 1 << i;
        }
    }
    return mask;
}

s32 AudioMaskByInstance(s32 arg0) {
    s32 i;
    s32 mask = 0;

    for (i = 0; i < 12; i++) {
        if (arg0 == sUpd[i].tid && sUpd[i].pri != 0) {
            mask |= 1 << i;
        }
    }
    return mask;
}

s32 AudioSetTrackVolSfx(u32 arg0, s32 arg1) {
    u32 cmd[2];
    s32 prev = sAudioQueBusy;
    s32 vol;

    arg1 = (arg1 * sAudioVolSfx) >> 8;
    vol = ClampVolume(arg1);

    if (sAudioMute == 0) {
        if (!(arg0 & 0x1FFF)) {
            return 0;
        }
        cmd[0] = 0x55AB;
        cmd[1] = (arg0 << 16) | (vol & 0xFF);
        sAudioQueBusy = 1;
        if (sAudioSuspend == 0) {
            sndRegisterList(cmd, 2);
        }
        if (prev == 0) {
            sAudioQueBusy = 0;
        }
    }
    return 0;
}

s32 AudioSetTrackVolMusic(u32 arg0, s32 arg1) {
    u32 cmd[2];
    s32 prev = sAudioQueBusy;
    s32 vol;

    arg1 = (arg1 * sAudioVolMusic) >> 8;
    vol = ClampVolume(arg1);

    if (sAudioMute == 0) {
        if (!(arg0 & 0x1FFF)) {
            return 0;
        }
        cmd[0] = 0x55AB;
        cmd[1] = (arg0 << 16) | (vol & 0xFF);
        sAudioQueBusy = 1;
        if (sAudioSuspend == 0) {
            sndRegisterList(cmd, 2);
        }
        if (prev == 0) {
            sAudioQueBusy = 0;
        }
    }
    return 0;
}

s32 AudioSetTrackPan(u32 arg0, u16 arg1) {
    s32 prev = sAudioQueBusy;
    u16 vol = GetPanVolume(arg1);
    u32 cmd[2];

    if (sAudioMute == 0) {
        if (!(arg0 & 0x1FFF)) {
            return 0;
        }
        cmd[0] = 0x55AC;
        cmd[1] = (arg0 << 16) | vol;
        sAudioQueBusy = 1;
        if (sAudioSuspend == 0) {
            sndRegisterList(cmd, 2);
        }
        if (prev == 0) {
            sAudioQueBusy = 0;
        }
    }
    return 0;
}

void sndFxVoiceUpdateCb(DcsResp *msg) {
    TempTrack *req;
    u16 mask;
    s32 i;
    s32 id;
    s32 idx;
    s32 played;

    req = msg->user;
    id = req->idx;
    mask = msg->response >> 16;
    idx = (id & 0xFFF) + sAudioBankTable->entries[id >> 16].index;
    sAudioBankTable->sounds[idx].time = (f32)pbLoad;
    played = 0;
    for (i = 0; i < 12; i++) {
        if (mask & (1 << i)) {
            sUpd[i].idx = id;
            sUpd[i].pri = req->pri;
            sUpd[i].endtime = 60.0f * sAudioBankTable->sounds[idx].len + (f32)pbLoad;
            sUpd[i].pos = req->pos;
            sUpd[i].pri = req->pri;
            sUpd[i].tid = req->tid;
            AudioTrackRegister(i, id, req->vol, req->pan, req->pri);
            played = 1;
            if (req->tid == 0 || req->pri == 0) {
                AudioKillMask(1 << i);
            }
        }
    }
    if (played == 0) {
        AudioTrackRegister(-1, id, req->vol, req->pan, req->pri);
    }
    req->pri = 0;
    req->tid = 0;
}

u16 sndFxStartVoice(s32 arg0, s32 id, s32 vol, f32 *pos, s32 pan, s32 arg5) {
    s32 handle;
    s32 prev;
    s32 i;
    s32 params[3];
    s32 off;
    s32 prio;
    s32 bank;

    handle = 0;
    prev = sAudioQueBusy;
    if (sAudioMute == 0 && sAudioReady >= 0) {
        off = sAudioBankTable->entries[id >> 16].handle;
        if (off == 0 || off == 0xFFFF) {
            if (off == 0) {
                bank = id >> 16;
                ErrorPrintf("AUDIO: BANK %s NOT LOADED. SOUND:%s\n", sAudioBankTable->entries[bank].file,
                            &sAudioBankTable->sounds[(id & 0xFFF) + sAudioBankTable->entries[bank].index]);
                sAudioBankTable->entries[bank].handle = 0xFFFF;
            }
            return 0;
        }
        off = (id & 0xFFF) + off;
        if (arg0 >= 0) {
            prio = arg0 & 0x1FFF;
            prio |= 0x8000;
        } else {
            prio = arg5;
        }
        sAudioQueBusy = 1;
        vol = (vol * sAudioVolSfx) >> 8;
        if (sAudioInitFlag != 0) {
            pan = 0x7F;
        }
        params[0] = off;
        params[1] = (vol << 16) | (pan & 0xFFFF);
        params[2] = prio;
        i = findFreeSlot();
        if (i >= 0 && sAudioSuspend == 0) {
            if (pos != NULL) {
                pan = AudioAng(pos);
            }
            if (++sAudioVoiceSeq > 0x3FFF) {
                sAudioVoiceSeq = 1;
            }
            sFxVoice[i].dcsresp.complete = sndFxVoiceUpdateCb;
            sFxVoice[i].dcsresp.user = &sFxVoice[i].req;
            sFxVoice[i].req.idx = id;
            sFxVoice[i].req.vol = vol;
            sFxVoice[i].req.pos = (s32)pos;
            sFxVoice[i].req.pan = pan;
            sFxVoice[i].req.pri = arg5;
            sFxVoice[i].req.tid = sAudioVoiceSeq;
            handle = sFxVoice[i].req.tid;
            if (sndRegisterPair(params, 3, &sFxVoice[i].dcsresp) <= 0) {
                sAudioErrFlags |= 2;
                sFxVoice[i].req.pri = 0;
                sFxVoice[i].req.tid = 0;
            }
        }
        if (prev == 0) {
            sAudioQueBusy = 0;
        }
    } else if (arg0 < 0 && pos == NULL) {
        sndFxQueAddEx(0, id, vol, pan, arg5, -1.0f, 2.0f);
    }
    return handle;
}

void sndFxInitVoices(void) {
    CH_INFO *p;
    s32 i;
    for (i = 0; i < 12; i++) {
        sUpd[i].pri = 0;
    }
    for (i = 0; i < 32; i++) {
        sFxVoice[i].req.pri = 0;
    }
    for (i = 0; i < 4; i++) {
        sStrm[i].req.pidx = -1;
    }
    p = sChan;
    for (i = 0; i < 12; i++) {
        p->index = -1;
        p->lastidx = -1;
        p->num = 0;
        p->frame = 0;
        p->vol = 0;
        p->pan = 0x7F;
        p->pri = 0;
        p->endframe = -1;
        p++;
    }
}

u16 sndFxPlay3D(s32 arg0, f32 *pos, s32 arg2, s32 arg3) {
    s32 pan;

    if ((gGameMode & 0x8000) && sAudioOverride == 0) {
        return 0;
    }
    if (arg0 < 0) {
        return 0;
    }
    pan = calcPan(pos);
    return sndFxStartVoice(-1, arg0, arg2, pos, pan, arg3);
}

u16 sndFxPlayEx(s32 arg0, s32 arg1, s32 arg2, s32 arg3) {
    if ((gGameMode & 0x8000) && sAudioOverride == 0) {
        return 0;
    }
    if (arg0 < 0) {
        return 0;
    }
    return sndFxStartVoice(-1, arg0, arg2, 0, arg1, arg3);
}

u16 sndFxPlay3DAtten(s32 arg0, f32 *pos, s32 arg2, s32 arg3) {
    f32 vol;
    s32 pan;
    s32 v;

    if ((gGameMode & 0x8000) && sAudioOverride == 0) {
        return 0;
    }
    if (arg0 < 0) {
        return 0;
    }
    vol = calcVolume(pos);
    if (vol <= 0.0) {
        return 0;
    }
    pan = calcPan(pos);
    v = arg2 * vol;
    return sndFxStartVoice(-1, arg0, v, pos, pan, arg3);
}

void sndFxPlayHandle(s32 arg0, s32 arg1, s32 arg2) {
    sndFxStartVoice(-1, arg0, arg1, 0, 0x7F, arg2);
}

u16 sndFxPlay3DTracked(s32 arg0, f32 *pos, s32 arg2, s32 arg3) {
    if ((gGameMode & 0x8000) && sAudioOverride == 0) {
        return 0;
    }
    return sndFxStartVoice(-1, arg0, arg2, pos, calcPan(pos), arg3);
}

void sndFxResetVoices(void) {
    s32 temp_r5;

    sAudioQueBusy = 1;
    sndCmdD();
    temp_r5 = sAudioQueBusy;
    sAudioQueCount[0] = 0;
    sAudioQueBusy = 1;
    sAudioQueCount[1] = 0;
    sAudioQueFade[0] = 0.0f;
    sAudioQueFade[1] = 0.0f;
    audQuePos = 0;
    if (temp_r5 == 0) {
        sAudioQueBusy = 0;
    }
    AudioKillMask(0x1FFF);
    sndFxInitVoices();
    sAudioQueBusy = 0;
}

s32 sndFxQueUpdate(void) {
    int mode;
    int did = 0;
    u8 unused[8];

    if (sAudioSuspend != 0) {
        return 0;
    }
    if (sAudioMute == 0 && sAudioQueBusy == 0) {
        for (mode = 0; mode < 2; mode++) {
            int n = sAudioQueCount[mode];
            f32* fade;

            if (n <= 0) {
                continue;
            }
            did = 1;
            fade = &sAudioQueFade[mode];
            if (*fade == 0.0) {
                AudioQueEntry* slots = sQue[mode];
                if (slots[0].idx >= 0) {
                    sndFxStartVoice(-1, slots[0].idx, slots[0].vol, 0, slots[0].pan, slots[0].pri);
                }
                *fade = (f32)pbLoad + slots[0].duration;
            } else if ((f32)pbLoad >= *fade) {
                int j;
                for (j = 1; j < n; j++) {
                    sQue[mode][j - 1] = sQue[mode][j];
                }
                *fade = 0.0f;
                sAudioQueCount[mode] = sAudioQueCount[mode] - 1;
            }
        }
    }
    return did;
}

s32 sndFxUpdate(s32 arg0) {
    s32 i;
    s32 off;

    WDOG = off = 0;
    if (sAudioSuspend != 0) {
        return 0;
    }
    sndSysUpdate(1.0f);
    if (sndFxQueUpdate() != 0) {
        sAudioTimeoutAcc += arg0;
        if (sAudioTimeoutAcc > 50000000) {
            ErrorPrintf("Audio Play Timeout");
            sAudioTimeoutErrs++;
            return 0;
        }
        return 1;
    }
    for (i = 0; i < 12; i++) {
        u8 *p = (u8 *)sUpd + off;
        f32 f = *(f32 *)(p + 8);
        if (*(s32 *)p != 0 && f > 0.0f && gGameTime < f) {
            break;
        }
        off += 0x14;
    }
    sAudioTimeoutAcc = 0;
    return 0;
}

void sndFxQueEmpty(void) {
    s32 temp_r5;

    temp_r5 = sAudioQueBusy;
    sAudioQueBusy = 1;
    sAudioQueCount[0] = 0;
    sAudioQueCount[1] = 0;
    sAudioQueFade[0] = 0.0f;
    sAudioQueFade[1] = 0.0f;
    audQuePos = 0;
    if (temp_r5 == 0) {
        sAudioQueBusy = 0;
    }
}

f32 sndFxQueAddEx(s32 arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4, f32 farg0, f32 farg1) {
    AudioQueEntry *slots;
    SndHeader *b0;
    f32 sum;
    s32 idx;
    s32 i;
    s32 *count;
    s32 n;
    s32 old;

    old = sAudioQueBusy;
    if ((gGameMode & 0x8000) && sAudioOverride == 0) {
        return 0.0f;
    }
    count = &sAudioQueCount[arg0];
    if (*count >= 16) {
        return 0.0f;
    }
    n = *count;
    if (n > 0) {
        sum = sAudioQueFade[arg0];
        if (0.0 == sum) {
            sum = (f32)pbLoad + sQue[arg0][0].duration;
        }
        slots = sQue[arg0];
        for (i = 1; i < n; i++) {
            sum += slots[i].duration;
        }
        if (farg1 >= 0.0 && sum - (f32)pbLoad > 60.0f * farg1) {
            return 0.0f;
        }
    } else {
        sum = (f32)pbLoad;
    }
    if (arg1 >= 0) {
        b0 = sAudioBankTable;
        idx = (arg1 & 0xFFF) + b0->entries[arg1 >> 16].index;
        if (farg0 <= 0.0) {
            farg0 = 60.0f * b0->sounds[idx].len;
        }
        b0->sounds[idx].time = sum;
    }
    sAudioQueBusy = 1;
    sQue[arg0][n].idx = arg1;
    sQue[arg0][n].vol = arg2;
    sQue[arg0][n].pan = arg3;
    sQue[arg0][n].pri = arg4;
    sQue[arg0][n].duration = farg0;
    *count += 1;
    if (old == 0) {
        sAudioQueBusy = 0;
    }
    return farg0;
}

void sndFxQueAdd(s32 arg0, s32 arg1, s32 arg2, s32 arg3, f32 arg4, f32 arg5) {
    sndFxQueAddEx(0, arg0, arg1, arg2, arg3, arg4, arg5);
}
