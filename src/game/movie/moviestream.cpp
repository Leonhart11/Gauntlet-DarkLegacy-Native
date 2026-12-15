/*
 * game/movie/moviestream.cpp: 0x800DB29C-0x800DBE98 (merged from 36 single-function units).
 *
 * MWCC GC/1.2.5, cflags_demo (-O4, -Cpp_exceptions on, -str reuse,readonly), C++.
 *
 * Classes recovered from the target's vtables/RTTI/extab (names from the binary's RTTI strings):
 *   MoviePlayerBase (abstract: dtor + Open/Update/Close) <- MoviePlayer (members MovieStream at +0x20,
 *   VQCodec at +0x150); Codec <- VQCodec (data first, vptr at +0x20, five virtual slots after the dtor).
 *   MovieStream is a plain class (ctor/dtor).  The member functions replace the old fn_800DA60C /
 *   fn_800DA6A4 / fn_800DA920 / fn_800D8784 / fn_800D9614 / fn_800D9648 / fn_800D967C / fn_800D96B0 /
 *   dtor_800DBB94 / fn_800DBC64 / fn_800DBE04 placeholders (symbols.txt renamed to the mangled names).
 *
 * Where the TU ends: the VQCodec ctor at 0x800DBE04 is the last function (it owns the VQ quantize table
 * at .bss 0x80321340 and the instance count at .sbss 0x803452B8, which ~VQCodec also uses).  Everything
 * from 0x800DBE98 on (YCbCr convert, Codec dtor/ctor, little-endian readers) is game/movie/codec.cpp:
 * its sdata2 pool restarts (the double 0x4330000000000000 exists a second time at 0x803493F0) and its
 * .sbss starts a new 8-aligned object at 0x803452C0.
 *
 * Functions that must not be auto-inlined into later callers carry `#pragma auto_inline off` /
 * `dont_inline`: the original had them as plain calls although they are defined earlier in the file.
 */
#include "common.h"

extern "C" {
#undef NULL
#define NULL 0

/* Shared declarations for the whole translation unit. */
void* AllocHiMem(u32 size);
void __dla__FPv(void* p);
void __dl__FPv(void* p);
void ResetAllocTot(void);
void DCFlushRange(void* addr, u32 nBytes);
void DCInvalidateRange(void* addr, u32 nBytes);
void GXInvalidateTexAll(void);
u16 ReadU16LE(u8* src);
u32 ReadU32LE(u8* src);
u32 ReadF32LE(u8* src);
void* memcpy(void* dst, const void* src, u32 n);
void* memset(void* dst, int c, u32 n);
void adsPoll(void);
s32 sndCmd16(s32);
s32 sndCmd17(u8* arg0, s32 arg1);
s32 sceLseek(s32, s32, s32);
s32 sceRead(s32 fd, void* dst, s32 size);
void VQYCbCrToRGB(void* arg0, u8* p);
void VQCodebookToYUY2(void* arg0, u8* src, s32 n);
void VQCodebookToUYVY(void* arg0, u8* src, s32 n);

#include "game/movie/movie.h"

s32 VQDecodeFrame(VQDecoder* arg0, s32 arg1, s32 arg2, u8* arg3, BmpHeader* arg4, u8* arg5);
s32 VQUnpack(void* arg0, u8* arg1, s32 arg2, u8* arg3);
/* .sbss */
s32 RingBufUsed(RingBuf* arg0);
void RingBufInit(RingBuf* arg0);
extern u8 gMovieFrameTimeReset;
extern s32 gMovieAllocCount;
extern MoviePlayer* gMovieStreamState;

/* .bss */
extern u8 gMovieTexObj[0x20];
extern char gMovieAudioCallback[0x18];
u8 MovieStreamReadAudio(MovieStream* arg0, u8* arg1, s32 arg2, s32 arg3);
struct RingBuf;
u8 VQMaskBitCount(void* arg0, s32 x);
u8 VQMaskShift(void* arg0, s32 x);
u8 MovieDecoderInitBuffers(MovieStream* this_, u32 size, u8 flag);
void MovieStreamStart(MovieStream* obj, s32 arg1, s32 arg2);
void MovieStreamPopChunk(MovieStream* arg0);
void* MovieStreamGetChunk(MovieStream* arg0);
void MovieStreamFill(MovieStream* s, s32 file, s32 size);
s32 RingBufRead(struct RingBuf* rb, u8* dst, s32 len, u8 consume);
s32 RingBufWrite(struct RingBuf* rb, u8* src, s32 len);
extern "C++" {
inline void operator delete(void* p) throw() {
    if (p != NULL) {
        gMovieAllocCount--;
        if (gMovieAllocCount == 0) {
            ResetAllocTot();
        }
    }
}
void operator delete[](void* p) throw();
}
struct RingBufHeap;
struct RingBufDataOwner;
void RingBufAlloc(struct RingBufHeap* this_, s32 arg1);
struct RingBufDataOwner* RingBufDestroy(struct RingBufDataOwner* this_, s16 flags);
void MovieStreamFreeBuffers(MovieStream* dec, s32 fd);
void VQLzDecompress(u8* src, s32 size, u8* dst, s32* outSize);

/* ===== auto/text_800DB29C.c ===== */
#pragma push
/* Functions from 0x800DB29C to 0x800DB2F4, found by decomp-toolkit. */
#include "common.h"
void MovieStreamPopChunk(MovieStream *arg0) {
    MovieChunk *node = arg0->chunks;

    arg0->chunks = node->next;
    arg0->tail = node->offset + node->size;
    node->next = arg0->freeList;
    arg0->freeList = node;
    if (arg0->chunks != NULL && arg0->tail + arg0->chunks->size >= arg0->capacity) {
        arg0->tail = 0;
    }
}
#pragma pop

/* ===== auto/text_800DB2F4.c ===== */
#pragma push
#pragma optimize_for_size on
u8 MovieStreamReadAudio(MovieStream *arg0, u8 *arg1, s32 arg2, s32 arg3) {
    s32 pad[2];
    if (RingBufUsed(&arg0->audio) < arg3) {
        memset(arg1, 0, arg3);
        return 0;
    }
    arg0->consumeAudio = 1;
    RingBufRead(&arg0->audio, arg1, arg3, arg0->consumeAudio);
    return 1;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800DB36C.c ===== */
#pragma push
/* Functions from 0x800DB36C to 0x800DB3D4, found by decomp-toolkit. */
#include "common.h"

void* MovieStreamGetChunk(MovieStream* arg0) {
    MovieChunk *temp_r0;

    temp_r0 = arg0->chunks;
    if ((temp_r0 == NULL) || (((u32) temp_r0->video == 0U) && ((u32) temp_r0->audio == 0U) && (temp_r0->junkSize == 0U))) {
        return NULL;
    }
    if (((u32) temp_r0->next == 0U) && (arg0->filePos != arg0->fileSize)) {
        return NULL;
    }
    return temp_r0;
}
#pragma pop

/* ===== auto/text_800DB3D4.c ===== */
#pragma push


static inline MovieChunk* lastChunk800DB3D4(MovieStream* s) {
    MovieChunk* c;

    for (c = s->chunks; c != NULL && c->next != NULL; c = c->next) {
    }
    return c;
}

static inline void linkChunk800DB3D4(MovieStream* s, MovieChunk* prev) {
    prev->next = s->freeList;
    s->freeList = s->freeList->next;
}

static inline void clearSizes800DB3D4(MovieChunk* c) {
    c->junkSize = 0;
    c->videoSize = 0;
    c->audioSize = 0;
}

static inline u8* ptrAt800DB3D4(MovieStream* s, u32 offset) {
    return s->buf + offset;
}

static inline u32 headDist800DB3D4(MovieStream* s, u32 offset) {
    return s->head - offset;
}

static inline u8* bufAt800DB3D4(u8* buf, u32 offset) {
    return buf + offset;
}

static inline u32 parseStep800DB3D4(MovieChunk* c, MovieStream* s, u32 pos) {
    s32 tag;
    u8* p;
    u32 len;

    p = s->buf + c->offset + pos;
    tag = ReadF32LE(p);
    len = ReadF32LE(p + 4);
    if (tag == 'TSIL') {
        pos += 0xC;
    } else {
        pos += len + 8;
        switch (tag) {
        case 'bw10':
            c->audio = p + 8;
            c->audioSize = len;
            c->audioPos = s->audioTotal;
            s->audioTotal += len;
            RingBufWrite(&s->audio, p + 8, len);
            break;
        case 'KNUJ':
            c->junkSize = len;
            break;
        case 'bd00':
        case 'cd00':
            c->video = p + 8;
            c->videoSize = len;
            c->frame = s->numFrames;
            s->numFrames++;
            break;
        }
        pos = (pos + 1) & ~1;
    }
    return pos;
}

static inline u32 readTag800DB3D4(MovieStream* s, u32 offset) {
    u32 tag;

    if (offset >= s->capacity) {
        tag = ReadF32LE(s->buf);
    } else {
        tag = ReadF32LE(s->buf + offset);
    }
    return tag;
}

static inline void roundUp800DB3D4(s32* v) {
    *v = (*v + 0x7FF) & ~0x7FF;
}

static inline void clampMax800DB3D4(s32* v, s32 max) {
    if (*v > max) {
        *v = max;
    }
}

static inline void clampMaxLt800DB3D4(s32* v, s32 max) {
    if (max < *v) {
        *v = max;
    }
}

static inline void clampMin800DB3D4(s32* v, s32 min) {
    if (*v < min) {
        *v = min;
    }
}

static inline s32 space800DB3D4(MovieStream* s) {
    if (s->head >= s->tail) {
        if (s->tail != 0) {
            return s->capacity - s->head;
        }
        return s->capacity - s->head - 0x800;
    }
    return s->tail - s->head - 0x800;
}

void MovieStreamFill(MovieStream* s, s32 file, s32 size) {
    MovieChunk* c;
    unsigned end;
    unsigned int n;
    register unsigned long len;
    long off;
    s32* req = &size;
    MovieChunk* nc;
    int new_var;
    u32 sz;
    u32 t;
    u32 tmp;
    u32 pos;
    s32 tag;
    u8* p;
    u32 clen;

    if (s->pending != 0 || s->head > s->capacity - 0x800) {
        if (s->pending <= 0x10000) {
            memcpy(s->buf + s->head, s->readBuf, s->pending);
        }
        s->filePos += s->pending;
        s->head += s->pending;
        s->pending = 0;
        for (;;) {
            c = lastChunk800DB3D4(s);
            off = c->offset;
            end = off + c->size;
            if (end >= s->capacity - 0x800) {
                n = s->head - off;
                if (n != 0) {
                    if (s->tail <= s->head && s->tail > n) {
                    } else {
                        return;
                    }
                    memcpy(s->buf, s->buf + off, n);
                    s->head = n;
                    c->offset = 0;
                    break;
                }
            }
            if (s->head > s->tail) {
                if (end >= s->head - 8) {
                    break;
                }
            } else if (off < s->head - 8 && end >= s->head - 8) {
                break;
            }
            clearSizes800DB3D4(c);
            pos = 0;
            do {
                pos = parseStep800DB3D4(c, s, pos);
            } while (pos < c->size);
            if (s->filePos == s->fileSize) {
                break;
            }
            if (s->numFrames == s->maxFrames) {
                break;
            }
            n = c->offset + c->size + 8;
            if (n > s->head) {
                break;
            }
            switch (readTag800DB3D4(s, c->offset + c->size)) {
            case 'bd00':
            case 'TSIL':
            case 'KNUJ':
            case 'cd00':
            case 'bw10':
                break;
            default:
                s->numFrames = s->maxFrames;
                return;
            }
            if (c->offset + (sz = c->size + (new_var = 4)) >= s->capacity) {
                tmp = ReadF32LE(s->buf);
                len = tmp;
            } else {
                len = ReadF32LE(s->buf + new_var + (c->offset + c->size));
            }
            linkChunk800DB3D4(s, c);
            nc = c->next;
            nc->next = NULL;
            nc->offset = end;
            nc->size = len + 8 + (t = len & 1);
            nc->video = NULL;
            nc->audio = NULL;
            nc->junkSize = 0;
            nc->videoSize = 0;
            nc->audioSize = 0;
        }
    }
    roundUp800DB3D4(req);
    clampMaxLt800DB3D4(req, space800DB3D4(s));
    if (*req > (s32)(s->fileSize - s->filePos)) { *req = s->fileSize - s->filePos; }
    clampMin800DB3D4(req, 0);
    *req &= ~0x7FF;
    if (*req > 0 && s->numFrames < s->maxFrames) {
        sceRead(file, s->readBuf, *req);
        s->pending = *req;
    }
}
#pragma pop

/* ===== auto/text_800DB82C.c ===== */
#pragma push


#pragma optimize_for_size on
void MovieStreamStart(MovieStream *obj, s32 arg1, s32 arg2) {
    obj->fileSize = sceLseek(arg1, 0, 2);
    sceLseek(arg1, arg2, 0);
    obj->filePos = arg2;
    obj->pending = (obj->capacity - 0x2000) & ~0x7FF;
    sceRead(arg1, obj->buf, obj->pending);
    obj->chunks = obj->freeList;
    obj->freeList = obj->freeList->next;
    obj->chunks->next = NULL;
    obj->chunks->offset = 0;
    obj->chunks->size = ReadF32LE(obj->buf + 4) + 8;
    obj->chunks->size += obj->chunks->size & 1;
    obj->chunks->video = 0;
    obj->chunks->audio = 0;
    obj->chunks->junkSize = 0;
    obj->numFrames = 0;
    obj->consumeAudio = 0;
}
#pragma pop

/* ===== auto/text_800DB91C.c ===== */
#pragma push



static inline void *alloc_800DB91C(s32 size) {
    void *p;
    gMovieAllocCount++;
    p = AllocHiMem(size);
    return p;
}

#pragma optimize_for_size on
u8 MovieDecoderInitBuffers(MovieStream *this_, u32 size, u8 flag) {
    s32 i;

    operator delete[](this_->rawBuf);
    this_->rawBuf = 0;
    this_->buf = 0;
    operator delete[](this_->rawReadBuf);
    this_->rawReadBuf = 0;
    this_->readBuf = 0;
    operator delete[](this_->chunkPool);
    this_->capacity = 0;
    this_->tail = 0;
    this_->head = 0;
    this_->unk20 = 0;
    this_->unk24 = 0;
    this_->freeList = 0;
    this_->chunks = 0;
    this_->chunkPool = 0;
    if (flag) {
        RingBufAlloc((RingBufHeap*)&this_->audio, 0x40000);
    }
    this_->capacity = size & ~0x7FF;
    this_->rawBuf = (u8*)alloc_800DB91C(this_->capacity + 0x20);
    this_->rawReadBuf = (u8*)alloc_800DB91C(0x10020);
    this_->buf = (u8*)(((u32)this_->rawBuf + 0x20) & ~0x1F);
    this_->readBuf = (u8*)(((u32)this_->rawReadBuf + 0x20) & ~0x1F);
    this_->chunkPool = (MovieChunk*)alloc_800DB91C(0x2800);
    this_->freeList = this_->chunkPool;
    for (i = 0; i < 0xFF; i++) {
        this_->chunkPool[i].next = &this_->chunkPool[i + 1];
    }
    this_->chunkPool[i].next = NULL;
    return (this_->buf != 0) & 0xFF;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800DBA80.c ===== */
#pragma push

#pragma optimize_for_size on
extern "C" void MovieStreamFreeBuffers(MovieStream *dec, s32 fd) {
    MovieStream *self = dec;

    ::operator delete(self->rawBuf);
    self->rawBuf = 0;
    self->buf = 0;
    ::operator delete(self->rawReadBuf);
    self->rawReadBuf = 0;
    self->readBuf = 0;
    ::operator delete(self->chunkPool);
    self->capacity = 0;
    self->tail = 0;
    self->head = 0;
    self->unk20 = 0;
    self->unk24 = 0;
    self->freeList = 0;
    self->chunks = 0;
    self->chunkPool = 0;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800DBB94.c ===== */
#pragma push



static inline void free_800DBB94(void *p) throw() {
    if (p != NULL) {
        gMovieAllocCount--;
        if (gMovieAllocCount == 0) {
            ResetAllocTot();
        }
    }
}

#pragma optimize_for_size on
MovieStream::~MovieStream() {
    MovieStream* this_ = this;
    {
        operator delete[](this_->rawBuf);
        this_->rawBuf = 0;
        this_->buf = 0;
        operator delete[](this_->rawReadBuf);
        this_->rawReadBuf = 0;
        this_->readBuf = 0;
        operator delete[](this_->chunkPool);
        this_->capacity = 0;
        this_->tail = 0;
        this_->head = 0;
        this_->unk20 = 0;
        this_->unk24 = 0;
        this_->freeList = 0;
        this_->chunks = 0;
        this_->chunkPool = 0;
        RingBufDestroy((RingBufDataOwner*)&this_->audio, -1);
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800DBC64.c ===== */
#pragma push

MovieStream::MovieStream() {
    MovieStream* arg0 = this;
    RingBufInit(&arg0->audio);
    arg0->buf = arg0->rawBuf = arg0->readBuf = arg0->rawReadBuf = 0;
    arg0->head = arg0->tail = arg0->capacity = 0;
    arg0->unk20 = 0;
    arg0->unk24 = 0;
    arg0->chunks = arg0->chunkPool = arg0->freeList = 0;
}
#pragma pop

/* ===== auto/text_800DBCCC.c ===== */
#pragma push
/* Functions from 0x800DBCCC to 0x800DBD30, found by decomp-toolkit. */
#include "common.h"

u8 VQMaskBitCount(void* arg0, s32 x) {
    s32 n;

    if (x == 0) {
        return 0;
    }
    n = 0;
    while (x != 0) {
        n += x & 1;
        x >>= 1;
    }
    return n;
}

u8 VQMaskShift(void* arg0, s32 x) {
    s32 n;

    if (x == 0) {
        return 0;
    }
    n = 0;
    while (!(x & 1)) {
        x >>= 1;
        n++;
    }
    return n;
}
#pragma pop



/* ===== auto/text_800DBD30.c ===== */
/* VQCodec's 8-bit -> 5-bit quantize table and its instance count. */
u8 gVQQuant5Table[256];
u32 gVQCodecCount;
#pragma optimize_for_size on
static inline void free_800DBD30(void* p) throw() {
    if (p != NULL) {
        gMovieAllocCount--;
        if (gMovieAllocCount == 0) {
            ResetAllocTot();
        }
    }
}

VQCodec::~VQCodec() {
    free_800DBD30(unk30);
    gVQCodecCount--;
}
#pragma optimize_for_size reset

/* ===== auto/text_800DBE04.c ===== */
#pragma push
#pragma optimize_for_size on
VQCodec::VQCodec() {
    s32 i;

    if (gVQCodecCount == 0) {
        for (i = 0; i < 256; i++) {
            gVQQuant5Table[i] = (i * 31 + 128) / 255;
        }
    }
    gVQCodecCount++;
    unk30 = 0;
}
#pragma pop

}
