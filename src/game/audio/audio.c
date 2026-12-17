/* game/audio/audio.c: audio engine, sound-effect/voice front end and bank/stream loader
 * (0x8001516C-0x800183FC).  The Audio* half shares many function names with Xbox
 * AUDIO.OBJ; the sndFx* half has no Xbox counterpart.
 *
 * Built with -inline deferred: functions are emitted in the reverse of their order in
 * this file, and uninitialised globals are laid out in reverse definition order. */
#include "common.h"
#include "game/audio/audio.h"
#include "game/world/camera.h"
#include "game/ps2/ml_error.h"
#include "game/ps2/ml_fmath.h"
#include "game/sys/ml_mem.h"
#include "game/sys/main.h"
#include "game/mb/mb_particle.h"
#include "game/audio/dcs_ps2.h"
#include "game/world/items.h"
#include "game/game/clock.h"
#include "game/game/controls.h"
#include "game/game/gamemain.h"
#include "game/crt/vsprintf.h"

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
/* audQueEndtime, audQuePos, audQueLine: Xbox AUDIO.OBJ data in that order, as
 * here by address. audQueEndtime[queue] is the time the queue runs out,
 * audQuePos[queue] its entry count (Xbox audQuePos is 8 bytes). audQueLine is
 * only ever zeroed; named by position. */
s32 audQueLine;
s32 audQuePos[2];
f32 audQueEndtime[2];
/* sndFxStartVoice's temptrackdata req.tid counter; Xbox has a `tid` static in
 * AudioTempTrackSet, which fills temptrackdata the same way. File scope here
 * (a function static would sit elsewhere in .sbss). */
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
 * streamresp is first at 0x8023D200 and sUpd last at 0x8023DD28). sStreamNameBuf is also
 * written by the stream-name builders in other files. Xbox AUDIO.OBJ names by size
 * and use: audioQue 0x280, ch_info 0x180 (CH_INFO[12]), streamresp 0x18 (the
 * stream's DcsResp, passed to aud_stream_play). */
audiotrackdata sUpd[12];
temptrackdata sFxVoice[32];
dcsloaddata sStrm[4];
char sStreamNameBuf[0x80];
AudioQueEntry audioQue[2][16];
CH_INFO ch_info[12];
DcsResp streamresp;

int strncmp(const char *, const char *, s32);

/* Definitions that audio.h leaves out (see the notes there). */
void AudioSetListenerPos(mbnode *node, s32 psys, f32 *pos);
static void DispChannelInfo(void);
s32 AudioSetTrackPan(u32 mask, u16 pan);
u16 sndFxPlay3D(s32 id, f32 *pos, s32 vol, s32 pri);
u16 sndFxPlay3DAtten(s32 id, f32 *pos, s32 volume, s32 pri);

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

/* ---- Audio* functions, 0x800160F0-0x800183FC ---- */
/* Xbox AUDIO.OBJ names: this range is that list in reverse (AudioStreamPlay,
 * PlayStreamDone, PlayStreamComplete, AudioStreamStop; ...; AudioSetStereo,
 * AudioSetVolSfx, AudioSetVolMusic, AudioAttractVolume, AudioGameVolume (both
 * empty, 1 byte on Xbox), AudioSoundLength, AudioFindSound, update_chinfo,
 * AudioEnabled), checked by body and callers. */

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
    aud_poll(1.0f);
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
    audQueLine = 0;
}

static inline void ResetQueueRestore(void) {
    s32 old = sAudioQueBusy;
    audQuePos[0] = 0;
    sAudioQueBusy = 1;
    audQuePos[1] = 0;
    audQueEndtime[0] = 0.0f;
    audQueEndtime[1] = 0.0f;
    audQueLine = 0;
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

static inline void TrackSetSearch(CH_INFO *p, s32 num, s32 vol, s32 pan, s32 pri) {
    f32 f;
    p->index = TrackBase(num);
    p->lastidx = p->index;
    p->num = num;
    p->frame = *(volatile u32*)&pbLoad;
    p->vol = vol;
    p->pan = pan;
    p->pri = pri;
    f = TrackLen(p->index);
    if (f > 0.0f) {
        p->endframe = 60.0f * f + p->frame;
    } else {
        p->endframe = -1;
    }
}

static inline void TrackSetIndex(s32 idx, s32 num, s32 vol, s32 pan, s32 pri) {
    CH_INFO *p = &ch_info[idx];
    f32 f;
    p->index = TrackBase(num);
    p->lastidx = p->index;
    p->num = num;
    p->frame = *(volatile u32*)&pbLoad;
    p->vol = vol;
    p->pan = pan;
    p->pri = pri;
    f = TrackLen(p->index);
    if (f > 0.0f) {
        p->endframe = (f32)p->frame + 60.0f * f;
    } else {
        p->endframe = -1;
    }
}

void AudioSetListenerPos(mbnode *node, s32 psys, f32 *pos) {
    f32 v[3];
    s32 i;

    for (i = 0; i < 3; i++) {
        v[i] = swapF32(pos[i]);
    }
    MBNewWorldPsys(0, node, (PsysDescrip *)psys, 1, 0, v);
    node->flags |= 1;
}

s32 AudioEnabled(void) {
    if (sAudioSuspend != 0) {
        return 0;
    }
    return 1;
}

void update_chinfo(s32 chan, s32 num, s32 vol, s32 pan, s32 pri) {
    s32 i;
    if (chan >= 0) {
        TrackSetIndex(chan, num, vol, pan, pri);
        return;
    }
    for (i = 12; i < 12; i++) {
        CH_INFO *p = &ch_info[i];
        if (p->index < 0) {
            TrackSetSearch(p, num, vol, pan, pri);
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
            sprintf(buf, "%d %-18s  %02X %3d %3d %6d %6d", i, ch_info[i].num, ch_info[i].pan, ch_info[i].vol, ch_info[i].pri, ch_info[i].frame, ch_info[i].endframe);
        } else {
            sprintf(buf, "%d                                             ", i);
        }
        bulletproof_printf(buf);
    }
}

s32 AudioFindSound(char *name, s32 len, s32 warn) {
    s32 off, i, j;
    SndBank *grp;
    SndSound *ent;
    if (*(s8 *)name == 0) {
        return -1;
    }
    if (len <= 0) {
        len = 0xF;
    }
    i = 0;
    off = 0;
    for (; i < sAudioBankTable->numEntries; i++, off += 0x2c) {
        grp = (SndBank *)((u8 *)sAudioBankTable->entries + off);
        for (j = 0; j < grp->numsounds; j++) {
            ent = (SndSound *)((u8 *)sAudioBankTable->sounds + (grp->index + j) * 0x1c);
            if (strncmp((char *)ent, name, len) == 0) {
                return ent->idx;
            }
        }
    }
    if (warn != 0 && (AuxLevels & 0x10) == 0) {
        ErrorPrintf("UNABLE TO FIND SOUND: %s\n", name);
    }
    return -1;
}

f32 AudioSoundLength(s32 id) {
    SndBank *entry = GetEntry(id >> 16);
    return sAudioBankTable->sounds[(id & 0xFFF) + entry->index].len;
}

void AudioGameVolume(void) {
}

void AudioAttractVolume(void) {
}

s32 AudioSetVolMusic(s32 vol) {
    sAudioVolMusic = vol;
    if (vol < 0) {
        ErrorPrintf("AUDIO music volume can't be less than 0  (%d)\n", vol);
        sAudioVolMusic = 0;
    } else if (vol > 0xFF) {
        ErrorPrintf("AUDIO music volume can't be greater than %d  (%d)\n", 0xFF, vol);
        sAudioVolMusic = 0xFF;
    }
    return 1;
}

s32 AudioSetVolSfx(s32 vol) {
    sAudioVolSfx = vol;
    if (vol < 0) {
        ErrorPrintf("AUDIO sfx volume can't be less than 0  (%d)\n", vol);
        sAudioVolSfx = 0;
    } else if (vol > 0xFF) {
        ErrorPrintf("AUDIO sfx volume can't be greater than %d  (%d)\n", 0xFF, vol);
        sAudioVolSfx = 0xFF;
    }
    return 1;
}

s32 AudioSetStereo(s32 enable) {
    if (sAudioSuspend != 0) {
        return 1;
    }
    sAudioInitFlag = !enable;
    aud_set_output_mode(enable);
    return 1;
}

void audio_init(void) {
    s32 v;

    sAudioQueBusy = 1;
    if (AuxLevels & 0x20) {
        sAudioSuspend = 1;
        sAudioDisabled = 1;
        audio_suspend_seen = 1;
    }
    if (sAudioSuspend == 0) {
        aud_init(0);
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
        set_stream_playing(0);
        set_stream_looping(0);
        streamresp.status = 0;
        v = sAudioInitFlag != 0 ? 0 : 1;
        aud_set_output_mode(v);
    }
    sAudioQueBusy = 0;
}

void AudioSysSync(s32 time) {
    if (sAudioSuspend == 0) {
        sAudioReady = aud_poll(time);
        if (sAudioReady == -2) {
            sAudioErrFlags |= 1;
            FatalErrorf("Audio Busy = -2");
        }
    }
}

void AudioReset(s32 force) {
    s32 i;
    s32 tries = 0;

    if (sAudioSuspend == 0 && (force != 0 || sAudioErrFlags != 0 || sAudioResetErrs != 0 || sAudioLoadFails != 0)) {
        if (force == 0) {
            sAudioResetCount++;
        }
        sAudioErrFlags = 0;
        sAudioResetErrs = 0;
        sAudioTimeoutAcc = 0;
        sAudioLoadFails = 0;
        sAudioTimeoutErrs = 0;
        sAudioQueBusy = 1;
        aud_reset();
        AudioClearTracks();
        for (;;) {
            if (aud_poll(0.0f) == 1) {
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
        ResetQueue(audQueEndtime, audQuePos);
        sAudioResetClear = 0;
        sAudioQueBusy = 0;
        set_stream_playing(0);
        set_stream_looping(0);
        streamresp.status = 0;
        sMusicRepeat = -1;
        for (i = 0; i < gAudioBankTbl->count; i++) {
            if (AudioLoadPart(i, gAudioBankTbl->parts[i].cur, 0, 0) == 0) {
                sAudioLoadFails++;
            }
        }
    }
}

s32 AudioSysUpdate(s32 time) {
    s32 i;

    if (sAudioSuspend != 0) {
        return 0;
    }
    WDOG = 0;
    aud_poll(time);
    if (sAudioMute != 0) {
        sAudioMuteFrames += time;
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
                    aud_remove_bank(entry->bankidx);
                    entry->bankidx = 0;
                    entry->handle = 0;
                }
                /* A comparison whose result is unused. It emits no instruction, but keeps
                 * `bank` alive past the handle reset; without it, or as `bank;`,
                 * `if (bank) {}` or `if (bank == 0) {}`, main.dol changes. What source
                 * statement produced it is unknown (AudioLoadPart has the same
                 * construct; the PDB keeps no trace of it). */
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
            gAudioBankTbl->parts[i].cur = -1;
            gAudioBankTbl->parts[i].handle = -1;
        }
        for (i = 0; i < sAudioBankTable->numEntries; i++) {
            sAudioBankTable->entries[i].bankidx = 0;
            sAudioBankTable->entries[i].handle = 0;
        }
        aud_flush_banks();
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
        aud_bank_info(entry->bankidx, &size, &extra);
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

    start = *(volatile u32*)&pbLoad;
    if (sAudioSuspend != 0) {
        return;
    }
    if (sAudioDisabled != 0) {
        set_stream_playing(0);
        return;
    }
    result = aud_stream_stop();
    if (result == -2) {
        return;
    }
    if (result < 0) {
        set_stream_playing(0);
        if (result != -2) {
            ErrorPrintf("aud_stream_stop failed: %d", result);
        }
    }
    while (stream_playing() != 0) {
        serve_busy(-1);
        if ((*(volatile u32*)&pbLoad - start) * 2 > 900) {
            ErrorPrintf("AudioStreamStop: Timeout");
            set_stream_playing(0);
        } else {
            for (i = 0; i < 10000; i++) {
            }
        }
        WDOG = 0;
    }
}

void PlayStreamComplete(void) {
    sMusicStreamPart++;
    set_stream_playing(0);
    set_stream_looping(0);
}

void PlayStreamDone(void) {
    set_stream_playing(0);
    set_stream_looping(1);
}

s32 AudioStreamPlay(u16 vol, s32 loop, s32 track) {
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
    if (FileMap("streams", sStreamNameBuf, buf, 0x100, (u32 *)&size, &data) == 0) {
        ErrorPrintf("Audio Stream bad file: %s", sStreamNameBuf);
    } else {
        result = aud_stream_set_file(buf, size, data);
        if (result == -4) {
            ErrorPrintf("Audio Stream no buffer memory: %s", sStreamNameBuf);
        } else if (result < 0) {
            ErrorPrintf("Audio Stream bad file: %s", sStreamNameBuf);
        } else {
            aud_stream_rewind();
            streamresp.complete = loop ? PlayStreamDone : PlayStreamComplete;
            if (loop < 2) {
                loop = 0;
            }
            if (aud_stream_play(vol, loop ? 1 : 0, track, &streamresp) >= -1) {
                set_stream_playing(1);
                ret = 1;
            } else {
                ErrorPrintf("Audio Stream Err: %s", sStreamNameBuf);
            }
        }
    }
    set_stream_looping(0);
    return ret;
}

void AudioStreamSetVolume(s32 slot, f32 volume) {
    if (sAudioSuspend == 0) {
        switch (sAudioDisabled) {
        case 0:
            aud_stream_volume(slot);
            break;
        }
    }
}

s32 AudioLoadPart(s32 part, s32 bank, s32 mode, s32 attempt) {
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
    if (0 > bank) {
        bank = 0;
    }
    p = &gAudioBankTbl->parts[part];
    off = bank * 4;
    entry = &sAudioBankTable->entries[p->ids[bank]];
    if (entry->handle != 0 && entry->handle != 0xFFFF) {
        p->cur = bank;
        p->handle = entry->handle;
        return 1;
    }
    entry->bankidx = -1;
    entry->handle = 0;
    prev = sAudioQueBusy;
    sAudioQueBusy = 1;
    sprintf(name, "%s.vbk", entry);
    if (FileMap("audio", name, path, 0x100, (u32 *)&size, &data) == 0) {
        ErrorPrintf("Audio Bank bad file: %s", name);
    } else {
        sStrm[i].req.attempt = attempt;
        sStrm[i].req.pidx = part;
        sStrm[i].req.bidx = bank;
        tries = 0;
        sStrm[i].dcsresp.complete = AudioLoadComplete;
        sStrm[i].dcsresp.user = &sStrm[i].req;
        serial = ++sAudioMute;
        for (;;) {
            r = aud_load_bank(path, size, data, &sStrm[i].dcsresp, mode);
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
        /* Discarded comparison, as in AudioUnloadPart: no instruction, but it keeps
         * the id-table offset alive across the retry loop (removing it changes main.dol). */
        (void)(off == 0);
        if (2 > mode) {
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

s32 AudioBankQueueName(const char *part, const char *bank, s32 mode) {
    s32 i;
    s32 j;
    SndPart *e;
    if (sAudioSuspend != 0) {
        return 1;
    }
    i = FindPart(part);
    e = &gAudioBankTbl->parts[i];
    j = FindItem(e, bank);
    return AudioLoadPart(i, j, mode, 0);
}

s32 AudioBankLoadName(char *part, char *bank, s32 mode) {
    s32 target;
    s32 j;
    s32 i;
    SndPart *entry;
    SndBank *item;

    if (sAudioSuspend != 0) {
        return 1;
    }
    i = FindPart(part);
    entry = &gAudioBankTbl->parts[i];
    for (j = 0; j < entry->count; j++) {
        item = &sAudioBankTable->entries[entry->ids[j]];
        if (strncmp(item->file, bank, 0x10) == 0) {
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
    AudioUnloadPart(part);
    return AudioLoadPart(i, target, mode, 0);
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
        aud_init(0);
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

s32 AudioKillMask(u32 mask) {
    s32 prev = sAudioQueBusy;
    u32 cmd[2];
    s32 i;

    if (sAudioMute == 0) {
        if (!(mask & 0x1FFF)) {
            return 0;
        }
        cmd[0] = 0x55AE;
        cmd[1] = mask << 16;
        sAudioQueBusy = 1;
        if (sAudioSuspend == 0) {
            aud_mput(cmd, 2);
        }
        for (i = 0; i < 12; i++) {
            if (mask & (1 << i)) {
                sUpd[i].pri = 0;
            }
        }
        if (prev == 0) {
            sAudioQueBusy = 0;
        }
    }
    return 0;
}

void AudioKillByBank(s32 bank) {
    s32 i;
    s32 mask = 0;

    for (i = 0; i < 12; i++) {
        if (bank == sUpd[i].idx >> 16) {
            mask |= 1 << i;
        }
    }
    if (mask != 0) {
        AudioKillMask(mask);
    }
    for (i = 0; i < 32; i++) {
        if (bank == sFxVoice[i].req.idx >> 16) {
            sFxVoice[i].req.tid = 0;
        }
    }
}

s32 AudioKillBySound(s32 sound) {
    s32 i;
    s32 mask = 0;

    for (i = 0; i < 12; i++) {
        if (sound == sUpd[i].idx && sUpd[i].pri != 0) {
            mask |= 1 << i;
        }
    }
    if (mask != 0) {
        AudioKillMask(mask);
    }
    for (i = 0; i < 32; i++) {
        if (sound == sFxVoice[i].req.idx && sFxVoice[i].req.pri != 0) {
            sFxVoice[i].req.tid = 0;
        }
    }
    return mask;
}

s32 AudioKillByEvent(s32 event) {
    s32 i;
    s32 mask = 0;

    for (i = 0; i < 12; i++) {
        if (event == sUpd[i].pri) {
            mask |= 1 << i;
        }
    }
    if (mask != 0) {
        AudioKillMask(mask);
    }
    for (i = 0; i < 32; i++) {
        if (event == sFxVoice[i].req.pri) {
            sFxVoice[i].req.tid = 0;
        }
    }
    return mask;
}

s32 AudioMaskBySound(s32 sound) {
    s32 i;
    s32 mask = 0;

    for (i = 0; i < 12; i++) {
        if (sound == sUpd[i].idx && sUpd[i].pri != 0) {
            mask |= 1 << i;
        }
    }
    return mask;
}

s32 AudioSoundExists(s32 sound) {
    s32 i;

    for (i = 0; i < 12; i++) {
        if (sound == sUpd[i].idx && sUpd[i].pri != 0) {
            return sUpd[i].tid;
        }
    }
    for (i = 0; i < 32; i++) {
        if (sound == sFxVoice[i].req.idx && sFxVoice[i].req.pri != 0) {
            return sFxVoice[i].req.tid;
        }
    }
    return 0;
}

s32 AudioSoundPlaying(s32 sound) {
    s32 i;

    for (i = 0; i < 12; i++) {
        if (sound == sUpd[i].idx && (f32)*(volatile u32*)&pbLoad < sUpd[i].endtime) {
            return 1;
        }
    }
    return 0;
}

s32 AudioMaskByEvent(s32 event) {
    s32 i;
    s32 mask = 0;

    for (i = 0; i < 12; i++) {
        if (event == sUpd[i].pri) {
            mask |= 1 << i;
        }
    }
    return mask;
}

s32 AudioMaskByInstance(s32 instance) {
    s32 i;
    s32 mask = 0;

    for (i = 0; i < 12; i++) {
        if (instance == sUpd[i].tid && sUpd[i].pri != 0) {
            mask |= 1 << i;
        }
    }
    return mask;
}

s32 AudioSetTrackVolSfx(u32 mask, s32 volume) {
    u32 cmd[2];
    s32 prev = sAudioQueBusy;
    s32 vol;

    volume = (volume * sAudioVolSfx) >> 8;
    vol = ClampVolume(volume);

    if (sAudioMute == 0) {
        if (!(mask & 0x1FFF)) {
            return 0;
        }
        cmd[0] = 0x55AB;
        cmd[1] = (mask << 16) | (vol & 0xFF);
        sAudioQueBusy = 1;
        if (sAudioSuspend == 0) {
            aud_mput(cmd, 2);
        }
        if (prev == 0) {
            sAudioQueBusy = 0;
        }
    }
    return 0;
}

s32 AudioSetTrackVolMusic(u32 mask, s32 volume) {
    u32 cmd[2];
    s32 prev = sAudioQueBusy;
    s32 vol;

    volume = (volume * sAudioVolMusic) >> 8;
    vol = ClampVolume(volume);

    if (sAudioMute == 0) {
        if (!(mask & 0x1FFF)) {
            return 0;
        }
        cmd[0] = 0x55AB;
        cmd[1] = (mask << 16) | (vol & 0xFF);
        sAudioQueBusy = 1;
        if (sAudioSuspend == 0) {
            aud_mput(cmd, 2);
        }
        if (prev == 0) {
            sAudioQueBusy = 0;
        }
    }
    return 0;
}

s32 AudioSetTrackPan(u32 mask, u16 pan) {
    s32 prev = sAudioQueBusy;
    u16 vol = GetPanVolume(pan);
    u32 cmd[2];

    if (sAudioMute == 0) {
        if (!(mask & 0x1FFF)) {
            return 0;
        }
        cmd[0] = 0x55AC;
        cmd[1] = (mask << 16) | vol;
        sAudioQueBusy = 1;
        if (sAudioSuspend == 0) {
            aud_mput(cmd, 2);
        }
        if (prev == 0) {
            sAudioQueBusy = 0;
        }
    }
    return 0;
}

/* ---- sndFx* functions, 0x8001516C-0x800160F0 ---- */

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
    sAudioBankTable->sounds[idx].time = (f32)*(volatile u32*)&pbLoad;
    played = 0;
    for (i = 0; i < 12; i++) {
        if (mask & (1 << i)) {
            sUpd[i].idx = id;
            sUpd[i].pri = req->pri;
            sUpd[i].endtime = 60.0f * sAudioBankTable->sounds[idx].len + (f32)*(volatile u32*)&pbLoad;
            sUpd[i].pos = req->pos;
            sUpd[i].pri = req->pri;
            sUpd[i].tid = req->tid;
            update_chinfo(i, id, req->vol, req->pan, req->pri);
            played = 1;
            if (req->tid == 0 || req->pri == 0) {
                AudioKillMask(1 << i);
            }
        }
    }
    if (played == 0) {
        update_chinfo(-1, id, req->vol, req->pan, req->pri);
    }
    req->pri = 0;
    req->tid = 0;
}

u16 sndFxStartVoice(s32 track, s32 id, s32 vol, f32 *pos, s32 pan, s32 pri) {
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
        if (track >= 0) {
            prio = track & 0x1FFF;
            prio |= 0x8000;
        } else {
            prio = pri;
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
            sFxVoice[i].req.pri = pri;
            sFxVoice[i].req.tid = sAudioVoiceSeq;
            handle = sFxVoice[i].req.tid;
            if (aud_mput_cb(params, 3, &sFxVoice[i].dcsresp) <= 0) {
                sAudioErrFlags |= 2;
                sFxVoice[i].req.pri = 0;
                sFxVoice[i].req.tid = 0;
            }
        }
        if (prev == 0) {
            sAudioQueBusy = 0;
        }
    } else if (track < 0 && pos == NULL) {
        AudioAnyQueAdd4(0, id, vol, pan, pri, -1.0f, 2.0f);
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
    p = ch_info;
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

u16 sndFxPlay3D(s32 id, f32 *pos, s32 vol, s32 pri) {
    s32 pan;

    if ((gGameMode & 0x8000) && sAudioOverride == 0) {
        return 0;
    }
    if (id < 0) {
        return 0;
    }
    pan = calcPan(pos);
    return sndFxStartVoice(-1, id, vol, pos, pan, pri);
}

u16 sndFxPlayEx(s32 id, s32 pan, s32 vol, s32 pri) {
    if ((gGameMode & 0x8000) && sAudioOverride == 0) {
        return 0;
    }
    if (id < 0) {
        return 0;
    }
    return sndFxStartVoice(-1, id, vol, 0, pan, pri);
}

u16 sndFxPlay3DAtten(s32 id, f32 *pos, s32 volume, s32 pri) {
    f32 vol;
    s32 pan;
    s32 v;

    if ((gGameMode & 0x8000) && sAudioOverride == 0) {
        return 0;
    }
    if (id < 0) {
        return 0;
    }
    vol = calcVolume(pos);
    if (vol <= 0.0) {
        return 0;
    }
    pan = calcPan(pos);
    v = volume * vol;
    return sndFxStartVoice(-1, id, v, pos, pan, pri);
}

u16 sndFxPlayHandle(s32 id, s32 vol, s32 pri) {
    return sndFxStartVoice(-1, id, vol, 0, 0x7F, pri);
}

u16 sndFxPlay3DTracked(s32 id, f32 *pos, s32 vol, s32 pri) {
    if ((gGameMode & 0x8000) && sAudioOverride == 0) {
        return 0;
    }
    return sndFxStartVoice(-1, id, vol, pos, calcPan(pos), pri);
}

void sndFxResetVoices(void) {
    s32 wasBusy;

    sAudioQueBusy = 1;
    aud_stop_all_sounds();
    wasBusy = sAudioQueBusy;
    audQuePos[0] = 0;
    sAudioQueBusy = 1;
    audQuePos[1] = 0;
    audQueEndtime[0] = 0.0f;
    audQueEndtime[1] = 0.0f;
    audQueLine = 0;
    if (wasBusy == 0) {
        sAudioQueBusy = 0;
    }
    AudioKillMask(0x1FFF);
    sndFxInitVoices();
    sAudioQueBusy = 0;
}

/* AudioQueUpdate, AudioQueEmpty, AudioAnyQueAdd4 and AudioQueAdd4 take Xbox
 * AUDIO.OBJ names by body and relative size (Xbox 0x11A, 0x3A, 0x210, 0x29):
 * they run, empty and fill the audioQue/audQuePos/audQueEndtime queues, and
 * AudioQueAdd4 is the queue-0 wrapper of AudioAnyQueAdd4. */
s32 AudioQueUpdate(void) {
    int mode;
    int did = 0;

    if (sAudioSuspend != 0) {
        return 0;
    }
    if (sAudioMute == 0 && sAudioQueBusy == 0) {
        for (mode = 0; mode < 2; mode++) {
            int n = audQuePos[mode];
            f32* fade;

            if (n <= 0) {
                continue;
            }
            did = 1;
            fade = &audQueEndtime[mode];
            if (*fade == 0.0) {
                AudioQueEntry* slots = audioQue[mode];
                if (slots[0].idx >= 0) {
                    sndFxStartVoice(-1, slots[0].idx, slots[0].vol, 0, slots[0].pan, slots[0].pri);
                }
                *fade = (f32)pbLoad + slots[0].duration;
            } else {
                f32 now = pbLoad;
                if (now >= *fade) {
                    int j;
                    for (j = 1; j < n; j++) {
                        audioQue[mode][j - 1] = audioQue[mode][j];
                    }
                    *fade = 0.0f;
                    audQuePos[mode] = audQuePos[mode] - 1;
                }
            }
        }
    }
    return did;
}

s32 AudioStillPlaying(s32 ticks) {
    s32 i;
    s32 off;

    WDOG = off = 0;
    if (sAudioSuspend != 0) {
        return 0;
    }
    aud_poll(1.0f);
    if (AudioQueUpdate() != 0) {
        sAudioTimeoutAcc += ticks;
        if (sAudioTimeoutAcc > 50000000) {
            ErrorPrintf("Audio Play Timeout");
            sAudioTimeoutErrs++;
            return 0;
        }
        return 1;
    }
    for (i = 0; i < 12; i++) {
        audiotrackdata *p = (audiotrackdata *)((u8 *)sUpd + off);
        f32 f = p->endtime;
        /* gGameTime is read through a volatile cast here: a plain read changes the code */
        if (p->idx != 0 && f > 0.0f && (*(volatile f32 *)&gGameTime) < f) {
            break;
        }
        off += 0x14;
    }
    sAudioTimeoutAcc = 0;
    return 0;
}

void AudioQueEmpty(void) {
    s32 wasBusy;

    wasBusy = sAudioQueBusy;
    sAudioQueBusy = 1;
    audQuePos[0] = 0;
    audQuePos[1] = 0;
    audQueEndtime[0] = 0.0f;
    audQueEndtime[1] = 0.0f;
    audQueLine = 0;
    if (wasBusy == 0) {
        sAudioQueBusy = 0;
    }
}

f32 AudioAnyQueAdd4(s32 queue, s32 id, s32 vol, s32 pan, s32 pri, f32 duration, f32 maxDelay) {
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
    count = &audQuePos[queue];
    if (*count >= 16) {
        return 0.0f;
    }
    n = *count;
    if (n > 0) {
        sum = audQueEndtime[queue];
        if (0.0 == sum) {
            sum = (f32)*(volatile u32*)&pbLoad + audioQue[queue][0].duration;
        }
        slots = audioQue[queue];
        for (i = 1; i < n; i++) {
            sum += slots[i].duration;
        }
        if (maxDelay >= 0.0 && sum - (f32)*(volatile u32*)&pbLoad > 60.0f * maxDelay) {
            return 0.0f;
        }
    } else {
        sum = (f32)*(volatile u32*)&pbLoad;
    }
    if (id >= 0) {
        b0 = sAudioBankTable;
        idx = (id & 0xFFF) + b0->entries[id >> 16].index;
        if (duration <= 0.0) {
            duration = 60.0f * b0->sounds[idx].len;
        }
        b0->sounds[idx].time = sum;
    }
    sAudioQueBusy = 1;
    audioQue[queue][n].idx = id;
    audioQue[queue][n].vol = vol;
    audioQue[queue][n].pan = pan;
    audioQue[queue][n].pri = pri;
    audioQue[queue][n].duration = duration;
    *count += 1;
    if (old == 0) {
        sAudioQueBusy = 0;
    }
    return duration;
}

void AudioQueAdd4(s32 id, s32 vol, s32 pan, s32 pri, f32 duration, f32 maxDelay) {
    AudioAnyQueAdd4(0, id, vol, pan, pri, duration, maxDelay);
}
