/* game/audio/dcs.c: 0x800d1e04-0x800d4308 (DCS audio driver: voices, banks, samples, ARAM). */
#include "types.h"
#include "dolphin/ax.h"
#include "game/sndvoice.h"

typedef struct FileBuf FileBuf;

typedef struct MemListNode {
    u32 address;
    u32 size;
    struct MemListNode* prev;
    struct MemListNode* next;
} MemListNode;

typedef struct MemList {
    MemListNode* head;
} MemList;

typedef struct MemPoolLists {
    MemList primary;
    MemList secondary;
    s32 alignmentShift;
} MemPoolLists;

typedef struct ARQRequest {
    struct ARQRequest* next;
    u32 owner;
    u32 type;
    u32 priority;
    u32 source;
    u32 destination;
    u32 length;
    void* callback;
} ARQRequest;

typedef struct DcsBankEntry {
    s32 start; /* first call index of the bank */
    s32 count; /* number of calls, 0 = slot free */
} DcsBankEntry;

typedef struct DcsSample {
    MemListNode memSPU; /* 0x00 ARAM allocation */
    MemListNode memEE;  /* 0x10 staging RAM allocation */
    u32 rate;           /* 0x20 nonzero = slot in use */
    u32 length;         /* 0x24 */
    u16 coef[8][2];     /* 0x28 */
    u16 predScale;      /* 0x48 */
    u16 pad4A;
} DcsSample;

typedef struct DcsChannel {
    s16 volume;
    s16 pan;
    u16 duck;
    u16 pad6;
    s32 priority;
    s32 cursor; /* call-list index, -1 = none */
    DcsSample* sample;
} DcsChannel;

typedef struct BankHeader {
    u32 id;
    s32 size;
    u32 type;
    s32 count;
    s32 extra;
} BankHeader;

typedef struct VagHeader { /* PS2 VAG file header ("VAGp") */
    /* 0x00 */ u32 id;
    /* 0x04 */ u32 type;       /* version */
    /* 0x08 */ u32 reserved;
    /* 0x0C */ u32 dataSize;
    /* 0x10 */ u32 sampleRate;
} VagHeader;

/* The data below is one contiguous block; DcsLayout is a view of it for code that addresses it from its base. */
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

static DcsBankEntry dcsBanks[16];  /* 0x802C9EE0 */
static DcsSample dcsSamples[2048]; /* 0x802C9F60 */
static u16 dcsCallStart[2048];     /* 0x802F0F60-0x1000 */
static u16 dcsCallInstr[10240];
static MemPoolLists dcsPool;
static DcsChannel ch_info[12];
static ARQRequest dcsSampleReq;
static ARQRequest dcsAramReq;
/* GUESS: a 32-byte-aligned 0x8000-byte buffer that no code on GC references
 * (name and type unknown; ARAM transfers need 32-byte alignment). */
static u8 dcsUnusedBuf[0x8000] ATTRIBUTE_ALIGN(32);

extern AXVPB* sVoice[14];

/* .data */
u32 dcsSecretCode[16] = {
    0x00200000, 0x10200000, 0x20200000, 0x40200000, 0x80200000, 0x00200000, 0x00000000, 0x00200000,
    0x80200000, 0x40200000, 0x20200000, 0x10200000, 0x00200000, 0x00000000, 0x00200000, 0x00000000,
};

/* .sdata */
s32 DUCK_SCALE = 0x100;

/* .sbss (the compiler places uninitialized globals in reverse order of definition) */
u32 dcsVoiceActiveMask;
u32 dcsCodeRepeat;
u32 dcsCodePos;
u32 dcsCodeLastInput;
s32 dcsLastBankInstr;
s32 dcsNextVoice;
volatile u8 dcsAramBusy;
volatile u8 dcsSampleBusy;
s32 dcsFreeSampleHint;
s32 dcsPitchShift;
s32 dcsResetPending;
s32 dcsDuckTotal;
s32 dcsBankUnloadClear;
s32 dcsNumCallInstr;
s32 dcsNumCalls;
s32 dcsNumSamples;
s32 dcsNumBanks;

int printf(const char* format, ...);
int strncmp(const char* a, const char* b, unsigned long n);
void* memcpy(void* dst, const void* src, u32 n);
void* memset(void* dst, int c, u32 n);
void* memmove(void* dst, const void* src, u32 n);
void DCFlushRange(void* addr, u32 nBytes);
void DCInvalidateRange(void* addr, u32 nBytes);
void ARQPostRequest(ARQRequest* req, u32 owner, u32 type, u32 priority, u32 src, u32 dst, u32 len, void* cb);

s32 BytesFree(void);
void* AllocHiMem(s32 size);
void ResetAllocTot(void);
void listVerifyHook(void);
s32 dcsMemLock(s32);
s32 dcsMemUnlock(s32);
void dcsMemLockTag(s32 slot, u32 tag);
u32 pool_new(MemList* list);
void pool_alloc(MemPoolLists* pool, MemListNode* node);
void pool_free(MemPoolLists* pool, MemListNode* node);
s32 pool_dispose(MemPoolLists* pool, u32 address, u32 size, s32 mode);
s32 pool_garbage_collect(MemPoolLists* pool, s32 (*cb)(void*, s32));
s32 pool_alloc_at(MemPoolLists* pool, MemListNode* node, s32 size, s32 arg);
s32 pool_dispose_and_alloc(MemPoolLists* pool, MemListNode* node, s32 size);

FileBuf* FileBufStart(s32 id);
s32 FileBufReopen(FileBuf* file);
s32 FileBufClose(FileBuf* file);
s32 FileBufGet(FileBuf* file, void* dst, s32 len);

s32 dcsVoiceStart(s32, s32, s32);
s32 dcsVoicePlay(s32);
s32 dcsVoiceSetupAdpcm(s32);
s32 dcsVoiceStartAx(s32);
void dcsVoiceUpdate(s32);
void dcsVoiceSetMaster(s32, u32, u32);
BOOL dcsVoiceInUse(s32);
s32 update_chinfo(s32);
s32 AudioQueUpdate(s32);
s32 dcsSampleStream(void*, s32);
s32 dcsSampleUpload(MemListNode*, s32);
s32 dcsSampleAllocUpload(DcsSample*, s32);
s32 dcsBankCheckSamples(s32, s32);
s32 dcsReadVags(FileBuf*, BankHeader*);
s32 dcsReadCalls(FileBuf*, BankHeader*);
s32 BankReadHeader(FileBuf*, BankHeader*);
s32 BankParseHeader(BankHeader*, s32*, s32*);
s32 VagParseHeader(FileBuf*, VagHeader*, DcsSample*);
void dcsSetStreamFlag(void*, s32);
void dcsSampleCallback(void);
void dcsAramCallback(void);

#define SWAP32(x) (((x) << 24) | (((x) << 8) & 0xFF0000) | ((x) >> 24) | (((x) >> 8) & 0xFF00))

/* 0x800D1E04 */
#pragma push
#pragma exceptions on
void dcsChannelPlay(u32 arg0) {
    if (arg0 != dcsCodeLastInput) {
        dcsCodeLastInput = arg0;
        dcsCodeRepeat = 0;
        if ((arg0 & 0x0FDC0000) || dcsCodePos == 0xF) {
            dcsCodePos = 0;
        } else if ((arg0 & 0xF0F00000) == dcsSecretCode[dcsCodePos]) {
            dcsCodePos++;
        }
    } else {
        if (++dcsCodeRepeat > 0xF) {
            if (dcsCodePos == 0xF) {
                dcsPitchShift = !dcsPitchShift;
                dcsVoiceStart(0x1001, 0x7F7F, 0xFF);
            }
            dcsCodePos = 0;
            dcsCodeRepeat = 0;
        }
    }
}
#pragma pop

/* 0x800D1ED0 */
#pragma push
#pragma exceptions on
static inline void ShiftSlots(u16* p) {
    s32 j;
    s32 delta;

    if (*p != 0) {
        delta = (-*p * DUCK_SCALE) >> 8;
        dcsDuckTotal += delta;
        for (j = 0; j < 12; j++) {
            if (dcsVoiceInUse(j)) {
                ch_info[j].volume -= delta;
                dcsVoiceUpdate(j);
            }
        }
        *p = 0;
    }
}

#pragma optimize_for_size on
s32 update_chinfo(s32 arg0) {
    s32 i;
    s32 bits;
    s32 unused[2];

    bits = arg0 & 0xFFF;
    i = 0;
    dcsMemLockTag(0, bits);
    dcsMemLock(bits);
    while (bits != 0) {
        if (bits & 1) {
            ShiftSlots(&ch_info[i].duck);
            ch_info[i].cursor = -1;
            dcsVoiceActiveMask &= ~(1 << i);
            AXSetVoiceState(sVoice[i], 0);
        }
        if (++i >= 12) {
            break;
        }
        bits >>= 1;
    }
    return 0;
}
#pragma optimize_for_size reset
#pragma pop

/* 0x800D1FFC */
#pragma push
#pragma optimize_for_size on
#pragma exceptions on
s32 dcsChannelSetVolPan(s32 arg0, s16 arg1) {
    u16 vol[2];
    DcsChannel* e;
    s32 i;
    s32 mask;
    AXVPB** h;
    s16* pan;
    s16 d;
    s32 v;
    s32 l;

    mask = arg0 & 0xFFF;
    for (i = 0; mask != 0; mask >>= 1, i++) {
        if (!(mask & 1)) {
            continue;
        }
        e = &ch_info[i];
        pan = &e->pan;
        d = arg1 - *pan;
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
        *pan += d;
        if (*pan > 0x1FF) {
            *pan -= 0x400;
        }
        if (*pan < -0x200) {
            *pan += 0x400;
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
        dcsVoiceSetMaster(i, l, l);
    }
    return 0;
}
#pragma pop

/* 0x800D21B4 */
#pragma push
#define ABS800D21B4(x) ((((x) >> 31) ^ (x)) - ((x) >> 31))
#pragma exceptions on
#pragma optimize_for_size on
s32 dcsChannelSetVolPan2(s32 mask, s32 target) {
    u16 vol[2];
    DcsChannel* voice;
    s32 i;
    s32 diff;
    s32 v;
    s32 p;
    AXVPB** handle;

    mask &= 0xFFF;
    target -= dcsDuckTotal;
    for (i = 0; mask != 0; mask >>= 1, i++) {
        voice = &ch_info[i];
        diff = target - voice->volume;
        if ((mask & 1) && diff != 0) {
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
            vol[0] = vol[1] = v;
            if (vol[0] > 0x3FFF) {
                vol[1] -= 0x3FFF - vol[0];
                vol[0] = 0x3FFF;
            }
            if (vol[1] > 0x3FFF) {
                vol[0] -= 0x3FFF - vol[1];
            }
            handle = &sVoice[i];
            p = 0x100 - ((voice->pan + 0x100) & 0x1FF);
            sndVoiceSetVolume(*handle, ABS800D21B4(p) >> 1);
            p = 0x100 - ((voice->pan + 0x180) & 0x1FF);
            sndVoiceSetPan(*handle, ABS800D21B4(p) >> 1);
            dcsVoiceSetMaster(i, vol[0], vol[0]);
        }
    }
    return 0;
}
#pragma pop

/* 0x800D2314 */
#pragma push
static inline s32 fn_800D2314_inline(MemList* list) {
    s32 result = pool_new(list);
    return result;
}
void dcsAllocReset(s32* arg0) {
    *arg0 = fn_800D2314_inline(&dcsPool.primary);
}
#pragma pop

/* 0x800D2350 */
#pragma push
s32 dcsBankQuery(s32 arg0, s32* arg1, s32* arg2) {
    s32 i = arg0 - 1;
    s32 ret = 1;
    if (arg0 != 0) {
        *arg1 = ((i + 1) << 12) + 1;
        *arg2 = dcsBanks[i].count;
    } else {
        *arg1 = 0;
        ret = 0;
        *arg2 = 0;
    }
    return ret;
}
#pragma pop

/* 0x800D23A0 */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
static inline u16* FindMarker(u16* table, s32 count, s32 start) {
    u16* s;

    for (s = table + start; s < table + count; s++) {
        if (*s & 0x8000) {
            break;
        }
    }
    return s;
}

static inline void LowerSlots23A0(s32 delta) {
    s32 j;

    for (j = 0; j < 12; j++) {
        if (dcsVoiceInUse(j)) {
            ch_info[j].volume -= delta;
            dcsVoiceUpdate(j);
        }
    }
}

s32 dcsVoiceStart(s32 arg0, s32 arg1, s32 arg2) {
    s32 ret = -1;
    s32 idx;
    u16* d;
    s32 delta;

    idx = (arg0 & 0xFFF) + dcsBanks[(arg0 >> 12) - 1].start;
    if (idx > 0 && idx <= dcsNumCalls) {
        d = FindMarker(dcsCallInstr, 0x2800, dcsCallStart[idx - 1]) + 1;
        ret = dcsVoicePlay(arg2);
        if (ret >= 0) {
            ch_info[ret].volume = ((arg1 >> 16) * d[0]) / 127 - dcsDuckTotal;
            ch_info[ret].pan = (u16)arg1;
            ch_info[ret].duck = 0;
            ch_info[ret].priority = (arg2 << 16) | d[2];
            ch_info[ret].cursor = -1;
            if (d[1] != 0) {
                delta = (d[1] * DUCK_SCALE) >> 8;
                dcsDuckTotal += delta;
                LowerSlots23A0(delta);
            }
            ch_info[ret].duck = d[1];
            ch_info[ret].cursor = dcsCallStart[idx - 1];
            dcsVoiceSetupAdpcm(ret);
        }
    }
    return ret;
}
#pragma optimize_for_size reset
#pragma pop

/* 0x800D2534 */
#pragma push
#pragma exceptions on
s32 AudioStillLoading(void) {
    s32 cur;

    while ((cur = dcsNumBanks) != 0) {
        AudioQueUpdate(cur);
    }
    return 1;
}
#pragma pop

/* 0x800D2568 */
#pragma push
void dcsQuePoll(void) {
    AudioQueUpdate(dcsNumBanks);
}
#pragma pop

/* 0x800D258C */
#pragma push
static inline void freeEntry800D258C(u16* q) {
    s32 idx = *q & 0xFFF;
    DcsSample* slot;
    if (idx >= 0 && idx < 0x800) {
        slot = &dcsSamples[idx];
        if (slot->rate != 0) {
            if (slot->memSPU.address != 0) {
                pool_alloc(&dcsPool, &slot->memSPU);
            }
            slot->rate = 0;
            slot->predScale = 0;
        }
        if (dcsFreeSampleHint > idx) {
            dcsFreeSampleHint = idx;
        }
    }
}

static inline void trimSlots800D258C(void) {
    s32 n;
    while ((n = dcsNumSamples) > 0) {
        if (dcsSamples[n - 1].rate != 0) {
            break;
        }
        dcsNumSamples--;
    }
}

static inline void trimEntries800D258C(void) {
    s32 n;
    while ((n = dcsNumBanks) > 0) {
        if (dcsBanks[n - 1].count != 0) {
            break;
        }
        dcsNumBanks--;
    }
}

static inline s32 entryLen800D258C(s32 i) {
    s32 len = dcsBanks[i].count;
    return len;
}

#pragma optimize_for_size on
s32 AudioQueUpdate(s32 arg0) {
    s32 len;
    s32 i;
    s32 j;
    s32 start;
    s32 end;
    s32 diff;
    s32 first;
    s32 last;
    s32 ret = 0;

    update_chinfo(0xFFF);
    if (dcsDuckTotal != 0) {
        printf("DCSERROR: ");
        printf("Duck nonzero (%d) -- resetting\n", dcsDuckTotal);
        dcsDuckTotal = 0;
    }
    if (arg0 - 1 < 0 || (i = arg0 - 1) >= 16) {
        return -1;
    }
    len = entryLen800D258C(i);
    if (len != 0) {
        start = dcsBanks[i].start;
        end = start + len;
        first = dcsCallStart[start];
        if (end < dcsNumCalls) {
            last = dcsCallStart[end];
        } else {
            last = dcsNumCallInstr;
        }
        diff = last - first;
        for (j = first; j < last; j++) {
            freeEntry800D258C(&dcsCallInstr[j]);
            if (dcsCallInstr[j] & 0x8000) {
                j += 3;
            }
        }
        trimSlots800D258C();
        if (last < dcsNumCallInstr) {
            memmove(&dcsCallInstr[first], &dcsCallInstr[last], (dcsNumCallInstr - last) * 2);
        }
        dcsNumCallInstr -= diff;
        for (j = end; j < dcsNumCalls; j++) {
            dcsCallStart[j - len] = dcsCallStart[j] - diff;
        }
        dcsNumCalls -= len;
        dcsBanks[i].start = 0;
        dcsBanks[i].count = 0;
        for (j = 0; j < dcsNumBanks; j++) {
            if (dcsBanks[j].start > start) {
                dcsBanks[j].start -= len;
            }
        }
        trimEntries800D258C();
        ret = 1;
    }
    pool_garbage_collect(&dcsPool, (void*)dcsSampleStream);
    return ret;
}
#pragma pop

/* 0x800D285C */
#pragma push
#pragma exceptions on
static inline s32 findFreeSlot(DcsBankEntry* banks) {
    s32 i;
    for (i = 0; i < 16; i++) {
        if (banks[i].start == 0 && banks[i].count == 0) {
            break;
        }
    }
    return i;
}

#pragma optimize_for_size on
s32 dcsBankLoad(s32 arg0) {
    BankHeader sp14;
    s32 ret = 0;
    s32 err = 0;
    FileBuf* h;
    s32 start = dcsNumCalls;
    s32 i;
    DcsBankEntry* e;

    h = FileBufStart(arg0);
    if (h != NULL && FileBufReopen(h) != 0) {
        dcsSetStreamFlag(h, 0);
        err = BankReadHeader(h, &sp14);
        if (err == 0) {
            err = dcsReadCalls(h, &sp14);
        }
        if (err == 0) {
            i = findFreeSlot(dcsBanks);
            if (dcsNumBanks <= i) {
                dcsNumBanks = i + 1;
            }
            e = &dcsBanks[i];
            e->count = dcsNumCalls - start;
            if (e->count == 0) {
                err = 1;
            } else {
                e->start = start;
                dcsLastBankInstr = dcsCallStart[start];
                ret = (e - dcsBanks) + 1;
                err = dcsReadVags(h, &sp14);
                if (err != 0) {
                    AudioQueUpdate(ret);
                }
            }
        }
        FileBufClose(h);
    }
    if (dcsResetPending != 0) {
        ret = -2;
    } else if (err != 0) {
        ret = -1;
    }
    dcsResetPending = 0;
    return ret;
}
#pragma pop

/* 0x800D29D4 */
#pragma push
void dcsRequestReset(void) {
    dcsResetPending = 1;
}
#pragma pop

/* 0x800D29E0 */
#pragma push
#pragma optimize_for_size on
s32 dcsBankUnload(u32* arg0) {
    s32 i;

    if (arg0[0] != 0) {
        pool_dispose(&dcsPool, arg0[0], arg0[1], 0x40);
    }
    dcsBankUnloadClear = 0;
    DUCK_SCALE = arg0[7];
    dcsDuckTotal = 0;
    dcsResetPending = 0;
    for (i = 0; i < 12; i++) {
        ch_info[i].cursor = -1;
    }
    return 0;
}
#pragma pop

/* 0x800D2A68 */
#pragma push
static inline s32 findFreeSlotG800D2A68(void) {
    s32 i;

    if (dcsFreeSampleHint >= 0x800) {
        return -1;
    }
    while (dcsSamples[i = dcsFreeSampleHint].rate != 0) {
        if (++dcsFreeSampleHint >= 0x800) {
            return -1;
        }
    }
    return i;
}

#pragma opt_lifetimes off
s32 dcsReadVags(FileBuf* file, BankHeader* hdr) {
    s32 idx;
    DcsSample* slot;
    s32 err;
    s32 n;
    s32 start;
    s32 alloc;
    s32 size;
    u8 buf[0x30];
    u8 pad[4];

    err = 0;
    start = 0;
    n = hdr->extra;
    while (n--) {
        if ((u32)FileBufGet(file, buf, 0x30) != 0x30) {
            break;
        }
        idx = findFreeSlotG800D2A68();
        if (idx < 0) {
            err = 1;
            break;
        }
        slot = (DcsSample*)((u8*)dcsBanks + idx * 0x4C);
        slot = (DcsSample*)((u8*)slot + 0x80);
        if (slot->memSPU.address != 0 || slot->memEE.address != 0) {
            printf("DCSFATAL: ");
            printf("OVERWRITE existing SAMPLE (%d)\n", idx);
            listVerifyHook();
        }
        if (VagParseHeader(file, (VagHeader*)buf, slot) >= 0) {
            size = slot->length;
            if (BytesFree() >= (alloc = (size + 0x3F) & ~0x3F)) {
                slot->memEE.address = (u32)AllocHiMem(alloc);
                slot->memEE.size = alloc;
                slot->memEE.prev = &slot->memEE;
                slot->memEE.next = &slot->memEE;
                memset((void*)slot->memEE.address, 0, alloc);
                if (size == FileBufGet(file, (void*)slot->memEE.address, size)) {
                    dcsSampleUpload(&slot->memEE, 0);
                    slot->memEE.address = 0;
                    slot->memEE.size = 0;
                    if (dcsNumSamples <= idx) {
                        dcsNumSamples = idx + 1;
                    }
                } else {
                    err = 1;
                }
                ResetAllocTot();
            } else {
                err = 1;
            }
        } else {
            err = 1;
        }
        if (err != 0 || dcsResetPending != 0) {
            if (idx >= 0 && idx < 0x800) {
                if (slot->rate != 0) {
                    if (slot->memSPU.address != 0) {
                        pool_alloc(&dcsPool, &slot->memSPU);
                    }
                    slot->rate = 0;
                    slot->predScale = 0;
                }
                if (dcsFreeSampleHint > idx) {
                    dcsFreeSampleHint = idx;
                }
            }
            dcsBankCheckSamples(start, 0);
            break;
        }
        if (idx != start) {
            dcsBankCheckSamples(start, idx - start);
        }
        start = idx + 1;
    }
    if (n > 0) {
        printf("DCSERROR: ");
        printf("%d samples read OK -- %d PUNTED\n", hdr->extra - n, n);
    }
    return err;
}
#pragma opt_lifetimes reset
#pragma pop

/* 0x800D2CEC */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
s32 dcsReadCalls(FileBuf* file, BankHeader* hdr) {
    s32 ret;
    u16* dst;
    s32 count;
    u32* src;
    u16* end;
    s32 swap;
    s32 type;
    s32 n;
    s32 k;

    ret = 1;
    if (BankParseHeader(hdr, &swap, &type) >= 0) {
        ret = 0;
        dst = &dcsCallInstr[dcsNumCallInstr];
        count = hdr->count;
        switch (type) {
        case 0x100:
            if ((u32)dst & 3) {
                src = (u32*)(dst + 1);
            } else {
                src = (u32*)dst;
            }
            if (hdr->size != FileBufGet(file, src, hdr->size)) {
                printf("DCSERROR: ");
                printf("BANK End of file in CALL list\n");
                ret = 1;
                goto done;
            }
            end = &dcsCallInstr[dcsNumCallInstr + hdr->size / 4];
            while (count-- != 0) {
                if (dcsNumCalls >= 0x800) {
                    printf("DCSERROR: ");
                    printf("BANK max call index exceeded\n");
                    goto done;
                }
                dcsCallStart[dcsNumCalls] = dcsNumCallInstr;
                if (dcsNumCallInstr + 4 > 0x2800) {
                    printf("DCSERROR: ");
                    printf("BANK max call instructions exceeded\n");
                    goto done;
                }
                if (dst > end) {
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
                dcsNumCallInstr += 4;
                dcsNumCalls++;
            }
            break;
        default:
            if (hdr->size != FileBufGet(file, dst, hdr->size)) {
                printf("DCSERROR: ");
                printf("BANK End of file in CALL list\n");
                ret = 1;
                goto done;
            }
            n = hdr->size / 2;
            end = &dcsCallInstr[dcsNumCallInstr + n];
            if (swap) {
                for (k = n - 1; k >= 0; k--) {
                    dst[k] = ((dst[k] << 8) & 0xFF00) | ((dst[k] >> 8) & 0xFF);
                }
            }
            while (count-- != 0) {
                if (dcsNumCalls >= 0x800) {
                    printf("DCSERROR: ");
                    printf("BANK max call index exceeded\n");
                    goto done;
                }
                dcsCallStart[dcsNumCalls] = dcsNumCallInstr;
                do {
                    if (dcsNumCallInstr + 3 >= 0x2800) {
                        printf("DCSERROR: ");
                        printf("BANK max call instructions exceeded\n");
                        goto done;
                    }
                    if (dst > end) {
                        printf("DCSERROR: ");
                        printf("BANK nCall exceeds size\n");
                        goto done;
                    }
                    dcsNumCallInstr++;
                } while (!(*dst++ & 0x8000));
                dst += 3;
                dcsNumCallInstr += 3;
                dcsNumCalls++;
            }
            break;
        }
        if (dst != end) {
            printf("DCSERROR: ");
            printf("BANK call list size mismatches header\n");
        }
    }
done:
    return ret;
}
#pragma pop

/* 0x800D30B4 */
#pragma push
#pragma exceptions on
#pragma cplusplus on
extern "C" s32 dcsBankCheckSamples(s32 arg0, s32 arg1) {
    s32 i;
    u16* p;
    s32 v;

    for (i = dcsLastBankInstr; i < dcsNumCallInstr; i++) {
        p = &dcsCallInstr[i];
        v = *p & 0xFFF;
        if (v >= arg0) {
            if (v + arg1 > 0xFFF) {
                printf("DCSERROR: ");
                printf("BANK max sample index exceeded\n");
                arg1 = 0;
            }
            if (arg1 == 0) {
                *p |= 0xFFF;
            } else {
                *p += arg1;
            }
        }
        if (*p & 0x8000) {
            i += 3;
        }
    }
    return 0;
}
#pragma cplusplus reset
#pragma pop

/* 0x800D3184 */
#pragma push
#pragma exceptions on
static inline u32 getPos0(AXPBADDR* p) { return (p->endAddressHi << 16) + p->endAddressLo; }
static inline u32 getPos1(AXPBADDR* p) { return (p->currentAddressHi << 16) + p->currentAddressLo; }

#pragma optimize_for_size on
void dcsServiceQueue(void) {
    s32 i;

    for (i = 0; i < 12; i++) {
        if (dcsVoiceActiveMask & (1 << i)) {
            AXPBADDR* p = &sVoice[i]->pb.addr;
            if (getPos0(p) - getPos1(p) < 0xC0) {
                dcsVoiceSetupAdpcm(i);
            }
        }
    }
}
#pragma optimize_for_size reset
#pragma pop

/* 0x800D321C */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
static inline void ScaleSlots800D321C(s32 n) {
    s32 j;

    n = (n * DUCK_SCALE) >> 8;
    dcsDuckTotal += n;
    for (j = 0; j < 12; j++) {
        if (dcsVoiceInUse(j)) {
            ch_info[j].volume -= n;
            dcsVoiceUpdate(j);
        }
    }
}

static inline BOOL IsSlotBusy800D321C(s32 i) {
    BOOL ret = FALSE;

    if (ch_info[i].cursor >= 0 || ch_info[i].duck != 0) {
        ret = TRUE;
    } else if (sVoice[i]->pb.state != 0) {
        ret = TRUE;
    }
    return ret;
}

s32 dcsVoicePlay(s32 arg0) {
    s32 start = dcsNextVoice;
    s32 max = -1;
    s32 free = 1;
    s32 best = -1;

    do {
        DcsChannel* slot = &ch_info[dcsNextVoice];
        if (!IsSlotBusy800D321C(dcsNextVoice)) {
            best = dcsNextVoice;
            free = 0;
            break;
        }
        if (max < slot->priority) {
            max = slot->priority;
            if (max <= arg0) {
                best = dcsNextVoice;
            }
        }
        if (++dcsNextVoice >= 12) {
            dcsNextVoice = 0;
        }
    } while (dcsNextVoice != start);

    if (best >= 0 && free) {
        dcsMemUnlock(best);
        dcsVoiceActiveMask &= ~(1 << dcsNextVoice);
        if (ch_info[best].duck != 0) {
            ScaleSlots800D321C(-ch_info[best].duck);
        }
    }
    return best;
}
#pragma optimize_for_size reset
#pragma pop

/* 0x800D33B8 */
#pragma push
static inline void AdjustSlots800D33B8(s32 delta) {
    s32 j;

    dcsDuckTotal += delta;
    for (j = 0; j < 12; j++) {
        if (dcsVoiceInUse(j)) {
            ch_info[j].volume -= delta;
            dcsVoiceUpdate(j);
        }
    }
}

#pragma exceptions on
#pragma optimize_for_size on
s32 dcsVoiceSetupAdpcm(s32 arg0) {
    s32 delta;
    s32 cur;
    u16 flags;
    DcsSample* e;

    cur = ch_info[arg0].cursor;
    ch_info[arg0].cursor = -1;
    if (cur < 0) {
        if (ch_info[arg0].duck != 0) {
            delta = -ch_info[arg0].duck;
            AdjustSlots800D33B8(delta = (delta * DUCK_SCALE) >> 8);
        }
        ch_info[arg0].duck = 0;
    } else {
        flags = dcsCallInstr[cur];
        e = &dcsSamples[flags & 0xFFF];
        ch_info[arg0].sample = e;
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
            AXSetVoiceAdpcm(sVoice[arg0], &adpcm);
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
            AXSetVoiceAddr(sVoice[arg0], &addr);
            AXSetVoiceSrcType(sVoice[arg0], 1);
        }
        if (dcsVoiceStartAx(arg0)) {
            pool_free(&dcsPool, &e->memSPU);
            if (flags & 0x2000) {
                while (!(dcsCallInstr[cur] & 0x4000)) {
                    cur--;
                }
            } else if (flags & 0x8000) {
                cur = -1;
            } else {
                cur++;
            }
            ch_info[arg0].cursor = cur;
            if (cur >= 0 || ch_info[arg0].duck != 0) {
                dcsVoiceActiveMask |= 1 << arg0;
            }
        }
    }
    return 0;
}
#pragma pop

/* 0x800D3608 */
#pragma push
static inline s32 fn_800D3608_inner(MemListNode* p, s32 arg1) {
    return dcsSampleUpload(p, arg1);
}

#pragma optimize_for_size on
s32 dcsSampleStream(void* arg0, s32 arg1) {
    s32 ret;
    MemListNode* p;

    p = &((DcsSample*)arg0)->memEE;
    dcsSampleAllocUpload(arg0, 0);
    pool_alloc(&dcsPool, arg0);
    ret = fn_800D3608_inner(p, arg1);
    p->address = 0;
    p->size = 0;
    ResetAllocTot();
    return ret;
}
#pragma pop

/* 0x800D3674 */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
s32 dcsSampleUpload(MemListNode* arg0, s32 arg1) {
    DcsLayout* p = (DcsLayout*)dcsBanks;
    u32* dst = (u32*)((u8*)arg0 + ((u8*)&p->samples[0].memSPU - (u8*)&p->samples[0].memEE));
    MemPoolLists* buf = &p->pool;
    if (arg1 != 0) {
        pool_alloc_at(buf, (MemListNode*)dst, arg0->size, arg1);
    } else {
        pool_dispose_and_alloc(buf, (MemListNode*)dst, arg0->size);
    }
    if (*dst == 0) {
        return -2;
    }
    DCFlushRange((void*)arg0->address, arg0->size);
    dcsSampleBusy = 1;
    ARQPostRequest(&p->sampleReq, 0, 0, 1, arg0->address, *dst, arg0->size, dcsSampleCallback);
    while (dcsSampleBusy != 0) {
    }
    return 0;
}
#pragma optimize_for_size reset
#pragma pop

/* 0x800D374C */
#pragma push
#pragma exceptions on
static inline BOOL fn_800D374C_IsLoaded(DcsSample* arg0) {
    BOOL found = FALSE;
    s32 i;
    for (i = 0; i < 12; i++) {
        if (dcsVoiceInUse(i) && ch_info[i].sample == arg0) {
            found = TRUE;
            break;
        }
    }
    return found;
}

#pragma optimize_for_size on
s32 dcsSampleAllocUpload(DcsSample* arg0, s32 unused) {
    MemListNode* node = &arg0->memEE;

    if (fn_800D374C_IsLoaded(arg0)) {
        return -1;
    }
    if ((u32)BytesFree() < ((arg0->memSPU.size + 0x3F) & ~0x3F)) {
        return -2;
    }
    node->address = (u32)AllocHiMem((arg0->memSPU.size + 0x3F) & ~0x3F);
    node->size = (arg0->memSPU.size + 0x3F) & ~0x3F;
    node->prev = node;
    node->next = node;
    DCFlushRange((void*)node->address, arg0->memSPU.size);
    dcsSampleBusy = 1;
    ARQPostRequest(&dcsSampleReq, 0, 1, 1, arg0->memSPU.address, node->address, arg0->memSPU.size, dcsSampleCallback);
    while (dcsSampleBusy != 0) {
    }
    DCInvalidateRange((void*)node->address, arg0->memSPU.size);
    return 0;
}
#pragma optimize_for_size reset
#pragma pop

/* 0x800D3874 */
#pragma push
#pragma optimize_for_size on
void dcsAramReadTop(void* dst, u32 len) {
    u32 src;
    dcsAramBusy = 1;
    src = 0x01000000 - len;
    DCFlushRange(dst, len);
    ARQPostRequest(&dcsAramReq, 0, 1, 1, src, (u32)dst, len, dcsAramCallback);
    while (dcsAramBusy != 0) {
    }
    DCInvalidateRange(dst, len);
}
#pragma optimize_for_size reset
#pragma pop

/* 0x800D38F8 */
#pragma push
#pragma optimize_for_size on
void dcsAramWriteTop(void* src, u32 len) {
    u32 dst;
    dcsAramBusy = 1;
    dst = 0x01000000 - len;
    DCFlushRange(src, len);
    ARQPostRequest(&dcsAramReq, 0, 0, 1, (u32)src, dst, len, dcsAramCallback);
    while (dcsAramBusy != 0) {
    }
}
#pragma optimize_for_size reset
#pragma pop

/* 0x800D3970 */
#pragma push
#pragma optimize_for_size on
void dcsAramWrite(void* src, u32 dst, u32 len) {
    dcsAramBusy = 1;
    DCFlushRange(src, len);
    ARQPostRequest(&dcsAramReq, 0, 0, 1, (u32)src, dst, len, dcsAramCallback);
    while (dcsAramBusy != 0) {
    }
}
#pragma optimize_for_size reset
#pragma pop

/* 0x800D39E8 */
#pragma push
#pragma optimize_for_size on
void dcsAramRead(u32 src, void* dst, u32 len) {
    dcsAramBusy = 1;
    DCFlushRange(dst, len);
    ARQPostRequest(&dcsAramReq, 0, 1, 1, src, (u32)dst, len, dcsAramCallback);
    while (dcsAramBusy != 0) {
    }
    DCInvalidateRange(dst, len);
}
#pragma optimize_for_size reset
#pragma pop

/* 0x800D3A70 */
#pragma push
void dcsAramCallback(void) {
    dcsAramBusy = 0;
}

void dcsSampleCallback(void) {
    dcsSampleBusy = 0;
}
#pragma pop

/* 0x800D3A88 */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
s32 dcsVoiceStartAx(s32 arg0) {
    DcsChannel* e = &ch_info[arg0];
    u16 left;
    AXVPB** h;
    DcsSample* obj;
    u16 right;
    AXPBSRC sp;
    char unused[4];
    s32 l;
    s32 v;
    f32 f;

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
    h = &sVoice[arg0];
    sndVoiceSetVolume(*h, __abs(0x100 - ((e->pan + 0x100) & 0x1FF)) >> 1);
    sndVoiceSetPan(*h, __abs(0x100 - ((e->pan + 0x180) & 0x1FF)) >> 1);
    l = left;
    dcsVoiceSetMaster(arg0, l, l);
    f = (f32)(((obj->rate << dcsPitchShift) * 48000) >> 12) / 32000.0f;
    sp.ratioHi = f;
    f -= (s32)f;
    sp.ratioLo = 65536.0 * f;
    sp.currentAddressFrac = 0;
    sp.last_samples[0] = 0;
    sp.last_samples[1] = 0;
    sp.last_samples[2] = 0;
    sp.last_samples[3] = 0;
    AXSetVoiceSrc(*h, &sp);
    AXSetVoiceState(*h, 1);
    return 1;
}
#pragma optimize_for_size reset
#pragma pop

/* 0x800D3C40 */
#pragma push
void dcsVoiceSetMaster(s32 arg0, u32 arg1, u32 arg2) {
    s32 vol;
    u32 bit;

    if (arg1 == 0x3FFF) {
        vol = 0;
    } else if ((s32)arg1 == 0) {
        vol = -1000;
    } else {
        bit = 0x2000;
        vol = -30;
        while (!(arg1 & bit)) {
            bit >>= 1;
            vol -= 30;
        }
        vol += ((bit >> 1) + (arg1 - bit) * 30) / bit;
    }
    sndVoiceSetMaster(sVoice[arg0], vol);
}
#pragma pop

/* 0x800D3CCC */
#pragma push
#pragma exceptions on
static inline DcsChannel* GetVoice800D3CCC(s32 i) {
    return &ch_info[i];
}

static inline void SetVoiceVol800D3CCC(u16* vol, s32 v) {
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

#pragma optimize_for_size on
void dcsVoiceUpdate(s32 arg0) {
    u16 vol[2];
    AXVPB** handle;
    DcsChannel* voice = GetVoice800D3CCC(arg0);
    char unused[8];

    SetVoiceVol800D3CCC(vol, voice->volume);
    handle = &sVoice[arg0];
    sndVoiceSetVolume(*handle, __abs(0x100 - ((voice->pan + 0x100) & 0x1FF)) >> 1);
    sndVoiceSetPan(*handle, __abs(0x100 - ((voice->pan + 0x180) & 0x1FF)) >> 1);
    dcsVoiceSetMaster(arg0, vol[0], vol[0]);
}
#pragma pop

/* 0x800D3DC4 */
#pragma push
BOOL dcsVoiceInUse(s32 arg0) {
    DcsChannel* entry = &ch_info[arg0];
    BOOL ret = FALSE;

    if (entry->cursor >= 0 || entry->duck != 0) {
        ret = TRUE;
    } else if (sVoice[arg0]->pb.state != 0) {
        ret = TRUE;
    }
    return ret;
}
#pragma pop

/* 0x800D3E24 */
#pragma push
#define SWAP32_MASKED(x) (((x) << 24) | (((x) << 8) & 0xFF0000) | (((x) >> 24) & 0xFF) | (((x) >> 8) & 0xFF00))

#pragma optimize_for_size on
s32 BankReadHeader(FileBuf* file, BankHeader* hdr) {
    s32 ret;
    s32 swap;
    char tag[4];
    u32 v;

    ret = 0;
    swap = 0;
    if ((u32)FileBufGet(file, hdr, 0x10) != 0x10) {
        printf("DCSERROR: ");
        printf("No BANK header found\n");
        ret = -1;
    } else {
        v = hdr->id;
        tag[0] = (s8)(v >> 24);
        tag[1] = (v >> 16) & 0xFF;
        tag[2] = (v >> 8) & 0xFF;
        tag[3] = v & 0xFF;
        if (strncmp(tag, "VBNK", 4) == 0) {
            swap = 1;
        } else if (strncmp(tag, "KNBV", 4) == 0) {
            swap = 0;
        } else {
            printf("DCSERROR: ");
            printf("BankReadHeader NOT A BANK!\n");
            ret = -2;
        }
    }
    if (ret >= 0) {
        if (swap) {
            hdr->size = SWAP32_MASKED(hdr->size);
            hdr->type = SWAP32_MASKED(hdr->type);
            hdr->count = SWAP32_MASKED(hdr->count);
        }
        if ((s32)hdr->count > 0x4FF) {
            printf("DCSERROR: ");
            printf("BankReadHeader TOO MANY CALLS: 0x%04x > 0x4FF", hdr->count);
            ret = -5;
        } else {
            switch ((u16)hdr->type) {
            case 0x106:
                if (FileBufGet(file, &hdr->extra, 4) != 4) {
                    printf("DCSERROR: ");
                    printf("Incomplete BANK header found\n");
                    ret = -3;
                } else if (swap) {
                    hdr->extra = SWAP32_MASKED(hdr->extra);
                }
                break;
            case 0x100:
                if ((s32)hdr->size != (s32)hdr->count * 16) {
                    printf("DCSERROR: ");
                    printf("BankReadHeader BAD SIZE for call list");
                    ret = -4;
                }
                hdr->extra = -1;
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
#pragma pop

/* 0x800D4048 */
#pragma push
s32 BankParseHeader(BankHeader* arg0, s32* arg1, s32* arg2) {
    char tag[4];
    s32 ret = 0;
    u32 v = arg0->id;

    tag[0] = (s8)(v >> 24);
    tag[1] = (v >> 16) & 0xFF;
    tag[2] = (v >> 8) & 0xFF;
    tag[3] = v & 0xFF;
    if (strncmp(tag, "VBNK", 4) == 0) {
        *arg1 = TRUE;
    } else if (strncmp(tag, "KNBV", 4) == 0) {
        *arg1 = FALSE;
    } else {
        printf("DCSERROR: ");
        printf("BankReadHeader NOT A BANK!\n");
        *arg1 = FALSE;
        *arg2 = 0;
        ret = -1;
    }
    if (ret >= 0) {
        *arg2 = arg0->type & 0xFFFF;
        printf("DCS: ");
        printf("Bank type %d.%03d,  made with VAGBANK v%d.%03d\n", (arg0->type >> 8) & 0xFF, arg0->type & 0xFF, arg0->type >> 24, (arg0->type >> 16) & 0xFF);
    }
    return ret;
}
#pragma pop

/* 0x800D415C */
s32 VagParseHeader(FileBuf* file, VagHeader* hdr, DcsSample* info) {
    s32 ret;
    char tag[4];
    u8 buf[0x60];
    u32 v;

    ret = 0;
    v = hdr->id;
    tag[0] = v >> 24;
    tag[1] = (v >> 16) & 0xFF;
    tag[2] = (v >> 8) & 0xFF;
    tag[3] = v & 0xFF;
    info->predScale = 0;
    if (strncmp(tag, "pGAV", 4) == 0) {
        v = hdr->dataSize;
        info->memSPU.size = info->length = SWAP32(v);
        v = hdr->sampleRate;
        info->rate = (SWAP32(v) << 12) / 48000;
        v = hdr->type;
        hdr->type = SWAP32(v);
    } else if (strncmp(tag, "VAGp", 4) == 0) {
        v = hdr->dataSize;
        info->length = v;
        info->memSPU.size = v;
        info->rate = (hdr->sampleRate << 12) / 48000;
    } else {
        printf("DCSERROR: ");
        printf("VagParseHeader NOT A VAG!\n");
        info->rate = 0;
        ret = -1;
        info->length = 0;
        info->memSPU.size = 0;
    }
    if (hdr->type == 0x28) {
        if ((u32)FileBufGet(file, buf, 0x60) != 0x60) {
            ret = -1;
        }
        memcpy(info->coef, buf + 0x1C, 0x20);
        info->predScale = *(u16*)(buf + 0x3E);
    } else if (hdr->type == 0x29) {
        info->predScale = 1;
    }
    return ret;
}

/* 0x800D42E4 */
#pragma push
void dcsSetStreamFlag(void* arg0, s32 arg1) {
    s32 var_r0;

    if (arg0 != NULL) {
        if (arg1 != 0) {
            var_r0 = 0;
        } else {
            var_r0 = 1;
        }
        *(s32*)((u8*)arg0 + 0x1C) = var_r0;
    }
}
#pragma pop
