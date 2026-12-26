/* code/game/audio.c: audio engine, sound-effect/voice front end and bank/stream loader
 * (0x8001516C-0x80018350).  Xbox AUDIO.OBJ / PS2 audio.c: every function named after
 * the PS2 mdebug list (same order, reversed here) and the Xbox PDB signatures; the
 * globals after PS2 audio.c's data in definition order.
 *
 * Built with -inline deferred: functions are emitted in the reverse of their order in
 * this file, and uninitialised globals are laid out in reverse definition order. */
#include "common.h"
#include "code/game/audio.h"
#include "code/game/camera.h"
#include "code/mb/ml_error.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/ml_mem.h"
#include "code/game/main.h"
#include "code/mb/mb_particle.h"
#include "code/game/dcs_ps2.h"
#include "code/game/items.h"
#include "code/game/clock.h"
#include "code/game/controls.h"
#include "code/game/gamemain.h"
#include "code/game/gamedefs.h"
#include "code/mb/vsprintf.h"

/* .sdata */
s32 volSFX = 0x80;
s32 volMusic = 100;

/* .sbss (uninitialized globals are laid out in reverse definition order) */
/* hist_idx: nothing in the DOL reads or writes it. PS2 audio.c defines the
 * static hist_idx directly before mono_flag, oldstreampart, streampart and
 * streamloopcnt, the order of the definitions here; its only PS2 users are
 * update_history and DispChannelInfo (update_history is empty on Xbox, size 1,
 * and has no GC body). */
s32 hist_idx;
s32 mono_flag;
SndMode *CurMode;
s32 AudioLoading;
s32 audQueMod;
s32 oldstreampart;
s32 streampart;
s32 streamloopcnt;
/* audQueEndtime, audQuePos, audQueLine: Xbox AUDIO.OBJ data in that order, as
 * here by address. audQueEndtime[queue] is the time the queue runs out,
 * audQuePos[queue] its entry count (Xbox audQuePos is 8 bytes). audQueLine is
 * only ever zeroed; named by position. */
s32 audQueLine;
s32 audQuePos[2];
f32 audQueEndtime[2];
/* AudioTrack4's temptrackdata req.tid counter; Xbox has a `tid` static in
 * AudioTempTrackSet, which fills temptrackdata the same way. File scope here
 * (a function static would sit elsewhere in .sbss). */
u16 sAudioVoiceSeq;
s32 sAudioResetClear;
s32 AudioBusy;
s32 AudioTimeout;
s32 AudioLoadError;
s32 AudioResets;
s32 AudioErr;
s32 AudioPlayError;
s32 AudioPlayTimeout;
s32 AudioLoadTimeout;
SndHeader *AudioData;
s32 attract_audio_flag;
s32 WDOG;
s32 NO_STREAM;
s32 NO_AUDIO;

/* .bss 0x8023D200-0x8023DE18: audio-core state block (reverse definition order, so
 * streamresp is first at 0x8023D200 and audioTrackData last at 0x8023DD28). streambuf is also
 * written by the stream-name builders in other files. Xbox AUDIO.OBJ names by size
 * and use: audioQue 0x280, ch_info 0x180 (CH_INFO[12]), streamresp 0x18 (the
 * stream's DcsResp, passed to aud_stream_play). */
audiotrackdata audioTrackData[12];
temptrackdata tempTrackData[32];
dcsloaddata DcsLoadData[4];
char streambuf[0x80];
AudioQueEntry audioQue[2][16];
CH_INFO ch_info[12];
DcsResp streamresp;


/* Definitions that audio.h leaves out (see the notes there). */
static void DispChannelInfo(void);
s32 AudioTrackPan(u32 trackmask, u16 pan);
u16 AudioSFX(s32 idx, f32 *pos, s32 svol, s32 pri);
u16 AudioSFX3(s32 idx, f32 *pos, s32 svol, s32 pri);

/* inlined copy of AudioAng (sound pan from camera-relative position) */
static inline s32 AudioAngCopy(f32 *pos) {
    f32 v[3];
    f32 dist;
    f32 dot;
    s32 pan;

    if (mono_flag != 0 || pos == NULL) {
        return 0x7F;
    }
    v[0] = pos[0] - Cam[0].attn[0];
    v[1] = pos[1] - Cam[0].attn[1];
    v[2] = pos[2] - Cam[0].attn[2];
    v[1] = 0.0f;
    dist = NormalVector(v);
    dot = v[0] * Cam[0].mat[0][0] + v[1] * Cam[0].mat[0][1] + v[2] * Cam[0].mat[0][2];
    pan = 127.5 * dot * (1.0 < dist / 20.0f ? 1.0 : dist / 20.0f) + 127.5;
    if (Cam[0].mat[0][2] * v[0] > Cam[0].mat[0][0] * v[2]) {
        pan = -pan;
    }
    return pan < -0x100 ? -0x100 : (pan > 0xFF ? 0xFF : pan);
}

static inline f32 AudioVolMul(f32 *pos) {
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

#ifdef PLATFORM_PC
#include "../../../port/host/net_game.h"
#include "../../../port/host/coop.h"
#include "../../../port/host/host.h"
extern s32 BossType;
s32 pc_keep_music;   /* a bank is loaded in the middle of play: the music needn't stop for it here */

/* how loud something at pos is. Online the heroes can be far apart, each PC with its own view: only this PC's heroes
 * listen, and what they can't see soon fades. Loudness goes with the square root of the level (bank.c), hence the fourth
 * power: 12 dB less halfway. In a boss fight everybody is in the one arena and the original's levels hold. */
static f32 pc_sound_mul(f32 *pos, s32 fades) {
    f32 f;

    if (pos == NULL || !net_on() || BossType >= 0) {
        return fades ? AudioVolMul(pos) : 1.0f;
    }
    f = (45.0f - net_listen_distance(pos)) / 30.0f;
    if (f <= 0.0f) {
        return 0.0f;
    }
    if (f >= 1.0f) {
        return 1.0f;
    }
    f *= f;
    return f * f;
}
#endif

static inline s32 EmptyTempTrack(void) {
    s32 i;

    for (i = 0; i < 32; i++) {
        if (tempTrackData[i].req.pri == 0) {
            return i;
        }
    }
    return -1;
}

/* ---- Audio* functions, 0x800160F0-0x80018350 ---- */
/* Xbox AUDIO.OBJ names: this range is that list in reverse (AudioStreamPlay,
 * PlayStreamDone, PlayStreamComplete, AudioStreamStop; ...; AudioSetStereo,
 * AudioSetVolSfx, AudioSetVolMusic, AudioAttractVolume, AudioGameVolume (both
 * empty, 1 byte on Xbox), AudioSoundLength, AudioFindSound, update_chinfo,
 * AudioEnabled), checked by body and callers. */

static inline u16 GetPanVolume(u16 v) {
    u16 ret = v;

    if (mono_flag != 0) {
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
#ifdef PLATFORM_PC /* the files are little-endian (PS2 tools), as the PC is: nothing to swap */
    return value;
#endif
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

/* inlined copy of AudioStillLoading(1) */
static inline s32 AudioStillLoadingCopy(void) {
    s32 i;

    if (NO_AUDIO != 0) {
        return 0;
    }
    WDOG = 0;
    aud_poll(1.0f);
    if (AudioLoading != 0) {
        AudioLoadTimeout++;
        for (i = 0; i < 10000; i++) {
        }
    } else {
        AudioLoadTimeout = 0;
    }
    return AudioLoading;
}

static inline s32 AudioFindPart(const char *pname) {
    s32 i;
    SndPart *e;
    for (i = 0; i < CurMode->count; i++) {
        e = &CurMode->parts[i];
        if (strncmp(e->name, pname, 0x10) == 0) {
            break;
        }
    }
    if (i == CurMode->count) {
        NO_AUDIO = 1;
        i = -1;
    }
    return i;
}

static inline int AudioFindBank(SndPart *part, const char *bname) {
    int j;
    SndBank *item;
    for (j = 0; j < part->count; j++) {
        item = &AudioData->entries[part->ids[j]];
        if (strncmp(item->file, bname, 0x10) == 0) {
            break;
        }
    }
    if (j == part->count) {
        NO_AUDIO = 1;
        return -1;
    }
    return j;
}

static inline s32 EmptyDcsLoad(void) {
    s32 i;

    for (i = 0; i < 4; i++) {
        if (DcsLoadData[i].req.pidx < 0) {
            return i;
        }
    }
    return -1;
}

static inline void AudioQueEmptyCopy(void) {
    s32 old = audQueMod;
    audQuePos[0] = 0;
    audQueMod = 1;
    audQuePos[1] = 0;
    audQueEndtime[0] = 0.0f;
    audQueEndtime[1] = 0.0f;
    audQueLine = 0;
    if (old == 0) {
        audQueMod = 0;
    }
}

static inline SndBank *GetEntry(s32 idx) {
    return &AudioData->entries[idx];
}

/* PS2/Xbox audnum_to_index (same body; PS2 update_chinfo and AudioSoundLength call it). */
static inline s32 audnum_to_index(s32 idx) {
    return (idx & 0xFFF) + AudioData->entries[idx >> 16].index;
}

static inline f32 TrackLen(s32 n) {
    return AudioData->sounds[n].len;
}

static inline void TrackSetSearch(CH_INFO *p, s32 num, s32 vol, s32 pan, s32 pri) {
    f32 f;
    p->index = audnum_to_index(num);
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
    p->index = audnum_to_index(num);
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

s32 AudioEnabled(void) {
    if (NO_AUDIO != 0) {
        return 0;
    }
    return 1;
}

void update_chinfo(s32 channel, s32 idx, s32 vol, s32 pan, s32 pri) {
    s32 i;
    if (channel >= 0) {
        TrackSetIndex(channel, idx, vol, pan, pri);
        return;
    }
    for (i = 12; i < 12; i++) {
        CH_INFO *p = &ch_info[i];
        if (p->index < 0) {
            TrackSetSearch(p, idx, vol, pan, pri);
            return;
        }
    }
}

/* Channel table dump (debug view); never called in this build, only its strings survive. */
static void DispChannelInfo(void) {
    s32 i;
    char buf[0x40];

    LogfilePrintf("C NAME               PRI VOL PAN FRAME  END   ");
    LogfilePrintf("- ------------------ --- --- --- ------ ------");
    for (i = 0; i < 12; i++) {
        if (audioTrackData[i].pri != 0) {
            sprintf(buf, "%d %-18s  %02X %3d %3d %6d %6d", i, ch_info[i].num, ch_info[i].pan, ch_info[i].vol, ch_info[i].pri, ch_info[i].frame, ch_info[i].endframe);
        } else {
            sprintf(buf, "%d                                             ", i);
        }
        LogfilePrintf(buf);
    }
}

s32 AudioFindSound(char *name, s32 len, s32 warn) {
    s32 i, j;
    SndBank *grp;
    SndSound *ent;
    if (name[0] == 0) {
        return -1;
    }
    if (len <= 0) {
        len = 0xF;
    }
    for (i = 0; i < AudioData->numEntries; i++) {
        grp = &AudioData->entries[i];
        for (j = 0; j < grp->numsounds; j++) {
            ent = &AudioData->sounds[grp->index + j];
            if (strncmp(ent->name, name, len) == 0) {
                return ent->idx;
            }
        }
    }
    if (warn != 0 && (AuxLevels & 0x10) == 0) {
        Errorf("UNABLE TO FIND SOUND: %s\n", name);
    }
    return -1;
}

f32 AudioSoundLength(s32 snd) {
    SndBank *entry = GetEntry(snd >> 16);
    return AudioData->sounds[(snd & 0xFFF) + entry->index].len;
}

void AudioGameVolume(void) {
}

void AudioAttractVolume(void) {
}

#ifdef PLATFORM_PC
/* port/sdk/audio.c applies the two volumes to the finished sound; the game's own levels stay at its default */
#define PC_VOL_LEVEL 0x80
void ax_pc_set_volume(int music, int level);
extern s32 pc_bank_tune;
extern s32 pc_bank_word;
f32 pc_bank_word_extra(s32 n, s32 word);
#include "../../../port/host/narrator.h"
#endif

s32 AudioSetVolMusic(s32 music_vol) {
    volMusic = music_vol;
    if (music_vol < 0) {
        Errorf("AUDIO music volume can't be less than 0  (%d)\n", music_vol);
        volMusic = 0;
    } else if (music_vol > 0xFF) {
        Errorf("AUDIO music volume can't be greater than %d  (%d)\n", 0xFF, music_vol);
        volMusic = 0xFF;
    }
#ifdef PLATFORM_PC
    ax_pc_set_volume(1, volMusic);
    volMusic = PC_VOL_LEVEL;
#endif
    return 1;
}

s32 AudioSetVolSfx(s32 sfx_vol) {
    volSFX = sfx_vol;
    if (sfx_vol < 0) {
        Errorf("AUDIO sfx volume can't be less than 0  (%d)\n", sfx_vol);
        volSFX = 0;
    } else if (sfx_vol > 0xFF) {
        Errorf("AUDIO sfx volume can't be greater than %d  (%d)\n", 0xFF, sfx_vol);
        volSFX = 0xFF;
    }
#ifdef PLATFORM_PC
    ax_pc_set_volume(0, volSFX);
    volSFX = PC_VOL_LEVEL;
#endif
    return 1;
}

s32 AudioSetStereo(s32 stereo) {
    if (NO_AUDIO != 0) {
        return 1;
    }
    mono_flag = !stereo;
    aud_set_output_mode(stereo);
    return 1;
}

void audio_init(void) {
    s32 v;

    audQueMod = 1;
    if (AuxLevels & 0x20) {
        NO_AUDIO = 1;
        NO_STREAM = 1;
        audio_suspend_seen = 1;
    }
    if (NO_AUDIO == 0) {
        aud_init(0);
    }
    AudioLoading = 0;
    AudioTrackInit();
    AudioQueEmptyCopy();
    AudioSetMode("ALL");
    AudioErr = 0;
    AudioLoadError = 0;
    AudioTimeout = 0;
    AudioBusy = 0;
    sAudioResetClear = 0;
    if (NO_AUDIO == 0) {
        set_stream_playing(0);
        set_stream_looping(0);
        streamresp.status = 0;
        v = mono_flag != 0 ? 0 : 1;
        aud_set_output_mode(v);
    }
    audQueMod = 0;
}

void AudioPoll(s32 dtime) {
    if (NO_AUDIO == 0) {
        AudioBusy = aud_poll(dtime);
        if (AudioBusy == -2) {
            AudioErr |= 1;
            FatalErrorf("Audio Busy = -2");
        }
    }
}

void AudioReset(s32 force) {
    s32 i;
    s32 timeout = 0;

    if (NO_AUDIO == 0 && (force != 0 || AudioErr != 0 || AudioTimeout != 0 || AudioLoadError != 0)) {
        if (force == 0) {
            AudioResets++;
        }
        AudioErr = 0;
        AudioTimeout = 0;
        AudioPlayTimeout = 0;
        AudioLoadError = 0;
        AudioPlayError = 0;
        audQueMod = 1;
        aud_reset();
        AudioUnloadAll();
        for (;;) {
            if (aud_poll(0.0f) == 1) {
                break;
            }
            timeout++;
            if (timeout > 400000000.0) {
                Errorf("Audio Reset Error\n", AudioTimeout++);
                return;
            }
            for (i = 0; i < 10000; i++) {
            }
        }
        AudioLoading = 0;
        AudioTrackInit();
        AudioQueEmptyCopy();
        sAudioResetClear = 0;
        audQueMod = 0;
        set_stream_playing(0);
        set_stream_looping(0);
        streamresp.status = 0;
        streamloopcnt = -1;
        for (i = 0; i < CurMode->count; i++) {
            if (AudioLoadBank(i, CurMode->parts[i].cur, 0, 0) == 0) {
                AudioLoadError++;
            }
        }
    }
}

s32 AudioStillLoading(s32 dtime) {
    s32 i;

    if (NO_AUDIO != 0) {
        return 0;
    }
    WDOG = 0;
    aud_poll(dtime);
    if (AudioLoading != 0) {
        AudioLoadTimeout += dtime;
        for (i = 0; i < 10000; i++) {
        }
    } else {
        AudioLoadTimeout = 0;
    }
    return AudioLoading;
}

void AudioUnloadPart(const char *pname) {
    s32 i;
    SndBank *entry;
    SndPart *p;
    s32 j;
    s32 bidx;

    if (NO_AUDIO == 0) {
        i = AudioFindPart(pname);
#ifdef PLATFORM_PC
        if (i < 0) { /* no such part: the original reads just before the table; the sound is off now anyway */
            return;
        }
#endif
        p = &CurMode->parts[i];
        if (p->cur >= 0) {
            bidx = p->ids[p->cur];
            entry = &AudioData->entries[bidx];
            if ((entry->handle != 0) && (entry->handle != 0xFFFF)) {
                for (j = CurMode->count - 1; j >= 0; j--) {
                    if (j != i) {
                        p = &CurMode->parts[j];
                        if (bidx == p->ids[p->cur]) {
                            LogfilePrintf("AudioUnloadPart skipped bank, still in use\n");
                            break;
                        }
                    }
                }
                if (j < 0) {
                    AudioClearTracks(bidx);
                    aud_remove_bank(entry->bankidx);
                    entry->bankidx = 0;
                    entry->handle = 0;
                }
                /* A comparison whose result is unused. It emits no instruction, but keeps
                 * `bank` alive past the handle reset; without it, or as `bank;`,
                 * `if (bank) {}` or `if (bank == 0) {}`, main.dol changes. What source
                 * statement produced it is unknown (AudioLoadBank has the same
                 * construct; the PDB keeps no trace of it). */
                (void)(bidx == 0);
            }
            p = &CurMode->parts[i];
            p->cur = -1;
            p->handle = -1;
        }
    }
}

void AudioUnloadAll(void) {
    s32 i;

    if (NO_AUDIO == 0) {
        for (i = 0; i < CurMode->count; i++) {
            CurMode->parts[i].cur = -1;
            CurMode->parts[i].handle = -1;
        }
        for (i = 0; i < AudioData->numEntries; i++) {
            AudioData->entries[i].bankidx = 0;
            AudioData->entries[i].handle = 0;
        }
        aud_flush_banks();
    }
}

void AudioLoadComplete(DcsResp *dcsresp) {
    DcsLoadReq *req = dcsresp->user;
    SndPart *p;
    SndBank *entry;
    s32 snd;
    u16 first;
    u16 num;
    s32 id;

    p = &CurMode->parts[req->pidx];
    snd = req->bidx;
    id = p->ids[snd];
    entry = &AudioData->entries[id];
    if (dcsresp->status) {
        Errorf("DCS Audio Bank load failed:%s (%d): %d", entry->file, req->attempt, dcsresp->status);
        AudioLoadError++;
        entry->bankidx = -2;
        AudioLoadTimeout = 0;
        AudioLoading--;
        if (req->attempt < 5) {
            AudioLoadBank(req->pidx, req->bidx, 2, req->attempt + 1);
        } else {
            NO_AUDIO = 1;
            NO_STREAM = 1;
            return;
        }
    } else {
        p->cur = snd;
        entry->bankidx = dcsresp->response;
        aud_bank_info(entry->bankidx, &first, &num);
        entry->handle = first;
        p->handle = entry->handle;
        AudioLoadTimeout = 0;
        AudioLoading--;
    }
    req->pidx = -1;
}

void AudioStreamStop(void) {
    u32 start;
    s32 result;
    s32 i;

    start = *(volatile u32*)&pbLoad;
    if (NO_AUDIO != 0) {
        return;
    }
    if (NO_STREAM != 0) {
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
            Errorf("aud_stream_stop failed: %d", result);
        }
    }
    while (stream_playing() != 0) {
        serve_busy(-1);
        if ((*(volatile u32*)&pbLoad - start) * 2 > 900) {
            Errorf("AudioStreamStop: Timeout");
            set_stream_playing(0);
        } else {
            for (i = 0; i < 10000; i++) {
            }
        }
        WDOG = 0;
    }
}

void PlayStreamComplete(void) {
    streampart++;
    set_stream_playing(0);
    set_stream_looping(0);
}

void PlayStreamDone(void) {
    set_stream_playing(0);
    set_stream_looping(1);
}

s32 AudioStreamPlay(u16 volume, s32 loop, s32 mode) {
    s32 ret = -1;
    char osfile[0x100];
    s32 size;
    s32 data;
    s32 result;

    if (NO_AUDIO != 0) {
        return 0;
    }
    if (NO_STREAM != 0) {
        return 0;
    }
    if (FileMap("streams", streambuf, osfile, 0x100, (u32 *)&size, &data) == 0) {
        Errorf("Audio Stream bad file: %s", streambuf);
    } else {
        result = aud_stream_set_file(osfile, size, data);
        if (result == -4) {
            Errorf("Audio Stream no buffer memory: %s", streambuf);
        } else if (result < 0) {
            Errorf("Audio Stream bad file: %s", streambuf);
        } else {
            aud_stream_rewind();
            streamresp.complete = loop ? PlayStreamDone : PlayStreamComplete;
            if (loop < 2) {
                loop = 0;
            }
            if (aud_stream_play(volume, loop ? 1 : 0, mode, &streamresp) >= -1) {
                set_stream_playing(1);
                ret = 1;
            } else {
                Errorf("Audio Stream Err: %s", streambuf);
            }
        }
    }
    set_stream_looping(0);
    return ret;
}

void AudioStreamSetVolume(s32 slot, f32 vol) {
    if (NO_AUDIO == 0) {
        switch (NO_STREAM) {
        case 0:
            aud_stream_volume(slot);
            break;
        }
    }
}

s32 AudioLoadBank(s32 pidx, s32 bidx, s32 play, s32 attempt) {
    char tbuf[0x40];
    char osfile[0x100];
    s32 size;
    s32 i;
    SndBank *entry;
    s32 data;
    s32 old;
    s32 ret;
    SndPart *p;
    s32 tries;
    s32 serial;
    s32 r;
    s32 off;

    if (NO_AUDIO != 0) {
        return 0;
    }
#ifdef PLATFORM_PC
    if (!NO_STREAM && !pc_keep_music) {
#else
    if (!NO_STREAM) {
#endif
        AudioStreamStop();
    }
    i = EmptyDcsLoad();
    if (0 > i) {
        return 0;
    }
    ret = 1;
    if (0 > bidx) {
        bidx = 0;
    }
    p = &CurMode->parts[pidx];
    off = bidx * 4;
    entry = &AudioData->entries[p->ids[bidx]];
    if (entry->handle != 0 && entry->handle != 0xFFFF) {
        p->cur = bidx;
        p->handle = entry->handle;
        return 1;
    }
    entry->bankidx = -1;
    entry->handle = 0;
    old = audQueMod;
    audQueMod = 1;
    sprintf(tbuf, "%s.vbk", entry);
    if (FileMap("audio", tbuf, osfile, 0x100, (u32 *)&size, &data) == 0) {
        Errorf("Audio Bank bad file: %s", tbuf);
    } else {
        DcsLoadData[i].req.attempt = attempt;
        DcsLoadData[i].req.pidx = pidx;
        DcsLoadData[i].req.bidx = bidx;
        tries = 0;
        DcsLoadData[i].dcsresp.complete = AudioLoadComplete;
        DcsLoadData[i].dcsresp.user = &DcsLoadData[i].req;
        serial = ++AudioLoading;
        for (;;) {
            r = aud_load_bank(osfile, size, data, &DcsLoadData[i].dcsresp, play);
            if (0 <= r) {
                break;
            }
            if (r < 0) {
                Errorf("aud_load_bank failed: %d", r);
            }
            if (++tries > 10000) {
                FatalErrorC("aud_load_bank failed", 0x8000);
            }
        }
        /* Discarded comparison, as in AudioUnloadPart: no instruction, but it keeps
         * the id-table offset alive across the retry loop (removing it changes main.dol). */
        (void)(off == 0);
        if (2 > play) {
            while (serial == AudioStillLoadingCopy()) {
                WDOG = 0;
                wait_vb(1);
            }
            if (entry->bankidx < 0) {
                ret = 0;
            }
        }
    }
    audQueMod = old;
    return ret;
}

s32 AudioLoadBankDesc(const char *pname, const char *bname, s32 play) {
    s32 i;
    s32 j;
    SndPart *e;
    if (NO_AUDIO != 0) {
        return 1;
    }
    i = AudioFindPart(pname);
#ifdef PLATFORM_PC
    if (i < 0) { /* no such part: the original reads just before the table; the sound is off now anyway */
        return 1;
    }
#endif
    e = &CurMode->parts[i];
    j = AudioFindBank(e, bname);
    return AudioLoadBank(i, j, play, 0);
}

s32 AudioReplaceBank(char *pname, char *bname, s32 play) {
    s32 target;
    s32 j;
    s32 i;
    SndPart *entry;
    SndBank *item;

    if (NO_AUDIO != 0) {
        return 1;
    }
    i = AudioFindPart(pname);
#ifdef PLATFORM_PC
    if (i < 0) { /* no such part: the original reads just before the table; the sound is off now anyway */
        return 1;
    }
#endif
    entry = &CurMode->parts[i];
    for (j = 0; j < entry->count; j++) {
        item = &AudioData->entries[entry->ids[j]];
        if (strncmp(item->file, bname, 0x10) == 0) {
            break;
        }
    }
    if (j == entry->count) {
        NO_AUDIO = 1;
        j = -1;
    }
    target = j;
    if (entry->cur == target) {
        return 2;
    }
    while (AudioStillLoadingCopy()) {
        WDOG = 0;
        wait_vb(1);
    }
    if (entry->cur == j) {
        return 2;
    }
    AudioUnloadPart(pname);
    return AudioLoadBank(i, target, play, 0);
}

void LoadAudioData(void) {
    s32 i;
    s32 j;
    s32 k;
    SndMode *mode;
    SndPart *part;
    SndBank *b;
    SndSound *c;

#ifdef PC_PTR8
    {
        u8 *file = AllocFile("audio", "audatps2.rom");
        AudioData = pc_native_array(file, 1, sizeof(SndHeader), 0x18, "12 p3");
        AudioData->modes = (SndMode *)(file + (uptr)AudioData->modes);
        AudioData->entries = (SndBank *)(file + (uptr)AudioData->entries);
        AudioData->sounds = (SndSound *)(file + (uptr)AudioData->sounds);
    }
#else
    AudioData = AllocFile("audio", "audatps2.rom");

    AudioData->numModes = swap32(AudioData->numModes);
    AudioData->numEntries = swap32(AudioData->numEntries);
    AudioData->numSounds = swap32(AudioData->numSounds);
    AudioData->modes = (SndMode *)swap32((u32)AudioData->modes);
    AudioData->entries = (SndBank *)swap32((u32)AudioData->entries);
    AudioData->sounds = (SndSound *)swap32((u32)AudioData->sounds);

    AudioData->modes = (SndMode *)((u8 *)AudioData + (u32)AudioData->modes);
    AudioData->entries = (SndBank *)((u8 *)AudioData + (u32)AudioData->entries);
    AudioData->sounds = (SndSound *)((u8 *)AudioData + (u32)AudioData->sounds);
#endif

    for (i = 0; i < AudioData->numModes; i++) {
        mode = &AudioData->modes[i];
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

#ifdef PLATFORM_PC
    /* a voice bank part for each of players 5 to 8, like player 1's; players of one class share a bank */
    for (i = 0; i < AudioData->numModes; i++) {
        mode = &AudioData->modes[i];
        for (j = 0; j < mode->count && strncmp(mode->parts[j].name, "PLAYER1", 16) != 0; j++) {
        }
        for (k = 5; j < mode->count && k <= MAX_PLAYERS && mode->count < 32; k++) {
            mode->parts[mode->count] = mode->parts[j];
            sprintf(mode->parts[mode->count].name, "PLAYER%d", (int)k);
            mode->count++;
        }
    }
#endif
    for (i = 0; i < AudioData->numEntries; i++) {
        b = &AudioData->entries[i];
        b->size = swap32(b->size);
        b->numsounds = swap16(b->numsounds);
        b->index = swap16(b->index);
        b->bankidx = swap16(b->bankidx);
        b->handle = swap16(b->handle);
    }

    for (i = 0; i < AudioData->numSounds; i++) {
        c = &AudioData->sounds[i];
        c->idx = swap32(c->idx);
        c->len = swapF32(c->len);
        c->time = swapF32(c->time);
    }
}

s32 AudioSetMode(const char *s) {
    s32 result;
    s32 attempt;
    s32 i;

    CurMode = 0;
    for (attempt = 0; attempt < 2; attempt++) {
        for (i = 0; i < AudioData->numModes; i++) {
            if (strncmp(AudioData->modes[i].name, s, 16) == 0) {
                CurMode = &AudioData->modes[i];
                break;
            }
        }
        if (CurMode == 0) {
            FatalErrorf("AUDIO: UNABLE TO FIND MODE %s", s);
        }
        result = 0;
        i = 0;
        while (i < CurMode->count) {
            result = AudioLoadBank(i, 0, 0, 0);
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
        Errorf("RESETTING AUDIO AND TRYING AGAIN");
        aud_init(0);
    }
    return result;
}

s32 AudioAng(f32 *pos) {
    f32 dist;
    f32 v[3];
    f32 cosTheta;
    s32 pan;

    if (mono_flag != 0 || pos == NULL) {
        return 0x7F;
    }
    v[0] = pos[0] - Cam[0].attn[0];
    v[1] = pos[1] - Cam[0].attn[1];
    v[2] = pos[2] - Cam[0].attn[2];
    v[1] = 0.0f;
    dist = NormalVector(v);
    cosTheta = v[0] * Cam[0].mat[0][0] + v[1] * Cam[0].mat[0][1] + v[2] * Cam[0].mat[0][2];
    pan = 127.5 * cosTheta * (1.0 < dist / 20.0f ? 1.0 : dist / 20.0f) + 127.5;
    if (Cam[0].mat[0][2] * v[0] > Cam[0].mat[0][0] * v[2]) {
        pan = -pan;
    }
    return pan < -0x100 ? -0x100 : (pan > 0xFF ? 0xFF : pan);
}

s32 AudioTrackKill(u32 trackmask) {
    s32 old = audQueMod;
    u32 buf[2];
    s32 i;

    if (AudioLoading == 0) {
        if (!(trackmask & 0x1FFF)) {
            return 0;
        }
        buf[0] = 0x55AE;
        buf[1] = trackmask << 16;
        audQueMod = 1;
        if (NO_AUDIO == 0) {
            aud_mput(buf, 2);
        }
        for (i = 0; i < 12; i++) {
            if (trackmask & (1 << i)) {
                audioTrackData[i].pri = 0;
            }
        }
        if (old == 0) {
            audQueMod = 0;
        }
    }
    return 0;
}

void AudioClearTracks(s32 bidx) {
    s32 i;
    s32 mask = 0;

    for (i = 0; i < 12; i++) {
        if (bidx == audioTrackData[i].idx >> 16) {
            mask |= 1 << i;
        }
    }
    if (mask != 0) {
        AudioTrackKill(mask);
    }
    for (i = 0; i < 32; i++) {
        if (bidx == tempTrackData[i].req.idx >> 16) {
            tempTrackData[i].req.tid = 0;
        }
    }
}

s32 AudioSoundKill(s32 idx) {
    s32 i;
    s32 mask = 0;

    for (i = 0; i < 12; i++) {
        if (idx == audioTrackData[i].idx && audioTrackData[i].pri != 0) {
            mask |= 1 << i;
        }
    }
    if (mask != 0) {
        AudioTrackKill(mask);
    }
    for (i = 0; i < 32; i++) {
        if (idx == tempTrackData[i].req.idx && tempTrackData[i].req.pri != 0) {
            tempTrackData[i].req.tid = 0;
        }
    }
    return mask;
}

s32 AudioPriKill(s32 pri) {
    s32 i;
    s32 mask = 0;

    for (i = 0; i < 12; i++) {
        if (pri == audioTrackData[i].pri) {
            mask |= 1 << i;
        }
    }
    if (mask != 0) {
        AudioTrackKill(mask);
    }
    for (i = 0; i < 32; i++) {
        if (pri == tempTrackData[i].req.pri) {
            tempTrackData[i].req.tid = 0;
        }
    }
    return mask;
}

s32 AudioFindSoundTracks(s32 idx) {
    s32 i;
    s32 mask = 0;

    for (i = 0; i < 12; i++) {
        if (idx == audioTrackData[i].idx && audioTrackData[i].pri != 0) {
            mask |= 1 << i;
        }
    }
    return mask;
}

s32 AudioSoundExists(s32 idx) {
    s32 i;

    for (i = 0; i < 12; i++) {
        if (idx == audioTrackData[i].idx && audioTrackData[i].pri != 0) {
            return audioTrackData[i].tid;
        }
    }
    for (i = 0; i < 32; i++) {
        if (idx == tempTrackData[i].req.idx && tempTrackData[i].req.pri != 0) {
            return tempTrackData[i].req.tid;
        }
    }
    return 0;
}

s32 AudioSoundPlaying(s32 idx) {
    s32 i;

    for (i = 0; i < 12; i++) {
        if (idx == audioTrackData[i].idx && (f32)*(volatile u32*)&pbLoad < audioTrackData[i].endtime) {
            return 1;
        }
    }
    return 0;
}

s32 AudioPriExists(s32 pri) {
    s32 i;
    s32 mask = 0;

    for (i = 0; i < 12; i++) {
        if (pri == audioTrackData[i].pri) {
            mask |= 1 << i;
        }
    }
    return mask;
}

s32 AudioFindTID(s32 tid) {
    s32 i;
    s32 mask = 0;

    for (i = 0; i < 12; i++) {
        if (tid == audioTrackData[i].tid && audioTrackData[i].pri != 0) {
            mask |= 1 << i;
        }
    }
    return mask;
}

s32 AudioTrackVol(u32 trackmask, s32 vol) {
    u32 cmd[2];
    s32 prev = audQueMod;
    s32 clamped;

    vol = (vol * volSFX) >> 8;
    clamped = ClampVolume(vol);

    if (AudioLoading == 0) {
        if (!(trackmask & 0x1FFF)) {
            return 0;
        }
        cmd[0] = 0x55AB;
        cmd[1] = (trackmask << 16) | (clamped & 0xFF);
        audQueMod = 1;
        if (NO_AUDIO == 0) {
            aud_mput(cmd, 2);
        }
        if (prev == 0) {
            audQueMod = 0;
        }
    }
    return 0;
}

s32 AudioTrackMusicVol(u32 trackmask, s32 vol) {
    u32 cmd[2];
    s32 prev = audQueMod;
    s32 clamped;

    vol = (vol * volMusic) >> 8;
    clamped = ClampVolume(vol);

    if (AudioLoading == 0) {
        if (!(trackmask & 0x1FFF)) {
            return 0;
        }
        cmd[0] = 0x55AB;
        cmd[1] = (trackmask << 16) | (clamped & 0xFF);
        audQueMod = 1;
        if (NO_AUDIO == 0) {
            aud_mput(cmd, 2);
        }
        if (prev == 0) {
            audQueMod = 0;
        }
    }
    return 0;
}

s32 AudioTrackPan(u32 trackmask, u16 pan) {
    s32 old = audQueMod;
    u16 vol = GetPanVolume(pan);
    u32 buf[2];

    if (AudioLoading == 0) {
        if (!(trackmask & 0x1FFF)) {
            return 0;
        }
        buf[0] = 0x55AC;
        buf[1] = (trackmask << 16) | vol;
        audQueMod = 1;
        if (NO_AUDIO == 0) {
            aud_mput(buf, 2);
        }
        if (old == 0) {
            audQueMod = 0;
        }
    }
    return 0;
}

/* ---- track/SFX functions, 0x8001516C-0x800160F0 ---- */

void AudioTrackSet(DcsResp *dcsresp) {
    TempTrack *req;
    u16 mask;
    s32 i;
    s32 id;
    s32 idx;
    s32 played;

    req = dcsresp->user;
    id = req->idx;
    mask = dcsresp->response >> 16;
    idx = (id & 0xFFF) + AudioData->entries[id >> 16].index;
    AudioData->sounds[idx].time = (f32)*(volatile u32*)&pbLoad;
    played = 0;
    for (i = 0; i < 12; i++) {
        if (mask & (1 << i)) {
            audioTrackData[i].idx = id;
            audioTrackData[i].pri = req->pri;
            audioTrackData[i].endtime = 60.0f * AudioData->sounds[idx].len + (f32)*(volatile u32*)&pbLoad;
            audioTrackData[i].pos = req->pos;
            audioTrackData[i].pri = req->pri;
            audioTrackData[i].tid = req->tid;
            update_chinfo(i, id, req->vol, req->pan, req->pri);
            played = 1;
            if (req->tid == 0 || req->pri == 0) {
                AudioTrackKill(1 << i);
            }
        }
    }
    if (played == 0) {
        update_chinfo(-1, id, req->vol, req->pan, req->pri);
    }
    req->pri = 0;
    req->tid = 0;
}

u16 AudioTrack4(s32 track, s32 idx, s32 vol, f32 *pos, s32 pan, s32 pri) {
    s32 handle;
    s32 old;
    s32 i;
    s32 buf[3];
    s32 off;
    s32 prio;
    s32 bank;
#ifdef PLATFORM_PC
    s32 word = NARRATOR_WORD(idx); /* a new colour's name */
    s32 whole = idx;

    idx = NARRATOR_SOUND(idx);
    if (g_coop_test_sounds) {
        host_log("sound test: %X vol %d pri %d %s %.1f, bank %s\n", (int)idx, (int)vol, (int)pri, pos ? "at" : "everywhere",
                 pos ? net_listen_distance(pos) : 0.0f, AudioData->entries[idx >> 16].handle ? "here" : "MISSING");
    }
#endif

    handle = 0;
    old = audQueMod;
    if (AudioLoading == 0 && AudioBusy >= 0) {
        off = AudioData->entries[idx >> 16].handle;
        if (off == 0 || off == 0xFFFF) {
            if (off == 0) {
                bank = idx >> 16;
                Errorf("AUDIO: BANK %s NOT LOADED. SOUND:%s\n", AudioData->entries[bank].file,
                            &AudioData->sounds[(idx & 0xFFF) + AudioData->entries[bank].index]);
                AudioData->entries[bank].handle = 0xFFFF;
            }
            return 0;
        }
        off = (idx & 0xFFF) + off;
        if (track >= 0) {
            prio = track & 0x1FFF;
            prio |= 0x8000;
        } else {
            prio = pri;
        }
        audQueMod = 1;
        vol = (vol * volSFX) >> 8;
        if (mono_flag != 0) {
            pan = 0x7F;
        }
        buf[0] = off;
        buf[1] = (vol << 16) | (pan & 0xFFFF);
        buf[2] = prio;
        i = EmptyTempTrack();
        if (i >= 0 && NO_AUDIO == 0) {
            if (pos != NULL) {
                pan = AudioAng(pos);
            }
            if (++sAudioVoiceSeq > 0x3FFF) {
                sAudioVoiceSeq = 1;
            }
            tempTrackData[i].dcsresp.complete = AudioTrackSet;
            tempTrackData[i].dcsresp.user = &tempTrackData[i].req;
            tempTrackData[i].req.idx = idx;
            tempTrackData[i].req.vol = vol;
            tempTrackData[i].req.pos = (s32)(sptr)pos; /* nobody reads it */
            tempTrackData[i].req.pan = pan;
            tempTrackData[i].req.pri = pri;
            tempTrackData[i].req.tid = sAudioVoiceSeq;
            handle = tempTrackData[i].req.tid;
#ifdef PLATFORM_PC
            /* tunes have priority 1 and a bank of their own; the volume bars' test sounds (also 1) are in bank 0 */
            pc_bank_tune = pri == 1 && (idx >> 16) != 0;
            pc_bank_word = word;
#endif
            if (aud_mput_cb(buf, 3, &tempTrackData[i].dcsresp) <= 0) {
                AudioErr |= 2;
                tempTrackData[i].req.pri = 0;
                tempTrackData[i].req.tid = 0;
            }
#ifdef PLATFORM_PC
            pc_bank_tune = 0;
            pc_bank_word = 0;
#endif
        }
        if (old == 0) {
            audQueMod = 0;
        }
    } else if (track < 0 && pos == NULL) {
#ifdef PLATFORM_PC
        idx = whole;
#endif
        AudioAnyQueAdd4(0, idx, vol, pan, pri, -1.0f, 2.0f);
    }
    return handle;
}

void AudioTrackInit(void) {
    CH_INFO *p;
    s32 i;
    for (i = 0; i < 12; i++) {
        audioTrackData[i].pri = 0;
    }
    for (i = 0; i < 32; i++) {
        tempTrackData[i].req.pri = 0;
    }
    for (i = 0; i < 4; i++) {
        DcsLoadData[i].req.pidx = -1;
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

u16 AudioSFX(s32 idx, f32 *pos, s32 svol, s32 pri) {
    s32 pan;

    if ((game_mode & 0x8000) && attract_audio_flag == 0) {
        return 0;
    }
    if (idx < 0) {
        return 0;
    }
    pan = AudioAngCopy(pos);
#ifdef PLATFORM_PC
    svol = svol * pc_sound_mul(pos, 0);
    if (svol <= 0) {
        return 0;
    }
#endif
    return AudioTrack4(-1, idx, svol, pos, pan, pri);
}

u16 AudioSFX2(s32 idx, s32 pan, s32 svol, s32 pri) {
    if ((game_mode & 0x8000) && attract_audio_flag == 0) {
        return 0;
    }
    if (idx < 0) {
        return 0;
    }
    return AudioTrack4(-1, idx, svol, 0, pan, pri);
}

u16 AudioSFX3(s32 idx, f32 *pos, s32 svol, s32 pri) {
    f32 volmul;
    s32 pan;
    s32 v;

    if ((game_mode & 0x8000) && attract_audio_flag == 0) {
        return 0;
    }
    if (idx < 0) {
        return 0;
    }
#ifdef PLATFORM_PC
    volmul = pc_sound_mul(pos, 1);
#else
    volmul = AudioVolMul(pos);
#endif
    if (volmul <= 0.0) {
        return 0;
    }
    pan = AudioAngCopy(pos);
    v = svol * volmul;
    return AudioTrack4(-1, idx, v, pos, pan, pri);
}

u16 AudioFX(s32 idx, s32 svol, s32 pri) {
    return AudioTrack4(-1, idx, svol, 0, 0x7F, pri);
}

u16 AudioLOOP(s32 idx, f32 *pos, s32 svol, s32 pri) {
    if ((game_mode & 0x8000) && attract_audio_flag == 0) {
        return 0;
    }
    return AudioTrack4(-1, idx, svol, pos, AudioAngCopy(pos), pri);
}

void audio_stop_all(void) {
    audQueMod = 1;
    aud_stop_all_sounds();
    AudioQueEmptyCopy();
    AudioTrackKill(0x1FFF);
    AudioTrackInit();
    audQueMod = 0;
}

/* AudioQueUpdate, AudioQueEmpty, AudioAnyQueAdd4 and AudioQueAdd4 take Xbox
 * AUDIO.OBJ names by body and relative size (Xbox 0x11A, 0x3A, 0x210, 0x29):
 * they run, empty and fill the audioQue/audQuePos/audQueEndtime queues, and
 * AudioQueAdd4 is the queue-0 wrapper of AudioAnyQueAdd4. */
s32 AudioQueUpdate(void) {
    int mode;
    int did = 0;

    if (NO_AUDIO != 0) {
        return 0;
    }
    if (AudioLoading == 0 && audQueMod == 0) {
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
                    AudioTrack4(-1, slots[0].idx, slots[0].vol, 0, slots[0].pan, slots[0].pri);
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

s32 AudioStillPlaying(s32 dtime) {
    s32 i;

    WDOG = 0;
    if (NO_AUDIO != 0) {
        return 0;
    }
    aud_poll(1.0f);
    if (AudioQueUpdate() != 0) {
        AudioPlayTimeout += dtime;
        if (AudioPlayTimeout > 50000000) {
            Errorf("Audio Play Timeout");
            AudioPlayError++;
            return 0;
        }
        return 1;
    }
    for (i = 0; i < 12; i++) {
        audiotrackdata *p = &audioTrackData[i];
        f32 endtime = p->endtime;
        /* Time is read through a volatile cast here: a plain read changes the code */
        if (p->idx != 0 && endtime > 0.0f && (*(volatile f32 *)&Time) < endtime) {
            break;
        }
    }
    AudioPlayTimeout = 0;
    return 0;
}

void AudioQueEmpty(void) {
    s32 wasBusy;

    wasBusy = audQueMod;
    audQueMod = 1;
    audQuePos[0] = 0;
    audQuePos[1] = 0;
    audQueEndtime[0] = 0.0f;
    audQueEndtime[1] = 0.0f;
    audQueLine = 0;
    if (wasBusy == 0) {
        audQueMod = 0;
    }
}

f32 AudioAnyQueAdd4(s32 que, s32 idx, s32 vol, s32 pan, s32 pri, f32 len, f32 maxdt) {
    AudioQueEntry *slots;
    SndHeader *b0;
    f32 sum;
    s32 snd;
    s32 i;
    s32 *count;
    s32 n;
    s32 old;
#ifdef PLATFORM_PC
    s32 whole = idx;

    idx = NARRATOR_SOUND(idx);
#endif

    old = audQueMod;
    if ((game_mode & 0x8000) && attract_audio_flag == 0) {
        return 0.0f;
    }
    count = &audQuePos[que];
    if (*count >= 16) {
        return 0.0f;
    }
    n = *count;
    if (n > 0) {
        sum = audQueEndtime[que];
        if (0.0 == sum) {
            sum = (f32)*(volatile u32*)&pbLoad + audioQue[que][0].duration;
        }
        slots = audioQue[que];
        for (i = 1; i < n; i++) {
            sum += slots[i].duration;
        }
        if (maxdt >= 0.0 && sum - (f32)*(volatile u32*)&pbLoad > 60.0f * maxdt) {
            return 0.0f;
        }
    } else {
        sum = (f32)*(volatile u32*)&pbLoad;
    }
    if (idx >= 0) {
        b0 = AudioData;
        snd = (idx & 0xFFF) + b0->entries[idx >> 16].index;
        if (len <= 0.0) {
            len = 60.0f * b0->sounds[snd].len;
#ifdef PLATFORM_PC
            if (NARRATOR_WORD(whole) != 0 && b0->entries[idx >> 16].handle != 0xFFFF) {
                len += 60.0f * pc_bank_word_extra((idx & 0xFFF) + b0->entries[idx >> 16].handle, NARRATOR_WORD(whole));
            }
#endif
        }
        b0->sounds[snd].time = sum;
    }
    audQueMod = 1;
#ifdef PLATFORM_PC
    idx = whole;
#endif
    audioQue[que][n].idx = idx;
    audioQue[que][n].vol = vol;
    audioQue[que][n].pan = pan;
    audioQue[que][n].pri = pri;
    audioQue[que][n].duration = len;
    *count += 1;
    if (old == 0) {
        audQueMod = 0;
    }
    return len;
}

void AudioQueAdd4(s32 idx, s32 vol, s32 pan, s32 pri, f32 len, f32 maxdt) {
    AudioAnyQueAdd4(0, idx, vol, pan, pri, len, maxdt);
}
