/*
 * code/iop/adstream.c - Midway ADSTREAM streaming-audio layer (GameCube port),
 * text 0x800D6234-0x800D7CFC.  Streams a streams/*.ads file (SShd/SSbd
 * headers, see AdsParseHeader) through a file -> raw -> cooked -> ARAM
 * pipeline and plays it back on AX voices.
 */
#include "types.h"
#include "code/iop/adstream.h"
#include "code/mb/ml_mem.h"
#include "code/iop/mempool.h"
#include "code/iop/intq.h"
#include "code/iop/buffile.h"
#include "code/iop/bank.h"
#include "dolphin/os.h"
#include "dolphin/arq.h"
#include "dolphin/ax.h"
#include "code/game/dcs_ps2.h"
#include "gc/sndvoice.h"
#include "game/libc.h"

/* .sbss (reverse definition order) */
ARQCallback gAdsArqCallback;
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
volatile u8 gAdsArqDone;      /* set by the ARQ callback adsArqDone; spun on */
/* .bss */
ADSTREAM gADS[1];
ARQRequest gAdsArqRequest[2];

s32 _AdsThread(void);
s32 AdsStart(ADSTREAM *ads);
s32 adsFeed(ADSTREAM *ads);
void adsArqDone(u32 request);
s32 adsLockCallback(s32 voiceId);
void AdsSetVolumeDirect(ADSTREAM *ads, u32 vol);
s32 adsMoveCookedToSpu(ADSTREAM *ads);
s32 adsMoveRawToCooked(ADSTREAM *ads);
s32 adsMoveFileToRaw(ADSTREAM *ads);
s32 AdsParseHeader(ADSTREAM *ads, AdsHeader *hd, AdsBody *bd);

/* 0x800D6234 */
void adsPoll(void) {
    ADSTREAM *s;
    AXPBADDR *p;
    u32 v;
    s32 r;

    if (flagGOD & 0x2000) {
        s = &gADS[0];
        p = &sVoice[13]->pb.addr;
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
s32 adsMoveCookedToSpu(ADSTREAM *ads) {
    s32 ret = 0;
    u32 i;
    u32 len;
    u8 *src;
    u32 dst;
    u8 pad[8];
    AXPBADPCMLOOP loop;

    if (ads->ringWrite < halfVoiceLoop && (ads->fileRemaining > 0 || ads->ringRead > 0)) {
        if (ads->status != 0) {
            u32 vol;
            printf("DCSERROR: ");
            printf("SPU UNDERRUN, loop-glitch likely\n");
            spuIntAdd(ads->spuReadBase + ads->refillState * halfVoiceLoop, ads->voice[0], adsLockCallback, 0);
            flagGOD |= 1 << ads->voice[0];
            vol = ads->vol;
            AdsSetVolumeDirect(ads, 0);
            ads->vol = vol;
            ads->mode |= 0x80;
        }
    } else {
        src = ads->cookedPtr;
        if (ads->hd.format >= 0x20) {
            dst = ads->spuReadBase + ads->refillState * halfVoiceLoop;
        } else {
            dst = ads->spuReadBase + ads->refillState * sShortenedHalfVoiceLoop;
        }
        len = ads->ringWrite;
        for (i = 0; i < ads->hd.channels; i++) {
            if (ads->refillState == 0) {
                loop.loop_pred_scale = *src;
                loop.loop_yn1 = 0;
                loop.loop_yn2 = 0;
                AXSetVoiceAdpcmLoop(sVoice[ads->voice[i]], &loop);
            }
            DCFlushRange(src, len);
            gAdsArqCallback = NULL;
            if (i == ads->hd.channels - 1) {
                gAdsArqCallback = adsArqDone;
            }
            ARQPostRequest(&gAdsArqRequest[i], 0, 0, 1, (uptr)src, dst, len, gAdsArqCallback);
            src += halfVoiceLoop;
            dst += sizeVoiceLoop;
        }
        if (ads->status != 0) {
            u32 addr;
            if (ads->mode & 0x80) {
                u32 vol = ads->vol;
                ads->mode &= ~0x80;
                AdsSetVolumeDirect(ads, vol);
            }
            addr = dst - sizeVoiceLoop;
            if (ads->ringWrite < halfVoiceLoop) {
                addr = ads->ringWrite + addr;
                addr -= 0x10;
            }
            spuIntAdd(addr, ads->voice[i - 1], adsLockCallback, 0);
            flagGOD |= 0x2000;
        }
        ads->ringWrite = 0;
        ret = 1;
        ads->refillState = !ads->refillState;
    }
    return ret;
}

/* 0x800D657C */
void adsArqDone(u32 request) {
    gAdsArqDone = 1;
}

/* 0x800D6588 */
s32 adsMoveRawToCooked(ADSTREAM *ads) {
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

    n = (ads->hd.channels > 1) ? ads->hd.channels : 1;
    avail = ads->ringRead;
    skipped = 0;
    src = ads->ringPtr;
    rem = halfVoiceLoop - ads->ringWrite;
    blk = ads->hd.sizeBlock;
    end = ads->buffer + ads->ringSize;
    dst = ads->cookedPtr + ads->ringWrite;
    cnt = ((u32)(avail / (s32)n) < rem) ? avail / (s32)n : rem;
    if (cnt < halfVoiceLoop && ads->ringWrite != halfVoiceLoop) {
        src = ads->ringPtr;
    }
    if (blk != 0) {
        cnt -= cnt % blk;
    } else if (ads->loopMarker != NULL) {
        if (src > ads->loopMarker) {
            blk = ads->loopMarker + ads->ringSize - src;
        } else {
            blk = ads->loopMarker - src;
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
        for (i = 0; i < ads->hd.channels; i++) {
            if (src + blk > end) {
                part = end - src;
                memcpy(d, src, part);
                memcpy(d + part, ads->buffer, blk - part);
            } else {
                memcpy(d, src, blk);
            }
            src += blk;
            d += halfVoiceLoop;
            if (src >= end) {
                src -= ads->ringSize;
            }
        }
        if (ads->loopMarker != src) {
            dst += blk;
            continue;
        }
        ads->loopMarker = (u8 *)(k = 0);
        if (ads->hd.sizeBlock != 0) {
            if (dst - ads->cookedPtr >= 0x10) {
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
        for (i = 0; i < ads->hd.channels; i++) {
            q += halfVoiceLoop;
        }
    }
    k = n * (cnt + skipped);
    ads->ringRead -= k;
    ads->ringPtr += k;
    if (ads->ringPtr >= end) {
        ads->ringPtr -= ads->ringSize;
    }
    ads->ringWrite += cnt;
    return cnt;
}

/* 0x800D683C */
s32 adsMoveFileToRaw(ADSTREAM *ads) {
    s32 ret;
    s32 n;

    ret = !ads->fileRemaining;
    if (ret) {
        if (ads->endCount == 0 && (ads->mode & 2)) {
            if (ads->hd.format == 0x20) {
                FileBufSeek(ads->file, ((u32)(ads->hd.channels * 0xC0) >> 1) + 0x28, 0);
            } else {
                FileBufSeek(ads->file, 0x28, 0);
            }
            ads->fileRemaining += ads->bd.size;
        }
    } else {
        if (ads->ringRead > 0) {
            memcpy(ads->buffer, ads->ringPtr, ads->ringRead);
            if (ads->loopMarker != NULL) {
                ads->loopMarker -= ads->ringPtr - ads->buffer;
            }
        }
        if (ads->ringRead != ads->ringSize - sizeVoiceLoop) {
            ret = 0;
        }
        ads->ringPtr = ads->buffer;
        n = (ads->ringSize - ads->ringRead < ads->fileRemaining) ? ads->ringSize - ads->ringRead : ads->fileRemaining;
        n = FileBufGet(ads->file, ads->ringPtr + ads->ringRead, n);
        ads->fileRemaining -= n;
        ads->ringRead += n;
        if (ads->ringRead != ads->ringSize) {
            ret = 0;
        }
        if (ads->fileRemaining == 0) {
            ads->loopMarker = ads->ringPtr + ads->ringRead;
        }
    }
    return ret;
}

/* 0x800D69B8 */
s32 adsFeed(ADSTREAM *ads) {
    s32 ret;
    uptr prev;
    s32 pos;
    s32 *buf;

    ret = 0;
    adsMoveCookedToSpu(ads);
    if (ads->file != NULL) {
        adsMoveFileToRaw(ads);
    }
    prev = (uptr)ads->loopMarker;
    adsMoveRawToCooked(ads);
    pos = ads->fileRemaining;
    if (pos <= 0 && ads->ringRead <= 0) {
        ret = 1;
    } else if (prev != 0 && ads->loopMarker == 0) {
        ret = 1;
    }
    buf = (s32 *)ads->file;
    if (buf != NULL && (pos & ~0xF) != ((buf[3] + buf[5]) & ~0xF) && (ads->mode & 0x80)) {
        ads->loopCount++;
        ads->ringWrite = 0;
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
        r = spuIntEnable(0, 0);
        if (s->keyCount != 0) {
            s->keyCount = 0;
            s->status = 0x1000;
            if (s->endCount != 0) {
                s->endCount = 0;
            } else {
                adsResume(s);
            }
            flagGOD |= 0x2000;
            spuIntEnable(0, 1);
            adsFeed(s);
        } else {
            spuIntEnable(0, r);
        }
        break;
    case 0x1000:
        spuIntEnable(0, 0);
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
            spuIntEnable(0, 1);
        }
        break;
    }
    return 0;
}

/* 0x800D6D80 */
u32 AdsGetStatus(ADSTREAM *ads) {
    return ads->status;
}

u32 AdsGetMode(ADSTREAM *ads) {
    if (ads != NULL) {
        return ads->mode;
    }
    return 0;
}

static inline void adsMarkVol(ADSTREAM *s, u32 vol) {
    if (s != NULL) {
        s->volDirty = 1;
        s->vol = vol;
    }
}

void AdsSetMode(ADSTREAM *ads, u32 mode) {
    if (ads != NULL) {
        ads->mode &= 0xFFF0;
        ads->mode &= 0xFF0F;
        ads->mode |= mode;
        adsMarkVol(ads, ads->vol);
    }
}

/* 0x800D6DE8 */
void AdsSetVolumeDirect(ADSTREAM *ads, u32 vol) {
    u32 t;
    if (ads != NULL) {
        ads->vol = vol;
        if ((ads->mode & 0x80) == 0) {
            if (ads->hd.channels == 2) {
#ifdef PLATFORM_PC
                /* SetChannelVolume only uses its left level (the PS2 SPU's L/R pair became one master volume), so
                   the (0, right) call muted the right channel in stereo, and mono kept both voices panned hard
                   left/right: stereo music came out lopsided and "mono" was stereo. Each voice gets its own
                   level; mono centres both. */
                if (ads->mode & 0x10) {
                    t = ((vol >> 16) * 0x2D40) >> 14;
                    SetChannelVolume(ads->voice[0], t, t);
                    t = ((vol & 0xFFFF) * 0x2D40) >> 14;
                    SetChannelVolume(ads->voice[1], t, t);
                    sndVoiceSetVolume(sVoice[ads->voice[0]], 0x40);
                    sndVoiceSetVolume(sVoice[ads->voice[1]], 0x40);
                } else {
                    SetChannelVolume(ads->voice[0], vol >> 16, vol >> 16);
                    SetChannelVolume(ads->voice[1], vol & 0xFFFF, vol & 0xFFFF);
                    sndVoiceSetVolume(sVoice[ads->voice[0]], 0);
                    sndVoiceSetVolume(sVoice[ads->voice[1]], 0x7F);
                }
#else
                if (ads->mode & 0x10) {
                    t = ((vol >> 16) * 0x2D40) >> 14;
                    SetChannelVolume(ads->voice[0], t, t);
                    t = ((vol & 0xFFFF) * 0x2D40) >> 14;
                    SetChannelVolume(ads->voice[1], t, t);
                } else {
                    SetChannelVolume(ads->voice[0], vol >> 16, 0);
                    SetChannelVolume(ads->voice[1], 0, vol & 0xFFFF);
                }
                sndVoiceSetVolume(sVoice[ads->voice[0]], 0);
                sndVoiceSetVolume(sVoice[ads->voice[1]], 0x7F);
#endif
            } else if (ads->hd.channels == 1) {
                s32 v = (s32)((((vol >> 16) + (vol & 0xFFFF)) >> 1) * 0x2D40) >> 14;
                SetChannelVolume(ads->voice[0], v, v);
                sndVoiceSetVolume(sVoice[ads->voice[0]], 0x40);
            }
        }
    }
}

/* 0x800D6F18 */
void AdsSetVolume(ADSTREAM *ads, u32 vol) {
    adsMarkVol(ads, vol);
}

/* the stream's DSP-ADPCM headers are Nintendo's big-endian layout */
#ifdef PLATFORM_PC
#define ADS_BE16(x) __builtin_bswap16(x)
#else
#define ADS_BE16(x) (x)
#endif

/* 0x800D6F30 */
void adsInitFromHeader(ADSTREAM *ads) {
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

    addr = ads->spuReadBase;
    voice = 13;
    for (i = 0; i < ads->hd.channels; i++) {
        if (ads->hd.format >= 32) {
            f = ((ads->hd.rate << 12) / 48000 * 48000) >> 12;
        } else {
            f = ((ads->hd.rate << 12) / 48000 * 12000) >> 12;
        }
        if (ads->hd.format == 32) {
            for (j = 0; j < 8; j++) {
                adpcm.a[j][0] = ADS_BE16(ads->ADPCMInfo[i].Coefficients[j * 2]);
                adpcm.a[j][1] = ADS_BE16(ads->ADPCMInfo[i].Coefficients[j * 2 + 1]);
            }
            adpcm.gain = ADS_BE16(ads->ADPCMInfo[i].Gain);
            adpcm.pred_scale = ADS_BE16(ads->ADPCMInfo[i].Pred_Scale);
            adpcm.yn1 = ADS_BE16(ads->ADPCMInfo[i].YMinus1);
            adpcm.yn2 = ADS_BE16(ads->ADPCMInfo[i].YMinus2);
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
        ads->voice[i] = voice;
        voice--;
        addr += sizeVoiceLoop;
    }
}

/* 0x800D719C */
s32 AdsKeyVoices(ADSTREAM *ads) {
    s32 ret = -1;

    if (ads->status == 0x1000) {
        ads->keyCount = 0;
        ret = 0;
        ads->endCount = 0;
        ads->loopCount++;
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
/* needs #pragma opt_lifetimes off: without it AdsPutBuffer keeps &s->ADPCMInfo in r25 instead of r27 and the
 * header copy length in r27 instead of r31 (7 instructions). Left on to the end of the file; the functions
 * after it compile the same either way ; no pragma-free source found */
#pragma opt_lifetimes off
s32 AdsPutBuffer(ADSTREAM *ads, u8 *src, u32 size, s32 local) {
    u8 *end;
    s32 sent;
    s32 err;
    s32 over;
    s32 xfer;
    u8 *wp;
    s32 room;
    s32 saved;
    s32 hdrsize;

    err = 0;
    end = ads->buffer + ads->ringSize;
    wp = ads->ringPtr + ads->ringRead;
    if (wp > end) {
        wp -= ads->ringSize;
    }
    room = end - wp;
    over = ads->ringRead + size - ads->ringSize;
    if (size >= ads->fileRemaining && (s32)ads->fileRemaining > 0) {
        printf("DCS: ");
        printf("AdsPutBuffer EOF -- %d bytes UNSENT\n", size - ads->fileRemaining);
        sent = ads->fileRemaining;
        xfer = (sent + 15) & ~15;
    } else {
        if (over > 0) {
            size -= over;
        }
        xfer = size & ~15;
        if (over > 0) {
            printf("DCSERROR: ");
            printf("AdsPutBuffer overrun! %d bytes UNSENT\n", size - xfer);
        }
        sent = xfer;
        size = xfer;
    }
    if (xfer > 0) {
        if (xfer > room) {
            memcpy(wp, src, room);
            memcpy(ads->buffer, src + room, xfer - room);
        } else {
            memcpy(wp, src, xfer);
        }
    }
    ads->ringRead += sent;
    ads->fileRemaining -= sent;
    ads->loopMarker = ads->ringPtr + ads->ringRead;
    if (ads->loopMarker > ads->buffer + ads->ringSize) {
        ads->loopMarker -= ads->ringSize;
    }
    if (ads->fileRemaining + 0x28 <= 0) {
        ads->fileRemaining += 0x28;
        src = (u8 *)&ads->hd;
        adsReadHeader(ads, src, 0x28, end);
#ifdef PLATFORM_PC
        { /* a header stored the other way round ("SShd" read here) is swapped now: hdrsize below needs
             hd.channels, and the format saved around AdsParseHeader must be the real one */
            u32 *w = (u32 *)&ads->hd;
            s32 k;
            if (w[0] == 0x53536864) { /* bytes "dhSS": reads as "SShd" on the PC */
                for (k = 0; k < 10; k++) {
                    w[k] = __builtin_bswap32(w[k]);
                }
            }
        }
#endif
        hdrsize = (u32)(ads->hd.channels * 0xC0) / 2;
        src = (u8 *)ads->ADPCMInfo;
        ads->fileRemaining += hdrsize;
        adsReadHeader(ads, src, hdrsize, end);
        saved = ads->hd.format;
        ads->hd.format = 0x10;
        err = AdsParseHeader(ads, &ads->hd, &ads->bd);
        ads->hd.format = saved;
        if (err < 0) {
            size = err;
        } else {
            s32 res = adsAllocSpu(ads);

            err = res;
            if (res < 0) {
                size = res;
            }
        }
    }
    if (sent > 0 && err >= 0) {
        switch (ads->status) {
        case 0:
            if (adsMoveRawToCooked(ads) == 0) {
                adsMoveCookedToSpu(ads);
                adsMoveRawToCooked(ads);
                ads->status = 0x2000;
            }
            break;
        case 0x2000:
            adsMoveRawToCooked(ads);
            break;
        }
    }
    return size;
}

/* 0x800D76A4 */
s32 AdsStart(ADSTREAM *ads) {
    s32 ret = -1;

    if (ads->file != NULL) {
        FileBufReopen(ads->file);
        if (ads->status == 0x1000) {
            ret = 0;
        } else if (ads->status == 0) {
            gAdsArqDone = 0;
            if (FileBufGet(ads->file, &ads->hd, 0x28) == 0x28) {
                ads->fileRemaining = 0;
                if (AdsParseHeader(ads, &ads->hd, &ads->bd) >= 0 && adsAllocSpu(ads) >= 0) {
                    if (ads->endCount == 0) {
                        ads->refillState = 0;
                    }
                    if (ads->ringWrite == 0) {
                        adsFeed(ads);
                    }
                    adsFeed(ads);
                    ads->status = 0x2000;
                    if (ads->keyCount != 0) {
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
void AdsClose(ADSTREAM *ads) {
    if (ads->file != NULL) {
        FileBufClose(ads->file);
        ads->file = NULL;
    }
    ads->ringSize += ads->ringUsed;
    ads->ringUsed = 0;
    gAddrSpuNext -= sizeVoiceLoop * ads->hd.channels;
}

/* 0x800D78B8 */
s32 AdsOpen(ADSTREAM *ads, FILEBUF_OPEN *fileopen) {
    s32 ret = -1;

    if (ads->file != NULL) {
        if (FileBufOpen(ads->file, fileopen) >= 0) {
            if (ads->status == 0x2000) {
                flagGOD &= ~0x2000;
                ads->status = 0;
                gAddrSpuNext -= sizeVoiceLoop * ads->hd.channels;
            } else {
                ads->endCount++;
            }
            ret = 1;
        }
    } else {
        ads->file = FileBufStart(fileopen);
        if (ads->file != NULL) {
            FileBufAsync(ads->file, 1);
            ret = 1;
        }
    }
    return ret;
}

/* 0x800D7974 */
s32 AdsDelete(ADSTREAM *ads) {
    s32 ret = 0;

    if (ads->buffer == NULL) {
        ret = -1;
    }
    flagGOD &= ~0x2000;
    memset(ads, 0, sizeof(ADSTREAM));
    return ret;
}

/* 0x800D79C8 */
ADSTREAM *AdsNew(s32 sizeBuf) {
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
    if (count < 1 && sizeBuf >= limit) {
        memset(s, 0, sizeof(ADSTREAM));
        if (sizeBuf > gBuf_z) {
            if (gBuf != 0) {
                gBuf_z = sizeBuf;
                s->buffer = gBuf;
            }
        } else {
            s->buffer = gBuf;
        }
        if (s->buffer != 0) {
            s->ringSize = sizeBuf;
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

s32 AdsInit(s32 addrSpu, s32 sizeBlock, s32 nBlocks) {
    sizeVoiceLoop = sizeBlock;
    gAddrSpuNext = addrSpu;
    gAddrSpuTop = addrSpu + sizeBlock * nBlocks;
    halfVoiceLoop = sizeVoiceLoop >> 1;
    sShortenedHalfVoiceLoop = (halfVoiceLoop >> 4) * 0xE;
    sShortenedSizeVoiceLoop = sShortenedHalfVoiceLoop << 1;
    return 1;
}

/* 0x800D7B14 */
s32 adsLockCallback(s32 voiceId) {
    gAdsVoiceId = voiceId;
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

s32 AdsParseHeader(ADSTREAM *ads, AdsHeader *hd, AdsBody *bd) {
    s32 ret = 0;
    char SwapStr[4];
    char SwapStr2[4];
    u32 v = hd->id;
    u32 w = bd->id;

    IdToTag(SwapStr, v);
    IdToTag(SwapStr2, w);
    if (strncmp(SwapStr, "dhSS", 4) == 0) {
        if (strncmp(SwapStr2, "dbSS", 4) != 0) {
            ret = -1;
        }
    } else if (strncmp(SwapStr, "SShd", 4) == 0) {
        if (strncmp(SwapStr2, "SSbd", 4) != 0) {
            ret = -1;
        } else {
            hd->size = SWAP32(hd->size);
            hd->format = SWAP32(hd->format);
            hd->rate = SWAP32(hd->rate);
            hd->channels = SWAP32(hd->channels);
            hd->sizeBlock = SWAP32(hd->sizeBlock);
            bd->size = SWAP32(bd->size);
        }
    } else {
        ret = -1;
    }
    if (hd->channels != 1 && hd->channels != 2) {
        ret = -1;
    }
    if (ret < 0) {
        hd->size = 0;
        hd->format = 0;
        hd->rate = 0;
        hd->channels = 0;
        hd->sizeBlock = 0;
    }
    if (hd->format == 0x20) {
        FileBufGet(ads->file, ads->ADPCMInfo, (hd->channels * 0xC0) >> 1);
    }
    return ret;
}
