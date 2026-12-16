/*
 * game/audio/adstream.c - Midway ADSTREAM streaming-audio layer (GameCube port),
 * text 0x800D6234-0x800D7CFC.  Streams a ".ss" file through a file -> raw ->
 * cooked -> ARAM pipeline and plays it back on AX voices.
 */
#include "types.h"

typedef struct AXPBADPCM {
    u16 a[8][2];
    u16 gain;
    u16 pred_scale;
    u16 yn1;
    u16 yn2;
} AXPBADPCM;

typedef struct AXPBSRC {
    u16 ratioHi;
    u16 ratioLo;
    u16 currentAddressFrac;
    u16 last_samples[4];
} AXPBSRC;

typedef struct AXPBADDR {
    u16 loopFlag;
    u16 format;
    u16 loopAddressHi;
    u16 loopAddressLo;
    u16 endAddressHi;
    u16 endAddressLo;
    u16 currentAddressHi;
    u16 currentAddressLo;
} AXPBADDR;

typedef struct AXVPB {
    u8 pad0[0x1A6];
    AXPBADDR addr;
} AXVPB;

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

typedef struct ARQRequest {
    u8 data[0x20];
} ARQRequest;

/* .sbss (reverse definition order) */
void *gAdsArqCallback;
s32 sShortenedHalfVoiceLoop;
s32 sShortenedSizeVoiceLoop;
u32 flagGOD;
u32 halfVoiceLoop;
u32 sizeVoiceLoop;
s32 gAddrSpuTop;
s32 gAddrSpuNext;
s32 gAdsVoiceId;
s32 gBuf_z;
void *gBuf;
volatile u8 gAdsArqDone;
extern s32 sConfig;
/* .bss */
ADSTREAM gADS[1];
ARQRequest gAdsArqRequest[2];
extern AXVPB *sVoice[14];

extern void *AllocMem(u32 size);
extern s32 FileBufClose(void *file);
extern s32 FileBufOpen(void *file);
extern void *FileBufStart(s32 desc);
extern void FileBufSeek(void *file, s32 offset, s32 mode);
extern s32 FileBufGet(void *file, void *dst, s32 size);
extern void FileBufReopen(void *file);
extern void dcsSetStreamFlag(void *stream, s32 looping);
extern void dcsMemTryLock(u32 addr, s32 voice, void *cb, s32 arg3);
extern s32 dcsMemLockOwner(s32, s32);
extern void dcsVoiceSetMaster(s32 channel, u32 left, u32 right);
extern void sndVoiceSetVolume(AXVPB *voice, s32 volume);
extern void *memset(void *, int, unsigned long);
extern void *memcpy(void *, const void *, unsigned long);
extern int strncmp(const char *, const char *, unsigned long);
extern int printf(const char *format, ...);
extern void DCFlushRange(void *addr, u32 nBytes);
extern void ARQPostRequest(void *req, u32 a, u32 b, u32 c, u32 src, u32 dst, u32 len, void *cb);
extern void AXSetVoiceAdpcmLoop(AXVPB *voice, void *p);
extern void AXSetVoiceAdpcm(AXVPB *, AXPBADPCM *);
extern void AXSetVoiceSrc(AXVPB *, AXPBSRC *);
extern void AXSetVoiceAddr(AXVPB *, AXPBADDR *);
extern void AXSetVoiceSrcType(AXVPB *, s32);
extern void AXSetVoiceType(AXVPB *, s32);
extern void AXSetVoiceState(AXVPB *, s32);

s32 _AdsThread(void);
s32 AdsStart(ADSTREAM *stream);
s32 adsFeed(ADSTREAM *stream);
void adsArqDone(void);
s32 adsLockCallback(s32 command);
void AdsSetVolumeDirect(ADSTREAM *stream, u32 volume);
s32 adsMoveCookedToSpu(ADSTREAM *stream);
s32 adsMoveRawToCooked(ADSTREAM *stream);
s32 adsMoveFileToRaw(ADSTREAM *stream);
s32 AdsParseHeader(ADSTREAM *stream, AdsHeader *header, AdsBody *body);

/* 0x800D6234 */
void adsPoll(void) {
    ADSTREAM *s;
    AXPBADDR *p;
    u32 v;
    s32 r;

    if (flagGOD & 0x2000) {
        s = &gADS[0];
        p = &sVoice[13]->addr;
        v = (p->currentAddressHi << 16) + p->currentAddressLo;
        if (s->hd.format == 0x20) {
            v >>= 1;
            r = v >= s->spuReadBase + halfVoiceLoop;
        } else {
            v <<= 1;
            r = v >= s->spuReadBase + sShortenedHalfVoiceLoop;
        }
        if (s->refillState != r || s->loopCount != 0) {
            gAdsVoiceId = 13;
            _AdsThread();
        }
    }
}

/* 0x800D62F0 */
s32 adsMoveCookedToSpu(ADSTREAM *s) {
    s32 ret = 0;
    u32 i;
    u32 len;
    u8 *src;
    u32 dst;
    u8 pad[8];
    u16 loop[3];

    if (s->ringWrite < halfVoiceLoop && (s->fileRemaining > 0 || s->ringRead > 0)) {
        if (s->status != 0) {
            u32 vol;
            printf("DCSERROR: ");
            printf("SPU UNDERRUN, loop-glitch likely\n");
            dcsMemTryLock(s->spuReadBase + s->refillState * halfVoiceLoop, s->voice[0], adsLockCallback, 0);
            flagGOD |= 1 << s->voice[0];
            vol = s->vol;
            AdsSetVolumeDirect(s, 0);
            s->vol = vol;
            s->mode |= 0x80;
        }
    } else {
        src = s->cookedPtr;
        if (s->hd.format >= 0x20) {
            dst = s->spuReadBase + s->refillState * halfVoiceLoop;
        } else {
            dst = s->spuReadBase + s->refillState * sShortenedHalfVoiceLoop;
        }
        len = s->ringWrite;
        for (i = 0; i < s->hd.channels; i++) {
            if (s->refillState == 0) {
                loop[0] = *src;
                loop[1] = 0;
                loop[2] = 0;
                AXSetVoiceAdpcmLoop(sVoice[s->voice[i]], loop);
            }
            DCFlushRange(src, len);
            gAdsArqCallback = NULL;
            if (i == s->hd.channels - 1) {
                gAdsArqCallback = adsArqDone;
            }
            ARQPostRequest(&gAdsArqRequest[i], 0, 0, 1, (u32)src, dst, len, gAdsArqCallback);
            src += halfVoiceLoop;
            dst += sizeVoiceLoop;
        }
        if (s->status != 0) {
            u32 addr;
            if (s->mode & 0x80) {
                u32 vol = s->vol;
                s->mode &= ~0x80;
                AdsSetVolumeDirect(s, vol);
            }
            addr = dst - sizeVoiceLoop;
            if (s->ringWrite < halfVoiceLoop) {
                addr = s->ringWrite + addr;
                addr -= 0x10;
            }
            dcsMemTryLock(addr, s->voice[i - 1], adsLockCallback, 0);
            flagGOD |= 0x2000;
        }
        s->ringWrite = 0;
        ret = 1;
        s->refillState = !s->refillState;
    }
    return ret;
}

/* 0x800D657C */
void adsArqDone(void) {
    gAdsArqDone = 1;
}

/* 0x800D6588 */
s32 adsMoveRawToCooked(ADSTREAM *p) {
    u32 n;
    u8 *end;
    u32 blk;
    u8 *dst;
    u8 *d;
    u8 *src;
    u8 *dstEnd;
    u32 i;
    s32 cnt;
    s32 skipped;
    s32 limit;
    u32 part;
    s32 avail;
    u32 rem;
    s32 k;
    u8 *q;

    n = (p->hd.channels > 1) ? p->hd.channels : 1;
    avail = p->ringRead;
    skipped = 0;
    src = p->ringPtr;
    rem = halfVoiceLoop - p->ringWrite;
    blk = p->hd.sizeBlock;
    end = p->buffer + p->ringSize;
    dst = p->cookedPtr + p->ringWrite;
    cnt = ((u32)(avail / (s32)n) < rem) ? avail / (s32)n : rem;
    if (cnt < halfVoiceLoop && p->ringWrite != halfVoiceLoop) {
        src = p->ringPtr;
    }
    if (blk != 0) {
        cnt -= cnt % blk;
    } else if (p->loopMarker != NULL) {
        if (src > p->loopMarker) {
            blk = p->loopMarker + p->ringSize - src;
        } else {
            blk = p->loopMarker - src;
        }
        if (blk > cnt) {
            blk = cnt;
        }
    } else {
        blk = cnt;
    }
    limit = avail / (s32)n - cnt;
    dstEnd = dst + cnt;
    while (dst < dstEnd) {
        if (blk == 0) {
            cnt = dstEnd - dst;
            break;
        }
        d = dst;
        for (i = 0; i < p->hd.channels; i++) {
            if (src + blk > end) {
                part = end - src;
                memcpy(d, src, part);
                memcpy(d + part, p->buffer, blk - part);
            } else {
                memcpy(d, src, blk);
            }
            src += blk;
            d += halfVoiceLoop;
            if (src >= end) {
                src -= p->ringSize;
            }
        }
        if (p->loopMarker != src) {
            dst += blk;
            continue;
        }
        p->loopMarker = (u8 *)(k = 0);
        if (p->hd.sizeBlock != 0) {
            if (dst - p->cookedPtr >= 0x10) {
                for (k = 0; k < (s32)i; k++) {
                    d -= halfVoiceLoop;
                }
            }
            skipped += blk;
            if (limit < skipped) {
                dstEnd -= blk;
                cnt -= blk;
            }
            continue;
        }
        for (d = dst + blk - 0xF; d > dst; d -= 0x10) {
            k += 0x10;
        }
        skipped += k;
        if (limit < skipped) {
            dstEnd -= k;
            cnt -= k;
        }
        dst = d - 1;
        blk = dstEnd - dst;
    }
    if (cnt >= 0x10) {
        q = dst;
        for (i = 0; i < p->hd.channels; i++) {
            q += halfVoiceLoop;
        }
    }
    k = n * (cnt + skipped);
    p->ringRead -= k;
    p->ringPtr += k;
    if (p->ringPtr >= end) {
        p->ringPtr -= p->ringSize;
    }
    p->ringWrite += cnt;
    return cnt;
}

/* 0x800D683C */
s32 adsMoveFileToRaw(ADSTREAM *s) {
    s32 ret;
    s32 n;

    ret = !s->fileRemaining;
    if (ret) {
        if (s->endCount == 0 && (s->mode & 2)) {
            if (s->hd.format == 0x20) {
                FileBufSeek(s->file, ((u32)(s->hd.channels * 0xC0) >> 1) + 0x28, 0);
            } else {
                FileBufSeek(s->file, 0x28, 0);
            }
            s->fileRemaining += s->bd.size;
        }
    } else {
        if (s->ringRead > 0) {
            memcpy(s->buffer, s->ringPtr, s->ringRead);
            if (s->loopMarker != NULL) {
                s->loopMarker -= s->ringPtr - s->buffer;
            }
        }
        if ((u32)s->ringRead != (u32)(s->ringSize - sizeVoiceLoop)) {
            ret = 0;
        }
        s->ringPtr = s->buffer;
        n = (s->ringSize - s->ringRead < s->fileRemaining) ? s->ringSize - s->ringRead : s->fileRemaining;
        n = FileBufGet(s->file, s->ringPtr + s->ringRead, n);
        s->fileRemaining -= n;
        s->ringRead += n;
        if (s->ringRead != s->ringSize) {
            ret = 0;
        }
        if (s->fileRemaining == 0) {
            s->loopMarker = s->ringPtr + s->ringRead;
        }
    }
    return ret;
}

/* 0x800D69B8 */
s32 adsFeed(ADSTREAM *s) {
    s32 ret;
    u32 prev;
    s32 pos;
    s32 *buf;

    ret = 0;
    adsMoveCookedToSpu(s);
    if (s->file != NULL) {
        adsMoveFileToRaw(s);
    }
    prev = (u32)s->loopMarker;
    adsMoveRawToCooked(s);
    pos = s->fileRemaining;
    if (pos <= 0 && s->ringRead <= 0) {
        ret = 1;
    } else if (prev != 0 && (u32)s->loopMarker == 0) {
        ret = 1;
    }
    buf = (s32 *)s->file;
    if (buf != NULL && (pos & ~0xF) != ((buf[3] + buf[5]) & ~0xF) && (s->mode & 0x80)) {
        s->loopCount++;
        s->ringWrite = 0;
    }
    return ret;
}

static inline void adsResume(ADSTREAM *s) {
    u32 n;
    u32 vol = s->vol;

    s->mode &= ~0x80;
    AdsSetVolumeDirect(s, vol);
    for (n = 0; n < s->hd.channels; n++) {
        while (gAdsArqDone == 0) {
        }
        AXSetVoiceState(sVoice[s->voice[n]], 1);
    }
}

static inline void adsPause(ADSTREAM *s) {
    u32 n;
    u32 vol;

    for (n = 0; n < s->hd.channels; n++) {
        AXSetVoiceState(sVoice[s->voice[n]], 0);
    }
    vol = s->vol;
    AdsSetVolumeDirect(s, 0);
    s->vol = vol;
    s->mode |= 0x80;
}

static inline void adsClearId(void) {
    s32 none = -1;

    gAdsVoiceId = none;
}

/* 0x800D6A8C */
s32 _AdsThread(void) {
    ADSTREAM *s;
    s32 r;
    s32 j;
    s32 id;

    s = NULL;
    id = gAdsVoiceId;
    adsClearId();
    for (j = 0; j < 1; j++) {
        u32 i;

        for (i = 0; i < 2; i++) {
            if (id == gADS[j].voice[i]) {
                s = &gADS[j];
                break;
            }
        }
        if (s != NULL) {
            break;
        }
    }
    if (s == NULL) {
        return 0;
    }
    switch (s->status) {
    case 0x2000:
        r = dcsMemLockOwner(0, 0);
        if (s->keyCount != 0) {
            s->keyCount = 0;
            s->status = 0x1000;
            if (s->endCount != 0) {
                s->endCount = 0;
            } else {
                adsResume(s);
            }
            flagGOD |= 0x2000;
            dcsMemLockOwner(0, 1);
            adsFeed(s);
        } else {
            dcsMemLockOwner(0, r);
        }
        break;
    case 0x1000:
        dcsMemLockOwner(0, 0);
        flagGOD &= ~0x2000;
        if (s->volDirty != 0) {
            s->volDirty = 0;
            AdsSetVolumeDirect(s, s->vol);
        }
        if (s->loopCount != 0) {
            s->loopCount = 0;
            if (s->endCount != 0) {
                gAddrSpuNext -= sizeVoiceLoop * s->hd.channels;
                s->status = 0;
                AdsStart(s);
            } else {
                s->status = 0x2000;
                adsPause(s);
                sConfig = 0;
            }
        } else {
            if (s->endCount != 0) {
                s->fileRemaining = 0;
                s->ringRead = 0;
            }
            if (adsFeed(s) != 0) {
                if (s->endCount == 0 && (s->mode & 2)) {
                    sConfig = 3;
                } else {
                    flagGOD &= ~0x2000;
                    if (s->endCount == 0) {
                        sConfig = 0;
                    }
                    s->loopCount++;
                }
            }
            flagGOD |= 0x2000;
            dcsMemLockOwner(0, 1);
        }
        break;
    }
    return 0;
}

/* 0x800D6D80 */
s32 AdsGetStatus(ADSTREAM *s) {
    return s->status;
}

s32 AdsGetMode(ADSTREAM *s) {
    if (s != NULL) {
        return s->mode;
    }
    return 0;
}

static inline void adsMarkVol(ADSTREAM *s, u32 vol) {
    if (s != NULL) {
        s->volDirty = 1;
        s->vol = vol;
    }
}

void AdsSetMode(ADSTREAM *s, u32 mode) {
    if (s != NULL) {
        s->mode &= 0xFFF0;
        s->mode &= 0xFF0F;
        s->mode |= mode;
        adsMarkVol(s, s->vol);
    }
}

/* 0x800D6DE8 */
void AdsSetVolumeDirect(ADSTREAM *s, u32 vol) {
    u32 t;
    if (s != NULL) {
        s->vol = vol;
        if ((s->mode & 0x80) == 0) {
            if (s->hd.channels == 2) {
                if (s->mode & 0x10) {
                    t = ((vol >> 16) * 0x2D40) >> 14;
                    dcsVoiceSetMaster(s->voice[0], t, t);
                    t = ((vol & 0xFFFF) * 0x2D40) >> 14;
                    dcsVoiceSetMaster(s->voice[1], t, t);
                } else {
                    dcsVoiceSetMaster(s->voice[0], vol >> 16, 0);
                    dcsVoiceSetMaster(s->voice[1], 0, vol & 0xFFFF);
                }
                sndVoiceSetVolume(sVoice[s->voice[0]], 0);
                sndVoiceSetVolume(sVoice[s->voice[1]], 0x7F);
            } else if (s->hd.channels == 1) {
                s32 v = (s32)((((vol >> 16) + (vol & 0xFFFF)) >> 1) * 0x2D40) >> 14;
                dcsVoiceSetMaster(s->voice[0], v, v);
                sndVoiceSetVolume(sVoice[s->voice[0]], 0x40);
            }
        }
    }
}

/* 0x800D6F18 */
void AdsSetVolume(ADSTREAM *s, u32 vol) {
    adsMarkVol(s, vol);
}

/* 0x800D6F30 */
void adsInitFromHeader(ADSTREAM *s) {
    AXPBADDR a;
    AXPBSRC pitch;
    AXPBADPCM adpcm;
    u32 start;
    u32 end;
    s32 voice;
    u32 addr;
    u32 i;
    f32 f;
    s32 j;

    addr = s->spuReadBase;
    voice = 13;
    for (i = 0; i < s->hd.channels; i++) {
        if (s->hd.format >= 32) {
            f = ((s->hd.rate << 12) / 48000 * 48000) >> 12;
        } else {
            f = ((s->hd.rate << 12) / 48000 * 12000) >> 12;
        }
        if (s->hd.format == 32) {
            for (j = 0; j < 8; j++) {
                adpcm.a[j][0] = s->ADPCMInfo[i].Coefficients[j * 2];
                adpcm.a[j][1] = s->ADPCMInfo[i].Coefficients[j * 2 + 1];
            }
            adpcm.gain = s->ADPCMInfo[i].Gain;
            adpcm.pred_scale = s->ADPCMInfo[i].Pred_Scale;
            adpcm.yn1 = s->ADPCMInfo[i].YMinus1;
            adpcm.yn2 = s->ADPCMInfo[i].YMinus2;
            AXSetVoiceAdpcm(sVoice[voice], &adpcm);
            start = addr * 2 + 2;
            end = (addr + sizeVoiceLoop) * 2 - 1;
            a.loopFlag = 1;
            a.format = 0;
        } else {
            end = (addr + sShortenedSizeVoiceLoop) >> 1;
            start = addr >> 1;
            a.loopFlag = 1;
            a.format = 10;
        }
        f /= 32000.0f;
        pitch.ratioHi = (s32)f;
        f -= (s32)f;
        pitch.ratioLo = 65536.0 * f;
        pitch.currentAddressFrac = 0;
        pitch.last_samples[0] = 0;
        pitch.last_samples[1] = 0;
        pitch.last_samples[2] = 0;
        pitch.last_samples[3] = 0;
        AXSetVoiceSrc(sVoice[voice], &pitch);
        a.loopAddressHi = start >> 16;
        a.loopAddressLo = start;
        a.endAddressHi = end >> 16;
        a.endAddressLo = end;
        a.currentAddressHi = start >> 16;
        a.currentAddressLo = start;
        AXSetVoiceAddr(sVoice[voice], &a);
        AXSetVoiceSrcType(sVoice[voice], 1);
        AXSetVoiceType(sVoice[voice], 1);
        s->voice[i] = voice;
        voice--;
        addr += sizeVoiceLoop;
    }
}

/* 0x800D719C */
s32 AdsKeyVoices(ADSTREAM *s) {
    s32 ret = -1;

    if (s->status == 0x1000) {
        s->keyCount = 0;
        ret = 0;
        s->endCount = 0;
        s->loopCount++;
    }
    return ret;
}

/* 0x800D71D0 */
s32 adsUpdateStream(ADSTREAM *s) {
    s32 ret;

    ret = 0;
    if (s == NULL) {
        return 0;
    }
    switch (s->status) {
    case 0x1000:
        if (s->endCount != 0) {
            s->keyCount = s->keyCount + 1;
        }
        ret = -1;
        break;
    case 0x0:
        s->keyCount = s->keyCount + 1;
        if (s->endCount == 0) {
            s->loopCount = 0;
        }
        break;
    case 0x2000:
        s->keyCount = s->keyCount + 1;
        if (s->endCount == 0) {
            s->loopCount = 0;
        }
        gAdsVoiceId = 0xD;
        _AdsThread();
        break;
    }
    sConfig = 1;
    return ret;
}

static inline s32 adsAllocSpu(ADSTREAM *s) {
    s32 ret = -1;

    if (gAddrSpuNext + sizeVoiceLoop * s->hd.channels <= gAddrSpuTop && sizeVoiceLoop % s->hd.sizeBlock == 0) {
        s->spuReadBase = gAddrSpuNext;
        gAddrSpuNext += sizeVoiceLoop * s->hd.channels;
        s->ringSize += s->ringUsed;
        s->ringUsed = halfVoiceLoop * s->hd.channels;
        s->ringSize -= s->ringUsed;
        s->cookedPtr = s->buffer + s->ringSize;
        adsInitFromHeader(s);
        s->fileRemaining += s->bd.size;
        ret = s->bd.size;
    }
    return ret;
}

static inline void adsReadHeader(ADSTREAM *s, u8 *dst, s32 size, u8 *end) {
    if (s->ringPtr + size > end) {
        s32 chunk = end - s->ringPtr;
        memcpy(dst, s->ringPtr, chunk);
        memcpy(dst + chunk, s->buffer, size - chunk);
        s->ringPtr -= s->ringSize - size;
        s->ringRead -= size;
    } else {
        memcpy(dst, s->ringPtr, size);
        s->ringPtr += size;
        s->ringRead -= size;
    }
}

/* 0x800D72AC */
/* needs #pragma opt_lifetimes off: without it AdsPutBuffer splits src so the ADPCMInfo header copy uses r25 instead of r27 (and the copy length r27 instead of r31), shifting AdsParseHeader's literal labels ; no pragma-free source found */
#pragma opt_lifetimes off
s32 AdsPutBuffer(ADSTREAM *s, u8 *src, u32 len) {
    u8 *end;
    s32 n;
    s32 err;
    s32 over;
    s32 aligned;
    u8 *wp;
    s32 first;
    s32 saved;
    s32 size;
    s32 unused[2]; // never accessed; the original frame has these 8 extra bytes

    err = 0;
    end = s->buffer + s->ringSize;
    wp = s->ringPtr + s->ringRead;
    if (wp > end) {
        wp -= s->ringSize;
    }
    first = end - wp;
    over = s->ringRead + len - s->ringSize;
    if (len >= s->fileRemaining && (s32)s->fileRemaining > 0) {
        printf("DCS: ");
        printf("AdsPutBuffer EOF -- %d bytes UNSENT\n", len - s->fileRemaining);
        n = s->fileRemaining;
        aligned = (n + 15) & ~15;
    } else {
        if (over > 0) {
            len -= over;
        }
        aligned = len & ~15;
        if (over > 0) {
            printf("DCSERROR: ");
            printf("AdsPutBuffer overrun! %d bytes UNSENT\n", len - aligned);
        }
        n = aligned;
        len = aligned;
    }
    if (aligned > 0) {
        if (aligned > first) {
            memcpy(wp, src, first);
            memcpy(s->buffer, src + first, aligned - first);
        } else {
            memcpy(wp, src, aligned);
        }
    }
    s->ringRead += n;
    s->fileRemaining -= n;
    s->loopMarker = s->ringPtr + s->ringRead;
    if (s->loopMarker > s->buffer + s->ringSize) {
        s->loopMarker -= s->ringSize;
    }
    if (s->fileRemaining + 0x28 <= 0) {
        s->fileRemaining += 0x28;
        src = (u8 *)&s->hd;
        adsReadHeader(s, src, 0x28, end);
        size = (u32)(s->hd.channels * 0xC0) / 2;
        src = (u8 *)s->ADPCMInfo;
        s->fileRemaining += size;
        adsReadHeader(s, src, size, end);
        saved = s->hd.format;
        s->hd.format = 0x10;
        err = AdsParseHeader(s, &s->hd, &s->bd);
        s->hd.format = saved;
        if (err < 0) {
            len = err;
        } else {
            s32 res = adsAllocSpu(s);

            err = res;
            if (res < 0) {
                len = res;
            }
        }
    }
    if (n > 0 && err >= 0) {
        switch (s->status) {
        case 0:
            if (adsMoveRawToCooked(s) == 0) {
                adsMoveCookedToSpu(s);
                adsMoveRawToCooked(s);
                s->status = 0x2000;
            }
            break;
        case 0x2000:
            adsMoveRawToCooked(s);
            break;
        }
    }
    return len;
}

/* 0x800D76A4 */
s32 AdsStart(ADSTREAM *s) {
    s32 ret = -1;

    if (s->file != NULL) {
        FileBufReopen(s->file);
        if (s->status == 0x1000) {
            ret = 0;
        } else if (s->status == 0) {
            gAdsArqDone = 0;
            if (FileBufGet(s->file, &s->hd, 0x28) == 0x28) {
                s->fileRemaining = 0;
                if (AdsParseHeader(s, &s->hd, &s->bd) >= 0 && adsAllocSpu(s) >= 0) {
                    if (s->endCount == 0) {
                        s->refillState = 0;
                    }
                    if (s->ringWrite == 0) {
                        adsFeed(s);
                    }
                    adsFeed(s);
                    s->status = 0x2000;
                    if (s->keyCount != 0) {
                        gAdsVoiceId = 0xD;
                        _AdsThread();
                    }
                    ret = 0;
                }
            }
        }
    }
    return ret;
}

/* 0x800D7848 */
void AdsClose(ADSTREAM *s) {
    if (s->file != NULL) {
        FileBufClose(s->file);
        s->file = NULL;
    }
    s->ringSize += s->ringUsed;
    s->ringUsed = 0;
    gAddrSpuNext -= sizeVoiceLoop * s->hd.channels;
}

/* 0x800D78B8 */
s32 AdsOpen(ADSTREAM *s, s32 arg1) {
    s32 ret = -1;

    if (s->file != NULL) {
        if (FileBufOpen(s->file) >= 0) {
            if (s->status == 0x2000) {
                flagGOD &= ~0x2000;
                s->status = 0;
                gAddrSpuNext -= sizeVoiceLoop * s->hd.channels;
            } else {
                s->endCount++;
            }
            ret = 1;
        }
    } else {
        s->file = FileBufStart(arg1);
        if (s->file != NULL) {
            dcsSetStreamFlag(s->file, 1);
            ret = 1;
        }
    }
    return ret;
}

/* 0x800D7974 */
s32 AdsDelete(ADSTREAM *s) {
    s32 ret = 0;

    if (s->buffer == NULL) {
        ret = -1;
    }
    flagGOD &= ~0x2000;
    memset(s, 0, sizeof(ADSTREAM));
    return ret;
}

/* 0x800D79C8 */
ADSTREAM *AdsNew(s32 size) {
    ADSTREAM *result = 0;
    ADSTREAM *s = &gADS[0];
    s32 limit;
    s32 count;

    flagGOD &= ~0x2000;
    limit = sizeVoiceLoop * 4;
    count = 0;
    if (s->buffer != 0) {
        count = 1;
    }
    if (count < 1 && size >= limit) {
        memset(s, 0, sizeof(ADSTREAM));
        if (size > gBuf_z) {
            if (gBuf != 0) {
                gBuf_z = size;
                s->buffer = gBuf;
            }
        } else {
            s->buffer = gBuf;
        }
        if (s->buffer != 0) {
            s->ringSize = size;
            result = s;
            s->ringPtr = s->buffer;
            s->ringWrite = 0;
            s->ringRead = 0;
            s->file = 0;
        }
    }
    return result;
}

/* 0x800D7AA4 */
void AdsAllocBuffer(void) {
    gBuf = AllocMem(0x40000);
}

/* 0x800D7ACC */
void AdsQuit(void) {
}

s32 AdsInit(s32 arg0, s32 arg1, s32 arg2) {
    sizeVoiceLoop = arg1;
    gAddrSpuNext = arg0;
    gAddrSpuTop = arg0 + arg1 * arg2;
    halfVoiceLoop = sizeVoiceLoop >> 1;
    sShortenedHalfVoiceLoop = (halfVoiceLoop >> 4) * 0xE;
    sShortenedSizeVoiceLoop = sShortenedHalfVoiceLoop << 1;
    return 1;
}

/* 0x800D7B14 */
s32 adsLockCallback(s32 arg0) {
    gAdsVoiceId = arg0;
    _AdsThread();
    return 1;
}

/* 0x800D7B3C */
#define SWAP32(x) (((x) << 24) | (((x) << 8) & 0xFF0000) | (((x) >> 24) & 0xFF) | (((x) >> 8) & 0xFF00))

static inline void IdToTag(char *tag, u32 id) {
    tag[0] = (s8)(id >> 24);
    tag[1] = (id >> 16) & 0xFF;
    tag[2] = (id >> 8) & 0xFF;
    tag[3] = id & 0xFF;
}

s32 AdsParseHeader(ADSTREAM *s, AdsHeader *hdr, AdsBody *body) {
    s32 ret = 0;
    char tag[4];
    char tag2[4];
    u32 v = hdr->id;
    u32 w = body->id;

    IdToTag(tag, v);
    IdToTag(tag2, w);
    if (strncmp(tag, "dhSS", 4) == 0) {
        if (strncmp(tag2, "dbSS", 4) != 0) {
            ret = -1;
        }
    } else if (strncmp(tag, "SShd", 4) == 0) {
        if (strncmp(tag2, "SSbd", 4) != 0) {
            ret = -1;
        } else {
            hdr->size = SWAP32(hdr->size);
            hdr->format = SWAP32(hdr->format);
            hdr->rate = SWAP32(hdr->rate);
            hdr->channels = SWAP32(hdr->channels);
            hdr->sizeBlock = SWAP32(hdr->sizeBlock);
            body->size = SWAP32(body->size);
        }
    } else {
        ret = -1;
    }
    if (hdr->channels != 1 && hdr->channels != 2) {
        ret = -1;
    }
    if (ret < 0) {
        hdr->size = 0;
        hdr->format = 0;
        hdr->rate = 0;
        hdr->channels = 0;
        hdr->sizeBlock = 0;
    }
    if (hdr->format == 0x20) {
        FileBufGet(s->file, s->ADPCMInfo, (hdr->channels * 0xC0) >> 1);
    }
    return ret;
}
