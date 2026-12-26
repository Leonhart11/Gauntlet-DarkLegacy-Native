/* code/iop/bank.c: .text 0x800D1E04..0x800D4308 (DCS audio driver: voices, banks, samples, ARAM). */
/* The functions take Xbox BANK.OBJ names by body: VoiceStop/VoicePan/VoiceVolume
 * (channel mask), BankQueryMem (largest free pool block), BankInfo, BankPlay
 * (call index -> voice), BankUnloadAll/BankUnloadTop (BankUnload(bank_z) in a
 * loop / once), BankLoad, BankCancelLoad (sets gCancelLoad), BankInit (pool_new, zeroes the
 * duck state), readVags, readCalls, callFixup (renumbers links from iFixup),
 * bankPoll (voices in VoiceMask), voiceFind, voicePlayNextSample (follows the
 * chain), sampleSpuToEE/EEToSpu/SpuToSpu (ARAM <-> RAM copies; SpuToSpu is the
 * pool_garbage_collect move callback), samplePlayOnVoice, voiceSetVolPan,
 * voiceInUse, SetChannelVolume (linear level -> hundredths of a dB, called with
 * left/right levels by adstream.c; Xbox order puts it next to voiceInUse after
 * the three header parsers, which is this file's tail reversed). skew_correct
 * and the dcsAram* functions have no Xbox counterpart. */
#include "types.h"
#include "code/iop/bank.h"
#include "dolphin/os.h"
#include "dolphin/arq.h"
#include "dolphin/ax.h"
#include "gc/sndvoice.h"
#include "code/mb/ml_mem.h"
#include "code/iop/mempool.h"
#include "code/iop/intq.h"
#include "code/iop/err.h"
#include "code/iop/buffile.h"
#include "code/game/dcs_ps2.h"
#include "game/libc.h"
#ifdef PLATFORM_PC
#include "../../../port/host/narrator.h"
#endif

typedef struct DcsBankEntry {
    s32 start; /* first call index of the bank */
    s32 count; /* number of calls; start and count 0 = slot free */
} DcsBankEntry;

typedef struct DcsChannel {
    s16 volume;
    s16 pan;
    u16 duck;
    u16 unused; /* Xbox struct _voice (0x14): vol, pan, duck, unused, pri, NextChainIndex, sample */
    s32 priority;
    s32 cursor; /* call-list index, -1 = none */
    DcsSample* sample;
} DcsChannel;

/* The .bss data below is one contiguous block; DcsLayout is a view of it.
 * sampleEEToSpu addresses poolSPU and dcsSampleReq from gBank and computes
 * memSPU - memEE from two addresses; with the plain names the code changes. */
typedef struct DcsLayout {
    DcsBankEntry banks[16];  /* 0x00000 */
    DcsSample samples[2048]; /* 0x00080 */
    u16 callStart[2048];     /* 0x26080 */
    u16 callInstr[10240];    /* 0x27080 */
    MemPoolLists pool;       /* 0x2C080 */
    DcsChannel channels[12]; /* 0x2C08C */
    ARQRequest sampleReq;    /* 0x2C17C */
    ARQRequest aramReq;      /* 0x2C19C */
} DcsLayout;

/* Names from Xbox BANK.OBJ data, matched by order, size and use: gBank 0x80
 * (struct Bank {i, n}), gSample 0x26000 (struct Sample 0x4C: memSPU, memEE,
 * pitchBase, size, Coefficients, Pred_Scale), sChainStarts 0x1000, sChainLinks
 * 0x5000 (counted by sNumChains/sNumChainLinks), poolSPU 0xC (struct _pool),
 * gVoice 0xF0 (12 voices, used by the voice* functions). */
#ifdef PLATFORM_PC
/* PC: the code reaches these through DcsLayout, so they must really be one
 * contiguous block; the PC compiler/linker would place them freely. */
static DcsLayout sDcsLayout;
#define gBank sDcsLayout.banks
#define gSample sDcsLayout.samples
#define sChainStarts sDcsLayout.callStart
#define sChainLinks sDcsLayout.callInstr
#define poolSPU sDcsLayout.pool
#define gVoice sDcsLayout.channels
#define dcsSampleReq sDcsLayout.sampleReq
#define dcsAramReq sDcsLayout.aramReq
#else
static DcsBankEntry gBank[16];     /* 0x802C9EE0 */
static DcsSample gSample[2048];    /* 0x802C9F60 */
static u16 sChainStarts[2048];     /* 0x802EFF60 */
static u16 sChainLinks[10240];     /* 0x802F0F60 */
static MemPoolLists poolSPU;       /* 0x802F5F60 */
static DcsChannel gVoice[12];      /* 0x802F5F6C */
static ARQRequest dcsSampleReq;
static ARQRequest dcsAramReq;
#endif
/* 0x8000 bytes (0x802F60A0) that no code on GC references; type unknown.
 * GC-only: BANK.OBJ has no 0x8000-byte object in the PDB. It lands 32-byte
 * aligned without an alignment attribute (with one it matches as well). */
static u8 dcsUnusedBuf[0x8000];


/* .data */
u32 dcsSecretCode[16] = {
    0x00200000, 0x10200000, 0x20200000, 0x40200000, 0x80200000, 0x00200000, 0x00000000, 0x00200000,
    0x80200000, 0x40200000, 0x20200000, 0x10200000, 0x00200000, 0x00000000, 0x00200000, 0x00000000,
};

/* .sdata */
s32 gVolDuckScale = 0x100; /* Xbox BANK.OBJ gVolDuckScale (initialised data); BankInit sets it */

/* .sbss (the compiler places uninitialized globals in reverse order of definition).
 * Names from Xbox BANK.OBJ data, same order as here (address order bank_z,
 * sample_z, sNumChains, sNumChainLinks, gPadPools, gVolDuck, gCancelLoad,
 * pitchSkew, iSampleFree, iFixup) and the same use: bank/sample/chain counts,
 * gPadPools zeroed by BankInit next to poolSPU, gVolDuck the duck total,
 * gCancelLoad set by BankCancelLoad, pitchSkew the sample-rate shift,
 * iSampleFree the lowest free gSample slot, iFixup the first chain link
 * callFixup renumbers; VoiceMask (Xbox's last BANK.OBJ object) the voices
 * bankPoll services. dcsNextVoice is Xbox voiceFind's `static voice`; a
 * function static would be placed first in .sbss, so here it is file scope.
 * The dcsCode*, dcsSampleBusy/dcsAramBusy objects are GC-only. */
u32 VoiceMask;
u32 dcsCodeRepeat;
u32 dcsCodePos;
u32 dcsCodeLastInput;
s32 iFixup;
s32 dcsNextVoice;
/* cleared by the ARQ callbacks dcsAramCallback/dcsSampleCallback; spun on */
volatile u8 dcsAramBusy;
volatile u8 dcsSampleBusy;
s32 iSampleFree;
s32 pitchSkew;
s32 gCancelLoad;
s32 gVolDuck;
s32 gPadPools;
s32 sNumChainLinks;
s32 sNumChains;
s32 sample_z;
s32 bank_z;


s32 BankPlay(s32, s32, s32);
s32 voiceFind(s32);
s32 voicePlayNextSample(s32);
s32 samplePlayOnVoice(s32);
void voiceSetVolPan(s32);
void SetChannelVolume(s32, u32, u32);
BOOL voiceInUse(s32);
s32 VoiceStop(s32);
s32 BankUnload(s32);
s32 sampleSpuToSpu(void*, s32);
s32 sampleEEToSpu(MemListNode*, s32);
s32 sampleSpuToEE(DcsSample*, s32);
s32 callFixup(s32, s32);
s32 readVags(FileBuf*, BankHeader*);
s32 readCalls(FileBuf*, BankHeader*);
s32 BankReadHeader(FileBuf*, BankHeader*);
s32 BankParseHeader(BankHeader*, s32*, s32*);
s32 VagParseHeader(FileBuf*, VagHeader*, DcsSample*);
void dcsSampleCallback(u32 request);
void dcsAramCallback(u32 request);

#define SWAP32(x) (((x) << 24) | (((x) << 8) & 0xFF0000) | ((x) >> 24) | (((x) >> 8) & 0xFF00))

/* 0x800D1E04 */
void skew_correct(u32 arg) {
    if (arg != dcsCodeLastInput) {
        dcsCodeLastInput = arg;
        dcsCodeRepeat = 0;
        if ((arg & 0x0FDC0000) || dcsCodePos == 0xF) {
            dcsCodePos = 0;
        } else if ((arg & 0xF0F00000) == dcsSecretCode[dcsCodePos]) {
            dcsCodePos++;
        }
    } else {
        if (++dcsCodeRepeat > 0xF) {
            if (dcsCodePos == 0xF) {
                pitchSkew = !pitchSkew;
                BankPlay(0x1001, 0x7F7F, 0xFF);
            }
            dcsCodePos = 0;
            dcsCodeRepeat = 0;
        }
    }
}

/* Xbox BANK.OBJ / DCS.IRX bank.c voiceDuck(int duck): adds the scaled duck
 * to gVolDuck and takes it off every voice in use; returns 0. */
static inline s32 voiceDuck(s32 duck) {
    s32 i;

    duck = (duck * gVolDuckScale) >> 8;
    gVolDuck += duck;
    for (i = 0; i < 12; i++) {
        if (voiceInUse(i)) {
            gVoice[i].volume -= duck;
            voiceSetVolPan(i);
        }
    }
    return 0;
}

s32 VoiceStop(s32 voice_mask) {
    s32 i;
    s32 bits;
    s32 unused[2];

    bits = voice_mask & 0xFFF;
    i = 0;
    spuSetKOFF(0, bits);
    spuIntRemoveMany(bits);
    while (bits != 0) {
        if (bits & 1) {
            if (gVoice[i].duck != 0) {
                voiceDuck(-gVoice[i].duck);
                gVoice[i].duck = 0;
            }
            gVoice[i].cursor = -1;
            VoiceMask &= ~(1 << i);
            AXSetVoiceState(sVoice[i], 0);
        }
        if (++i >= 12) {
            break;
        }
        bits >>= 1;
    }
    return 0;
}

/* 0x800D1FFC */
s32 VoicePan(s32 voice_mask, s16 pan) {
    u16 vol[2];
    DcsChannel* e;
    s32 i;
    s32 mask;
    AXVPB** h;
    s16* curpan;
    s16 d;
    s32 v;
    s32 l;

    mask = voice_mask & 0xFFF;
    for (i = 0; mask != 0; mask >>= 1, i++) {
        if (!(mask & 1)) {
            continue;
        }
        e = &gVoice[i];
        curpan = &e->pan;
        d = pan - *curpan;
        if (d == 0) {
            continue;
        }
        if (d > 0x100) {
            d -= 0x200;
        }
        if (d < -0x100) {
            d += 0x200;
        }
        if (d == 0) {
            continue;
        }
        if (d < -8) {
            d = -8;
        }
        if (d > 8) {
            d = 8;
        }
        *curpan += d;
        if (*curpan > 0x1FF) {
            *curpan -= 0x400;
        }
        if (*curpan < -0x200) {
            *curpan += 0x400;
        }
        v = e->volume;
        if (v < 0) {
            v = 0;
        }
        v = v * 0x3FFF / 255;
        vol[0] = vol[1] = v;
        if (vol[0] > 0x3FFF) {
            vol[1] -= 0x3FFF - vol[0];
            vol[0] = 0x3FFF;
        }
        if (vol[1] > 0x3FFF) {
            vol[0] -= 0x3FFF - vol[1];
        }
        h = &sVoice[i];
        sndVoiceSetVolume(*h, __abs(0x100 - ((e->pan + 0x100) & 0x1FF)) >> 1);
        sndVoiceSetPan(*h, __abs(0x100 - ((e->pan + 0x180) & 0x1FF)) >> 1);
        l = vol[0];
        SetChannelVolume(i, l, l);
    }
    return 0;
}

/* 0x800D21B4 */
#define IABS(x) ((((x) >> 31) ^ (x)) - ((x) >> 31))
s32 VoiceVolume(s32 voice_mask, s32 vol) {
    u16 lr[2];
    DcsChannel* voice;
    s32 i;
    s32 diff;
    s32 v;
    s32 p;
    AXVPB** handle;

    voice_mask &= 0xFFF;
    vol -= gVolDuck;
    for (i = 0; voice_mask != 0; voice_mask >>= 1, i++) {
        voice = &gVoice[i];
        diff = vol - voice->volume;
        if ((voice_mask & 1) && diff != 0) {
            if (diff < -8) {
                diff = -8;
            }
            if (diff > 8) {
                diff = 8;
            }
            voice->volume += diff;
            v = voice->volume;
            if (v < 0) {
                v = 0;
            }
            v = (v * 0x3FFF) / 255;
            lr[0] = lr[1] = v;
            if (lr[0] > 0x3FFF) {
                lr[1] -= 0x3FFF - lr[0];
                lr[0] = 0x3FFF;
            }
            if (lr[1] > 0x3FFF) {
                lr[0] -= 0x3FFF - lr[1];
            }
            handle = &sVoice[i];
            p = 0x100 - ((voice->pan + 0x100) & 0x1FF);
            sndVoiceSetVolume(*handle, IABS(p) >> 1);
            p = 0x100 - ((voice->pan + 0x180) & 0x1FF);
            sndVoiceSetPan(*handle, IABS(p) >> 1);
            SetChannelVolume(i, lr[0], lr[0]);
        }
    }
    return 0;
}

/* 0x800D2314 */
void BankQueryMem(s32* spu, s32* iop, s32* ee) {
    *spu = pool_available_largest(&poolSPU.primary);
}

/* 0x800D2350 */
s32 BankInfo(s32 bank, s32* first, s32* n) {
    s32 i = bank - 1;
    s32 ret = 1;
    if (bank != 0) {
        *first = ((i + 1) << 12) + 1;
        *n = gBank[i].count;
    } else {
        *first = 0;
        ret = 0;
        *n = 0;
    }
    return ret;
}

/* 0x800D23A0 */
static inline u16* FindMarker(u16* table, s32 count, s32 start) {
    u16* s;

    for (s = table + start; s < table + count; s++) {
        if (*s & 0x8000) {
            break;
        }
    }
    return s;
}

static inline void lowerVoices(s32 delta) {
    s32 j;

    for (j = 0; j < 12; j++) {
        if (voiceInUse(j)) {
            gVoice[j].volume -= delta;
            voiceSetVolPan(j);
        }
    }
}

#ifdef PLATFORM_PC
/* which of the 12 bank voices play a tune (shop, map, hero select) and so follow the Music volume, not the Sfx one;
   the 2 stream voices are always music (and movies) */
s32 pc_bank_tune; /* audio.c AudioTrack4: the sound being started is a tune */
static u8 pc_voice_tune[12];
/* host/narrator.c: the word that takes the place of the first sample of the sound being started, 0 for none */
s32 pc_bank_word;
static s32 pc_start_word; /* only while BankPlay starts that first sample */

/* how much longer (seconds) a sound gets when the word takes the place of its first sample */
f32 pc_bank_word_extra(s32 n, s32 word) {
    s32 bank = (n >> 12) - 1;
    s32 idx;
    DcsSample* e;

    if (word == 0 || bank < 0 || bank >= 16) {
        return 0.0f;
    }
    idx = (n & 0xFFF) + gBank[bank].start;
    if (idx <= 0 || idx > sNumChains) {
        return 0.0f;
    }
    e = &gSample[sChainLinks[sChainStarts[idx - 1]] & 0xFFF];
    if (e->rate == 0) {
        return 0.0f;
    }
    return (f32)narrator_word_samples(word) / NARRATOR_RATE - (f32)(e->length / 8 * 14) / (e->rate * 48000.0f / 4096.0f);
}

int dcs_pc_voice_music(const AXVPB* v) {
    s32 i;
    for (i = 0; i < 12; i++) {
        if (sVoice[i] == v) {
            return pc_voice_tune[i];
        }
    }
    return 1;
}
#endif

s32 BankPlay(s32 n, s32 volpan, s32 pri) {
    s32 ret = -1;
    s32 idx;
    u16* d;
    s32 delta;

    idx = (n & 0xFFF) + gBank[(n >> 12) - 1].start;
    if (idx > 0 && idx <= sNumChains) {
        d = FindMarker(sChainLinks, 0x2800, sChainStarts[idx - 1]) + 1;
        ret = voiceFind(pri);
        if (ret >= 0) {
#ifdef PLATFORM_PC
            pc_voice_tune[ret] = pc_bank_tune != 0;
#endif
            gVoice[ret].volume = ((volpan >> 16) * d[0]) / 127 - gVolDuck;
            gVoice[ret].pan = (u16)volpan;
            gVoice[ret].duck = 0;
            gVoice[ret].priority = (pri << 16) | d[2];
            gVoice[ret].cursor = -1;
            if (d[1] != 0) {
                delta = (d[1] * gVolDuckScale) >> 8;
                gVolDuck += delta;
                lowerVoices(delta);
            }
            gVoice[ret].duck = d[1];
            gVoice[ret].cursor = sChainStarts[idx - 1];
#ifdef PLATFORM_PC
            pc_start_word = pc_bank_word;
#endif
            voicePlayNextSample(ret);
#ifdef PLATFORM_PC
            pc_start_word = 0;
#endif
        }
    }
    return ret;
}

/* 0x800D2534 */
s32 BankUnloadAll(void) {
    s32 cur;

    while ((cur = bank_z) != 0) {
        BankUnload(cur);
    }
    return 1;
}

/* 0x800D2568 */
void BankUnloadTop(void) {
    BankUnload(bank_z);
}

/* 0x800D258C */
static inline void sampleFree(u16* q) {
    s32 idx = *q & 0xFFF;
    DcsSample* slot;
    if (idx >= 0 && idx < 0x800) {
        slot = &gSample[idx];
        if (slot->rate != 0) {
            if (slot->memSPU.address != 0) {
                pool_free(&poolSPU, &slot->memSPU);
            }
            slot->rate = 0;
            slot->predScale = 0;
        }
        if (iSampleFree > idx) {
            iSampleFree = idx;
        }
    }
}

static inline void trimSamples(void) {
    s32 n;
    while ((n = sample_z) > 0) {
        if (gSample[n - 1].rate != 0) {
            break;
        }
        sample_z--;
    }
}

static inline void trimBanks(void) {
    s32 n;
    while ((n = bank_z) > 0) {
        if (gBank[n - 1].count != 0) {
            break;
        }
        bank_z--;
    }
}

static inline s32 bankCount(s32 i) {
    s32 len = gBank[i].count;
    return len;
}

s32 BankUnload(s32 bank) {
    s32 nCall;
    s32 i;
    s32 j;
    s32 minCall;
    s32 end;
    s32 nWord;
    s32 minWord;
    s32 last;
    s32 ret = 0;

    VoiceStop(0xFFF);
    if (gVolDuck != 0) {
        printf("DCSERROR: ");
        printf("Duck nonzero (%d) -- resetting\n", gVolDuck);
        gVolDuck = 0;
    }
    if (bank - 1 < 0 || (i = bank - 1) >= 16) {
        return -1;
    }
    nCall = bankCount(i);
    if (nCall != 0) {
        minCall = gBank[i].start;
        end = minCall + nCall;
        minWord = sChainStarts[minCall];
        if (end < sNumChains) {
            last = sChainStarts[end];
        } else {
            last = sNumChainLinks;
        }
        nWord = last - minWord;
        for (j = minWord; j < last; j++) {
            sampleFree(&sChainLinks[j]);
            if (sChainLinks[j] & 0x8000) {
                j += 3;
            }
        }
        trimSamples();
        if (last < sNumChainLinks) {
            memmove(&sChainLinks[minWord], &sChainLinks[last], (sNumChainLinks - last) * 2);
        }
        sNumChainLinks -= nWord;
        for (j = end; j < sNumChains; j++) {
            sChainStarts[j - nCall] = sChainStarts[j] - nWord;
        }
        sNumChains -= nCall;
        gBank[i].start = 0;
        gBank[i].count = 0;
        for (j = 0; j < bank_z; j++) {
            if (gBank[j].start > minCall) {
                gBank[j].start -= nCall;
            }
        }
        trimBanks();
        ret = 1;
    }
    pool_garbage_collect(&poolSPU, (void*)sampleSpuToSpu);
    return ret;
}

/* 0x800D285C */
/* DCS.IRX bank.c / Xbox BANK.OBJ static bankNew(): the first free bank slot,
 * raising bank_z past it. */
static inline DcsBankEntry* bankNew(void) {
    s32 i;

    for (i = 0; i < 16; i++) {
        if (gBank[i].start == 0 && gBank[i].count == 0) {
            break;
        }
    }
    if (bank_z <= i) {
        bank_z = i + 1;
    }
    return &gBank[i];
}

s32 BankLoad(FILEBUF_OPEN* fileopen) {
    BankHeader hd;
    s32 ret = 0;
    s32 err = 0;
    FileBuf* h;
    s32 start = sNumChains;
    s32 i; /* unread since bankNew holds the slot loop; without it the frame
            * grows by 8 and the stack slots move (tested) */
    DcsBankEntry* e;

    h = FileBufStart(fileopen);
    if (h != NULL && FileBufReopen(h) != 0) {
        FileBufAsync(h, 0);
        err = BankReadHeader(h, &hd);
        if (err == 0) {
            err = readCalls(h, &hd);
        }
        if (err == 0) {
            e = bankNew();
            e->count = sNumChains - start;
            if (e->count == 0) {
                err = 1;
            } else {
                e->start = start;
                iFixup = sChainStarts[start];
                ret = (e - gBank) + 1;
                err = readVags(h, &hd);
                if (err != 0) {
                    BankUnload(ret);
                }
            }
        }
        FileBufClose(h);
    }
#ifdef PLATFORM_PC
    else {
        err = 1;   /* told as a failure: with 0 the game would wait for it for ever */
    }
#endif
    if (gCancelLoad != 0) {
        ret = -2;
    } else if (err != 0) {
        ret = -1;
    }
    gCancelLoad = 0;
    return ret;
}

/* 0x800D29D4 */
void BankCancelLoad(void) {
    gCancelLoad = 1;
}

/* 0x800D29E0 */
s32 BankInit(u32* info) {
    s32 i;

    if (info[0] != 0) {
        pool_new(&poolSPU, info[0], info[1], 0x40);
    }
    gPadPools = 0;
    gVolDuckScale = info[7];
    gVolDuck = 0;
    gCancelLoad = 0;
    for (i = 0; i < 12; i++) {
        gVoice[i].cursor = -1;
    }
    return 0;
}

/* 0x800D2A68 */
static inline s32 sampleAlloc(void) {
    s32 i;
    s32 ret;

    if (iSampleFree >= 0x800) {
        return -1;
    }
    while (gSample[i = iSampleFree].rate != 0) {
        if (++iSampleFree >= 0x800) {
            return -1;
        }
    }
    ret = i;
    return ret;
}

s32 readVags(FileBuf* file, BankHeader* vbk) {
    s32 iSample;
    DcsSample* slot;
    s32 err;
    s32 n;
    s32 start;
    s32 alloc;
    s32 size;
    u8 hd[0x30];

    err = 0;
    start = 0;
    n = vbk->extra;
    while (n--) {
        if ((u32)FileBufGet(file, hd, 0x30) != 0x30) {
            break;
        }
        iSample = sampleAlloc();
        if (iSample < 0) {
            err = 1;
            break;
        }
        if ((slot = &gSample[iSample])->memSPU.address != 0 || slot->memEE.address != 0) {
            printf("DCSFATAL: ");
            printf("OVERWRITE existing SAMPLE (%d)\n", iSample);
            ErrorDie();
        }
        if (VagParseHeader(file, (VagHeader*)hd, slot) >= 0) {
            size = slot->length;
            if (BytesFree() >= (alloc = (size + 0x3F) & ~0x3F)) {
                slot->memEE.address = (uptr)AllocHiMem(alloc);
                slot->memEE.size = alloc;
                slot->memEE.prev = &slot->memEE;
                slot->memEE.next = &slot->memEE;
                memset((void*)slot->memEE.address, 0, alloc);
                if (size == FileBufGet(file, (void*)slot->memEE.address, size)) {
                    sampleEEToSpu(&slot->memEE, 0);
                    slot->memEE.address = 0;
                    slot->memEE.size = 0;
                    if (sample_z <= iSample) {
                        sample_z = iSample + 1;
                    }
                } else {
                    err = 1;
                }
                FreeHiMem();
            } else {
                err = 1;
            }
        } else {
            err = 1;
        }
        if (err != 0 || gCancelLoad != 0) {
            if (iSample >= 0 && iSample < 0x800) {
                if (slot->rate != 0) {
                    if (slot->memSPU.address != 0) {
                        pool_free(&poolSPU, &slot->memSPU);
                    }
                    slot->rate = 0;
                    slot->predScale = 0;
                }
                if (iSampleFree > iSample) {
                    iSampleFree = iSample;
                }
            }
            callFixup(start, 0);
            break;
        }
        if (iSample != start) {
            callFixup(start, iSample - start);
        }
        start = iSample + 1;
    }
    if (n > 0) {
        printf("DCSERROR: ");
        printf("%d samples read OK -- %d PUNTED\n", vbk->extra - n, n);
    }
    return err;
}

/* 0x800D2CEC */
s32 readCalls(FileBuf* file, BankHeader* hdr) {
    s32 err;
    u16* dst;
    s32 nCall;
    u32* src;
    u16* callwordEnd;
    s32 swap;
    s32 version;
    s32 n;
    s32 k;

    err = 1;
    if (BankParseHeader(hdr, &swap, &version) >= 0) {
        err = 0;
        dst = &sChainLinks[sNumChainLinks];
        nCall = hdr->count;
        switch (version) {
        case 0x100:
            if ((uptr)dst & 3) {
                src = (u32*)(dst + 1);
            } else {
                src = (u32*)dst;
            }
            if (hdr->size != FileBufGet(file, src, hdr->size)) {
                printf("DCSERROR: ");
                printf("BANK End of file in CALL list\n");
                err = 1;
                goto done;
            }
            callwordEnd = &sChainLinks[sNumChainLinks + hdr->size / 4];
            while (nCall-- != 0) {
                if (sNumChains >= 0x800) {
                    printf("DCSERROR: ");
                    printf("BANK max call index exceeded\n");
                    goto done;
                }
                sChainStarts[sNumChains] = sNumChainLinks;
                if (sNumChainLinks + 4 > 0x2800) {
                    printf("DCSERROR: ");
                    printf("BANK max call instructions exceeded\n");
                    goto done;
                }
                if (dst > callwordEnd) {
                    printf("DCSERROR: ");
                    printf("BANK nCall exceeds size\n");
                    goto done;
                }
                if (swap) {
                    src[0] = SWAP32(src[0]);
                    src[1] = SWAP32(src[1]);
                    src[2] = SWAP32(src[2]);
                    src[3] = SWAP32(src[3]);
                }
                dst[0] = (u16)src[0] | 0x8000;
                dst[1] = src[1];
                dst[2] = src[3];
                dst += 3;
                *dst++ = ((s32)src[2] ? 0x8000 : 0) | 0x7F;
                src += 4;
                sNumChainLinks += 4;
                sNumChains++;
            }
            break;
        default:
            if (hdr->size != FileBufGet(file, dst, hdr->size)) {
                printf("DCSERROR: ");
                printf("BANK End of file in CALL list\n");
                err = 1;
                goto done;
            }
            n = hdr->size / 2;
            callwordEnd = &sChainLinks[sNumChainLinks + n];
            if (swap) {
                for (k = n - 1; k >= 0; k--) {
                    dst[k] = ((dst[k] << 8) & 0xFF00) | ((dst[k] >> 8) & 0xFF);
                }
            }
            while (nCall-- != 0) {
                if (sNumChains >= 0x800) {
                    printf("DCSERROR: ");
                    printf("BANK max call index exceeded\n");
                    goto done;
                }
                sChainStarts[sNumChains] = sNumChainLinks;
                do {
                    if (sNumChainLinks + 3 >= 0x2800) {
                        printf("DCSERROR: ");
                        printf("BANK max call instructions exceeded\n");
                        goto done;
                    }
                    if (dst > callwordEnd) {
                        printf("DCSERROR: ");
                        printf("BANK nCall exceeds size\n");
                        goto done;
                    }
                    sNumChainLinks++;
                } while (!(*dst++ & 0x8000));
                dst += 3;
                sNumChainLinks += 3;
                sNumChains++;
            }
            break;
        }
        if (dst != callwordEnd) {
            printf("DCSERROR: ");
            printf("BANK call list size mismatches header\n");
        }
    }
done:
    return err;
}

/* 0x800D30B4 */
s32 callFixup(s32 iBase, s32 delta) {
    s32 i;
    u16* p;
    s32 v;

    for (i = iFixup; i < sNumChainLinks; i++) {
        p = &sChainLinks[i];
        v = *p & 0xFFF;
        if (v >= iBase) {
            if (v + delta > 0xFFF) {
                printf("DCSERROR: ");
                printf("BANK max sample index exceeded\n");
                delta = 0;
            }
            if (delta == 0) {
                *p |= 0xFFF;
            } else {
                *p += delta;
            }
        }
        if (*p & 0x8000) {
            i += 3;
        }
    }
    return 0;
}

/* 0x800D3184 */
static inline u32 getPos0(AXPBADDR* p) { return (p->endAddressHi << 16) + p->endAddressLo; }
static inline u32 getPos1(AXPBADDR* p) { return (p->currentAddressHi << 16) + p->currentAddressLo; }

void bankPoll(void) {
    s32 i;

    for (i = 0; i < 12; i++) {
        if (VoiceMask & (1 << i)) {
            AXPBADDR* p = &sVoice[i]->pb.addr;
            if (getPos0(p) - getPos1(p) < 0xC0) {
                voicePlayNextSample(i);
            }
        }
    }
}

static inline BOOL voiceInUseCopy(s32 i) {
    BOOL ret = FALSE;

    if (gVoice[i].cursor >= 0 || gVoice[i].duck != 0) {
        ret = TRUE;
    } else if (sVoice[i]->pb.state != 0) {
        ret = TRUE;
    }
    return ret;
}

s32 voiceFind(s32 pri) {
    s32 start = dcsNextVoice;
    s32 max = -1;
    s32 free = 1;
    s32 best = -1;

    do {
        DcsChannel* slot = &gVoice[dcsNextVoice];
        if (!voiceInUseCopy(dcsNextVoice)) {
            best = dcsNextVoice;
            free = 0;
            break;
        }
        if (max < slot->priority) {
            max = slot->priority;
            if (max <= pri) {
                best = dcsNextVoice;
            }
        }
        if (++dcsNextVoice >= 12) {
            dcsNextVoice = 0;
        }
    } while (dcsNextVoice != start);

    if (best >= 0 && free) {
        spuIntRemoveOne(best);
        VoiceMask &= ~(1 << dcsNextVoice);
        if (gVoice[best].duck != 0) {
            voiceDuck(-gVoice[best].duck);
        }
    }
    return best;
}

s32 voicePlayNextSample(s32 voice) {
    s32 cur;
    u16 flags;
    DcsSample* e;

    cur = gVoice[voice].cursor;
    gVoice[voice].cursor = -1;
    if (cur < 0) {
        if (gVoice[voice].duck != 0) {
            voiceDuck(-gVoice[voice].duck);
        }
        gVoice[voice].duck = 0;
    } else {
        flags = sChainLinks[cur];
        e = &gSample[flags & 0xFFF];
        gVoice[voice].sample = e;
        {
            s32 i;
            u32 start;
            u32 end;
            AXPBADDR addr;
            u8 unused1[12]; /* never used, but the original's stack frame has room for it */
            AXPBADPCM adpcm;
            u8 unused2[4];

            for (i = 0; i < 8; i++) {
                adpcm.a[i][0] = e->coef[i][0];
                adpcm.a[i][1] = e->coef[i][1];
            }
            adpcm.gain = 0;
            adpcm.yn1 = 0;
            adpcm.yn2 = 0;
            adpcm.pred_scale = e->predScale;
            AXSetVoiceAdpcm(sVoice[voice], &adpcm);
            start = e->memSPU.address * 2 + 2;
            end = (e->memSPU.address + e->length) * 2 - 1;
            addr.format = 0;
            addr.loopFlag = 0;
            addr.loopAddressHi = start >> 16;
            addr.loopAddressLo = start;
            addr.endAddressHi = end >> 16;
            addr.endAddressLo = end;
            addr.currentAddressHi = start >> 16;
            addr.currentAddressLo = start;
#ifdef PLATFORM_PC
            if (pc_start_word != 0) {
                start = narrator_word_address(pc_start_word);
                end = start + narrator_word_samples(pc_start_word) - 1;
                addr.format = 10; /* 16-bit samples */
                addr.loopAddressHi = addr.currentAddressHi = start >> 16;
                addr.loopAddressLo = addr.currentAddressLo = start;
                addr.endAddressHi = end >> 16;
                addr.endAddressLo = end;
            }
#endif
            AXSetVoiceAddr(sVoice[voice], &addr);
            AXSetVoiceSrcType(sVoice[voice], 1);
        }
        if (samplePlayOnVoice(voice)) {
            pool_touch(&poolSPU, &e->memSPU);
            if (flags & 0x2000) {
                while (!(sChainLinks[cur] & 0x4000)) {
                    cur--;
                }
            } else if (flags & 0x8000) {
                cur = -1;
            } else {
                cur++;
            }
            gVoice[voice].cursor = cur;
            if (cur >= 0 || gVoice[voice].duck != 0) {
                VoiceMask |= 1 << voice;
            }
        }
    }
    return 0;
}

/* 0x800D3608 */
static inline s32 sampleEEToSpuCopy(MemListNode* p, s32 addr) {
    return sampleEEToSpu(p, addr);
}

s32 sampleSpuToSpu(void* blkSPU, s32 addr) {
    s32 ret;
    MemListNode* p;

    p = &((DcsSample*)blkSPU)->memEE;
    sampleSpuToEE(blkSPU, 0);
    pool_free(&poolSPU, blkSPU);
    ret = sampleEEToSpuCopy(p, addr);
    p->address = 0;
    p->size = 0;
    FreeHiMem();
    return ret;
}

/* 0x800D3674 */
s32 sampleEEToSpu(MemListNode* blkEE, s32 data) {
    DcsLayout* p = (DcsLayout*)gBank;
    uptr* dst = (uptr*)((u8*)blkEE + ((u8*)&p->samples[0].memSPU - (u8*)&p->samples[0].memEE));
    MemPoolLists* buf = &p->pool;
    if (data != 0) {
        pool_alloc_at(buf, (MemListNode*)dst, blkEE->size, data);
    } else {
        pool_alloc(buf, (MemListNode*)dst, blkEE->size);
    }
    if (*dst == 0) {
        return -2;
    }
    DCFlushRange((void*)blkEE->address, blkEE->size);
    dcsSampleBusy = 1;
    ARQPostRequest(&p->sampleReq, 0, 0, 1, blkEE->address, *dst, blkEE->size, dcsSampleCallback);
    while (dcsSampleBusy != 0) {
    }
    return 0;
}

/* 0x800D374C */
static inline BOOL sampleInUse(DcsSample* sample) {
    BOOL found = FALSE;
    s32 i;
    for (i = 0; i < 12; i++) {
        if (voiceInUse(i) && gVoice[i].sample == sample) {
            found = TRUE;
            break;
        }
    }
    return found;
}

s32 sampleSpuToEE(DcsSample* blkSPU, s32 data) {
    MemListNode* node = &blkSPU->memEE;

    if (sampleInUse(blkSPU)) {
        return -1;
    }
    if ((u32)BytesFree() < ((blkSPU->memSPU.size + 0x3F) & ~0x3F)) {
        return -2;
    }
    node->address = (uptr)AllocHiMem((blkSPU->memSPU.size + 0x3F) & ~0x3F);
    node->size = (blkSPU->memSPU.size + 0x3F) & ~0x3F;
    node->prev = node;
    node->next = node;
    DCFlushRange((void*)node->address, blkSPU->memSPU.size);
    dcsSampleBusy = 1;
    ARQPostRequest(&dcsSampleReq, 0, 1, 1, blkSPU->memSPU.address, node->address, blkSPU->memSPU.size, dcsSampleCallback);
    while (dcsSampleBusy != 0) {
    }
    DCInvalidateRange((void*)node->address, blkSPU->memSPU.size);
    return 0;
}

/* 0x800D3874 */
void dcsAramReadTop(void* dst, u32 len) {
    u32 src;
    dcsAramBusy = 1;
    src = 0x01000000 - len;
    DCFlushRange(dst, len);
    ARQPostRequest(&dcsAramReq, 0, 1, 1, src, (uptr)dst, len, dcsAramCallback);
    while (dcsAramBusy != 0) {
    }
    DCInvalidateRange(dst, len);
}

/* 0x800D38F8 */
void dcsAramWriteTop(void* src, u32 len) {
    u32 dst;
    dcsAramBusy = 1;
    dst = 0x01000000 - len;
    DCFlushRange(src, len);
    ARQPostRequest(&dcsAramReq, 0, 0, 1, (uptr)src, dst, len, dcsAramCallback);
    while (dcsAramBusy != 0) {
    }
}

/* 0x800D3970 */
void dcsAramWrite(void* src, u32 dst, u32 len) {
    dcsAramBusy = 1;
    DCFlushRange(src, len);
    ARQPostRequest(&dcsAramReq, 0, 0, 1, (uptr)src, dst, len, dcsAramCallback);
    while (dcsAramBusy != 0) {
    }
}

/* 0x800D39E8 */
void dcsAramRead(u32 src, void* dst, u32 len) {
    dcsAramBusy = 1;
    DCFlushRange(dst, len);
    ARQPostRequest(&dcsAramReq, 0, 1, 1, src, (uptr)dst, len, dcsAramCallback);
    while (dcsAramBusy != 0) {
    }
    DCInvalidateRange(dst, len);
}

/* 0x800D3A70 */
void dcsAramCallback(u32 request) {
    dcsAramBusy = 0;
}

void dcsSampleCallback(u32 request) {
    dcsSampleBusy = 0;
}

/* 0x800D3A88 */
s32 samplePlayOnVoice(s32 voice) {
    DcsChannel* e = &gVoice[voice];
    u16 left;
    AXVPB** h;
    DcsSample* obj;
    u16 right;
    AXPBSRC sp;
    char unused[4];
    s32 l;
    s32 v;
    f32 freq;

    v = e->volume;
    obj = e->sample;
    if (v < 0) {
        v = 0;
    }
    v = v * 0x3FFF / 255;
    left = right = v;
    if (left > 0x3FFF) {
        right -= 0x3FFF - left;
        left = 0x3FFF;
    }
    if (right > 0x3FFF) {
        left -= 0x3FFF - right;
    }
    h = &sVoice[voice];
    sndVoiceSetVolume(*h, __abs(0x100 - ((e->pan + 0x100) & 0x1FF)) >> 1);
    sndVoiceSetPan(*h, __abs(0x100 - ((e->pan + 0x180) & 0x1FF)) >> 1);
    l = left;
    SetChannelVolume(voice, l, l);
    freq = (f32)(((obj->rate << pitchSkew) * 48000) >> 12) / 32000.0f;
    sp.ratioHi = freq;
    freq -= (s32)freq;
    sp.ratioLo = 65536.0 * freq;
    sp.currentAddressFrac = 0;
    sp.last_samples[0] = 0;
    sp.last_samples[1] = 0;
    sp.last_samples[2] = 0;
    sp.last_samples[3] = 0;
    AXSetVoiceSrc(*h, &sp);
    AXSetVoiceState(*h, 1);
    return 1;
}

/* 0x800D3C40 */
void SetChannelVolume(s32 voice, u32 VolL, u32 VolR) {
    s32 vol;
    u32 bit;

    if (VolL == 0x3FFF) {
        vol = 0;
    } else if ((s32)VolL == 0) {
        vol = -1000;
    } else {
        bit = 0x2000;
        vol = -30;
        while (!(VolL & bit)) {
            bit >>= 1;
            vol -= 30;
        }
        vol += ((bit >> 1) + (VolL - bit) * 30) / bit;
    }
    sndVoiceSetMaster(sVoice[voice], vol);
}

/* 0x800D3CCC */
static inline DcsChannel* getChannel(s32 i) {
    return &gVoice[i];
}

static inline void setVoiceVol(u16* vol, s32 v) {
    if (v < 0) {
        v = 0;
    }
    v = (v * 0x3FFF) / 255;
    vol[0] = vol[1] = v;
    if (vol[0] > 0x3FFF) {
        vol[1] -= 0x3FFF - vol[0];
        vol[0] = 0x3FFF;
    }
    if (vol[1] > 0x3FFF) {
        vol[0] -= 0x3FFF - vol[1];
    }
}

void voiceSetVolPan(s32 voice) {
    u16 vol[2];
    AXVPB** handle;
    DcsChannel* channel = getChannel(voice);
    u8 unused[4];

    setVoiceVol(vol, channel->volume);
    handle = &sVoice[voice];
    sndVoiceSetVolume(*handle, __abs(0x100 - ((channel->pan + 0x100) & 0x1FF)) >> 1);
    sndVoiceSetPan(*handle, __abs(0x100 - ((channel->pan + 0x180) & 0x1FF)) >> 1);
    SetChannelVolume(voice, vol[0], vol[0]);
}

/* 0x800D3DC4 */
BOOL voiceInUse(s32 voice) {
    DcsChannel* entry = &gVoice[voice];
    BOOL ret = FALSE;

    if (entry->cursor >= 0 || entry->duck != 0) {
        ret = TRUE;
    } else if (sVoice[voice]->pb.state != 0) {
        ret = TRUE;
    }
    return ret;
}

/* 0x800D3E24 */
#define SWAP32_MASKED(x) (((x) << 24) | (((x) << 8) & 0xFF0000) | (((x) >> 24) & 0xFF) | (((x) >> 8) & 0xFF00))

s32 BankReadHeader(FileBuf* file, BankHeader* bank) {
    s32 ret;
    s32 swap;
    char SwapStr[4];
    u32 v;

    ret = 0;
    swap = 0;
    if ((u32)FileBufGet(file, bank, 0x10) != 0x10) {
        printf("DCSERROR: ");
        printf("No BANK header found\n");
        ret = -1;
    } else {
        v = bank->id;
        SwapStr[0] = (s8)(v >> 24);
        SwapStr[1] = (v >> 16) & 0xFF;
        SwapStr[2] = (v >> 8) & 0xFF;
        SwapStr[3] = v & 0xFF;
        if (strncmp(SwapStr, "VBNK", 4) == 0) {
            swap = 1;
        } else if (strncmp(SwapStr, "KNBV", 4) == 0) {
            swap = 0;
        } else {
            printf("DCSERROR: ");
            printf("BankReadHeader NOT A BANK!\n");
            ret = -2;
        }
    }
    if (ret >= 0) {
        if (swap) {
            bank->size = SWAP32_MASKED(bank->size);
            bank->type = SWAP32_MASKED(bank->type);
            bank->count = SWAP32_MASKED(bank->count);
        }
        if ((s32)bank->count > 0x4FF) {
            printf("DCSERROR: ");
            printf("BankReadHeader TOO MANY CALLS: 0x%04x > 0x4FF", bank->count);
            ret = -5;
        } else {
            switch ((u16)bank->type) {
            case 0x106:
                if (FileBufGet(file, &bank->extra, 4) != 4) {
                    printf("DCSERROR: ");
                    printf("Incomplete BANK header found\n");
                    ret = -3;
                } else if (swap) {
                    bank->extra = SWAP32_MASKED(bank->extra);
                }
                break;
            case 0x100:
                if ((s32)bank->size != (s32)bank->count * 16) {
                    printf("DCSERROR: ");
                    printf("BankReadHeader BAD SIZE for call list");
                    ret = -4;
                }
                bank->extra = -1;
                break;
            default:
                printf("DCSERROR: ");
                printf("Unknown BANK version");
                ret = -5;
                break;
            }
        }
    }
    return ret;
}

/* 0x800D4048 */
s32 BankParseHeader(BankHeader* bank, s32* swap, s32* version) {
    char SwapStr[4];
    s32 ret = 0;
    u32 v = bank->id;

    SwapStr[0] = (s8)(v >> 24);
    SwapStr[1] = (v >> 16) & 0xFF;
    SwapStr[2] = (v >> 8) & 0xFF;
    SwapStr[3] = v & 0xFF;
    if (strncmp(SwapStr, "VBNK", 4) == 0) {
        *swap = TRUE;
    } else if (strncmp(SwapStr, "KNBV", 4) == 0) {
        *swap = FALSE;
    } else {
        printf("DCSERROR: ");
        printf("BankReadHeader NOT A BANK!\n");
        *swap = FALSE;
        *version = 0;
        ret = -1;
    }
    if (ret >= 0) {
        *version = bank->type & 0xFFFF;
        printf("DCS: ");
        printf("Bank type %d.%03d,  made with VAGBANK v%d.%03d\n", (bank->type >> 8) & 0xFF, bank->type & 0xFF, bank->type >> 24, (bank->type >> 16) & 0xFF);
    }
    return ret;
}

/* 0x800D415C */
s32 VagParseHeader(FileBuf* file, VagHeader* vag, DcsSample* sample) {
    s32 ret;
    char SwapStr[4];
    u8 ADPCMInfo[0x60];
    u32 v;

    ret = 0;
    v = vag->id;
    SwapStr[0] = v >> 24;
    SwapStr[1] = (v >> 16) & 0xFF;
    SwapStr[2] = (v >> 8) & 0xFF;
    SwapStr[3] = v & 0xFF;
    sample->predScale = 0;
    if (strncmp(SwapStr, "pGAV", 4) == 0) {
        v = vag->dataSize;
        sample->memSPU.size = sample->length = SWAP32(v);
        v = vag->sampleRate;
        sample->rate = (SWAP32(v) << 12) / 48000;
        v = vag->type;
        vag->type = SWAP32(v);
    } else if (strncmp(SwapStr, "VAGp", 4) == 0) {
        v = vag->dataSize;
        sample->length = v;
        sample->memSPU.size = v;
        sample->rate = (vag->sampleRate << 12) / 48000;
    } else {
        printf("DCSERROR: ");
        printf("VagParseHeader NOT A VAG!\n");
        sample->rate = 0;
        ret = -1;
        sample->length = 0;
        sample->memSPU.size = 0;
    }
    if (vag->type == 0x28) {
        if ((u32)FileBufGet(file, ADPCMInfo, 0x60) != 0x60) {
            ret = -1;
        }
        memcpy(sample->coef, ADPCMInfo + 0x1C, 0x20);
        /* buf has the layout of Nintendo's 0x60-byte DSP-ADPCM header (coef[16] at
         * 0x1C, ps at 0x3E); no struct for it here */
        sample->predScale = *(u16*)(ADPCMInfo + 0x3E);
#ifdef PLATFORM_PC
        { /* Nintendo's DSP-ADPCM header is big-endian */
            s32 k;
            for (k = 0; k < 8; k++) {
                sample->coef[k][0] = __builtin_bswap16(sample->coef[k][0]);
                sample->coef[k][1] = __builtin_bswap16(sample->coef[k][1]);
            }
            sample->predScale = __builtin_bswap16(sample->predScale);
        }
#endif
    } else if (vag->type == 0x29) {
        sample->predScale = 1;
    }
    return ret;
}
